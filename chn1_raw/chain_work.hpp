#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
using Bytes=std::vector<uint8_t>;
Bytes make_payload(uint64_t cycle, size_t count);
uint64_t partial(const Bytes& data,int passes);
uint64_t finish(const Bytes& data,uint64_t part,int passes);
