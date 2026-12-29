#pragma once

#include <quench/assets/Texture.h>
#include <quench/core/FileSystem.h>
#include <quench/gpu/Device.h>

namespace demo {
// The menu atlases are linear RGBA8. Preserve every level of the cooked texture.
inline quench::Result<void> loadMenuAtlas(quench::gpu::Device& device, const char* path, quench::gpu::Texture& atlas) {
    using namespace quench;
    auto file = fs::readAsset(path);
    if (!file) return Error{file.error()};
    auto prepared = assets::prepareTexture(*file, {});
    if (!prepared) return Error{prepared.error()};
    const auto& image = prepared->image;
    auto created = device.createTexture(
        {.width = image.width, .height = image.height, .mipLevels = image.mipLevels, .name = path});
    if (!created) return Error{created.error()};
    atlas = std::move(*created);
    for (unsigned i = 0; i < image.mipLevels; ++i)
        if (auto result = device.upload({.texture = atlas, .mipLevel = i}, std::as_bytes(image.level(i))); !result)
            return result;
    return {};
}
} // namespace demo
