#include "packet_transport.hpp"
#include "l2.hpp"
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <linux/if_packet.h>
#include <linux/if_ether.h>
#include <net/if_arp.h>
#include <sys/ioctl.h>
#include <algorithm>
#include <cstring>
#include <cerrno>
#include <stdexcept>
#include <cstdio>
namespace {
struct Fd {
    int n=-1;
    ~Fd(){if(n>=0) close(n);}
    void check(){if(n<0) throw std::runtime_error(std::strerror(errno));}
};
bool readable(int fd,int ms) {
    pollfd p{fd,POLLIN,0}; int n;
    n=poll(&p,1,ms);
    if(n<0 && errno==EINTR) return false;
    if(n<0) throw std::runtime_error(std::strerror(errno));
    if(n>0 && (p.revents&(POLLERR|POLLNVAL|POLLHUP))) throw std::runtime_error("socket poll error");
    return n>0 && (p.revents&POLLIN);
}
void sent(ssize_t n,size_t size){if(n<0 || static_cast<size_t>(n)!=size) throw std::runtime_error("send failed: "+std::string(std::strerror(errno)));}
class Local final:public Transport {
    Fd fd; int base;
    sockaddr_in address(int role) const {
        sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(base+role); a.sin_addr.s_addr=htonl(INADDR_LOOPBACK); return a;
    }
public:
    Local(int role,int base_port):base(base_port) {
        fd.n=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0); fd.check();
        auto a=address(role);
        if(bind(fd.n,reinterpret_cast<sockaddr*>(&a),sizeof a)<0) throw std::runtime_error("UDP bind: "+std::string(std::strerror(errno)));
    }
    void send(int dst,const Message& m) override {
        auto b=encode(m); auto a=address(dst);
        sent(sendto(fd.n,b.data(),b.size(),0,reinterpret_cast<sockaddr*>(&a),sizeof a),b.size());
    }
    std::optional<Message> receive(int ms) override {
        if(!readable(fd.n,ms)) return {};
        uint8_t b[2048]; sockaddr_in from{}; socklen_t len=sizeof from;
        auto n=recvfrom(fd.n,b,sizeof b,0,reinterpret_cast<sockaddr*>(&from),&len);
        if(n<0 && errno==EINTR) return {};
        if(n<0) throw std::runtime_error("UDP receive failed");
        auto m=decode(b,n);
        if(!m || from.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) || ntohs(from.sin_port)!=base+m->source) return {};
        return m;
    }
};
class Ethernet final:public Transport {
    Fd fd; int index,role; std::array<Mac,3> macs;
public:
    Ethernet(int node,const std::string& iface,const std::array<std::string,3>& names):index(if_nametoindex(iface.c_str())),role(node) {
        if(role<1 || role>3) throw std::runtime_error("invalid role");
        if(!index) throw std::runtime_error("unknown interface: "+iface);
        for(int i=0;i<3;++i) macs[i]=parse_mac(names[i]);
        if(macs[0]==macs[1] || macs[0]==macs[2] || macs[1]==macs[2]) throw std::runtime_error("MAC addresses must be distinct");
        // Validate that the selected interface really belongs to this node.
        Fd query; query.n=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0); query.check();
        ifreq req{};
        if(iface.size()>=IFNAMSIZ) throw std::runtime_error("interface name too long");
        std::memcpy(req.ifr_name,iface.c_str(),iface.size()+1);
        if(ioctl(query.n,SIOCGIFHWADDR,&req)<0) throw std::runtime_error("cannot get interface MAC");
        const auto* actual=reinterpret_cast<const uint8_t*>(req.ifr_hwaddr.sa_data);
        if(req.ifr_hwaddr.sa_family!=ARPHRD_ETHER || !std::equal(macs[role-1].begin(),macs[role-1].end(),actual))
            throw std::runtime_error("interface MAC does not match role");
        if(ioctl(query.n,SIOCGIFFLAGS,&req)<0 || !(req.ifr_flags&IFF_UP))
            throw std::runtime_error("interface is not up");
        if(ioctl(query.n,SIOCGIFMTU,&req)<0 || req.ifr_mtu<1424)
            throw std::runtime_error("interface MTU is too small");
        fd.n=socket(AF_PACKET,SOCK_RAW|SOCK_CLOEXEC,htons(chain_ether_type)); fd.check();
        sockaddr_ll a{}; a.sll_family=AF_PACKET; a.sll_protocol=htons(chain_ether_type); a.sll_ifindex=index;
        if(bind(fd.n,reinterpret_cast<sockaddr*>(&a),sizeof a)<0) throw std::runtime_error("Ethernet bind failed");
    }
    void send(int dst,const Message& m) override {
        auto b=encode_frame(macs.at(dst-1),macs.at(role-1),m);
        sockaddr_ll a{}; a.sll_family=AF_PACKET; a.sll_protocol=htons(chain_ether_type); a.sll_ifindex=index; a.sll_halen=6;
        std::copy(macs.at(dst-1).begin(),macs.at(dst-1).end(),a.sll_addr);
        sent(sendto(fd.n,b.data(),b.size(),0,reinterpret_cast<sockaddr*>(&a),sizeof a),b.size());
    }
    std::optional<Message> receive(int ms) override {
        if(!readable(fd.n,ms)) return {};
        uint8_t b[2048]; sockaddr_ll a{}; socklen_t len=sizeof a;
        auto n=recvfrom(fd.n,b,sizeof b,0,reinterpret_cast<sockaddr*>(&a),&len);
        if(n<0 && errno==EINTR) return {};
        if(n<0) throw std::runtime_error("Ethernet receive failed");
        if(a.sll_pkttype==PACKET_OUTGOING) return {};
        return decode_frame(b,static_cast<size_t>(n),macs[role-1],macs);
    }
};
}
std::unique_ptr<Transport> make_udp(int role,int port){return std::make_unique<Local>(role,port);}
std::unique_ptr<Transport> make_raw(int role,const std::string& iface,const std::array<std::string,3>& macs){return std::make_unique<Ethernet>(role,iface,macs);}
