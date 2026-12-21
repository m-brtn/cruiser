#include "SoundingGrid.h"

#include <cmath>
#include <cstdio>

namespace {
int samples = 0;
float seabed(glm::vec2 at) { return at.x * 23.f - at.y * 59.f; }

template <int width, int height, int step>
bool scroll() {
    demo::SoundingGrid<width, height, step> grid;
    glm::ivec2 previous{-10000, -10000};
    for (glm::ivec2 centre : std::array<glm::ivec2, 10>{{{-70, -72},
                                                         {-70, -72},
                                                         {-71, -72},
                                                         {-70, -71},
                                                         {7, 18},
                                                         {5, 22},
                                                         {5, -1},
                                                         {0, 0},
                                                         {400, -417},
                                                         {-500, 407}}}) {
        samples = 0;
        grid.survey(glm::vec2(centre) * float(step), [](glm::vec2 at) {
            ++samples;
            return seabed(at);
        });
        const auto move = glm::abs(centre - previous);
        const int area = std::max(0, width - move.x) * std::max(0, height - move.y);
        if (samples != width * height - area) {
            std::fprintf(stderr, "Expected %d fresh soundings, got %d\n", width * height - area, samples);
            return false;
        }
        for (int z = -height / 2; z < height / 2; ++z)
            for (int x = -width / 2; x < width / 2; ++x) {
                const auto at = glm::vec2(centre + glm::ivec2(x, z)) * float(step);
                if (grid.elevation(at) != seabed(at)) {
                    std::fprintf(stderr, "Stale reading at %.0f, %.0f\n", at.x, at.y);
                    return false;
                }
            }
        previous = centre;
    }
    return true;
}
} // namespace

int main() { return scroll<96, 96, 4>() && scroll<128, 80, 6>() ? 0 : 1; }
