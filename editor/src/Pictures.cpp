#include "Pictures.h"

#include <quench/assets/Texture.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>

namespace editor {

Pictures plantPictures(int models) {
    // The layout of the sheet (bayPicture in shaders/baywood.hlsl): four plants beside each other, each seen from eight
    // sides and four heights.
    constexpr int cell = 128, plantWide = 8 * cell, plantHigh = 4 * cell, across = 4;
    Pictures out;
    const auto file = quench::fs::readAsset("strand/great-bay-plants.ktx2");
    if (!file) {
        quench::log::warning("editor", "plant pictures: {}", file.error());
        return out;
    }
    const auto sheet = quench::assets::prepareTexture(*file, {});
    if (!sheet || int(sheet->image.width) != across * plantWide) {
        quench::log::warning("editor", "plant pictures: {}", sheet ? "an unexpected size" : sheet.error());
        return out;
    }
    const auto& image = sheet->image;
    const auto level = image.level(0);
    const auto at = [&](int x, int y) {
        const std::size_t k = 4 * (std::size_t(y) * image.width + std::size_t(x));
        return glm::vec4(level[k], level[k + 1], level[k + 2], level[k + 3]);
    };
    out.count = std::min(models, across * int(image.height) / plantHigh);
    out.width = Pictures::columns * Pictures::side;
    out.height = (out.count + Pictures::columns - 1) / Pictures::columns * Pictures::side;
    out.pixels.assign(std::size_t(out.width) * std::size_t(out.height), glm::u8vec4(0));
    for (int model = 0; model < out.count; ++model) {
        const glm::ivec2 corner(model % across * plantWide, model / across * plantHigh);
        // The plant fills its picture.
        glm::ivec2 low(cell), high(0);
        for (int y = 0; y < cell; ++y)
            for (int x = 0; x < cell; ++x)
                if (at(corner.x + x, corner.y + y).a > 100) low = glm::min(low, glm::ivec2(x, y)), high = glm::max(high, glm::ivec2(x + 1, y + 1));
        if (low.x >= high.x) continue;
        const float step = float(std::max(high.x - low.x, high.y - low.y)) / float(Pictures::side - 6);
        const glm::vec2 middle = .5f * glm::vec2(low + high);
        const glm::ivec2 to(model % Pictures::columns * Pictures::side, model / Pictures::columns * Pictures::side);
        for (int y = 0; y < Pictures::side; ++y)
            for (int x = 0; x < Pictures::side; ++x) {
                glm::vec4 sum(0);
                constexpr int fine = 3;
                for (int j = 0; j < fine; ++j)
                    for (int i = 0; i < fine; ++i) {
                        const glm::vec2 p = middle + step * (glm::vec2(x, y) + (glm::vec2(i, j) + .5f) / float(fine) - .5f * float(Pictures::side));
                        const glm::ivec2 q(glm::floor(p));
                        if (q.x < 0 || q.y < 0 || q.x >= cell || q.y >= cell) continue;
                        const glm::vec4 c = at(corner.x + q.x, corner.y + q.y);
                        sum += glm::vec4(glm::vec3(c) * c.a, c.a);
                    }
                if (sum.a <= 0) continue;
                // The sheet has the bare colours, without the light of the scene.
                const glm::vec3 lit = glm::min(1.55f * glm::vec3(sum) / sum.a, glm::vec3(255));
                out.pixels[std::size_t(to.y + y) * std::size_t(out.width) + std::size_t(to.x + x)] = glm::u8vec4(glm::vec4(lit, sum.a / float(fine * fine)));
            }
    }
    return out;
}

} // namespace editor
