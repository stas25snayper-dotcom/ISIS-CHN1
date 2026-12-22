#include "config.hpp"
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <charconv>
static std::string trim(std::string s) {
    auto a=s.find_first_not_of(" \t\r\n");
    if(a==std::string::npos) return {};
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
Config load_config(const std::string& path) {
    std::ifstream in(path);
    if(!in) throw std::runtime_error("cannot open config: "+path);
    Config c; std::unordered_set<std::string> seen;
    std::string line; int n=0;
    while(std::getline(in,line)) {
        ++n; line=trim(line.substr(0,line.find('#'))); if(line.empty()) continue;
        auto fail=[&](const std::string& msg){return std::runtime_error("line "+std::to_string(n)+": "+msg);};
        auto eq=line.find('='); if(eq==std::string::npos) throw fail("expected key=value");
        auto key=trim(line.substr(0,eq)), val=trim(line.substr(eq+1));
        if(!seen.insert(key).second) throw fail("duplicate key: "+key);
        auto number=[&](int lo,int hi){
            int x=0; auto r=std::from_chars(val.data(),val.data()+val.size(),x);
            if(r.ec!=std::errc{} || r.ptr!=val.data()+val.size() || x<lo || x>hi)
                throw fail("out of range: "+key);
            return x;
        };
        if(key=="payload_size") c.payload_size=number(1,1400);
        else if(key=="process_iters") c.process_iters=number(1,32);
        else if(key=="csv_every") c.csv_every=number(1,1000);
        else if(key=="timeout_ms") c.timeout_ms=number(1,10000);
        else if(key=="stop_on_over_200us") {
            if(val=="1" || val=="true") c.stop_on_over_200us=true;
            else if(val=="0" || val=="false") c.stop_on_over_200us=false;
            else throw fail("invalid boolean");
        } else throw fail("unknown key: "+key);
    }
    if(in.bad()) throw std::runtime_error("cannot read config: "+path);
    return c;
}
