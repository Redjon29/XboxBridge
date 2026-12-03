#include <windows.h>
#include <filesystem>
#include <array>
#include <cstring>
#include <cstdio>
#include "guest_api.h"
struct State {
 std::array<unsigned char,256> memory{};
 unsigned logs=0, writes=0, reads=0, rejected=0;
};
std::uint64_t clock_service(void*) {
 LARGE_INTEGER t{}; return QueryPerformanceCounter(&t)?static_cast<std::uint64_t>(t.QuadPart):0;
}
int log_service(void* ctx,const char* p,std::uint32_t n) {
 if(!p || n>256) return 1;
 auto& s=*static_cast<State*>(ctx);
 ++s.logs; std::printf("Guest: %.*s\n",static_cast<int>(n),p); return 0;
}
int write_service(void* ctx,std::uint32_t offset,const void* p,std::uint32_t n) {
 auto& s=*static_cast<State*>(ctx);
 if(!p || offset>s.memory.size() || n>s.memory.size()-offset) {++s.rejected;return 1;}
 std::memcpy(s.memory.data()+offset,p,n);++s.writes;return 0;
}
int read_service(void* ctx,std::uint32_t offset,void* p,std::uint32_t n) {
 auto& s=*static_cast<State*>(ctx);
 if(!p || offset>s.memory.size() || n>s.memory.size()-offset) {++s.rejected;return 1;}
 std::memcpy(p,s.memory.data()+offset,n);++s.reads;return 0;
}
struct Module { HMODULE h{}; ~Module(){if(h) FreeLibrary(h);} };
int wmain() {
 wchar_t exe[32768]{};
 DWORD n=GetModuleFileNameW(nullptr,exe,32768);
 if(!n || n>=32768) return 2;
 auto path=std::filesystem::path(exe).parent_path()/L"BridgeGuest.dll";
 // Only the accompanying trusted synthetic test DLL. Not a sandbox.
 Module mod{LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32)};
 if(!mod.h) {std::printf("Load failed: %lu\n",GetLastError());return 3;}
 auto entry=reinterpret_cast<GuestEntry>(GetProcAddress(mod.h,"BridgeGuestMain"));
 if(!entry) return 4;
 State s;
 GuestServices api{sizeof(GuestServices),1,&s,clock_service,log_service,write_service,read_service};
 int rc=entry(&api);
 if(rc || s.logs!=1 || s.writes!=1 || s.reads!=1 || s.rejected!=2) {
  std::printf("Guest test FAIL (%d)\n",rc);return 5;
 }
 for(unsigned i=0;i<32;++i) if(s.memory[16+i]!=(i*17+9)%251) return 6;
 std::puts("Independent guest execution: PASS");
 std::puts("Host clock, log, memory and bounds checks: PASS");
 auto bad=api; bad.version=2;
 if(entry(&bad)!=10) return 7;
 bad=api; bad.size=8;
 if(entry(&bad)!=10) return 8;
 bad=api; bad.read=nullptr;
 if(entry(&bad)!=10 || entry(nullptr)!=10) return 9;
 if(s.logs!=1 || s.writes!=1 || s.reads!=1 || s.rejected!=2) return 10;
 std::puts("ABI rejection tests: PASS");
 return 0;
}
