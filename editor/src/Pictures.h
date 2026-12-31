#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <utility>
#include <vector>

namespace editor {

// A small picture of each plant for the list, cut out of the sheet that the game draws its distant woods with
// (strand/great-bay-plants.ktx2). The sheet has none of the last few models, the sea stacks.
struct Pictures {
    static constexpr int side = 88, columns = 8;
    int width = 0, height = 0, count = 0;
    std::vector<glm::u8vec4> pixels; // empty: the sheet could not be read
    bool has(int model) const { return model < count; }
    // The corners in shares of the whole.
    std::pair<glm::vec2, glm::vec2> place(int model) const {
        const glm::vec2 cell(float(side) / float(width), float(side) / float(height)), at(model % columns, model / columns);
        return {at * cell, (at + 1.f) * cell};
    }
};
Pictures plantPictures(int models);

} // namespace editor
