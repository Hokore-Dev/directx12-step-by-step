#pragma once

#include "app.h"

#include <cstdint>
#include <vector>

struct ImageData
{
    uint32_t Width = 0;
    uint32_t Height = 0;
    std::vector<uint32_t> Pixels;
};

namespace TextureGen
{
ImageData Checkerboard(uint32_t size, uint32_t cellSize, uint32_t colorA, uint32_t colorB);
}

ComPtr<ID3D12Resource> CreateTexture(App& app, const ImageData& image,
                                     ComPtr<ID3D12Resource>& outUpload);
