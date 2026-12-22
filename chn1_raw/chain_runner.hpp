#pragma once
#include "config.hpp"
#include "packet_transport.hpp"
int run_chain(Transport& t,int role,int seconds,const Config& cfg,const std::string& out,const std::string& mode);
