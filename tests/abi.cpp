#include "bridge_abi.h"
#include <string>
#include <iostream>
int main() {
    std::string out;
    BridgeHost host{sizeof(BridgeHost),1,&out,
        [](void*) -> std::uint64_t { return 42; },
        [](void* p,const char* s,std::uint32_t n) -> int {
            static_cast<std::string*>(p)->append(s,n); return 0;
        }};
    if (guest_entry(&host) || out != "bridge") return 1;
    host.version=2;
    if (guest_entry(&host) != 1 || guest_entry(nullptr) != 1) return 2;
    std::cout << "Synthetic ABI PASS\n";
}
