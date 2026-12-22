#include "chain_runner.hpp"
#include "timing_stats.hpp"
#include <chrono>
#include <map>
#include <filesystem>
#include <iostream>
#include <csignal>
#include <random>
#include <algorithm>
namespace {
using Clock=std::chrono::steady_clock;
volatile std::sig_atomic_t stopped=0;
void stop_handler(int){stopped=1;}
struct Pending {
    std::optional<Bytes> data;
    std::optional<uint64_t> part;
};
}
int run_chain(Transport& t,int role,int seconds,const Config& c,const std::string& out,const std::string& mode) {
    stopped=0;
    std::signal(SIGINT,stop_handler); std::signal(SIGTERM,stop_handler);
    auto begin=Clock::now(), end=begin+std::chrono::seconds(seconds);
    if(role!=1) {
        std::map<std::pair<uint64_t,uint64_t>,Pending> pending;
        std::cout<<"READY node "<<role<<" ("<<mode<<")"<<std::endl;
        while(!stopped && Clock::now()<end) {
            auto m=t.receive(50); if(!m) continue;
            if(m->kind==Kind::Data && m->body.size()!=static_cast<size_t>(c.payload_size)) continue;
            if(role==2 && m->kind==Kind::Data) {
                Message answer{Kind::Partial,2,m->session,m->cycle,pack_value(partial(m->body,c.process_iters))};
                t.send(1,answer); t.send(3,answer);
            } else if(role==3 && (m->kind==Kind::Data || m->kind==Kind::Partial)) {
                auto key=std::make_pair(m->session,m->cycle);
                auto& item=pending[key];
                if(m->kind==Kind::Data) item.data=std::move(m->body);
                else item.part=unpack_value(m->body);
                if(item.data && item.part) {
                    t.send(1,{Kind::Final,3,m->session,m->cycle,pack_value(finish(*item.data,*item.part,c.process_iters))});
                    pending.erase(key);
                }
                // Bound the memory used by incomplete exchanges.
                if(pending.size()>64) pending.erase(pending.begin());
            }
        }
        return 0;
    }
    std::filesystem::create_directories(out);
    Stats s(out,c.csv_every);
    std::random_device rd; uint64_t session=(uint64_t(rd())<<32)|rd();
    if(session==0) session=1;
    uint64_t cycle=0;
    begin=Clock::now(); end=begin+std::chrono::seconds(seconds);
    std::string status="finished";
    while(!stopped && Clock::now()<end) {
        ++cycle;
        auto data=make_payload(cycle,c.payload_size);
        auto expected_part=partial(data,c.process_iters);
        auto expected_final=finish(data,expected_part,c.process_iters);
        Message request{Kind::Data,1,session,cycle,std::move(data)};
        auto start=Clock::now(); ++s.sent;
        t.send(2,request); t.send(3,request);
        std::optional<uint64_t> p,f,latency;
        auto deadline=start+std::chrono::milliseconds(c.timeout_ms);
        while(!stopped && Clock::now()<deadline && (!p || !f)) {
            auto left=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count();
            auto m=t.receive(static_cast<int>(std::max<int64_t>(1,left)));
            auto arrived=Clock::now();
            if(arrived>deadline) break;
            if(!m || m->cycle!=cycle || m->session!=session) continue;
            if(m->kind==Kind::Partial) p=unpack_value(m->body);
            if(m->kind==Kind::Final && !f) {
                f=unpack_value(m->body);
                latency=std::chrono::duration_cast<std::chrono::nanoseconds>(arrived-start).count();
            }
        }
        if(p && f) {
            s.record(cycle,*latency,*p==expected_part && *f==expected_final);
            if(c.stop_on_over_200us && *latency>200000) {status="threshold_stop"; break;}
        } else if(stopped) ++s.interrupted;
        else ++s.missed;
    }
    double elapsed=std::chrono::duration<double>(Clock::now()-begin).count();
    if(stopped) status="interrupted";
    s.save(out,mode,elapsed,seconds,status,c);
    std::cout<<"Completed: "<<s.completed<<"; invalid: "<<s.invalid<<"; timeout: "<<s.missed<<"; over 200 us: "<<s.over<<std::endl;
    return s.invalid || !s.completed || status!="finished" ? 1:0;
}
