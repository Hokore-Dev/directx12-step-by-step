#include "app.h"
#include "camera.h"
#include "mesh.h"
#include "rendertexture.h"
#include "shadowmap.h"
#include "texture.h"

#include <DirectXMath.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace DirectX;

struct ObjectConstants
{
    XMFLOAT4X4 World;
    XMFLOAT4X4 WorldViewProj;
    XMFLOAT4 TexTransform{ 1.0f, 1.0f, 0.0f, 0.0f };
    float SamplerIndex = 0.0f;
    float Shininess = 32.0f;
    float SpecularStrength = 0.6f;
    float Pad = 0.0f;
};

struct PassConstants
{
    XMFLOAT3 LightDirection;
    float Pad0 = 0.0f;
    XMFLOAT3 LightColor;
    float Pad1 = 0.0f;
    XMFLOAT3 Ambient;
    float Pad2 = 0.0f;
    XMFLOAT3 EyePosition;
    float Pad3 = 0.0f;
    XMFLOAT4X4 ShadowTransform;
    XMFLOAT4X4 LightViewProj;
};

struct SubMesh
{
    uint32_t IndexCount = 0;
    uint32_t StartIndex = 0;
    int32_t BaseVertex = 0;
};

static const float kSceneRadius = 24.0f;

static UINT AlignTo256(UINT bytes)
{
    return (bytes + 255) & ~255u;
}

static void UpdateCamera(Camera& camera, float dt)
{
    const float speed = 12.0f * dt;
    const float turn = 1.8f * dt;

    float forward = 0.0f;
    float strafe = 0.0f;
    float updown = 0.0f;
    if (IsKeyDown('W')) { forward += speed; }
    if (IsKeyDown('S')) { forward -= speed; }
    if (IsKeyDown('D')) { strafe += speed; }
    if (IsKeyDown('A')) { strafe -= speed; }
    if (IsKeyDown('E')) { updown += speed; }
    if (IsKeyDown('Q')) { updown -= speed; }
    camera.Move(forward, strafe, updown);

    float yaw = 0.0f;
    float pitch = 0.0f;
    if (IsKeyDown(VK_RIGHT)) { yaw += turn; }
    if (IsKeyDown(VK_LEFT))  { yaw -= turn; }
    if (IsKeyDown(VK_UP))    { pitch += turn; }
    if (IsKeyDown(VK_DOWN))  { pitch -= turn; }
    camera.Rotate(yaw, pitch);
}

