#include "sections/CoastGeometry.h"

#include <cmath>
#include <cstdio>

int main() {
    using namespace demo::coast;
    StrandHeights sampled;
    unsigned probes = 0;
    const auto check = [&](glm::vec2 p) {
        const float original = strandHeight(p);
        const float cached = sampled(p);
        ++probes;
        if (std::isfinite(cached) && cached == original) return true;
        std::fprintf(stderr, "Strand at %.9g, %.9g returned %.9g, expected %.9g\n", p.x, p.y, cached, original);
        return false;
    };

    // Both triangle orientations, a working set larger than the cache,
    // and a second visit in the opposite order after eviction.
    const float step = kFineCell / kDivisions;
    for (int sign : {1, -1}) {
        for (int x = 89; x <= 181; ++x) {
            for (int z = -160; z <= 22; ++z) {
                const glm::vec2 p(sign * x, z);
                if (!check(p) || !check(p + glm::vec2(.24f, .18f)) || !check(p + glm::vec2(.6f, .75f))) return 1;
            }
        }
    }
    for (int x = 181; x >= 89; --x)
        for (int z = 22; z >= -160; --z)
            if (!check({x, z})) return 1;
    // Exact boundaries and one representable float to either side. The
    // fine grid uses thirds of a coarse cell, which do not round exactly.
    for (float x : {-180.f, -95.f, 0.f, 95.f, 180.f}) {
        for (float z : {-150.f, 0.f, 15.f}) {
            for (float d : {-1.f, 1.f}) {
                for (int n = -120; n <= 120; ++n) {
                    if (!check({std::nextafter(x, x + d), z + n * step}) ||
                        !check({x + n * step, std::nextafter(z, z + d)}))
                        return 1;
                }
            }
        }
    }
    std::printf("%u terrain samples matched the resident grid\n", probes);
    return 0;
}
