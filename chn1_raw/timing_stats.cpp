#include "timing_stats.hpp"
#include <algorithm>
#include <iomanip>
#include <stdexcept>
Stats::Stats(const std::string& dir,int every):csv(dir+"/chain_samples.csv"),sample_step(every) {
    if(!csv) throw std::runtime_error("cannot create CSV");
    csv<<"cycle,latency_ns,correct\n";
}
void Stats::record(uint64_t cycle,uint64_t ns,bool correct) {
    ++completed; if(!correct) ++invalid;
    min_ns=completed==1?ns:std::min(min_ns,ns); max_ns=std::max(max_ns,ns); total_ns+=ns;
    bool first_over=ns>200000 && over==0;
    if(ns>200000) ++over;
    if(completed==1 || cycle%sample_step==0 || first_over) {csv<<cycle<<','<<ns<<','<<correct<<'\n'; ++samples;}
}
void Stats::save(const std::string& dir,const std::string& mode,double seconds,int requested,const std::string& status,const Config& config) {
    csv.flush();
    if(!csv) throw std::runtime_error("cannot write CSV");
    std::ofstream f(dir+"/chain_summary.txt"); if(!f) throw std::runtime_error("cannot write summary");
    f<<std::fixed<<std::setprecision(3)<<"transport="<<mode<<"\nelapsed_s="<<seconds
     <<"\nrequested_s="<<requested<<"\nrun_status="<<status
     <<"\npayload_size="<<config.payload_size<<"\nprocess_iters="<<config.process_iters<<"\ncsv_every="<<config.csv_every<<"\ntimeout_ms="<<config.timeout_ms
     <<"\nsent="<<sent<<"\ncompleted="<<completed<<"\ninvalid_results="<<invalid
     <<"\ntimeouts="<<missed<<"\ninterrupted="<<interrupted<<"\nmin_ns="<<min_ns<<"\nmax_ns="<<max_ns
     <<"\nmean_ns="<<(completed?double(total_ns)/completed:0.0)
     <<"\nover_200us_count="<<over<<"\nsample_count="<<samples
     <<"\ncycles_per_minute="<<(seconds>0?60.0*completed/seconds:0.0)<<"\n";
    f.flush(); if(!f) throw std::runtime_error("cannot write summary");
}
