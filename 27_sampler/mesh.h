#pragma once

#include <DirectXMath.h>
#include <cstdint>
#include <vector>

struct MeshVertex
{
    DirectX::XMFLOAT3 Position;
    DirectX::XMFLOAT3 Normal;
    DirectX::XMFLOAT2 TexCoord;
    DirectX::XMFLOAT4 Color;
};

struct MeshData
{
    std::vector<MeshVertex> Vertices;
    std::vector<uint16_t> Indices;

    uint32_t VertexCount() const { return static_cast<uint32_t>(Vertices.size()); }
    uint32_t IndexCount() const { return static_cast<uint32_t>(Indices.size()); }
};

namespace Geometry
{
MeshData CreateBox(float width, float height, float depth);

MeshData CreateSphere(float radius, uint32_t sliceCount, uint32_t stackCount);

MeshData CreateGrid(float width, float depth, uint32_t rows, uint32_t cols);
}
