#include "app.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

static ComPtr<ID3D12RootSignature> CreateEmptyRootSignature(App& app)
{
    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 0;
    desc.pParameters = nullptr;
    desc.NumStaticSamplers = 0;
    desc.pStaticSamplers = nullptr;

    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> blob;
    ComPtr<ID3DBlob> error;
    const HRESULT hr = D3D12SerializeRootSignature(
        &desc, D3D_ROOT_SIGNATURE_VERSION_1_0, &blob, &error);
    if (FAILED(hr))
    {
        if (error != nullptr)
        {
            std::printf("[루트 시그니처 오류] %.*s\n",
                        static_cast<int>(error->GetBufferSize()),
                        static_cast<const char*>(error->GetBufferPointer()));
        }
        Check(hr, "D3D12SerializeRootSignature");
    }

    ComPtr<ID3D12RootSignature> rootSig;
    Check(app.Device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                          IID_PPV_ARGS(&rootSig)),
          "CreateRootSignature");
    return rootSig;
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"11 · 루트 시그니처");

        ComPtr<ID3D12RootSignature> rootSig = CreateEmptyRootSignature(app);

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
