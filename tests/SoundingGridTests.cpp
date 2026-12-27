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
bool berths() {
    demo::SoundingGrid<128, 80, 6> grid;
    for (const glm::vec2 centre : {glm::vec2(-2232, -2736), glm::vec2(-2304, -2808)}) {
        grid.survey(centre, seabed);
        for (float z : {-2701.f, -2799.f}) {
            float sum = 0, middle = 0;
            bool valid = true;
            const glm::vec2 pier(-2267.845f, z);
            grid.footprint(pier, {42.155f, 2.1f}, [&](int x, int y, float cover) {
                const auto point = centre + glm::vec2(x - 64, y - 40) * 6.f;
                const auto offset = glm::abs(point - pier);
                valid &= x >= 0 && x < 128 && y >= 0 && y < 80 && cover >= 0 && cover <= 1;
                valid &= offset.x < 45.16f && offset.y <= 6.f;
                valid &= grid.elevation(point) == seabed(point);
                sum += cover;
                if (offset.x < 3.f) middle += cover;
            });
            if (!valid || std::abs(sum - 84.31f / 6.f) > .001f || std::abs(middle - 1.f) > .001f) return false;
        }
    }
    grid.survey({0, 0}, seabed);
    int visits = 0;
    grid.footprint({-2267.845f, -2701}, {42.155f, 2.1f}, [&](int, int, float) { ++visits; });
    if (visits) return false;
    grid.footprint({-384, -240}, {3, 3},
                   [&](int x, int y, float cover) { visits += x == 0 && y == 0 && cover == 1 ? 1 : 100; });
    return visits == 1;
}
} // namespace

int main() { return scroll<96, 96, 4>() && scroll<128, 80, 6>() && berths() ? 0 : 1; }
