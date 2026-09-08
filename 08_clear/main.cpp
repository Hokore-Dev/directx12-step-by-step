#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

using Microsoft::WRL::ComPtr;

static const UINT kFrameCount = 2;
static const UINT kWidth = 1280;
static const UINT kHeight = 720;

static bool g_running = true;

static void Check(HRESULT hr, const char* what)
{
    if (FAILED(hr))
    {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s 실패 (hr=0x%08lX)",
                      what, static_cast<unsigned long>(hr));
        throw std::runtime_error(buf);
    }
}

static bool EnableDebugLayer()
{
    ComPtr<ID3D12Debug> debug;
    if (FAILED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) { return false; }
    debug->EnableDebugLayer();
    return true;
}

static void DrainMessages(ID3D12Device* device)
{
    ComPtr<ID3D12InfoQueue> queue;
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&queue)))) { return; }

    const UINT64 count = queue->GetNumStoredMessages();
    for (UINT64 i = 0; i < count; ++i)
    {
        SIZE_T bytes = 0;
        queue->GetMessage(i, nullptr, &bytes);

        std::vector<char> raw(bytes);
        D3D12_MESSAGE* msg = reinterpret_cast<D3D12_MESSAGE*>(raw.data());
        if (FAILED(queue->GetMessage(i, msg, &bytes))) { continue; }

        const char* level = "정보";
        if (msg->Severity == D3D12_MESSAGE_SEVERITY_CORRUPTION) { level = "치명"; }
        else if (msg->Severity == D3D12_MESSAGE_SEVERITY_ERROR) { level = "에러"; }
        else if (msg->Severity == D3D12_MESSAGE_SEVERITY_WARNING) { level = "경고"; }

        std::printf("  [%s] %.*s\n", level,
                    static_cast<int>(msg->DescriptionByteLength), msg->pDescription);
    }
    queue->ClearStoredMessages();
}

struct Gpu
{
    ComPtr<IDXGIFactory6> Factory;
    ComPtr<ID3D12Device> Device;
    ComPtr<ID3D12CommandQueue> Queue;
    ComPtr<ID3D12CommandAllocator> Allocator;
    ComPtr<ID3D12GraphicsCommandList> CmdList;

    ComPtr<ID3D12Fence> Fence;
    UINT64 FenceValue = 0;
    HANDLE FenceEvent = nullptr;
};

static Gpu CreateGpu()
{
    EnableDebugLayer();

    Gpu gpu;
    Check(CreateDXGIFactory2(0, IID_PPV_ARGS(&gpu.Factory)), "CreateDXGIFactory2");

    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0;
         gpu.Factory->EnumAdapterByGpuPreference(
             i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
             IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND;
         ++i)
    {
        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                        IID_PPV_ARGS(&gpu.Device))))
        {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            std::printf("어댑터    : %ws\n", desc.Description);
            break;
        }
        adapter.Reset();
    }

    if (gpu.Device == nullptr)
    {
        throw std::runtime_error(
        "D3D12 를 지원하는 GPU 를 찾지 못했다.\n"
        "  · dxdiag 로 [디스플레이] 탭의 기능 수준이 11_0 이상인지 확인하라\n"
        "  · 그래픽 드라이버를 제조사 사이트에서 최신으로 올려라\n"
        "  · 원격 데스크톱으로 접속 중이라면 콘솔 세션에서 실행해 보라");
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    Check(gpu.Device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&gpu.Queue)),
          "CreateCommandQueue");

    Check(gpu.Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                             IID_PPV_ARGS(&gpu.Allocator)),
          "CreateCommandAllocator");

    Check(gpu.Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                        gpu.Allocator.Get(), nullptr,
                                        IID_PPV_ARGS(&gpu.CmdList)),
          "CreateCommandList");
    Check(gpu.CmdList->Close(), "Close");

    Check(gpu.Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&gpu.Fence)),
          "CreateFence");

    gpu.FenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (gpu.FenceEvent == nullptr) { throw std::runtime_error("CreateEvent 실패"); }

    return gpu;
}

static void WaitForGpu(Gpu& gpu)
{
    const UINT64 target = ++gpu.FenceValue;
    Check(gpu.Queue->Signal(gpu.Fence.Get(), target), "Signal");

    if (gpu.Fence->GetCompletedValue() < target)
    {
        Check(gpu.Fence->SetEventOnCompletion(target, gpu.FenceEvent),
              "SetEventOnCompletion");
        WaitForSingleObject(gpu.FenceEvent, INFINITE);
    }
}

static ComPtr<IDXGISwapChain3> CreateSwapChain(const Gpu& gpu, HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.BufferCount = kFrameCount;
    desc.Width = kWidth;
    desc.Height = kHeight;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.SampleDesc.Count = 1;

    ComPtr<IDXGISwapChain1> swapChain1;
    Check(gpu.Factory->CreateSwapChainForHwnd(
              gpu.Queue.Get(), hwnd, &desc, nullptr, nullptr, &swapChain1),
          "CreateSwapChainForHwnd");

    Check(gpu.Factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER),
          "MakeWindowAssociation");

    ComPtr<IDXGISwapChain3> swapChain;
    Check(swapChain1.As(&swapChain), "QueryInterface(IDXGISwapChain3)");
    return swapChain;
}

