#pragma once
#include <cstdint>
#include <cstddef>
// XboxBridge experimental ABI v1. Not the Xbox ABI. Windows AMD64 only.
struct GuestServices {
 std::uint32_t size, version;
 void* context;
 std::uint64_t (*clock)(void*);
 int (*log)(void*, const char*, std::uint32_t);
 int (*write)(void*, std::uint32_t, const void*, std::uint32_t);
 int (*read)(void*, std::uint32_t, void*, std::uint32_t);
};
static_assert(sizeof(GuestServices)==48);
using GuestEntry=int(*)(const GuestServices*);
