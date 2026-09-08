#include "app.h"

#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

static bool g_running = true;

static bool g_resizePending = false;
static UINT g_newWidth = 0;
static UINT g_newHeight = 0;

static bool g_keys[256] = {};

bool IsKeyDown(int virtualKey)
{
    if (virtualKey < 0 || virtualKey > 255) { return false; }
    return g_keys[virtualKey];
}

void Check(HRESULT hr, const char* what)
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

void DrainMessages(App& app)
{
    ComPtr<ID3D12InfoQueue> queue;
    if (FAILED(app.Device->QueryInterface(IID_PPV_ARGS(&queue)))) { return; }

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

ComPtr<ID3DBlob> CompileShader(const wchar_t* path, const char* entry, const char* target)
{
    UINT flags = 0;
#if defined(_DEBUG)
    flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    ComPtr<ID3DBlob> code;
    ComPtr<ID3DBlob> error;
    const HRESULT hr = D3DCompileFromFile(
        path, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entry, target, flags, 0, &code, &error);

    if (FAILED(hr))
    {
        std::printf("[셰이더 컴파일 실패] %s\n%.*s\n경로 : %ws\n",
                    entry,
                    error ? static_cast<int>(error->GetBufferSize()) : 0,
                    error ? static_cast<const char*>(error->GetBufferPointer()) : "",
                    path);
        Check(hr, "D3DCompileFromFile");
    }
    return code;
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
        if (wParam < 256) { g_keys[wParam] = true; }
        return 0;

    case WM_KEYUP:
        if (wParam < 256) { g_keys[wParam] = false; }
        return 0;

    case WM_KILLFOCUS:
        std::memset(g_keys, 0, sizeof(g_keys));
        return 0;

    case WM_SIZE:
        g_newWidth = LOWORD(lParam);
        g_newHeight = HIWORD(lParam);
        if (g_newWidth > 0 && g_newHeight > 0) { g_resizePending = true; }
        return 0;

    default:
        break;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static HWND CreateMainWindow(const wchar_t* title)
{
    HINSTANCE instance = GetModuleHandle(nullptr);

    WNDCLASSEX wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"TypingCourseWindow";
    RegisterClassEx(&wc);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rect{ 0, 0, static_cast<LONG>(kInitialWidth), static_cast<LONG>(kInitialHeight) };
    AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowEx(
        0, wc.lpszClassName, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);

    if (hwnd != nullptr) { ShowWindow(hwnd, SW_SHOW); }
    return hwnd;
}

static void CreateGpu(App& app)
{
    EnableDebugLayer();

    Check(CreateDXGIFactory2(0, IID_PPV_ARGS(&app.Factory)), "CreateDXGIFactory2");

    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0;
         app.Factory->EnumAdapterByGpuPreference(
             i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
             IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND;
         ++i)
    {
        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                        IID_PPV_ARGS(&app.Device))))
        {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            std::printf("어댑터    : %ws\n", desc.Description);
            break;
        }
        adapter.Reset();
    }

    if (app.Device == nullptr)
    {
        throw std::runtime_error(
        "D3D12 를 지원하는 GPU 를 찾지 못했다.\n"
        "  · dxdiag 로 [디스플레이] 탭의 기능 수준이 11_0 이상인지 확인하라\n"
        "  · 그래픽 드라이버를 제조사 사이트에서 최신으로 올려라\n"
        "  · 원격 데스크톱으로 접속 중이라면 콘솔 세션에서 실행해 보라");
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    Check(app.Device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&app.Queue)),
          "CreateCommandQueue");

    for (UINT i = 0; i < kFrameCount; ++i)
    {
        Check(app.Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                 IID_PPV_ARGS(&app.Allocators[i])),
              "CreateCommandAllocator");
    }

    Check(app.Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                        app.Allocators[0].Get(), nullptr,
                                        IID_PPV_ARGS(&app.CmdList)),
          "CreateCommandList");
    Check(app.CmdList->Close(), "Close");

    Check(app.Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&app.Fence)),
          "CreateFence");
    app.FenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (app.FenceEvent == nullptr) { throw std::runtime_error("CreateEvent 실패"); }
}

