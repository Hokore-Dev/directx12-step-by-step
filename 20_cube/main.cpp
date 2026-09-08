#include "app.h"

#include <DirectXMath.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace DirectX;

struct Vertex
{
    float Position[3];
    float Color[4];
};

struct ObjectConstants
{
    XMFLOAT4X4 WorldViewProj;
    XMFLOAT4 Tint;
};

static UINT AlignTo256(UINT bytes)
{
    return (bytes + 255) & ~255u;
}

static ComPtr<ID3D12RootSignature> CreateRootSignature(App& app)
{
    D3D12_ROOT_PARAMETER param{};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    param.Descriptor.ShaderRegister = 0;
    param.Descriptor.RegisterSpace = 0;
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 1;
    desc.pParameters = &param;
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> blob;
    ComPtr<ID3DBlob> error;
    Check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1_0, &blob, &error),
          "D3D12SerializeRootSignature");

    ComPtr<ID3D12RootSignature> rootSig;
    Check(app.Device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                          IID_PPV_ARGS(&rootSig)),
          "CreateRootSignature");
    return rootSig;
}

static ComPtr<ID3D12PipelineState> CreatePso(App& app, ID3D12RootSignature* rootSig)
{
    ComPtr<ID3DBlob> vs = CompileShader(L"shaders/object.hlsl", "VSMain", "vs_5_0");
    ComPtr<ID3DBlob> ps = CompileShader(L"shaders/object.hlsl", "PSMain", "ps_5_0");

    const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature = rootSig;
    pso.InputLayout = { inputLayout, _countof(inputLayout) };
    pso.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pso.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    pso.RasterizerState.FrontCounterClockwise = FALSE;
    pso.RasterizerState.DepthClipEnable = TRUE;
    pso.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    pso.DepthStencilState.DepthEnable = TRUE;
    pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    pso.DepthStencilState.StencilEnable = FALSE;

    pso.SampleMask = UINT_MAX;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.NumRenderTargets = 1;
    pso.RTVFormats[0] = kBackBufferFormat;
    pso.DSVFormat = kDepthFormat;
    pso.SampleDesc.Count = 1;

    ComPtr<ID3D12PipelineState> pipeline;
    Check(app.Device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipeline)),
          "CreateGraphicsPipelineState");
    return pipeline;
}

