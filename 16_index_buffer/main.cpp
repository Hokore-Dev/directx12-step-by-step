#include "app.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

struct Vertex
{
    float Position[3];
    float Color[4];
};

static ComPtr<ID3D12RootSignature> CreateEmptyRootSignature(App& app)
{
    D3D12_ROOT_SIGNATURE_DESC desc{};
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
    ComPtr<ID3DBlob> vs = CompileShader(L"shaders/triangle.hlsl", "VSMain", "vs_5_0");
    ComPtr<ID3DBlob> ps = CompileShader(L"shaders/triangle.hlsl", "PSMain", "ps_5_0");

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
    pso.DepthStencilState.DepthEnable = FALSE;
    pso.DepthStencilState.StencilEnable = FALSE;
    pso.SampleMask = UINT_MAX;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.NumRenderTargets = 1;
    pso.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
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

    void* mapped = nullptr;
    D3D12_RANGE noRead{ 0, 0 };
    Check(buffer->Map(0, &noRead, &mapped), "Map");
    std::memcpy(mapped, data, bytes);
    buffer->Unmap(0, nullptr);

    return buffer;
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"16 · 인덱스 버퍼");

        ComPtr<ID3D12RootSignature> rootSig = CreateEmptyRootSignature(app);
        ComPtr<ID3D12PipelineState> pso = CreatePso(app, rootSig.Get());

        const Vertex vertices[] = {
            { { -0.5f,  0.5f, 0.0f }, { 0.95f, 0.26f, 0.21f, 1.0f } },
            { {  0.5f,  0.5f, 0.0f }, { 0.99f, 0.76f, 0.18f, 1.0f } },
            { {  0.5f, -0.5f, 0.0f }, { 0.30f, 0.69f, 0.31f, 1.0f } },
            { { -0.5f, -0.5f, 0.0f }, { 0.13f, 0.59f, 0.95f, 1.0f } },
        };

        const uint16_t indices[] = {
            0, 1, 2,
            0, 2, 3,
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

        std::printf("\n--- 인덱스 버퍼 ---\n");
        std::printf("정점 %zu 개 · 인덱스 %zu 개\n", _countof(vertices), _countof(indices));
        std::printf("인덱스 없이 하면 정점 %zu 개가 필요했다\n", _countof(indices));
        std::printf("  인덱스 없이 : %zu 바이트\n", sizeof(Vertex) * _countof(indices));
        std::printf("  인덱스 사용 : %zu 바이트\n", sizeof(vertices) + sizeof(indices));

        while (AppPump(app))
        {
            const float clearColor[4] = { 0.06f, 0.07f, 0.09f, 1.0f };
            BeginFrame(app, clearColor);

            app.CmdList->SetGraphicsRootSignature(rootSig.Get());

            app.CmdList->SetPipelineState(pso.Get());

            app.CmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

            app.CmdList->IASetVertexBuffers(0, 1, &vbView);
            app.CmdList->IASetIndexBuffer(&ibView);

            app.CmdList->DrawIndexedInstanced(_countof(indices), 1, 0, 0, 0);

            EndFrame(app);
        }

        AppShutdown(app);
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
