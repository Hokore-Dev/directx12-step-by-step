#include "rendertexture.h"

RenderTexture CreateRenderTexture(App& app, UINT width, UINT height,
                                  DXGI_FORMAT format,
                                  D3D12_CPU_DESCRIPTOR_HANDLE srvCpu,
                                  D3D12_GPU_DESCRIPTOR_HANDLE srvGpu)
{
    RenderTexture target;
    target.Width = width;
    target.Height = height;
    target.SrvGpu = srvGpu;

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = width;
    desc.Height = height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE clear{};
    clear.Format = format;
    clear.Color[0] = 0.0f;
    clear.Color[1] = 0.0f;
    clear.Color[2] = 0.0f;
    clear.Color[3] = 1.0f;

    Check(app.Device->CreateCommittedResource(
              &heap, D3D12_HEAP_FLAG_NONE, &desc,
              D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear,
              IID_PPV_ARGS(&target.Texture)),
          "CreateCommittedResource(RenderTexture)");

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heapDesc.NumDescriptors = 1;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    Check(app.Device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&target.RtvHeap)),
          "CreateDescriptorHeap(RenderTexture RTV)");

    app.Device->CreateRenderTargetView(
        target.Texture.Get(), nullptr,
        target.RtvHeap->GetCPUDescriptorHandleForHeapStart());

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = format;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;
    app.Device->CreateShaderResourceView(target.Texture.Get(), &srvDesc, srvCpu);

    return target;
}

void SetRenderTexture(App& app, const RenderTexture& target, const float clearColor[4])
{
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv =
        target.RtvHeap->GetCPUDescriptorHandleForHeapStart();
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv =
        app.DsvHeap->GetCPUDescriptorHandleForHeapStart();

    app.CmdList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
    app.CmdList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    app.CmdList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

    D3D12_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(target.Width);
    viewport.Height = static_cast<float>(target.Height);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    app.CmdList->RSSetViewports(1, &viewport);

    D3D12_RECT scissor{};
    scissor.right = static_cast<LONG>(target.Width);
    scissor.bottom = static_cast<LONG>(target.Height);
    app.CmdList->RSSetScissorRects(1, &scissor);
}