static ComPtr<ID3D12Resource> CreateUploadBuffer(App& app, const void* data, size_t bytes)
{
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ComPtr<ID3D12Resource> buffer;
    Check(app.Device->CreateCommittedResource(
              &heap, D3D12_HEAP_FLAG_NONE, &desc,
              D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer)),
          "CreateCommittedResource");

    if (data != nullptr)
    {
        void* mapped = nullptr;
        D3D12_RANGE noRead{ 0, 0 };
        Check(buffer->Map(0, &noRead, &mapped), "Map");
        std::memcpy(mapped, data, bytes);
        buffer->Unmap(0, nullptr);
    }
    return buffer;
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"20 · 정육면체");

        ComPtr<ID3D12RootSignature> rootSig = CreateRootSignature(app);
        ComPtr<ID3D12PipelineState> pso = CreatePso(app, rootSig.Get());

        const Vertex vertices[] = {
            { { -1.0f, -1.0f, -1.0f }, { 0.20f, 0.20f, 0.24f, 1.0f } },
            { { -1.0f,  1.0f, -1.0f }, { 0.95f, 0.26f, 0.21f, 1.0f } },
            { {  1.0f,  1.0f, -1.0f }, { 0.99f, 0.76f, 0.18f, 1.0f } },
            { {  1.0f, -1.0f, -1.0f }, { 0.30f, 0.69f, 0.31f, 1.0f } },
            { { -1.0f, -1.0f,  1.0f }, { 0.13f, 0.59f, 0.95f, 1.0f } },
            { { -1.0f,  1.0f,  1.0f }, { 0.61f, 0.35f, 0.85f, 1.0f } },
            { {  1.0f,  1.0f,  1.0f }, { 0.95f, 0.95f, 0.95f, 1.0f } },
            { {  1.0f, -1.0f,  1.0f }, { 0.00f, 0.70f, 0.68f, 1.0f } },
        };

        const uint16_t indices[] = {
            0, 1, 2,   0, 2, 3,
            4, 6, 5,   4, 7, 6,
            4, 5, 1,   4, 1, 0,
            3, 2, 6,   3, 6, 7,
            1, 5, 6,   1, 6, 2,
            4, 0, 3,   4, 3, 7,
        };

        ComPtr<ID3D12Resource> vertexBuffer =
            CreateUploadBuffer(app, vertices, sizeof(vertices));
        ComPtr<ID3D12Resource> indexBuffer =
            CreateUploadBuffer(app, indices, sizeof(indices));

        D3D12_VERTEX_BUFFER_VIEW vbView{};
        vbView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
        vbView.StrideInBytes = sizeof(Vertex);
        vbView.SizeInBytes = sizeof(vertices);

        D3D12_INDEX_BUFFER_VIEW ibView{};
        ibView.BufferLocation = indexBuffer->GetGPUVirtualAddress();
        ibView.Format = DXGI_FORMAT_R16_UINT;
        ibView.SizeInBytes = sizeof(indices);

        const UINT kObjectCount = 2;
        const UINT cbStride = AlignTo256(sizeof(ObjectConstants));
        ComPtr<ID3D12Resource> constantBuffer =
            CreateUploadBuffer(app, nullptr, cbStride * kObjectCount);

        uint8_t* cbPtr = nullptr;
        D3D12_RANGE noRead{ 0, 0 };
        Check(constantBuffer->Map(0, &noRead, reinterpret_cast<void**>(&cbPtr)), "Map(CB)");

        std::printf("\n--- 정육면체 ---\n");
        std::printf("정점 %zu 개 · 인덱스 %zu 개 (삼각형 %zu 개)\n",
                    _countof(vertices), _countof(indices), _countof(indices) / 3);

        while (AppPump(app))
        {
            const float t = static_cast<float>(app.Frame) * 0.016f;

            const XMMATRIX view = XMMatrixLookAtLH(
                XMVectorSet(0.0f, 2.5f, -8.0f, 1.0f),
                XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f),
                XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));

            const float aspect = static_cast<float>(app.Width) /
                                 static_cast<float>(app.Height);
            const XMMATRIX proj = XMMatrixPerspectiveFovLH(
                XMConvertToRadians(60.0f), aspect, 0.1f, 100.0f);

            const XMMATRIX worlds[kObjectCount] = {
                XMMatrixRotationY(t * 0.8f) * XMMatrixTranslation(-2.2f, 0.0f, 0.0f),
                XMMatrixRotationX(t * 0.5f) * XMMatrixRotationY(t * 0.3f) *
                    XMMatrixTranslation(2.2f, 0.0f, 0.0f),
            };
            const XMFLOAT4 tints[kObjectCount] = {
                { 1.0f, 1.0f, 1.0f, 1.0f },
                { 0.75f, 0.85f, 1.0f, 1.0f },
            };

            for (UINT i = 0; i < kObjectCount; ++i)
            {
                ObjectConstants cb{};
                XMStoreFloat4x4(&cb.WorldViewProj,
                                XMMatrixTranspose(worlds[i] * view * proj));
                cb.Tint = tints[i];
                std::memcpy(cbPtr + static_cast<size_t>(i) * cbStride, &cb, sizeof(cb));
            }

            const float clearColor[4] = { 0.06f, 0.07f, 0.09f, 1.0f };
            BeginFrame(app, clearColor);

            app.CmdList->SetGraphicsRootSignature(rootSig.Get());
            app.CmdList->SetPipelineState(pso.Get());
            app.CmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            app.CmdList->IASetVertexBuffers(0, 1, &vbView);
            app.CmdList->IASetIndexBuffer(&ibView);

            for (UINT i = 0; i < kObjectCount; ++i)
            {
                app.CmdList->SetGraphicsRootConstantBufferView(
                    0, constantBuffer->GetGPUVirtualAddress() +
                       static_cast<UINT64>(i) * cbStride);

                app.CmdList->DrawIndexedInstanced(_countof(indices), 1, 0, 0, 0);
            }

            EndFrame(app);
        }

        constantBuffer->Unmap(0, nullptr);
        AppShutdown(app);
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
