#include "l2.hpp"
#include <algorithm>
#include <stdexcept>
namespace {
unsigned nibble(char c) {
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    throw std::runtime_error("invalid hexadecimal MAC digit");
}
}
Mac parse_mac(const std::string& value) {
    if(value.size()!=17) throw std::runtime_error("invalid MAC address: "+value);
    Mac mac{};
    for(size_t i=0;i<mac.size();++i) {
        size_t pos=i*3;
        if(i && value[pos-1]!=':') throw std::runtime_error("invalid MAC separator");
        mac[i]=static_cast<uint8_t>(16*nibble(value[pos])+nibble(value[pos+1]));
    }
    if((mac[0]&1) || std::all_of(mac.begin(),mac.end(),[](auto b){return b==0;}))
        throw std::runtime_error("MAC must be nonzero unicast");
    return mac;
}
Bytes encode_frame(const Mac& destination,const Mac& source,const Message& message) {
    auto body=encode(message);
    Bytes frame;
    frame.reserve(std::max<size_t>(60,14+body.size()));
    frame.insert(frame.end(),destination.begin(),destination.end());
    frame.insert(frame.end(),source.begin(),source.end());
    frame.push_back(chain_ether_type>>8);
    frame.push_back(chain_ether_type&255);
    frame.insert(frame.end(),body.begin(),body.end());
    if(frame.size()<60) frame.resize(60,0);
    return frame;
}
std::optional<Message> decode_frame(const uint8_t* frame,size_t size,const Mac& local,const std::array<Mac,3>& peers) {
    if(!frame || size<14 || !std::equal(local.begin(),local.end(),frame) ||
       frame[12]!=(chain_ether_type>>8) || frame[13]!=(chain_ether_type&255)) return {};
    auto message=decode(frame+14,size-14,true);
    if(!message || !std::equal(peers[message->source-1].begin(),peers[message->source-1].end(),frame+6)) return {};
    return message;
}
