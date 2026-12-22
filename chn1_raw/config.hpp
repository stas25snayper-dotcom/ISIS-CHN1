#pragma once
#include <string>
struct Config {
    int payload_size=1024, process_iters=4, csv_every=50;
    bool stop_on_over_200us=false;
    int timeout_ms=100;
};
Config load_config(const std::string& path);
