#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

using Microsoft::WRL::ComPtr;
void check(HRESULT hr, const char* step);
ComPtr<ID3D12Resource> buffer(ID3D12Device*, D3D12_HEAP_TYPE,
                             D3D12_RESOURCE_STATES, UINT64);

namespace {
constexpr UINT width = 641;
constexpr UINT height = 360;
constexpr DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT depth_format = DXGI_FORMAT_D32_FLOAT;
constexpr float background[] = {0, 0, 0, 1};
struct Vertex { float x, y, z; };
constexpr Vertex vertices[] = {
    {-1.0f, 1.0f, 0.0f}, // Deliberately skipped by the index buffer.
    {0.0f, 0.75f, 0.25f}, {0.75f, -0.75f, 0.25f}, {-0.75f, -0.75f, 0.25f},
    {0.125f, 0.75f, 0.75f}, {0.875f, -0.75f, 0.75f}, {-0.625f, -0.75f, 0.75f}
};
constexpr std::uint16_t indices[] = {1, 2, 3, 4, 5, 6};
constexpr char shader[] = R"(
float4 VS(float3 position : POSITION) : SV_Position {
    return float4(position, 1);
}
float4 PS(float4 position : SV_Position) : SV_Target {
    return position.z < 0.5 ? float4(0, 1, 1, 1) : float4(1, 0, 0, 1);
}
)";

ComPtr<ID3DBlob> compile(const char* entry, const char* profile) {
    ComPtr<ID3DBlob> bytecode, errors;
    const auto hr = D3DCompile(shader, sizeof(shader) - 1, "triangle", nullptr,
                               nullptr, entry, profile, D3DCOMPILE_ENABLE_STRICTNESS,
                               0, &bytecode, &errors);
    if (FAILED(hr) && errors)
        std::cerr << static_cast<const char*>(errors->GetBufferPointer()) << '\n';
    check(hr, entry);
    return bytecode;
}

ComPtr<ID3D12PipelineState> pipeline(ID3D12Device* device, ID3D12RootSignature* root,
                                     bool depth_enabled) {
    auto vs = compile("VS", "vs_5_0");
    auto ps = compile("PS", "ps_5_0");
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature = root;
    desc.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    desc.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    desc.BlendState.RenderTarget[0] = {
        FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL
    };
    desc.SampleMask = UINT_MAX;
    desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    desc.RasterizerState.DepthClipEnable = TRUE;
    desc.DepthStencilState.DepthEnable = depth_enabled;
    desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    desc.DSVFormat = depth_format;
    desc.DepthStencilState.FrontFace = {
        D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP,
        D3D12_COMPARISON_FUNC_ALWAYS
    };
    desc.DepthStencilState.BackFace = desc.DepthStencilState.FrontFace;
    const D3D12_INPUT_ELEMENT_DESC position{
        "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
    };
    desc.InputLayout = {&position, 1};
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.NumRenderTargets = 1;
    desc.RTVFormats[0] = format;
    desc.SampleDesc.Count = 1;
    ComPtr<ID3D12PipelineState> result;
    check(device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&result)), "Triangle pipeline");
    return result;
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

struct Window {
    HWND handle = nullptr;

    void create() {
        const auto instance = GetModuleHandleW(nullptr);
        const wchar_t name[] = L"XboxBridgeTriangle";
        WNDCLASSW cls{};
        cls.lpfnWndProc = window_proc;
        cls.hInstance = instance;
        cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        cls.lpszClassName = name;
        if (!RegisterClassW(&cls)) throw std::runtime_error("Register triangle window");
        constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT rect{0, 0, width, height};
        if (!AdjustWindowRect(&rect, style, FALSE))
            throw std::runtime_error("Adjust triangle window");
        handle = CreateWindowExW(0, name, L"XboxBridge V0.10 - D3D12", style,
                                  CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left,
                                  rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
        if (!handle) throw std::runtime_error("Create triangle window");
    }

    ~Window() {
        if (handle && IsWindow(handle)) DestroyWindow(handle);
    }
};

void transition(ID3D12GraphicsCommandList* list, ID3D12Resource* resource,
                D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, before, after};
    list->ResourceBarrier(1, &barrier);
}

