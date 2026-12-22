#include "chain_message.hpp"
#include <stdexcept>
#include <algorithm>
namespace {
void append(Bytes& b,uint64_t v,int n) {
    for(int i=n-1;i>=0;--i) b.push_back(static_cast<uint8_t>(v>>(8*i)));
}
uint64_t get(const uint8_t* b,int n) {
    uint64_t v=0; for(int i=0;i<n;++i) v=(v<<8)|b[i]; return v;
}
}
Bytes pack_value(uint64_t v) { Bytes b; append(b,v,8); return b; }
uint64_t unpack_value(const Bytes& b) {
    if(b.size()!=8) throw std::runtime_error("bad value length");
    return get(b.data(),8);
}
Bytes encode(const Message& m) {
    auto kind=static_cast<uint8_t>(m.kind);
    if(kind<1 || kind>3 || kind!=m.source || m.session==0 || m.cycle==0 ||
       m.body.empty() || m.body.size()>1400 || (kind!=1 && m.body.size()!=8))
        throw std::runtime_error("invalid message fields");
    Bytes b; b.reserve(24+m.body.size()); append(b,0x43484E31,4);
    b.push_back(static_cast<uint8_t>(m.kind)); b.push_back(m.source);
    append(b,m.body.size(),2); append(b,m.session,8); append(b,m.cycle,8);
    b.insert(b.end(),m.body.begin(),m.body.end()); return b;
}
std::optional<Message> decode(const uint8_t* b,size_t n,bool ethernet_padding) {
    if(!b || n<24 || get(b,4)!=0x43484E31) return {};
    auto k=b[4], src=b[5]; auto len=get(b+6,2);
    if(k<1 || k>3 || src!=k || len==0 || len>1400 || n<24+len) return {};
    if(k!=1 && len!=8) return {};
    const size_t exact=24+len;
    if(n!=exact && !(ethernet_padding && exact<46 && n==46)) return {};
    if(get(b+8,8)==0 || get(b+16,8)==0) return {};
    // Ethernet padding is not part of the application payload.
    return Message{static_cast<Kind>(k),src,get(b+8,8),get(b+16,8),Bytes(b+24,b+24+len)};
}
