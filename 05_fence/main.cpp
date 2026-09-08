#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdio>
#include <stdexcept>
#include <vector>

using Microsoft::WRL::ComPtr;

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
    RECT rect{ 0, 0, 1280, 720 };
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
        Gpu gpu = CreateGpu();

        std::printf("--- 펜스는 숫자 하나다 ---\n");
        std::printf("지금 값        : %llu\n",
                    static_cast<unsigned long long>(gpu.Fence->GetCompletedValue()));

        for (int i = 0; i < 3; ++i)
        {
            Check(gpu.Allocator->Reset(), "Allocator Reset");
            Check(gpu.CmdList->Reset(gpu.Allocator.Get(), nullptr), "CmdList Reset");
            Check(gpu.CmdList->Close(), "Close");

            ID3D12CommandList* lists[] = { gpu.CmdList.Get() };
            gpu.Queue->ExecuteCommandLists(1, lists);

            WaitForGpu(gpu);
            std::printf("%d 번째 제출 후 : %llu\n", i + 1,
                        static_cast<unsigned long long>(gpu.Fence->GetCompletedValue()));
        }

        HWND hwnd = CreateMainWindow(GetModuleHandle(nullptr), L"05 · 펜스");
        if (hwnd == nullptr) { throw std::runtime_error("CreateWindowEx 실패"); }

        MSG msg{};
        unsigned long long frame = 0;
        while (g_running)
        {
            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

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
