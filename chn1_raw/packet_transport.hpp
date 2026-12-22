#pragma once
#include "chain_message.hpp"
#include <array>
#include <memory>
#include <string>
class Transport {
public:
    virtual ~Transport()=default;
    virtual void send(int destination,const Message& message)=0;
    virtual std::optional<Message> receive(int timeout_ms)=0;
};
std::unique_ptr<Transport> make_udp(int role,int base_port);
std::unique_ptr<Transport> make_raw(int role,const std::string& iface,const std::array<std::string,3>& macs);
