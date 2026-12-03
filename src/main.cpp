#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <iostream>
#include <iomanip>
#include <string>
#include <array>
#include <cstring>
#include <stdexcept>
#include <intrin.h>
using Microsoft::WRL::ComPtr;
void check(HRESULT hr, const char* step) {
    if (FAILED(hr)) { std::cerr << step << " HRESULT 0x" << std::hex
        << static_cast<unsigned long>(hr) << std::dec << "\n";
        throw std::runtime_error(step); }
}
struct Event {
    HANDLE h=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    ~Event(){ if(h) CloseHandle(h); }
};
ComPtr<ID3D12Resource> buffer(ID3D12Device* d, D3D12_HEAP_TYPE type,
                             D3D12_RESOURCE_STATES state, UINT64 bytes) {
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type=type; hp.CreationNodeMask=1; hp.VisibleNodeMask=1;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width=bytes; desc.Height=1; desc.DepthOrArraySize=1;
    desc.MipLevels=1; desc.SampleDesc.Count=1;
    desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> r;
    check(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&desc,state,
        nullptr,IID_PPV_ARGS(&r)),"Create buffer");
    return r;
}
bool gpu_test(ID3D12Device* d) {
    constexpr size_t N=4096;
    std::array<unsigned char,N> pattern{};
    for(size_t i=0;i<N;++i) pattern[i]=static_cast<unsigned char>((i*37+13)%251);
    auto up=buffer(d,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ,N);
    auto gpu=buffer(d,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST,N);
    auto down=buffer(d,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST,N);
    void* p=nullptr; D3D12_RANGE empty{0,0}, full{0,N};
    check(up->Map(0,&empty,&p),"Map upload");
    std::memcpy(p,pattern.data(),N); up->Unmap(0,&full);
    D3D12_COMMAND_QUEUE_DESC qd{}; qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> q; ComPtr<ID3D12CommandAllocator> a;
    ComPtr<ID3D12GraphicsCommandList> list; ComPtr<ID3D12Fence> fence;
    check(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)),"Queue");
    check(d->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&a)),"Allocator");
    check(d->CreateCommandList(0,qd.Type,a.Get(),nullptr,IID_PPV_ARGS(&list)),"List");
    check(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"Fence");
    list->CopyBufferRegion(gpu.Get(),0,up.Get(),0,N);
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource=gpu.Get();
    barrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    list->ResourceBarrier(1,&barrier);
    list->CopyBufferRegion(down.Get(),0,gpu.Get(),0,N);
    check(list->Close(),"Close list");
    Event event; if(!event.h) throw std::runtime_error("CreateEvent");
    ID3D12CommandList* lists[]={list.Get()};
    q->ExecuteCommandLists(1,lists);
    check(q->Signal(fence.Get(),1),"Signal");
    check(fence->SetEventOnCompletion(1,event.h),"Fence event");
    if(WaitForSingleObject(event.h,15000)!=WAIT_OBJECT_0)
        throw std::runtime_error("GPU timeout");
    check(d->GetDeviceRemovedReason(),"Device status");
    check(down->Map(0,&full,&p),"Map readback");
    bool ok=std::memcmp(p,pattern.data(),N)==0;
    down->Unmap(0,&empty);
    return ok;
}
bool run_triangle(ID3D12Device* device, IDXGIFactory4* factory, bool visible, bool depth_enabled, const char* capture_path, UINT frame_count);