static void CreateSwapChain(App& app)
{
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.BufferCount = kFrameCount;
    desc.Width = app.Width;
    desc.Height = app.Height;
    desc.Format = kBackBufferFormat;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.SampleDesc.Count = 1;

    ComPtr<IDXGISwapChain1> swapChain1;
    Check(app.Factory->CreateSwapChainForHwnd(
              app.Queue.Get(), app.Hwnd, &desc, nullptr, nullptr, &swapChain1),
          "CreateSwapChainForHwnd");

    Check(app.Factory->MakeWindowAssociation(app.Hwnd, DXGI_MWA_NO_ALT_ENTER),
          "MakeWindowAssociation");

    Check(swapChain1.As(&app.SwapChain), "QueryInterface(IDXGISwapChain3)");
}

static void CreateRenderTargets(App& app)
{
    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    desc.NumDescriptors = kFrameCount;
    desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    Check(app.Device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&app.RtvHeap)),
          "CreateDescriptorHeap(RTV)");

    app.RtvSize =
        app.Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_CPU_DESCRIPTOR_HANDLE handle = app.RtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kFrameCount; ++i)
    {
        Check(app.SwapChain->GetBuffer(i, IID_PPV_ARGS(&app.BackBuffers[i])), "GetBuffer");
        app.Device->CreateRenderTargetView(app.BackBuffers[i].Get(), nullptr, handle);
        handle.ptr += app.RtvSize;
    }
}

static void CreateDepthBuffer(App& app)
{
    if (app.DsvHeap == nullptr)
    {
        D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        heapDesc.NumDescriptors = 1;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        Check(app.Device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&app.DsvHeap)),
              "CreateDescriptorHeap(DSV)");
    }

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = app.Width;
    desc.Height = app.Height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = kDepthFormat;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE clear{};
    clear.Format = kDepthFormat;
    clear.DepthStencil.Depth = 1.0f;
    clear.DepthStencil.Stencil = 0;

    Check(app.Device->CreateCommittedResource(
              &heap, D3D12_HEAP_FLAG_NONE, &desc,
              D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear, IID_PPV_ARGS(&app.DepthBuffer)),
          "CreateCommittedResource(Depth)");

    D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
    dsv.Format = kDepthFormat;
    dsv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    app.Device->CreateDepthStencilView(app.DepthBuffer.Get(), &dsv,
                                       app.DsvHeap->GetCPUDescriptorHandleForHeapStart());
}

static D3D12_CPU_DESCRIPTOR_HANDLE RtvHandle(const App& app, UINT index)
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = app.RtvHeap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(index) * app.RtvSize;
    return handle;
}

void Barrier(ID3D12GraphicsCommandList* cmdList, ID3D12Resource* resource,
                    D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    cmdList->ResourceBarrier(1, &barrier);
}

void WaitForGpu(App& app)
{
    const UINT64 target = ++app.FenceValue;
    Check(app.Queue->Signal(app.Fence.Get(), target), "Signal");

    if (app.Fence->GetCompletedValue() < target)
    {
        Check(app.Fence->SetEventOnCompletion(target, app.FenceEvent), "SetEventOnCompletion");
        WaitForSingleObject(app.FenceEvent, INFINITE);
    }
}

void AppInit(App& app, const wchar_t* title)
{
    SetConsoleOutputCP(CP_UTF8);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    app.Hwnd = CreateMainWindow(title);
    if (app.Hwnd == nullptr) { throw std::runtime_error("CreateWindowEx 실패"); }

    CreateGpu(app);
    CreateSwapChain(app);
    CreateRenderTargets(app);
    CreateDepthBuffer(app);
}

void AppShutdown(App& app)
{
    WaitForGpu(app);

    DrainMessages(app);

    if (app.FenceEvent != nullptr) { CloseHandle(app.FenceEvent); }
}

bool AppPump(App& app)
{
    MSG msg{};
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (!g_running) { return false; }

    static LARGE_INTEGER frequency{};
    static LARGE_INTEGER previous{};
    if (frequency.QuadPart == 0)
    {
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&previous);
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    app.DeltaTime = static_cast<float>(now.QuadPart - previous.QuadPart) /
                    static_cast<float>(frequency.QuadPart);
    previous = now;

    if (app.DeltaTime > 0.1f) { app.DeltaTime = 0.1f; }
    app.TotalTime += app.DeltaTime;

    ++app.Frame;
    return true;
}