bool save_bitmap(const char* path, const unsigned char* image, UINT row_pitch) {
    constexpr DWORD row_bytes = width * 4;
    BITMAPFILEHEADER file{};
    file.bfType = 0x4D42;
    file.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    file.bfSize = file.bfOffBits + row_bytes * height;
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = -static_cast<LONG>(height);
    info.biPlanes = 1;
    info.biBitCount = 32;
    info.biCompression = BI_RGB;
    info.biSizeImage = row_bytes * height;

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    output.write(reinterpret_cast<const char*>(&file), sizeof(file));
    output.write(reinterpret_cast<const char*>(&info), sizeof(info));
    std::array<unsigned char, row_bytes> bgrx{};
    for (UINT y = 0; y < height; ++y) {
        const auto* rgba = image + y * row_pitch;
        for (UINT x = 0; x < row_bytes; x += 4) {
            bgrx[x] = rgba[x + 2];
            bgrx[x + 1] = rgba[x + 1];
            bgrx[x + 2] = rgba[x];
        }
        output.write(reinterpret_cast<const char*>(bgrx.data()), bgrx.size());
    }
    output.close();
    return static_cast<bool>(output);
}

bool verify_pixels(ID3D12Resource* readback, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,
                   UINT64 bytes, bool depth_enabled, const char* capture_path) {
    void* mapped = nullptr;
    const D3D12_RANGE read{0, static_cast<SIZE_T>(bytes)};
    check(readback->Map(0, &read, &mapped), "Map triangle readback");
    using Pixel = std::array<unsigned char, 4>;
    constexpr Pixel cyan{0, 255, 255, 255};
    constexpr Pixel red{255, 0, 0, 255};
    constexpr Pixel black{0, 0, 0, 255};
    struct Sample { UINT x, y; Pixel expected; };
    const Pixel overlap = depth_enabled ? cyan : red;
    const Sample samples[] = {
        {320, 100, overlap}, {240, 240, overlap}, {400, 240, overlap},
        {110, 300, cyan}, {570, 305, red},
        {16, 16, black}, {624, 180, black}, {320, 340, black}
    };
    const auto* image = static_cast<const unsigned char*>(mapped) + layout.Offset;
    bool ok = true;
    for (const auto& sample : samples) {
        const auto* p = image + sample.y * layout.Footprint.RowPitch + sample.x * 4;
        const Pixel pixel{p[0], p[1], p[2], p[3]};
        const bool matches = pixel == sample.expected;
        ok &= matches;
        std::cout << "Pixel (" << sample.x << ", " << sample.y << "): "
                  << +p[0] << ' ' << +p[1] << ' ' << +p[2] << ' ' << +p[3]
                  << (matches ? " PASS\n" : " FAIL\n");
    }
    // Test pixel centers against the expected screen-space edges. The margin
    // accommodates subpixel rounding at the edges on different adapters.
    constexpr double top = height * 0.125;
    constexpr double bottom = height * 0.875;
    constexpr double center = width * 0.5;
    constexpr double margin = 1.0;
    UINT cyan_count = 0;
    UINT red_count = 0;
    UINT mismatches = 0;
    for (UINT y = 0; y < height; ++y) {
        const double py = y + 0.5;
        const double half_span = (py - top) * width / (2.0 * height);
        const auto* row = image + y * layout.Footprint.RowPitch;
        for (UINT x = 0; x < width; ++x) {
            const double px = x + 0.5;
            const auto edge_distance = [&](double midpoint) {
                return std::min({bottom - py, half_span - (px - midpoint),
                                 half_span + (px - midpoint)});
            };
            const double near_edge = edge_distance(center);
            const double far_edge = edge_distance(center + width / 16.0);
            const auto* p = row + x * 4;
            const Pixel pixel{p[0], p[1], p[2], p[3]};
            const bool is_cyan = pixel == cyan;
            const bool is_black = pixel == black;
            const bool is_red = pixel == red;
            cyan_count += is_cyan;
            red_count += is_red;
            const bool cyan_allowed = near_edge >= -margin && (depth_enabled || far_edge <= margin);
            const bool red_allowed = far_edge >= -margin && (!depth_enabled || near_edge <= margin);
            const bool black_allowed = near_edge <= margin && far_edge <= margin;
            mismatches += !(is_cyan && cyan_allowed) && !(is_red && red_allowed) &&
                          !(is_black && black_allowed);
        }
    }
    std::cout << "Coverage: " << cyan_count << " cyan pixels, " << red_count << " red pixels, " << mismatches
              << " mismatches across " << width * height << " pixels"
              << " (row pitch " << layout.Footprint.RowPitch << " bytes)\n";
    ok &= mismatches == 0;
    const bool write_capture = ok && capture_path;
    const bool saved = !write_capture || save_bitmap(capture_path, image, layout.Footprint.RowPitch);
    const D3D12_RANGE written{0, 0};
    readback->Unmap(0, &written);
    if (!saved) throw std::runtime_error(std::string("Cannot write triangle capture: ") + capture_path);
    if (write_capture) std::cout << "Triangle capture: " << capture_path << '\n';
    return ok;
}
}

