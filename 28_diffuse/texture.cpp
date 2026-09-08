#include "texture.h"

#include <cstdio>
#include <cstring>

namespace TextureGen
{
ImageData Checkerboard(uint32_t size, uint32_t cellSize, uint32_t colorA, uint32_t colorB)
{
    ImageData image;
    image.Width = size;
    image.Height = size;
    image.Pixels.resize(static_cast<size_t>(size) * size);

    for (uint32_t y = 0; y < size; ++y)
    {
        for (uint32_t x = 0; x < size; ++x)
        {
            const bool odd = ((x / cellSize) + (y / cellSize)) % 2 == 1;
            image.Pixels[static_cast<size_t>(y) * size + x] = odd ? colorB : colorA;
        }
    }
    return image;
}
}

ComPtr<ID3D12Resource> CreateTexture(App& app, const ImageData& image,
                                     ComPtr<ID3D12Resource>& outUpload)
{
    D3D12_HEAP_PROPERTIES defaultHeap{};
    defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC texDesc{};
    texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    texDesc.Width = image.Width;
    texDesc.Height = image.Height;
    texDesc.DepthOrArraySize = 1;
    texDesc.MipLevels = 1;
    texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

    ComPtr<ID3D12Resource> texture;
    Check(app.Device->CreateCommittedResource(
              &defaultHeap, D3D12_HEAP_FLAG_NONE, &texDesc,
              D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&texture)),
          "CreateCommittedResource(Texture)");

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT rowCount = 0;
    UINT64 rowBytes = 0;
    UINT64 totalBytes = 0;
    app.Device->GetCopyableFootprints(&texDesc, 0, 1, 0,
                                      &footprint, &rowCount, &rowBytes, &totalBytes);

    D3D12_HEAP_PROPERTIES uploadHeap{};
    uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC bufDesc{};
    bufDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bufDesc.Width = totalBytes;
    bufDesc.Height = 1;
    bufDesc.DepthOrArraySize = 1;
    bufDesc.MipLevels = 1;
    bufDesc.Format = DXGI_FORMAT_UNKNOWN;
    bufDesc.SampleDesc.Count = 1;
    bufDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Check(app.Device->CreateCommittedResource(
              &uploadHeap, D3D12_HEAP_FLAG_NONE, &bufDesc,
              D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&outUpload)),
          "CreateCommittedResource(Upload)");

    uint8_t* mapped = nullptr;
    D3D12_RANGE noRead{ 0, 0 };
    Check(outUpload->Map(0, &noRead, reinterpret_cast<void**>(&mapped)), "Map(Upload)");

    const uint8_t* source = reinterpret_cast<const uint8_t*>(image.Pixels.data());
    const size_t sourcePitch = static_cast<size_t>(image.Width) * 4;
    for (UINT y = 0; y < rowCount; ++y)
    {
        std::memcpy(mapped + footprint.Offset + static_cast<size_t>(y) * footprint.Footprint.RowPitch,
                    source + static_cast<size_t>(y) * sourcePitch,
                    sourcePitch);
    }
    outUpload->Unmap(0, nullptr);

    D3D12_TEXTURE_COPY_LOCATION dest{};
    dest.pResource = texture.Get();
    dest.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dest.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = outUpload.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint = footprint;

    app.CmdList->CopyTextureRegion(&dest, 0, 0, 0, &src, nullptr);

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = texture.Get();
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    app.CmdList->ResourceBarrier(1, &barrier);

    std::printf("텍스처 %ux%u\n", image.Width, image.Height);
    std::printf("  내 이미지 한 줄 : %zu 바이트\n", sourcePitch);
    std::printf("  업로드 RowPitch : %u 바이트  <- 256의 배수로 맞춰진다\n",
                footprint.Footprint.RowPitch);
    std::printf("  업로드 버퍼 전체 : %llu 바이트\n",
                static_cast<unsigned long long>(totalBytes));
    if (footprint.Footprint.RowPitch != sourcePitch)
    {
        std::printf("  -> 다르다. 통째로 memcpy 하면 그림이 비스듬히 기운다.\n");
    }
    else
    {
        std::printf("  -> 우연히 같다. 폭을 100 같은 값으로 바꾸면 달라진다.\n");
    }

    return texture;
}
