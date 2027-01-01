// How the plants and stones of the great bay are measured (Solid, BayBodies.h). Apart from the bodies, so that what only asks for
// the height of a stone needs no physics.
#include "BayBodies.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace demo::bay {

namespace {
// The value that a share of them stays below.
float quantile(std::vector<float>& values, float share) {
    if (values.empty()) return 0;
    const auto at = values.begin() + std::ptrdiff_t(share * float(values.size() - 1));
    std::nth_element(values.begin(), at, values.end());
    return *at;
}
} // namespace

void Solid::measureTree(std::span<const glm::vec3> wood, std::span<const glm::vec3> leaves, bool roots) {
    std::vector<float> x, z, away;
    for (const glm::vec2 band : {glm::vec2(.4f, 2.f), glm::vec2(0.f, 4.f)}) {
        if (x.size() >= 6) break;
        x.clear(), z.clear();
        for (const auto& p : wood)
            if (p.y >= band.x && p.y <= band.y) x.push_back(p.x), z.push_back(p.z);
    }
    if (!x.empty()) {
        const auto px = x, pz = z;
        stem = {quantile(x, .5f), quantile(z, .5f)};
        for (std::size_t k = 0; k < px.size(); ++k) away.push_back(glm::distance(stem, {px[k], pz[k]}));
        girth = quantile(away, roots ? .75f : .5f);
    }
    if (leaves.empty()) return;
    std::array<std::vector<float>, 3> axes;
    for (const auto& p : leaves)
        for (int k = 0; k < 3; ++k) axes[std::size_t(k)].push_back(p[k]);
    const float foot = quantile(axes[1], .06f), head = quantile(axes[1], .97f);
    crown = {quantile(axes[0], .5f), .5f * (foot + head), quantile(axes[2], .5f)};
    away.clear();
    for (const auto& p : leaves) away.push_back(glm::distance(glm::vec2(crown.x, crown.z), {p.x, p.z}));
    spread = {quantile(away, .85f), .5f * (head - foot)};
}

void Solid::measureStone(std::vector<glm::vec3> surface, std::vector<std::uint32_t> triangles) {
    points = std::move(surface);
    faces = std::move(triangles);
    if (points.empty()) return;
    glm::vec2 high(-1e9f);
    low = glm::vec2(1e9f);
    for (const auto& p : points) low = glm::min(low, {p.x, p.z}), high = glm::max(high, {p.x, p.z});
    cell = glm::max((high - low) / float(cells), glm::vec2(1e-3f));
    tops.assign(cells * cells, -1e9f);
    for (std::size_t k = 0; k + 2 < faces.size(); k += 3) {
        const auto &a = points[faces[k]], &b = points[faces[k + 1]], &c = points[faces[k + 2]];
        const float longest = std::max({glm::distance(a, b), glm::distance(b, c), glm::distance(c, a)});
        const int n = std::clamp(int(std::ceil(1.5f * longest / std::min(cell.x, cell.y))), 1, 2 * cells);
        for (int i = 0; i <= n; ++i)
            for (int j = 0; i + j <= n; ++j) {
                const glm::vec3 p = a + (float(i) * (b - a) + float(j) * (c - a)) / float(n);
                const glm::ivec2 at = glm::clamp(glm::ivec2((glm::vec2(p.x, p.z) - low) / cell), 0, cells - 1);
                auto& top = tops[std::size_t(at.y * cells + at.x)];
                top = std::max(top, p.y);
            }
    }
}

float Solid::top(glm::vec2 p) const {
    const glm::vec2 at = (p - low) / cell;
    if (tops.empty() || at.x < 0 || at.y < 0 || at.x >= float(cells) || at.y >= float(cells)) return -1e9f;
    return tops[std::size_t(int(at.y) * cells + int(at.x))];
}

} // namespace demo::bay
