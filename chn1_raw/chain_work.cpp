#include "chain_work.hpp"
Bytes make_payload(uint64_t cycle,size_t count) {
    Bytes out(count); uint64_t state=cycle+1;
    for(auto& byte:out) {
        state=state*6364136223846793005ULL+1442695040888963407ULL;
        byte=static_cast<uint8_t>(state>>56);
    }
    return out;
}
static uint64_t transform(const Bytes& data,int passes,uint64_t seed) {
    uint64_t result=seed;
    for(int p=0;p<passes;++p) {
        for(auto byte:data) {
            result=(result<<7)|(result>>57);
            result=(result+byte+1)*1099511628211ULL;
        }
        result^=static_cast<uint64_t>(p+1);
    }
    return result;
}
uint64_t partial(const Bytes& data,int passes) {
    return transform(data,passes,0xCBF29CE484222325ULL);
}
uint64_t finish(const Bytes& data,uint64_t part,int passes) {
    return transform(data,passes,part^0xA0761D6478BD642FULL);
}
