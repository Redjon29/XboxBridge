#pragma once
#include <cstdint>
// Experimental XboxBridge ABI only; not a Microsoft ABI.
struct BridgeHost {
    std::uint32_t size;
    std::uint32_t version;
    void* context;
    std::uint64_t (*clock_ticks)(void*);
    int (*write)(void*, const char*, std::uint32_t);
};
inline int guest_entry(const BridgeHost* host) {
    if (!host || host->size < sizeof(BridgeHost) || host->version != 1 ||
        !host->clock_ticks || !host->write) return 1;
    if (host->clock_ticks(host->context) == 0) return 2;
    return host->write(host->context, "bridge", 6);
}
