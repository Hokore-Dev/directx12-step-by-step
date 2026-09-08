#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

const UINT kFrameCount = 2;

const UINT kInitialWidth = 1280;
const UINT kInitialHeight = 720;

const DXGI_FORMAT kBackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
const DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

struct App
{
    HWND Hwnd = nullptr;

    ComPtr<IDXGIFactory6> Factory;
    ComPtr<ID3D12Device> Device;
    ComPtr<ID3D12CommandQueue> Queue;
    ComPtr<ID3D12GraphicsCommandList> CmdList;

    ComPtr<ID3D12CommandAllocator> Allocators[kFrameCount];

    UINT64 FrameFenceValues[kFrameCount] = {};

    ComPtr<IDXGISwapChain3> SwapChain;
    ComPtr<ID3D12Resource> BackBuffers[kFrameCount];
    ComPtr<ID3D12DescriptorHeap> RtvHeap;
    UINT RtvSize = 0;

    ComPtr<ID3D12Resource> DepthBuffer;
    ComPtr<ID3D12DescriptorHeap> DsvHeap;

    ComPtr<ID3D12Fence> Fence;
    UINT64 FenceValue = 0;
    HANDLE FenceEvent = nullptr;

    UINT BackBufferIndex = 0;

    UINT Width = kInitialWidth;
    UINT Height = kInitialHeight;

    unsigned long long Frame = 0;

    float DeltaTime = 0.0f;
    float TotalTime = 0.0f;
};

bool IsKeyDown(int virtualKey);

void Check(HRESULT hr, const char* what);

void AppInit(App& app, const wchar_t* title);

void AppShutdown(App& app);

bool AppPump(App& app);

void WaitForGpu(App& app);

void BeginInitCommands(App& app);
void EndInitCommands(App& app);

void BeginCommands(App& app);
void SetBackBufferTarget(App& app, const float clearColor[4]);

D3D12_CPU_DESCRIPTOR_HANDLE BackBufferRtv(const App& app);

void Barrier(ID3D12GraphicsCommandList* cmdList, ID3D12Resource* resource,
             D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

void EndFrame(App& app);

void DrainMessages(App& app);

ComPtr<ID3DBlob> CompileShader(const wchar_t* path, const char* entry, const char* target);