int main(int argc,char** argv) {
    const std::string mode = argc >= 2 ? argv[1] : "";
    const bool test = mode == "--self-test";
    const bool test_warp = mode == "--self-test-warp";
    const bool triangle = mode == "--triangle";
    const bool depth_control = mode == "--triangle-depth-control";
    const bool capture = mode == "--triangle-capture";
    const bool repeat = mode == "--triangle-repeat-warp";
    const bool profile = mode == "--triangle-profile";
    const bool warp = mode == "--triangle-test-warp" || depth_control || capture || repeat || test_warp;
    if (argc > 3 || (argc == 3 && !triangle && !capture) ||
        (argc == 2 && capture) || (argc >= 2 && !test && !triangle && !warp && !profile)) {
        std::cerr << "Usage: XboxBridge [--self-test | --self-test-warp | --triangle [BMP] | --triangle-test-warp | "
                     "--triangle-depth-control | --triangle-capture BMP | --triangle-repeat-warp | --triangle-profile]\n";
        return 2;
    }
    const char* capture_path = argc == 3 ? argv[2] : nullptr;
    try {
        std::cout<<"XboxBridge 1.0 | Windows host lab\n";
        int regs[4]{}; char cpu[49]{};
        __cpuid(regs,static_cast<int>(0x80000000u));
        if(static_cast<unsigned>(regs[0])>=0x80000004u)
            for(unsigned i=0;i<3;++i) {
                __cpuid(regs,static_cast<int>(0x80000002u+i));
                std::memcpy(cpu+16*i,regs,16);
            }
        SYSTEM_INFO si{}; GetNativeSystemInfo(&si);
        MEMORYSTATUSEX mem{}; mem.dwLength=sizeof(mem);
        std::cout<<"CPU: "<<cpu<<" | logical threads: "<<si.dwNumberOfProcessors<<"\n";
        if(GlobalMemoryStatusEx(&mem))
            std::cout<<"RAM GiB: "<<mem.ullTotalPhys/1073741824.0<<"\n";
        ComPtr<IDXGIFactory4> factory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"DXGI");
        if (warp) {
            ComPtr<IDXGIAdapter> adapter;
            check(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)), "Find WARP adapter");
            ComPtr<ID3D12Device> device;
            check(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                   IID_PPV_ARGS(&device)), "Create WARP D3D12 device");
            std::cout << "D3D12 adapter: WARP (software)\n";
            if (test_warp) {
                const bool ok = gpu_test(device.Get());
                std::cout << "GPU round-trip: " << (ok ? "PASS" : "FAIL") << '\n';
                return ok ? 0 : 4;
            }
            return run_triangle(device.Get(), factory.Get(), false, !depth_control, capture_path, repeat ? 8u : 1u) ? 0 : 5;
        }
        ComPtr<ID3D12Device> selected; SIZE_T best=0;
        for(UINT i=0;;++i) {
            ComPtr<IDXGIAdapter1> adapter;
            HRESULT hr=factory->EnumAdapters1(i,&adapter);
            if(hr==DXGI_ERROR_NOT_FOUND) break;
            check(hr,"Enumerate adapter");
            DXGI_ADAPTER_DESC1 desc{}; check(adapter->GetDesc1(&desc),"Adapter desc");
            if(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            std::wcout<<L"GPU: "<<desc.Description<<L" | dedicated GiB: "
                       <<desc.DedicatedVideoMemory/1073741824.0<<L"\n";
            ComPtr<ID3D12Device> device;
            hr=D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&device));
            std::cout<<"D3D12 feature level 12_0: "<<(SUCCEEDED(hr)?"YES":"NO")<<"\n";
            ComPtr<IDXGIAdapter3> a3;
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            if(SUCCEEDED(adapter.As(&a3)) &&
               SUCCEEDED(a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info)))
                std::cout<<"Local VRAM budget GiB: "<<info.Budget/1073741824.0<<"\n";
            if(device && (!selected || desc.DedicatedVideoMemory>best)){
                selected=device; best=desc.DedicatedVideoMemory;
            }
        }
        if(!test && !triangle && !profile) { std::cout<<"Probe complete. No Xbox OS or game loaded.\n"; return 0; }
        if(!selected) { std::cerr<<"No hardware D3D12 device\n"; return 3; }
        if (profile) return run_triangle(selected.Get(), factory.Get(), false, true, nullptr, 8) ? 0 : 5;
        if (triangle) return run_triangle(selected.Get(), factory.Get(), true, true, capture_path, 1) ? 0 : 5;
        bool ok=gpu_test(selected.Get());
        std::cout<<"GPU round-trip: "<<(ok?"PASS":"FAIL")<<"\n"; return ok?0:4;
    } catch(const std::exception& e){ std::cerr<<e.what()<<"\n"; return 1; }
}
