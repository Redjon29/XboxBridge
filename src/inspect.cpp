#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <algorithm>
using U=std::uint64_t;
struct PE {
 std::vector<unsigned char> b;
 std::vector<IMAGE_SECTION_HEADER> sections;
 IMAGE_OPTIONAL_HEADER64 opt{};
 template<class T> T get(U p) const {
  if(p>b.size() || sizeof(T)>b.size()-p) throw std::runtime_error("Truncated PE");
  T v{}; std::memcpy(&v,b.data()+p,sizeof(v)); return v;
 }
 U offset(U r,U n) const {
  if(r<opt.SizeOfHeaders && n<=opt.SizeOfHeaders-r && r<=b.size() && n<=b.size()-r) return r;
  for(const auto& s:sections) {
   if(r<s.VirtualAddress) continue;
   U d=r-s.VirtualAddress;
   if(d>=s.SizeOfRawData || n>s.SizeOfRawData-d) continue;
   U p=U(s.PointerToRawData)+d;
   if(p<=b.size() && n<=b.size()-p) return p;
  }
  throw std::runtime_error("RVA not backed by file");
 }
 template<class T> T at(U r) const {return get<T>(offset(r,sizeof(T)));}
 std::string str(U r) const {
  std::string s;
  for(U i=0;i<1024;++i) {
   char c=at<char>(r+i); if(!c) return s;
   if(c<32 || c>126) throw std::runtime_error("Invalid import string");
   s+=c;
  }
  throw std::runtime_error("Unterminated string");
 }
 void run(const std::filesystem::path& path) {
  std::ifstream in(path,std::ios::binary|std::ios::ate);
  if(!in) throw std::runtime_error("Cannot open file");
  auto n=in.tellg();
  if(n<=0 || n>std::streamoff(256)*1024*1024) throw std::runtime_error("File size outside 1..256 MiB");
  b.resize(static_cast<size_t>(n)); in.seekg(0);
  if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size()))) throw std::runtime_error("Read failed");
  auto dos=get<IMAGE_DOS_HEADER>(0);
  if(dos.e_magic!=IMAGE_DOS_SIGNATURE || dos.e_lfanew<0) throw std::runtime_error("Not a PE file");
  U pe=static_cast<U>(dos.e_lfanew);
  if(get<DWORD>(pe)!=IMAGE_NT_SIGNATURE) throw std::runtime_error("Missing PE signature");
  auto h=get<IMAGE_FILE_HEADER>(pe+4);
  U op=pe+4+sizeof(h);
  if(h.Machine!=IMAGE_FILE_MACHINE_AMD64 || get<WORD>(op)!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
     h.SizeOfOptionalHeader<sizeof(opt)) throw std::runtime_error("Only standard AMD64 PE32+ supported");
  opt=get<IMAGE_OPTIONAL_HEADER64>(op);
  if(!h.NumberOfSections || h.NumberOfSections>96) throw std::runtime_error("Invalid section count");
  U st=op+h.SizeOfOptionalHeader;
  std::cout<<"XboxBridge PE lab | read-only\nAMD64 PE32+\nEntry RVA: 0x"<<std::hex<<opt.AddressOfEntryPoint<<std::dec<<"\n";
  for(unsigned i=0;i<h.NumberOfSections;++i) {
   auto s=get<IMAGE_SECTION_HEADER>(st+U(i)*sizeof(IMAGE_SECTION_HEADER));
   if(s.SizeOfRawData && (U(s.PointerToRawData)+s.SizeOfRawData>b.size())) throw std::runtime_error("Truncated section");
   sections.push_back(s);
   std::string name;
   for(auto c:s.Name) { if(!c) break; name+=(c>=32 && c<=126)?char(c):'?'; }
   std::cout<<"Section "<<name<<" | raw bytes "<<s.SizeOfRawData<<"\n";
  }
  if(opt.NumberOfRvaAndSizes<=IMAGE_DIRECTORY_ENTRY_IMPORT) { std::cout<<"No import directory\n";return; }
  auto d=opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if(!d.VirtualAddress && !d.Size) { std::cout<<"No imports\n";return; }
  if(!d.VirtualAddress || d.Size<sizeof(IMAGE_IMPORT_DESCRIPTOR)) throw std::runtime_error("Invalid import directory");
  unsigned total=0;
  for(U i=0;i<d.Size/sizeof(IMAGE_IMPORT_DESCRIPTOR) && i<4096;++i) {
   auto x=at<IMAGE_IMPORT_DESCRIPTOR>(U(d.VirtualAddress)+i*sizeof(IMAGE_IMPORT_DESCRIPTOR));
   if(!x.OriginalFirstThunk&&!x.FirstThunk&&!x.Name&&!x.TimeDateStamp&&!x.ForwarderChain) {std::cout<<"Total imports: "<<total<<"\n";return;}
   if(!x.Name || !x.FirstThunk) throw std::runtime_error("Invalid import descriptor");
   std::cout<<"DLL "<<str(x.Name)<<"\n";
   U thunk=x.OriginalFirstThunk?x.OriginalFirstThunk:x.FirstThunk;
   bool terminated=false;
   for(U j=0;j<65536 && total<100000;++j) {
    U t=at<ULONGLONG>(thunk+j*8);
    if(!t) { terminated=true;break; }
    ++total;
    if(t&IMAGE_ORDINAL_FLAG64) std::cout<<"  ordinal "<<(t&0xffff)<<"\n";
    else {
     if(t>0x7fffffff) throw std::runtime_error("Unsupported bound or invalid import");
     (void)at<WORD>(t);
     std::cout<<"  "<<str(t+2)<<"\n";
    }
   }
   if(!terminated) throw std::runtime_error("Import limit exceeded");
  }
  throw std::runtime_error("Missing import terminator");
 }
};
int wmain(int argc,wchar_t** argv) {
 if(argc!=2) {std::cerr<<"Usage: BridgeInspect <PE-file>\n"; return 2;}
 try {PE p;p.run(argv[1]);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
