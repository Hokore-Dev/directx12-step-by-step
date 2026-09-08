#include "app.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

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
    pso.DSVFormat = DXGI_FORMAT_UNKNOWN;
    pso.SampleDesc.Count = 1;

    ComPtr<ID3D12PipelineState> pipeline;
    Check(app.Device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipeline)),
          "CreateGraphicsPipelineState");
    return pipeline;
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"13 · 파이프라인 상태 객체");

        ComPtr<ID3D12RootSignature> rootSig = CreateEmptyRootSignature(app);
        ComPtr<ID3D12PipelineState> pso = CreatePso(app, rootSig.Get());

        while (AppPump(app))
        {
            const float t = static_cast<float>(app.Frame) * 0.01f;
            const float clearColor[4] = {
                0.10f + 0.10f * std::sin(t),
                0.12f + 0.10f * std::sin(t + 2.1f),
                0.18f + 0.10f * std::sin(t + 4.2f),
                1.0f,
            };

            BeginFrame(app, clearColor);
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
