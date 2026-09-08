#pragma once

#include "app.h"

struct RenderTexture
{
    ComPtr<ID3D12Resource> Texture;

    ComPtr<ID3D12DescriptorHeap> RtvHeap;

    D3D12_GPU_DESCRIPTOR_HANDLE SrvGpu{};

    UINT Width = 0;
    UINT Height = 0;
};

RenderTexture CreateRenderTexture(App& app, UINT width, UINT height,
                                  DXGI_FORMAT format,
                                  D3D12_CPU_DESCRIPTOR_HANDLE srvCpu,
                                  D3D12_GPU_DESCRIPTOR_HANDLE srvGpu);

void SetRenderTexture(App& app, const RenderTexture& target, const float clearColor[4]);
