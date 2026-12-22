#include "chain_message.hpp"
#include "config.hpp"
#include "l2.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <chrono>
static void require(bool ok){if(!ok) throw std::runtime_error("test assertion failed");}
int main() {
    auto data=make_payload(1,1024); require(data.size()==1024 && data!=make_payload(2,1024));
    auto p=partial(data,4),f=finish(data,p,4);
    require(f==finish(data,p,4) && f!=finish(data,p+1,4));
    Message m{Kind::Data,1,999,123,data}; auto b=encode(m); auto decoded=decode(b.data(),b.size());
    require(decoded && decoded->body==data && decoded->cycle==123 && decoded->session==999);
    require(!decode(b.data(),b.size()-1));
    b[0]=0; require(!decode(b.data(),b.size()));
    require(unpack_value(pack_value(f))==f);
    auto aa=parse_mac("02:00:00:00:00:01"),bb=parse_mac("02:00:00:00:00:02"),cc=parse_mac("02:00:00:00:00:03");
    std::array<Mac,3> peers{aa,bb,cc};
    auto frame=encode_frame(bb,aa,m);
    auto got=decode_frame(frame.data(),frame.size(),bb,peers);
    require(got && got->body==data);
    require(!decode_frame(frame.data(),frame.size(),cc,peers));
    auto damaged=frame; damaged[12]=0; require(!decode_frame(damaged.data(),damaged.size(),bb,peers));
    damaged=frame; damaged[11]^=1; require(!decode_frame(damaged.data(),damaged.size(),bb,peers));
    Message result{Kind::Partial,2,999,123,pack_value(p)};
    auto padded=encode_frame(aa,bb,result);
    require(padded.size()==60 && decode_frame(padded.data(),padded.size(),aa,peers));
    require(!decode(padded.data()+14,padded.size()-14)); // UDP has no Ethernet padding
    auto exact=encode(result); exact.push_back(0);
    require(!decode(exact.data(),exact.size()));
    require(!decode(nullptr,100));
    auto valid_frame=encode(result); valid_frame[5]=3;
    require(!decode(valid_frame.data(),valid_frame.size()));
    valid_frame=encode(result); std::fill(valid_frame.begin()+8,valid_frame.begin()+16,0);
    require(!decode(valid_frame.data(),valid_frame.size()));
    bool invalid_mac=false;
    try{parse_mac("02:00:00:00:00:0x");}catch(const std::runtime_error&){invalid_mac=true;}
    require(invalid_mac);
    auto path=std::filesystem::temp_directory_path()/("chn1-config-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::mt19937 gen(42);
    int accepted=0,rejected=0;
    for(int i=0;i<5000;++i) {
        int size=1+gen()%1400,it=1+gen()%32,step=1+gen()%1000,timeout=1+gen()%10000;
        bool stop=gen()%2;
        std::array<std::string,5> lines{
            "payload_size = "+std::to_string(size),
            "process_iters="+std::to_string(it),
            "csv_every="+std::to_string(step),
            "timeout_ms="+std::to_string(timeout),
            std::string("stop_on_over_200us = ")+(i%2?(stop?"true":"false"):std::to_string(stop))
        };
        std::shuffle(lines.begin(),lines.end(),gen);
        std::string valid;
        for(auto& line:lines) valid+="  "+line+" # comment"+(i%2?"\r\n":"\n");
        {std::ofstream o(path);o<<"# sample\n"<<valid;}
        auto c=load_config(path.string());
        require(c.payload_size==size && c.process_iters==it && c.csv_every==step && c.timeout_ms==timeout && c.stop_on_over_200us==stop); ++accepted;
        const char* bad[]={"payload_size=1401\n","process_iters=0\n","unknown=1\n","missing_eq\n","stop_on_over_200us=maybe\n",
            "csv_every=0\n","timeout_ms=10001\n","payload_size=1\npayload_size=2\n","payload_size=10junk\n","timeout_ms=99999999999999999999\n"};
        {std::ofstream o(path);o<<bad[i%10];}
        bool failed=false;try{load_config(path.string());}catch(const std::runtime_error&){failed=true;}
        require(failed); ++rejected;
    }
    std::filesystem::remove(path);
    std::cout<<"Protocol, Ethernet frames and computation OK; accepted="<<accepted<<"; rejected="<<rejected<<'\n';
}
