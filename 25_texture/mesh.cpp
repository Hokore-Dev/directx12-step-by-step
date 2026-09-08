#include "mesh.h"

#include <cmath>

using namespace DirectX;

namespace
{
MeshVertex MakeVertex(float px, float py, float pz,
                      float nx, float ny, float nz,
                      float u, float v)
{
    MeshVertex vertex{};
    vertex.Position = XMFLOAT3(px, py, pz);
    vertex.Normal = XMFLOAT3(nx, ny, nz);
    vertex.TexCoord = XMFLOAT2(u, v);
    vertex.Color = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
    return vertex;
}
}

namespace Geometry
{
MeshData CreateBox(float width, float height, float depth)
{
    const float w = width * 0.5f;
    const float h = height * 0.5f;
    const float d = depth * 0.5f;

    MeshData mesh;
    mesh.Vertices = {
        MakeVertex(-w, -h, -d,  0, 0, -1,  0, 1),
        MakeVertex(-w,  h, -d,  0, 0, -1,  0, 0),
        MakeVertex( w,  h, -d,  0, 0, -1,  1, 0),
        MakeVertex( w, -h, -d,  0, 0, -1,  1, 1),

        MakeVertex(-w, -h,  d,  0, 0, 1,   1, 1),
        MakeVertex( w, -h,  d,  0, 0, 1,   0, 1),
        MakeVertex( w,  h,  d,  0, 0, 1,   0, 0),
        MakeVertex(-w,  h,  d,  0, 0, 1,   1, 0),

        MakeVertex(-w,  h, -d,  0, 1, 0,   0, 1),
        MakeVertex(-w,  h,  d,  0, 1, 0,   0, 0),
        MakeVertex( w,  h,  d,  0, 1, 0,   1, 0),
        MakeVertex( w,  h, -d,  0, 1, 0,   1, 1),

        MakeVertex(-w, -h, -d,  0, -1, 0,  1, 1),
        MakeVertex( w, -h, -d,  0, -1, 0,  0, 1),
        MakeVertex( w, -h,  d,  0, -1, 0,  0, 0),
        MakeVertex(-w, -h,  d,  0, -1, 0,  1, 0),

        MakeVertex(-w, -h,  d,  -1, 0, 0,  0, 1),
        MakeVertex(-w,  h,  d,  -1, 0, 0,  0, 0),
        MakeVertex(-w,  h, -d,  -1, 0, 0,  1, 0),
        MakeVertex(-w, -h, -d,  -1, 0, 0,  1, 1),

        MakeVertex( w, -h, -d,  1, 0, 0,   0, 1),
        MakeVertex( w,  h, -d,  1, 0, 0,   0, 0),
        MakeVertex( w,  h,  d,  1, 0, 0,   1, 0),
        MakeVertex( w, -h,  d,  1, 0, 0,   1, 1),
    };

    mesh.Indices.reserve(36);
    for (uint16_t face = 0; face < 6; ++face)
    {
        const uint16_t base = static_cast<uint16_t>(face * 4);
        mesh.Indices.push_back(base + 0);
        mesh.Indices.push_back(base + 1);
        mesh.Indices.push_back(base + 2);
        mesh.Indices.push_back(base + 0);
        mesh.Indices.push_back(base + 2);
        mesh.Indices.push_back(base + 3);
    }
    return mesh;
}

MeshData CreateSphere(float radius, uint32_t sliceCount, uint32_t stackCount)
{
    MeshData mesh;

    mesh.Vertices.push_back(MakeVertex(0, radius, 0,  0, 1, 0,  0, 0));

    const float phiStep = XM_PI / stackCount;
    const float thetaStep = XM_2PI / sliceCount;

    for (uint32_t i = 1; i <= stackCount - 1; ++i)
    {
        const float phi = i * phiStep;
        for (uint32_t j = 0; j <= sliceCount; ++j)
        {
            const float theta = j * thetaStep;

            const float x = radius * std::sin(phi) * std::cos(theta);
            const float y = radius * std::cos(phi);
            const float z = radius * std::sin(phi) * std::sin(theta);

            const float inv = 1.0f / radius;
            mesh.Vertices.push_back(MakeVertex(
                x, y, z,  x * inv, y * inv, z * inv,
                theta / XM_2PI, phi / XM_PI));
        }
    }

    mesh.Vertices.push_back(MakeVertex(0, -radius, 0,  0, -1, 0,  0, 1));

    for (uint16_t i = 1; i <= sliceCount; ++i)
    {
        mesh.Indices.push_back(0);
        mesh.Indices.push_back(static_cast<uint16_t>(i + 1));
        mesh.Indices.push_back(i);
    }

    const uint32_t ringVertexCount = sliceCount + 1;
    uint32_t base = 1;
    for (uint32_t i = 0; i < stackCount - 2; ++i)
    {
        for (uint32_t j = 0; j < sliceCount; ++j)
        {
            const uint16_t a = static_cast<uint16_t>(base + i * ringVertexCount + j);
            const uint16_t b = static_cast<uint16_t>(base + i * ringVertexCount + j + 1);
            const uint16_t c = static_cast<uint16_t>(base + (i + 1) * ringVertexCount + j);
            const uint16_t d = static_cast<uint16_t>(base + (i + 1) * ringVertexCount + j + 1);

            mesh.Indices.push_back(a);
            mesh.Indices.push_back(b);
            mesh.Indices.push_back(c);

            mesh.Indices.push_back(b);
            mesh.Indices.push_back(d);
            mesh.Indices.push_back(c);
        }
    }

    const uint16_t southPole = static_cast<uint16_t>(mesh.Vertices.size() - 1);
    base = southPole - ringVertexCount;
    for (uint16_t i = 0; i < sliceCount; ++i)
    {
        mesh.Indices.push_back(southPole);
        mesh.Indices.push_back(static_cast<uint16_t>(base + i));
        mesh.Indices.push_back(static_cast<uint16_t>(base + i + 1));
    }

    return mesh;
}

MeshData CreateGrid(float width, float depth, uint32_t rows, uint32_t cols)
{
    MeshData mesh;

    const float halfW = width * 0.5f;
    const float halfD = depth * 0.5f;
    const float dx = width / (cols - 1);
    const float dz = depth / (rows - 1);

    const float du = 1.0f / (cols - 1);
    const float dv = 1.0f / (rows - 1);

    for (uint32_t i = 0; i < rows; ++i)
    {
        const float z = halfD - i * dz;
        for (uint32_t j = 0; j < cols; ++j)
        {
            const float x = -halfW + j * dx;
            mesh.Vertices.push_back(MakeVertex(x, 0.0f, z,  0, 1, 0,  j * du, i * dv));
        }
    }

    for (uint32_t i = 0; i < rows - 1; ++i)
    {
        for (uint32_t j = 0; j < cols - 1; ++j)
        {
            const uint16_t a = static_cast<uint16_t>(i * cols + j);
            const uint16_t b = static_cast<uint16_t>(i * cols + j + 1);
            const uint16_t c = static_cast<uint16_t>((i + 1) * cols + j);
            const uint16_t d = static_cast<uint16_t>((i + 1) * cols + j + 1);

            mesh.Indices.push_back(a);
            mesh.Indices.push_back(b);
            mesh.Indices.push_back(c);

            mesh.Indices.push_back(b);
            mesh.Indices.push_back(d);
            mesh.Indices.push_back(c);
        }
    }

    return mesh;
}
}
