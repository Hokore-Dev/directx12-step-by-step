#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdio>
#include <stdexcept>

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
        ComPtr<IDXGIFactory6> factory;
        Check(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "CreateDXGIFactory2");

        ComPtr<ID3D12Device> device;
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0;
             factory->EnumAdapterByGpuPreference(
                 i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                 IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND;
             ++i)
        {
            if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                            IID_PPV_ARGS(&device))))
            {
                DXGI_ADAPTER_DESC1 desc{};
                adapter->GetDesc1(&desc);
                std::printf("어댑터    : %ws\n", desc.Description);
                std::printf("전용 VRAM : %llu MB\n",
                            static_cast<unsigned long long>(
                                desc.DedicatedVideoMemory / (1024 * 1024)));
                break;
            }
            adapter.Reset();
        }

        if (device == nullptr)
        {
            throw std::runtime_error(
            "D3D12 를 지원하는 GPU 를 찾지 못했다.\n"
            "  · dxdiag 로 [디스플레이] 탭의 기능 수준이 11_0 이상인지 확인하라\n"
            "  · 그래픽 드라이버를 제조사 사이트에서 최신으로 올려라\n"
            "  · 원격 데스크톱으로 접속 중이라면 콘솔 세션에서 실행해 보라");
        }

        HWND hwnd = CreateMainWindow(GetModuleHandle(nullptr), L"02 · 디바이스");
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
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