struct RenderTargets
{
    ComPtr<ID3D12DescriptorHeap> Heap;
    ComPtr<ID3D12Resource> Buffers[kFrameCount];
    UINT DescriptorSize = 0;
};

static RenderTargets CreateRenderTargets(const Gpu& gpu, IDXGISwapChain3* swapChain)
{
    RenderTargets rt;

    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    desc.NumDescriptors = kFrameCount;
    desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    Check(gpu.Device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&rt.Heap)),
          "CreateDescriptorHeap(RTV)");

    rt.DescriptorSize =
        gpu.Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_CPU_DESCRIPTOR_HANDLE handle = rt.Heap->GetCPUDescriptorHandleForHeapStart();

    std::printf("--- 렌더 타깃 뷰 ---\n");
    std::printf("디스크립터 한 칸 : %u 바이트 (이 드라이버가 정한 값)\n", rt.DescriptorSize);
    std::printf("힙 시작 주소     : 0x%016llX\n",
                static_cast<unsigned long long>(handle.ptr));

    for (UINT i = 0; i < kFrameCount; ++i)
    {
        Check(swapChain->GetBuffer(i, IID_PPV_ARGS(&rt.Buffers[i])), "GetBuffer");

        gpu.Device->CreateRenderTargetView(rt.Buffers[i].Get(), nullptr, handle);

        std::printf("  [%u] 0x%016llX   (시작 + %u * %u)\n",
                    i, static_cast<unsigned long long>(handle.ptr), i, rt.DescriptorSize);

        handle.ptr += rt.DescriptorSize;
    }

    return rt;
}

static D3D12_CPU_DESCRIPTOR_HANDLE RtvHandle(const RenderTargets& rt, UINT index)
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = rt.Heap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(index) * rt.DescriptorSize;
    return handle;
}

static void Barrier(ID3D12GraphicsCommandList* cmdList, ID3D12Resource* resource,
                    D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    cmdList->ResourceBarrier(1, &barrier);
}

static void RenderFrame(Gpu& gpu, IDXGISwapChain3* swapChain, const RenderTargets& rt,
                        const float clearColor[4])
{
    const UINT index = swapChain->GetCurrentBackBufferIndex();

    Check(gpu.Allocator->Reset(), "Allocator Reset");
    Check(gpu.CmdList->Reset(gpu.Allocator.Get(), nullptr), "CmdList Reset");

    Barrier(gpu.CmdList.Get(), rt.Buffers[index].Get(),
            D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);

    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = RtvHandle(rt, index);
    gpu.CmdList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);

    Barrier(gpu.CmdList.Get(), rt.Buffers[index].Get(),
            D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);

    Check(gpu.CmdList->Close(), "Close");

    ID3D12CommandList* lists[] = { gpu.CmdList.Get() };
    gpu.Queue->ExecuteCommandLists(1, lists);

    Check(swapChain->Present(1, 0), "Present");

    WaitForGpu(gpu);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_DESTROY:
        g_running = false;
        PostQuitMessage(0);
        return 0;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { DestroyWindow(hwnd); }
        return 0;

    default:
        break;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static HWND CreateMainWindow(HINSTANCE instance, const wchar_t* title)
{
    WNDCLASSEX wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"TypingCourseWindow";
    RegisterClassEx(&wc);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rect{ 0, 0, static_cast<LONG>(kWidth), static_cast<LONG>(kHeight) };
    AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowEx(
        0, wc.lpszClassName, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);

    ShowWindow(hwnd, SW_SHOW);
    return hwnd;
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    try
    {
        HWND hwnd = CreateMainWindow(GetModuleHandle(nullptr), L"08 · 화면 지우기");
        if (hwnd == nullptr) { throw std::runtime_error("CreateWindowEx 실패"); }

        Gpu gpu = CreateGpu();
        ComPtr<IDXGISwapChain3> swapChain = CreateSwapChain(gpu, hwnd);
        RenderTargets rt = CreateRenderTargets(gpu, swapChain.Get());

        MSG msg{};
        unsigned long long frame = 0;
        while (g_running)
        {
            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

            const float t = static_cast<float>(frame) * 0.01f;
            const float clearColor[4] = {
                0.10f + 0.10f * std::sin(t),
                0.12f + 0.10f * std::sin(t + 2.1f),
                0.18f + 0.10f * std::sin(t + 4.2f),
                1.0f,
            };

            RenderFrame(gpu, swapChain.Get(), rt, clearColor);

            ++frame;
        }

        WaitForGpu(gpu);

        DrainMessages(gpu.Device.Get());
        CloseHandle(gpu.FenceEvent);
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
