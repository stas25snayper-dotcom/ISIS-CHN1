#pragma once
#include "chain_work.hpp"
#include <optional>
enum class Kind:uint8_t { Data=1, Partial=2, Final=3 };
struct Message {
    Kind kind;
    uint8_t source;
    uint64_t session, cycle;
    Bytes body;
};
Bytes encode(const Message& m);
std::optional<Message> decode(const uint8_t* data,size_t size,bool ethernet_padding=false);
Bytes pack_value(uint64_t v);
uint64_t unpack_value(const Bytes& b);
