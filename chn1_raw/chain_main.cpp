#include "chain_runner.hpp"
#include <iostream>
#include <stdexcept>
#include <charconv>
#include <csignal>
#include <array>
#include <string>
#include <set>
static int integer(const std::string& s,int lo,int hi) {
    int x=0; auto r=std::from_chars(s.data(),s.data()+s.size(),x);
    if(r.ec!=std::errc{} || r.ptr!=s.data()+s.size() || x<lo || x>hi) throw std::runtime_error("invalid number: "+s);
    return x;
}
int main(int argc,char** argv) {
    try {
        int role=0,seconds=60,port=38100;
        std::string config,mode="udp",iface,out="chain_out";
        std::array<std::string,3> macs; bool validate=false,help=false,crash=false;
        for(int i=1;i<argc;++i) {
            std::string a=argv[i];
            auto next=[&](){if(i+1==argc) throw std::runtime_error("missing value for "+a); return std::string(argv[++i]);};
            if(a=="--role") role=integer(next(),1,3);
            else if(a=="--seconds") seconds=integer(next(),1,86400);
            else if(a=="--base-port") port=integer(next(),1024,65532);
            else if(a=="--mode") mode=next();
            else if(a=="--iface") iface=next();
            else if(a=="--config") config=next();
            else if(a=="--out") out=next();
            else if(a=="--mac1" || a=="--mac2" || a=="--mac3") macs[a.back()-'1']=next();
            else if(a=="--check-config") validate=true;
            else if(a=="--help") help=true;
            else if(a=="--crash-test") crash=true;
            else throw std::runtime_error("unknown option: "+a);
        }
        auto cfg=config.empty()?Config{}:load_config(config);
        if(help || validate) {
            std::cout<<"payload_size="<<cfg.payload_size<<" process_iters="<<cfg.process_iters<<" csv_every="<<cfg.csv_every<<" timeout_ms="<<cfg.timeout_ms<<" stop_on_over_200us="<<cfg.stop_on_over_200us<<"\n";
            if(help) std::cout<<"--role 1|2|3 --mode udp|raw --seconds N --config FILE --out DIR --base-port N\nraw: --iface IFACE --mac1 MAC --mac2 MAC --mac3 MAC\n--check-config validates without network; --crash-test terminates this process for debugger demonstration.\n";
            return 0;
        }
        if(crash) {std::cerr<<"Intentional test SIGSEGV\n"; std::raise(SIGSEGV); return 1;}
        if(!role) throw std::runtime_error("required: --role 1|2|3");
        std::unique_ptr<Transport> t;
        if(mode=="udp") t=make_udp(role,port);
        else if(mode=="raw" && !iface.empty()) t=make_raw(role,iface,macs);
        else throw std::runtime_error("invalid mode or missing interface");
        return run_chain(*t,role,seconds,cfg,out,mode);
    } catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 2;}
}