static ComPtr<ID3D12RootSignature> CreateRootSignature(App& app)
{
    D3D12_DESCRIPTOR_RANGE srvRange{};
    srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srvRange.NumDescriptors = 1;
    srvRange.BaseShaderRegister = 0;
    srvRange.RegisterSpace = 0;
    srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_DESCRIPTOR_RANGE shadowRange{};
    shadowRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    shadowRange.NumDescriptors = 1;
    shadowRange.BaseShaderRegister = 1;
    shadowRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER params[4]{};

    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister = 0;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &srvRange;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[2].Descriptor.ShaderRegister = 1;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[3].DescriptorTable.NumDescriptorRanges = 1;
    params[3].DescriptorTable.pDescriptorRanges = &shadowRange;
    params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    const D3D12_TEXTURE_ADDRESS_MODE modes[4] = {
        D3D12_TEXTURE_ADDRESS_MODE_WRAP,
        D3D12_TEXTURE_ADDRESS_MODE_MIRROR,
        D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
        D3D12_TEXTURE_ADDRESS_MODE_BORDER,
    };

    D3D12_STATIC_SAMPLER_DESC samplers[5]{};
    for (UINT i = 0; i < 4; ++i)
    {
        samplers[i].Filter = D3D12_FILTER_ANISOTROPIC;
        samplers[i].MaxAnisotropy = 8;
        samplers[i].AddressU = modes[i];
        samplers[i].AddressV = modes[i];
        samplers[i].AddressW = modes[i];
        samplers[i].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
        samplers[i].MaxLOD = D3D12_FLOAT32_MAX;
        samplers[i].ShaderRegister = i;
        samplers[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    }

    samplers[4].Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    samplers[4].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[4].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[4].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[4].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    samplers[4].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    samplers[4].MaxLOD = D3D12_FLOAT32_MAX;
    samplers[4].ShaderRegister = 4;
    samplers[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = _countof(params);
    desc.pParameters = params;
    desc.NumStaticSamplers = _countof(samplers);
    desc.pStaticSamplers = samplers;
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

static ComPtr<ID3D12RootSignature> CreateFullscreenRootSignature(App& app)
{
    D3D12_DESCRIPTOR_RANGE srvRange{};
    srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srvRange.NumDescriptors = 1;
    srvRange.BaseShaderRegister = 0;
    srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER param{};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    param.DescriptorTable.NumDescriptorRanges = 1;
    param.DescriptorTable.pDescriptorRanges = &srvRange;
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC sampler{};
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;
    sampler.ShaderRegister = 0;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 1;
    desc.pParameters = &param;
    desc.NumStaticSamplers = 1;
    desc.pStaticSamplers = &sampler;
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ComPtr<ID3DBlob> blob;
    ComPtr<ID3DBlob> error;
    Check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1_0, &blob, &error),
          "D3D12SerializeRootSignature(fullscreen)");

    ComPtr<ID3D12RootSignature> rootSig;
    Check(app.Device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                          IID_PPV_ARGS(&rootSig)),
          "CreateRootSignature(fullscreen)");
    return rootSig;
}

static ComPtr<ID3D12PipelineState> CreateFullscreenPso(App& app, ID3D12RootSignature* rootSig)
{
    ComPtr<ID3DBlob> vs = CompileShader(L"shaders/fullscreen.hlsl", "VSMain", "vs_5_0");
    ComPtr<ID3DBlob> ps = CompileShader(L"shaders/fullscreen.hlsl", "PSMain", "ps_5_0");

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature = rootSig;
    pso.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pso.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso.RasterizerState.DepthClipEnable = TRUE;
    pso.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso.DepthStencilState.DepthEnable = FALSE;
    pso.DepthStencilState.StencilEnable = FALSE;
    pso.SampleMask = UINT_MAX;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.NumRenderTargets = 1;
    pso.RTVFormats[0] = kBackBufferFormat;
    pso.DSVFormat = DXGI_FORMAT_UNKNOWN;
    pso.SampleDesc.Count = 1;

    ComPtr<ID3D12PipelineState> pipeline;
    Check(app.Device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipeline)),
          "CreateGraphicsPipelineState(fullscreen)");
    return pipeline;
}

static ComPtr<ID3D12PipelineState> CreateShadowPso(App& app, ID3D12RootSignature* rootSig)
{
    ComPtr<ID3DBlob> vs = CompileShader(L"shaders/shadow.hlsl", "VSMain", "vs_5_0");

    UINT layoutCount = 0;
    const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    layoutCount = _countof(inputLayout);

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature = rootSig;
    pso.InputLayout = { inputLayout, layoutCount };
    pso.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pso.PS = { nullptr, 0 };

    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_FRONT;
    pso.RasterizerState.DepthClipEnable = TRUE;

    pso.DepthStencilState.DepthEnable = TRUE;
    pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    pso.DepthStencilState.StencilEnable = FALSE;

    pso.SampleMask = UINT_MAX;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.NumRenderTargets = 0;
    pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pso.SampleDesc.Count = 1;

    ComPtr<ID3D12PipelineState> pipeline;
    Check(app.Device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipeline)),
          "CreateGraphicsPipelineState(shadow)");
    return pipeline;
}

