#pragma once

#include <algorithm>
#include <array>
#include <glm/glm.hpp>

namespace demo {
// Cache a moving patch of the same seabed used by grounding. Scroll by
// sampling only newly exposed rows and columns, including after a teleport.
template <int Width, int Height, int Pitch>
class SoundingGrid {
    static_assert(Width > 0 && Height > 0 && Width % 2 == 0 && Height % 2 == 0 && Pitch > 0);
    using GridPoint = glm::vec2;
    glm::ivec2 centre{-100000, -100000};
    std::array<float, Width * Height> bed{};
    static int cell(int x, int z) { return ((z % Height + Height) % Height) * Width + (x % Width + Width) % Width; }

public:
    static constexpr int step = Pitch;
    void survey(GridPoint at, const auto& seabed) {
        const glm::ivec2 next(glm::round(at / float(step)));
        if (centre == next) return;
        for (int z = next.y - Height / 2; z < next.y + Height / 2; ++z) {
            const bool same = z >= centre.y - Height / 2 && z < centre.y + Height / 2;
            const int lo =
                same && next.x >= centre.x ? std::max(next.x - Width / 2, centre.x + Width / 2) : next.x - Width / 2;
            const int hi =
                same && next.x < centre.x ? std::min(next.x + Width / 2, centre.x - Width / 2) : next.x + Width / 2;
            for (int x = lo; x < hi; ++x) bed[cell(x, z)] = seabed(GridPoint(x * step, z * step));
        }
        centre = next;
    }
    // Coverage of a fixed chart feature in the current window, independent
    // of depth. A pier is at least one cell wide, split between neighbours
    // when it falls across a boundary. Clip before visiting any cells.
    void footprint(GridPoint at, GridPoint half, const auto& ink) const {
        const auto middle = (at - GridPoint(centre * step)) / float(step) + GridPoint(Width / 2, Height / 2);
        const auto extent = glm::max(half / float(step), GridPoint(.5f));
        const auto lo = middle - extent, hi = middle + extent;
        const auto first = glm::max(glm::ivec2(glm::floor(lo + .5f)), glm::ivec2(0));
        const auto end = glm::min(glm::ivec2(glm::ceil(hi + .5f)), glm::ivec2(Width, Height));
        for (int z = first.y; z < end.y; ++z)
            for (int x = first.x; x < end.x; ++x) {
                const GridPoint cellAt(x, z);
                const auto cover = glm::min(hi, cellAt + .5f) - glm::max(lo, cellAt - .5f);
                ink(x, z, cover.x * cover.y);
            }
    }
    float elevation(GridPoint at) const {
        const glm::ivec2 pos(glm::round(at / float(step)));
        return bed[cell(pos.x, pos.y)];
    }
};
} // namespace demo