bool run_triangle(ID3D12Device* device, IDXGIFactory4* factory, bool visible,
                  bool depth_enabled, const char* capture_path, UINT frame_count) {
    Window window;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<ID3D12Resource> target;
    ComPtr<ID3D12CommandQueue> queue;
    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    check(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue)), "Triangle queue");
    if (visible) {
        window.create();
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = width;
        desc.Height = height;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        check(factory->CreateSwapChainForHwnd(queue.Get(), window.handle, &desc,
                                              nullptr, nullptr, &swap), "Triangle swap chain");
        check(factory->MakeWindowAssociation(window.handle, DXGI_MWA_NO_ALT_ENTER),
              "Triangle window association");
        check(swap->GetBuffer(0, IID_PPV_ARGS(&target)), "Triangle back buffer");
    } else {
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.CreationNodeMask = heap.VisibleNodeMask = 1;
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = width;
        desc.Height = height;
        desc.DepthOrArraySize = desc.MipLevels = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                 D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(&target)),
              "Offscreen triangle target");
    }

    D3D12_ROOT_SIGNATURE_DESC root_desc{};
    root_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    ComPtr<ID3DBlob> signature;
    check(D3D12SerializeRootSignature(&root_desc, D3D_ROOT_SIGNATURE_VERSION_1,
                                      &signature, nullptr), "Serialize triangle root signature");
    ComPtr<ID3D12RootSignature> root;
    check(device->CreateRootSignature(0, signature->GetBufferPointer(),
          signature->GetBufferSize(), IID_PPV_ARGS(&root)), "Triangle root signature");
    const auto pso = pipeline(device, root.Get(), depth_enabled);
    ComPtr<ID3D12PipelineState> alternate_pso;
    if (frame_count > 1)
        alternate_pso = pipeline(device, root.Get(), !depth_enabled);
    D3D12_DESCRIPTOR_HEAP_DESC rtv_desc{};
    rtv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv_desc.NumDescriptors = 1;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    check(device->CreateDescriptorHeap(&rtv_desc, IID_PPV_ARGS(&rtv_heap)), "Triangle RTV heap");
    const auto rtv = rtv_heap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target.Get(), nullptr, rtv);

    constexpr SIZE_T geometry_bytes = sizeof(vertices) + sizeof(indices);
    const auto geometry = buffer(device, D3D12_HEAP_TYPE_UPLOAD,
                                 D3D12_RESOURCE_STATE_GENERIC_READ, geometry_bytes);
    const D3D12_RANGE no_read{0, 0};
    void* data = nullptr;
    check(geometry->Map(0, &no_read, &data), "Map triangle geometry");
    std::memcpy(data, vertices, sizeof(vertices));
    std::memcpy(static_cast<unsigned char*>(data) + sizeof(vertices), indices, sizeof(indices));
    const D3D12_RANGE geometry_range{0, geometry_bytes};
    geometry->Unmap(0, &geometry_range);
    const auto address = geometry->GetGPUVirtualAddress();
    const D3D12_VERTEX_BUFFER_VIEW vb{address, sizeof(vertices), sizeof(Vertex)};
    const D3D12_INDEX_BUFFER_VIEW ib{address + sizeof(vertices), sizeof(indices), DXGI_FORMAT_R16_UINT};

    D3D12_DESCRIPTOR_HEAP_DESC dsv_desc{};
    dsv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsv_desc.NumDescriptors = 1;
    ComPtr<ID3D12DescriptorHeap> dsv_heap;
    check(device->CreateDescriptorHeap(&dsv_desc, IID_PPV_ARGS(&dsv_heap)), "Triangle DSV heap");
    const auto dsv = dsv_heap->GetCPUDescriptorHandleForHeapStart();
    D3D12_HEAP_PROPERTIES depth_heap{};
    depth_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    depth_heap.CreationNodeMask = depth_heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC depth_desc{};
    depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depth_desc.Width = width;
    depth_desc.Height = height;
    depth_desc.DepthOrArraySize = depth_desc.MipLevels = 1;
    depth_desc.Format = depth_format;
    depth_desc.SampleDesc.Count = 1;
    depth_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear_depth{};
    clear_depth.Format = depth_format;
    clear_depth.DepthStencil.Depth = 1.0f;
    ComPtr<ID3D12Resource> depth;
    check(device->CreateCommittedResource(&depth_heap, D3D12_HEAP_FLAG_NONE, &depth_desc,
              D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear_depth, IID_PPV_ARGS(&depth)),
          "Triangle depth buffer");
    device->CreateDepthStencilView(depth.Get(), nullptr, dsv);

    const auto target_desc = target->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
    UINT64 bytes = 0;
    device->GetCopyableFootprints(&target_desc, 0, 1, 0, &layout, nullptr, nullptr, &bytes);
    const auto readback = buffer(device, D3D12_HEAP_TYPE_READBACK,
                                 D3D12_RESOURCE_STATE_COPY_DEST, bytes);
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    check(device->CreateCommandAllocator(queue_desc.Type, IID_PPV_ARGS(&allocator)),
          "Triangle allocator");
    check(device->CreateCommandList(0, queue_desc.Type, allocator.Get(), pso.Get(),
                                    IID_PPV_ARGS(&list)), "Triangle command list");
    check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "Triangle fence");

    constexpr UINT timestamp_count = 3;
    constexpr UINT64 timestamp_bytes = timestamp_count * sizeof(UINT64);
    ComPtr<ID3D12QueryHeap> timestamps;
    ComPtr<ID3D12Resource> timestamp_readback;
    UINT64 frequency = 0;
    if (frame_count > 1) {
        check(queue->GetTimestampFrequency(&frequency), "Triangle timestamp frequency");
        if (frequency == 0) throw std::runtime_error("Triangle timestamp frequency is zero");
        D3D12_QUERY_HEAP_DESC query_desc{};
        query_desc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        query_desc.Count = timestamp_count;
        check(device->CreateQueryHeap(&query_desc, IID_PPV_ARGS(&timestamps)), "Triangle query heap");
        timestamp_readback = buffer(device, D3D12_HEAP_TYPE_READBACK,
                                    D3D12_RESOURCE_STATE_COPY_DEST, timestamp_bytes);
        std::cout << "D3D12 queue timestamp frequency: " << frequency << " Hz\n";
    }

    bool ok = true;
    for (UINT frame = 0; frame < frame_count; ++frame) {
        const bool alternate = frame % 2 != 0;
        const bool frame_depth = alternate ? !depth_enabled : depth_enabled;
        if (frame != 0) {
            // The previous fence wait completed before these objects are reset.
            check(allocator->Reset(), "Reset triangle allocator");
            check(list->Reset(allocator.Get(), alternate ? alternate_pso.Get() : pso.Get()),
                  "Reset triangle command list");
        }
        std::cout << "Frame " << frame + 1 << '/' << frame_count << " | depth test: "
                  << (frame_depth ? "enabled" : "disabled (control)") << '\n';

        if (timestamps)
            list->EndQuery(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
        if (visible)
            transition(list.Get(), target.Get(), D3D12_RESOURCE_STATE_PRESENT,
                       D3D12_RESOURCE_STATE_RENDER_TARGET);
        const D3D12_VIEWPORT viewport{0, 0, width, height, 0, 1};
        const D3D12_RECT scissor{0, 0, width, height};
        list->RSSetViewports(1, &viewport);
        list->RSSetScissorRects(1, &scissor);
        list->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
        list->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
        list->ClearRenderTargetView(rtv, background, 0, nullptr);
        list->SetGraphicsRootSignature(root.Get());
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->IASetVertexBuffers(0, 1, &vb);
        list->IASetIndexBuffer(&ib);
        list->DrawIndexedInstanced(3, 1, 0, 0, 0);
        // Submit the farther triangle last so overlap verifies the depth test.
        list->DrawIndexedInstanced(3, 1, 3, 0, 0);
        if (timestamps)
            list->EndQuery(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);

        transition(list.Get(), target.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                   D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION source{};
        source.pResource = target.Get();
        source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        D3D12_TEXTURE_COPY_LOCATION destination{};
        destination.pResource = readback.Get();
        destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        destination.PlacedFootprint = layout;
        list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
        if (timestamps) {
            list->EndQuery(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2);
            list->ResolveQueryData(timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0,
                                   timestamp_count, timestamp_readback.Get(), 0);
        }
        transition(list.Get(), target.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE,
                   visible ? D3D12_RESOURCE_STATE_PRESENT : D3D12_RESOURCE_STATE_RENDER_TARGET);

        check(list->Close(), "Close triangle command list");
        HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event) throw std::runtime_error("Create triangle fence event");
        ID3D12CommandList* commands[] = {list.Get()};
        queue->ExecuteCommandLists(1, commands);
        HRESULT hr = queue->Signal(fence.Get(), frame + 1);
        if (SUCCEEDED(hr)) hr = fence->SetEventOnCompletion(frame + 1, event);
        const DWORD wait = SUCCEEDED(hr) ? WaitForSingleObject(event, 15000) : WAIT_FAILED;
        CloseHandle(event);
        check(hr, "Signal triangle fence");
        if (wait != WAIT_OBJECT_0) throw std::runtime_error("Triangle fence wait failed or timed out");
        check(device->GetDeviceRemovedReason(), "Triangle device status");
        if (timestamps) {
            void* mapped = nullptr;
            const D3D12_RANGE read{0, timestamp_bytes};
            check(timestamp_readback->Map(0, &read, &mapped), "Map triangle timestamps");
            std::array<UINT64, timestamp_count> ticks{};
            std::memcpy(ticks.data(), mapped, timestamp_bytes);
            const D3D12_RANGE no_write{0, 0};
            timestamp_readback->Unmap(0, &no_write);
            if (!std::is_sorted(ticks.begin(), ticks.end()))
                throw std::runtime_error("Triangle timestamps are out of order");
            const double microseconds_per_tick = 1'000'000.0 / static_cast<double>(frequency);
            std::cout << std::fixed << std::setprecision(3)
                      << "D3D12 queue: render " << (ticks[1] - ticks[0]) * microseconds_per_tick
                      << " us | copy " << (ticks[2] - ticks[1]) * microseconds_per_tick
                      << " us\n" << std::defaultfloat;
        }
        ok &= verify_pixels(readback.Get(), layout, bytes, frame_depth, capture_path);
    }
    std::cout << "Triangle pixel readback: " << (ok ? "PASS" : "FAIL") << std::endl;

    if (visible) {
        SetWindowTextW(window.handle, ok ? L"XboxBridge V0.10 - Pixel readback PASS"
                                        : L"XboxBridge V0.10 - Pixel readback FAIL");
        ShowWindow(window.handle, SW_SHOW);
        check(swap->Present(1, 0), "Present triangle");
        MSG message{};
        BOOL result;
        while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (result == -1) throw std::runtime_error("Triangle window message loop");
    }
    return ok;
}