static ComPtr<ID3D12PipelineState> CreatePso(App& app, ID3D12RootSignature* rootSig)
{
    ComPtr<ID3DBlob> vs = CompileShader(L"shaders/object.hlsl", "VSMain", "vs_5_0");
    ComPtr<ID3DBlob> ps = CompileShader(L"shaders/object.hlsl", "PSMain", "ps_5_0");

    const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT,
          D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT,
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

static void PackMeshes(const std::vector<MeshData>& meshes,
                       std::vector<MeshVertex>& outVertices,
                       std::vector<uint16_t>& outIndices,
                       std::vector<SubMesh>& outSubMeshes)
{
    for (const MeshData& mesh : meshes)
    {
        SubMesh sub{};
        sub.IndexCount = mesh.IndexCount();
        sub.StartIndex = static_cast<uint32_t>(outIndices.size());
        sub.BaseVertex = static_cast<int32_t>(outVertices.size());
        outSubMeshes.push_back(sub);

        outVertices.insert(outVertices.end(), mesh.Vertices.begin(), mesh.Vertices.end());
        outIndices.insert(outIndices.end(), mesh.Indices.begin(), mesh.Indices.end());
    }
}

int main()
{
    App app;

    try
    {
        AppInit(app, L"32 · 그림자 맵");

        std::printf("\n--- 텍스처 올리기 ---\n");
        BeginInitCommands(app);

        const UINT kTextureCount = 3;
        ComPtr<ID3D12Resource> uploads[kTextureCount];
        ComPtr<ID3D12Resource> textures[kTextureCount];

        textures[0] = CreateTexture(
            app, TextureGen::Checkerboard(256, 32, 0xFF3A4048u, 0xFFD8DCE4u), uploads[0]);
        textures[1] = CreateTexture(
            app, TextureGen::Checkerboard(256, 8, 0xFF2A4C6Eu, 0xFFB8D4F0u), uploads[1]);
        textures[2] = CreateTexture(
            app, TextureGen::Checkerboard(256, 64, 0xFF503828u, 0xFFE8D8C0u), uploads[2]);

        EndInitCommands(app);
        for (ComPtr<ID3D12Resource>& upload : uploads) { upload.Reset(); }

        D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc{};
        srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvHeapDesc.NumDescriptors = kTextureCount + 2;
        srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

        ComPtr<ID3D12DescriptorHeap> srvHeap;
        Check(app.Device->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&srvHeap)),
              "CreateDescriptorHeap(SRV)");

        const UINT srvSize = app.Device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        D3D12_CPU_DESCRIPTOR_HANDLE srvCpu = srvHeap->GetCPUDescriptorHandleForHeapStart();
        for (UINT i = 0; i < kTextureCount; ++i)
        {
            D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
            srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Texture2D.MipLevels = 1;

            app.Device->CreateShaderResourceView(textures[i].Get(), &srvDesc, srvCpu);
            srvCpu.ptr += srvSize;
        }

        const D3D12_GPU_DESCRIPTOR_HANDLE srvGpuStart =
            srvHeap->GetGPUDescriptorHandleForHeapStart();

        D3D12_CPU_DESCRIPTOR_HANDLE sceneSrvCpu =
            srvHeap->GetCPUDescriptorHandleForHeapStart();
        sceneSrvCpu.ptr += static_cast<SIZE_T>(kTextureCount) * srvSize;

        D3D12_GPU_DESCRIPTOR_HANDLE sceneSrvGpu = srvGpuStart;
        sceneSrvGpu.ptr += static_cast<UINT64>(kTextureCount) * srvSize;

        D3D12_CPU_DESCRIPTOR_HANDLE shadowSrvCpu =
            srvHeap->GetCPUDescriptorHandleForHeapStart();
        shadowSrvCpu.ptr += static_cast<SIZE_T>(kTextureCount + 1) * srvSize;

        D3D12_GPU_DESCRIPTOR_HANDLE shadowSrvGpu = srvGpuStart;
        shadowSrvGpu.ptr += static_cast<UINT64>(kTextureCount + 1) * srvSize;

        const UINT kShadowSize = 2048;
        ShadowMap shadowMap = CreateShadowMap(app, kShadowSize, shadowSrvCpu, shadowSrvGpu);

        RenderTexture scene = CreateRenderTexture(
            app, app.Width, app.Height, kBackBufferFormat, sceneSrvCpu, sceneSrvGpu);

        ComPtr<ID3D12RootSignature> fullscreenRootSig = CreateFullscreenRootSignature(app);
        ComPtr<ID3D12PipelineState> fullscreenPso =
            CreateFullscreenPso(app, fullscreenRootSig.Get());

        std::printf("SRV 힙 : %u 칸 · 한 칸 %u 바이트 · SHADER_VISIBLE\n",
                    kTextureCount + 2, srvSize);
        std::printf("오프스크린 : %ux%u\n", scene.Width, scene.Height);
        std::printf("그림자 맵  : %ux%u · 텍셀당 약 %.1f cm\n",
                    shadowMap.Size, shadowMap.Size,
                    kSceneRadius * 2.0f / shadowMap.Size * 100.0f);

        Camera camera;
        camera.SetPosition(XMFLOAT3(0.0f, 4.0f, -14.0f));

        ComPtr<ID3D12RootSignature> rootSig = CreateRootSignature(app);
        ComPtr<ID3D12PipelineState> pso = CreatePso(app, rootSig.Get());
        ComPtr<ID3D12PipelineState> shadowPso = CreateShadowPso(app, rootSig.Get());

        const std::vector<MeshData> meshes = {
            Geometry::CreateBox(2.0f, 2.0f, 2.0f),
            Geometry::CreateSphere(1.4f, 24, 16),
            Geometry::CreateGrid(30.0f, 30.0f, 20, 20),
        };

        std::vector<MeshVertex> vertices;
        std::vector<uint16_t> indices;
        std::vector<SubMesh> subMeshes;
        PackMeshes(meshes, vertices, indices, subMeshes);

        const SubMesh& boxMesh = subMeshes[0];
        const SubMesh& sphereMesh = subMeshes[1];
        const SubMesh& gridMesh = subMeshes[2];

        ComPtr<ID3D12Resource> vertexBuffer = CreateUploadBuffer(
            app, vertices.data(), sizeof(MeshVertex) * vertices.size());
        ComPtr<ID3D12Resource> indexBuffer = CreateUploadBuffer(
            app, indices.data(), sizeof(uint16_t) * indices.size());

        D3D12_VERTEX_BUFFER_VIEW vbView{};
        vbView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
        vbView.StrideInBytes = sizeof(MeshVertex);
        vbView.SizeInBytes = static_cast<UINT>(sizeof(MeshVertex) * vertices.size());

        D3D12_INDEX_BUFFER_VIEW ibView{};
        ibView.BufferLocation = indexBuffer->GetGPUVirtualAddress();
        ibView.Format = DXGI_FORMAT_R16_UINT;
        ibView.SizeInBytes = static_cast<UINT>(sizeof(uint16_t) * indices.size());

        const UINT kObjectCount = 11;
        const UINT cbStride = AlignTo256(sizeof(ObjectConstants));
        const UINT cbSlots = kObjectCount * kFrameCount;
        ComPtr<ID3D12Resource> constantBuffer =
            CreateUploadBuffer(app, nullptr, cbStride * cbSlots);

        uint8_t* cbPtr = nullptr;
        D3D12_RANGE noRead{ 0, 0 };
        Check(constantBuffer->Map(0, &noRead, reinterpret_cast<void**>(&cbPtr)), "Map(CB)");

        const UINT passStride = AlignTo256(sizeof(PassConstants));
        ComPtr<ID3D12Resource> passBuffer =
            CreateUploadBuffer(app, nullptr, passStride * kFrameCount);

        uint8_t* passPtr = nullptr;
        Check(passBuffer->Map(0, &noRead, reinterpret_cast<void**>(&passPtr)), "Map(Pass)");

        std::printf("\n--- 메시 ---\n");
        std::printf("MeshVertex : %zu 바이트 (위치12 + 법선12 + UV8 + 색16)\n",
                    sizeof(MeshVertex));
        std::printf("상자   : 정점 %4u · 삼각형 %4u   (면마다 법선이 달라 24 정점)\n",
                    meshes[0].VertexCount(), meshes[0].IndexCount() / 3);
        std::printf("구     : 정점 %4u · 삼각형 %4u\n",
                    meshes[1].VertexCount(), meshes[1].IndexCount() / 3);
        std::printf("격자   : 정점 %4u · 삼각형 %4u\n",
                    meshes[2].VertexCount(), meshes[2].IndexCount() / 3);
        std::printf("한 버퍼에 합침 : 정점 %zu · 인덱스 %zu\n",
                    vertices.size(), indices.size());

        while (AppPump(app))
        {
            const float t = app.TotalTime;
            UpdateCamera(camera, app.DeltaTime);

            const float aspect = static_cast<float>(app.Width) /
                                 static_cast<float>(app.Height);
            camera.SetLens(XMConvertToRadians(60.0f), aspect, 0.1f, 300.0f);
            const XMMATRIX viewProj = camera.ViewProj();

            const UINT frameSlot = static_cast<UINT>(app.Frame % kFrameCount);
            const UINT slotBase = frameSlot * kObjectCount;

            PassConstants pass{};
            const float angle = t * 0.5f;
            XMVECTOR dir = XMVectorSet(std::cos(angle), -0.7f, std::sin(angle), 0.0f);
            dir = XMVector3Normalize(dir);
            XMStoreFloat3(&pass.LightDirection, dir);

            pass.LightColor = XMFLOAT3(1.0f, 0.97f, 0.90f);
            pass.Ambient = XMFLOAT3(0.22f, 0.24f, 0.30f);
            pass.EyePosition = camera.Position();

            BuildShadowMatrices(pass.LightDirection, XMFLOAT3(0.0f, 0.0f, 0.0f),
                                kSceneRadius, pass.LightViewProj, pass.ShadowTransform);

            XMStoreFloat4x4(&pass.LightViewProj,
                            XMMatrixTranspose(XMLoadFloat4x4(&pass.LightViewProj)));
            XMStoreFloat4x4(&pass.ShadowTransform,
                            XMMatrixTranspose(XMLoadFloat4x4(&pass.ShadowTransform)));

            std::memcpy(passPtr + static_cast<size_t>(frameSlot) * passStride,
                        &pass, sizeof(pass));

            XMMATRIX worlds[kObjectCount];
            for (UINT i = 0; i < 5; ++i)
            {
                const float x = (static_cast<float>(i) - 2.0f) * 3.4f;
                worlds[i] = XMMatrixRotationY(t * 0.6f + i * 0.5f) *
                            XMMatrixTranslation(x, 1.2f, -3.0f);
                worlds[5 + i] = XMMatrixRotationY(t * 0.3f) *
                                XMMatrixTranslation(x, 1.6f, 3.5f);
            }
            worlds[10] = XMMatrixIdentity();

            for (UINT i = 0; i < kObjectCount; ++i)
            {
                ObjectConstants cb{};
                XMStoreFloat4x4(&cb.World, XMMatrixTranspose(worlds[i]));
                XMStoreFloat4x4(&cb.WorldViewProj, XMMatrixTranspose(worlds[i] * viewProj));

                if (i < 5)
                {
                    const float shininess[5] = { 8.0f, 32.0f, 64.0f, 128.0f, 256.0f };
                    cb.TexTransform = XMFLOAT4(2.0f, 2.0f, 0.0f, 0.0f);
                    cb.Shininess = shininess[i];
                    cb.SpecularStrength = 0.8f;
                }
                else if (i < 10)
                {
                    cb.TexTransform = XMFLOAT4(2.0f, 2.0f, 0.0f, 0.0f);
                    cb.Shininess = 64.0f;
                    cb.SpecularStrength = (i - 5) * 0.35f;
                }
                else
                {
                    cb.TexTransform = XMFLOAT4(24.0f, 24.0f, 0.0f, 0.0f);
                    cb.Shininess = 16.0f;
                    cb.SpecularStrength = 0.15f;
                }

                std::memcpy(cbPtr + static_cast<size_t>(slotBase + i) * cbStride,
                            &cb, sizeof(cb));
            }

            const float clearColor[4] = { 0.06f, 0.07f, 0.09f, 1.0f };

            BeginCommands(app);

            ID3D12DescriptorHeap* heaps[] = { srvHeap.Get() };
            app.CmdList->SetDescriptorHeaps(1, heaps);

            app.CmdList->SetGraphicsRootSignature(rootSig.Get());

            app.CmdList->SetGraphicsRootConstantBufferView(
                2, passBuffer->GetGPUVirtualAddress() +
                   static_cast<UINT64>(frameSlot) * passStride);

            Barrier(app.CmdList.Get(), shadowMap.Texture.Get(),
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                    D3D12_RESOURCE_STATE_DEPTH_WRITE);
            SetShadowMapTarget(app, shadowMap);

            app.CmdList->SetPipelineState(shadowPso.Get());
            app.CmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            app.CmdList->IASetVertexBuffers(0, 1, &vbView);
            app.CmdList->IASetIndexBuffer(&ibView);

            for (UINT i = 0; i < kObjectCount - 1; ++i)
            {
                const SubMesh& sub = (i < 5) ? boxMesh : sphereMesh;
                app.CmdList->SetGraphicsRootConstantBufferView(
                    0, constantBuffer->GetGPUVirtualAddress() +
                       static_cast<UINT64>(slotBase + i) * cbStride);
                app.CmdList->DrawIndexedInstanced(
                    sub.IndexCount, 1, sub.StartIndex, sub.BaseVertex, 0);
            }

            Barrier(app.CmdList.Get(), shadowMap.Texture.Get(),
                    D3D12_RESOURCE_STATE_DEPTH_WRITE,
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

            app.CmdList->SetGraphicsRootDescriptorTable(3, shadowMap.SrvGpu);

            Barrier(app.CmdList.Get(), scene.Texture.Get(),
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                    D3D12_RESOURCE_STATE_RENDER_TARGET);
            SetRenderTexture(app, scene, clearColor);

            app.CmdList->SetPipelineState(pso.Get());

            for (UINT i = 0; i < kObjectCount; ++i)
            {
                const SubMesh& sub = (i < 5) ? boxMesh
                                   : (i < 10) ? sphereMesh
                                              : gridMesh;

                app.CmdList->SetGraphicsRootConstantBufferView(
                    0, constantBuffer->GetGPUVirtualAddress() +
                       static_cast<UINT64>(slotBase + i) * cbStride);

                const UINT textureSlot = (i < 5) ? 0u : (i < 10) ? 1u : 2u;
                D3D12_GPU_DESCRIPTOR_HANDLE srvHandle = srvGpuStart;
                srvHandle.ptr += static_cast<UINT64>(textureSlot) * srvSize;
                app.CmdList->SetGraphicsRootDescriptorTable(1, srvHandle);

                app.CmdList->DrawIndexedInstanced(
                    sub.IndexCount, 1, sub.StartIndex, sub.BaseVertex, 0);
            }

            Barrier(app.CmdList.Get(), scene.Texture.Get(),
                    D3D12_RESOURCE_STATE_RENDER_TARGET,
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

            SetBackBufferTarget(app, clearColor);

            app.CmdList->SetGraphicsRootSignature(fullscreenRootSig.Get());
            app.CmdList->SetPipelineState(fullscreenPso.Get());
            app.CmdList->SetGraphicsRootDescriptorTable(0, scene.SrvGpu);

            app.CmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            app.CmdList->DrawInstanced(3, 1, 0, 0);

            EndFrame(app);
        }

        constantBuffer->Unmap(0, nullptr);
        passBuffer->Unmap(0, nullptr);
        AppShutdown(app);
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