static void ResizeSwapChain(App& app, UINT width, UINT height)
{
    WaitForGpu(app);

    for (UINT i = 0; i < kFrameCount; ++i) { app.BackBuffers[i].Reset(); }

    Check(app.SwapChain->ResizeBuffers(kFrameCount, width, height,
                                       kBackBufferFormat, 0),
          "ResizeBuffers");

    app.Width = width;
    app.Height = height;

    D3D12_CPU_DESCRIPTOR_HANDLE handle = app.RtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kFrameCount; ++i)
    {
        Check(app.SwapChain->GetBuffer(i, IID_PPV_ARGS(&app.BackBuffers[i])), "GetBuffer");
        app.Device->CreateRenderTargetView(app.BackBuffers[i].Get(), nullptr, handle);
        handle.ptr += app.RtvSize;
    }

    std::printf("크기 변경 : %u x %u\n", width, height);
}

void BeginInitCommands(App& app)
{
    Check(app.Allocators[0]->Reset(), "Allocator Reset(init)");
    Check(app.CmdList->Reset(app.Allocators[0].Get(), nullptr), "CmdList Reset(init)");
}

void EndInitCommands(App& app)
{
    Check(app.CmdList->Close(), "Close(init)");

    ID3D12CommandList* lists[] = { app.CmdList.Get() };
    app.Queue->ExecuteCommandLists(1, lists);

    WaitForGpu(app);
}

D3D12_CPU_DESCRIPTOR_HANDLE BackBufferRtv(const App& app)
{
    return RtvHandle(app, app.BackBufferIndex);
}

void BeginCommands(App& app)
{
    if (g_resizePending)
    {
        g_resizePending = false;
        ResizeSwapChain(app, g_newWidth, g_newHeight);
    }

    app.BackBufferIndex = app.SwapChain->GetCurrentBackBufferIndex();

    const UINT64 wanted = app.FrameFenceValues[app.BackBufferIndex];
    if (wanted != 0 && app.Fence->GetCompletedValue() < wanted)
    {
        Check(app.Fence->SetEventOnCompletion(wanted, app.FenceEvent),
              "SetEventOnCompletion");
        WaitForSingleObject(app.FenceEvent, INFINITE);
    }

    ID3D12CommandAllocator* allocator = app.Allocators[app.BackBufferIndex].Get();
    Check(allocator->Reset(), "Allocator Reset");
    Check(app.CmdList->Reset(allocator, nullptr), "CmdList Reset");
}

void SetBackBufferTarget(App& app, const float clearColor[4])
{
    Barrier(app.CmdList.Get(), app.BackBuffers[app.BackBufferIndex].Get(),
            D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);

    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = RtvHandle(app, app.BackBufferIndex);
    app.CmdList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);

    const D3D12_CPU_DESCRIPTOR_HANDLE dsv =
        app.DsvHeap->GetCPUDescriptorHandleForHeapStart();
    app.CmdList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    app.CmdList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

    D3D12_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(app.Width);
    viewport.Height = static_cast<float>(app.Height);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    app.CmdList->RSSetViewports(1, &viewport);

    D3D12_RECT scissor{};
    scissor.right = static_cast<LONG>(app.Width);
    scissor.bottom = static_cast<LONG>(app.Height);
    app.CmdList->RSSetScissorRects(1, &scissor);
}

void EndFrame(App& app)
{
    Barrier(app.CmdList.Get(), app.BackBuffers[app.BackBufferIndex].Get(),
            D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);

    Check(app.CmdList->Close(), "Close");

    ID3D12CommandList* lists[] = { app.CmdList.Get() };
    app.Queue->ExecuteCommandLists(1, lists);

    Check(app.SwapChain->Present(1, 0), "Present");

    app.FrameFenceValues[app.BackBufferIndex] = ++app.FenceValue;
    Check(app.Queue->Signal(app.Fence.Get(), app.FenceValue), "Signal");
}
