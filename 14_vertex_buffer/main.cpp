#include "app.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

struct Vertex
{
    float Position[3];
    float Color[4];
};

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
        AppInit(app, L"14 · 정점 버퍼");

        const Vertex vertices[] = {
            { {  0.0f,  0.6f, 0.0f }, { 0.95f, 0.26f, 0.21f, 1.0f } },
            { {  0.6f, -0.5f, 0.0f }, { 0.30f, 0.69f, 0.31f, 1.0f } },
            { { -0.6f, -0.5f, 0.0f }, { 0.13f, 0.59f, 0.95f, 1.0f } },
        };

        ComPtr<ID3D12Resource> vertexBuffer =
            CreateUploadBuffer(app, vertices, sizeof(vertices));

        D3D12_VERTEX_BUFFER_VIEW view{};
        view.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
        view.StrideInBytes = sizeof(Vertex);
        view.SizeInBytes = sizeof(vertices);

        std::printf("\n--- 정점 버퍼 ---\n");
        std::printf("정점 하나  : %zu 바이트 (위치 12 + 색 16)\n", sizeof(Vertex));
        std::printf("정점 개수  : %zu\n", _countof(vertices));
        std::printf("버퍼 크기  : %u 바이트\n", view.SizeInBytes);
        std::printf("GPU 주소   : 0x%016llX\n",
                    static_cast<unsigned long long>(view.BufferLocation));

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
