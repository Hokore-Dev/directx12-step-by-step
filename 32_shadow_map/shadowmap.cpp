#include "shadowmap.h"

using namespace DirectX;

ShadowMap CreateShadowMap(App& app, UINT size,
                          D3D12_CPU_DESCRIPTOR_HANDLE srvCpu,
                          D3D12_GPU_DESCRIPTOR_HANDLE srvGpu)
{
    ShadowMap shadow;
    shadow.Size = size;
    shadow.SrvGpu = srvGpu;

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = size;
    desc.Height = size;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_R32_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE clear{};
    clear.Format = DXGI_FORMAT_D32_FLOAT;
    clear.DepthStencil.Depth = 1.0f;

    Check(app.Device->CreateCommittedResource(
              &heap, D3D12_HEAP_FLAG_NONE, &desc,
              D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear,
              IID_PPV_ARGS(&shadow.Texture)),
          "CreateCommittedResource(ShadowMap)");

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    heapDesc.NumDescriptors = 1;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    Check(app.Device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&shadow.DsvHeap)),
          "CreateDescriptorHeap(ShadowMap DSV)");

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    app.Device->CreateDepthStencilView(shadow.Texture.Get(), &dsvDesc,
                                       shadow.DsvHeap->GetCPUDescriptorHandleForHeapStart());

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;
    app.Device->CreateShaderResourceView(shadow.Texture.Get(), &srvDesc, srvCpu);

    return shadow;
}

void SetShadowMapTarget(App& app, const ShadowMap& shadow)
{
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv =
        shadow.DsvHeap->GetCPUDescriptorHandleForHeapStart();

    app.CmdList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    app.CmdList->OMSetRenderTargets(0, nullptr, FALSE, &dsv);

    D3D12_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(shadow.Size);
    viewport.Height = static_cast<float>(shadow.Size);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    app.CmdList->RSSetViewports(1, &viewport);

    D3D12_RECT scissor{};
    scissor.right = static_cast<LONG>(shadow.Size);
    scissor.bottom = static_cast<LONG>(shadow.Size);
    app.CmdList->RSSetScissorRects(1, &scissor);
}

void BuildShadowMatrices(const XMFLOAT3& lightDirection,
                         const XMFLOAT3& center, float radius,
                         XMFLOAT4X4& outLightViewProj,
                         XMFLOAT4X4& outShadowTransform)
{
    const XMVECTOR direction = XMVector3Normalize(XMLoadFloat3(&lightDirection));
    const XMVECTOR target = XMLoadFloat3(&center);

    const XMVECTOR eye = target - direction * (radius * 2.0f);

    const XMMATRIX view = XMMatrixLookAtLH(eye, target, XMVectorSet(0, 1, 0, 0));

    const XMMATRIX proj = XMMatrixOrthographicLH(
        radius * 2.0f, radius * 2.0f, 0.1f, radius * 4.0f);

    const XMMATRIX lightViewProj = view * proj;
    XMStoreFloat4x4(&outLightViewProj, lightViewProj);

    const XMMATRIX toTexture(
        0.5f,  0.0f, 0.0f, 0.0f,
        0.0f, -0.5f, 0.0f, 0.0f,
        0.0f,  0.0f, 1.0f, 0.0f,
        0.5f,  0.5f, 0.0f, 1.0f);

    XMStoreFloat4x4(&outShadowTransform, lightViewProj * toTexture);
}
