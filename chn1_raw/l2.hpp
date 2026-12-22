#pragma once
#include "chain_message.hpp"
#include <array>
#include <string>
using Mac=std::array<uint8_t,6>;
constexpr uint16_t chain_ether_type=0x88B5;
Mac parse_mac(const std::string& value);
Bytes encode_frame(const Mac& destination,const Mac& source,const Message& message);
std::optional<Message> decode_frame(const uint8_t* frame,size_t size,const Mac& local,const std::array<Mac,3>& peers);
