#include "app.h"

#include <d3dcompiler.h>
#include <cmath>
#include <cstdio>
#include <stdexcept>

static ComPtr<ID3DBlob> CompileShader(const wchar_t* path, const char* entry,
                                      const char* target, bool expectFailure = false)
{
    UINT flags = 0;
#if defined(_DEBUG)
    flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    ComPtr<ID3DBlob> code;
    ComPtr<ID3DBlob> error;
    const HRESULT hr = D3DCompileFromFile(
        path, nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entry, target, flags, 0, &code, &error);

    if (FAILED(hr))
    {
        std::printf("%s%.*s\n",
                    expectFailure ? "  " : "[셰이더 컴파일 실패]\n",
                    error ? static_cast<int>(error->GetBufferSize()) : 0,
                    error ? static_cast<const char*>(error->GetBufferPointer()) : "");
        if (!expectFailure)
        {
            std::printf("경로를 확인해라 : %ws\n", path);
            Check(hr, "D3DCompileFromFile");
        }
        return nullptr;
    }

    return code;
}

static void ShowInputLayout(ID3DBlob* vs)
{
    ComPtr<ID3D12ShaderReflection> refl;
    if (FAILED(D3DReflect(vs->GetBufferPointer(), vs->GetBufferSize(), IID_PPV_ARGS(&refl))))
    {
        return;
    }

    D3D12_SHADER_DESC desc{};
    refl->GetDesc(&desc);

    std::printf("\n--- 정점 셰이더가 요구하는 입력 ---\n");
    for (UINT i = 0; i < desc.InputParameters; ++i)
    {
        D3D12_SIGNATURE_PARAMETER_DESC p{};
        refl->GetInputParameterDesc(i, &p);
        std::printf("  [%u] %-9s index=%u  성분마스크=0x%X\n",
                    i, p.SemanticName, p.SemanticIndex, p.Mask);
    }
    std::printf("자원 요구 : %u 개 (지금은 없다 — 그래서 루트 시그니처가 비어 있다)\n",
                desc.BoundResources);
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"12 · 셰이더 컴파일");

        const wchar_t* kShader = L"shaders/triangle.hlsl";

        std::printf("\n--- 컴파일 ---\n");
        ComPtr<ID3DBlob> vs = CompileShader(kShader, "VSMain", "vs_5_0");
        ComPtr<ID3DBlob> ps = CompileShader(kShader, "PSMain", "ps_5_0");
        std::printf("VS : %zu 바이트\n", vs->GetBufferSize());
        std::printf("PS : %zu 바이트\n", ps->GetBufferSize());

        ShowInputLayout(vs.Get());

        std::printf("\n--- 없는 진입점을 달라고 해 보면 ---\n");
        CompileShader(kShader, "NoSuchEntry", "vs_5_0", true);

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
