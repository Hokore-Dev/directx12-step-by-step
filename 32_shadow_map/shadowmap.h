#pragma once

#include "app.h"

#include <DirectXMath.h>

struct ShadowMap
{
    ComPtr<ID3D12Resource> Texture;
    ComPtr<ID3D12DescriptorHeap> DsvHeap;
    D3D12_GPU_DESCRIPTOR_HANDLE SrvGpu{};
    UINT Size = 0;
};

ShadowMap CreateShadowMap(App& app, UINT size,
                          D3D12_CPU_DESCRIPTOR_HANDLE srvCpu,
                          D3D12_GPU_DESCRIPTOR_HANDLE srvGpu);

void SetShadowMapTarget(App& app, const ShadowMap& shadow);

void BuildShadowMatrices(const DirectX::XMFLOAT3& lightDirection,
                         const DirectX::XMFLOAT3& center, float radius,
                         DirectX::XMFLOAT4X4& outLightViewProj,
                         DirectX::XMFLOAT4X4& outShadowTransform);
