#pragma once
#include "config.hpp"
#include <cstdint>
#include <fstream>
#include <string>
class Stats {
    std::ofstream csv;
    uint64_t total_ns=0,min_ns=0,max_ns=0;
    int sample_step;
public:
    uint64_t sent=0, completed=0, invalid=0, missed=0, interrupted=0, over=0, samples=0;
    Stats(const std::string& dir,int every);
    void record(uint64_t cycle,uint64_t ns,bool correct);
    void save(const std::string& dir,const std::string& mode,double seconds,int requested,const std::string& status,const Config& config);
};
