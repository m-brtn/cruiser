#include "Relief.h"

#include <algorithm>
#include <cmath>

namespace editor {
float hash(int x, int z, std::uint32_t seed) {
    std::uint32_t h = std::uint32_t(x) * 0x8da6b343u ^ std::uint32_t(z) * 0xd8163841u ^ seed * 0x9e3779b1u;
    h = (h ^ h >> 15) * 0x2c1b3c6du;
    h = (h ^ h >> 12) * 0x297a2d39u;
    return float((h ^ h >> 15) & 0xffffffu) / float(0x1000000);
}

float noise(glm::vec2 p, std::uint32_t seed) {
    const glm::vec2 c = glm::floor(p), f = p - c, u = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
    const int x = int(c.x), z = int(c.y);
    return 2.f * glm::mix(glm::mix(hash(x, z, seed), hash(x + 1, z, seed), u.x),
                          glm::mix(hash(x, z + 1, seed), hash(x + 1, z + 1, seed), u.x), u.y) - 1.f;
}

float layers(glm::vec2 p, int octaves, std::uint32_t seed) {
    float sum = 0, share = .5f;
    for (int k = 0; k < octaves; ++k, share *= .5f, p = p * 2.03f + 11.7f) sum += share * noise(p, seed + std::uint32_t(k));
    return sum;
}

namespace {
constexpr float kBand = 3; // metres on both sides of the water that take part
}
float shored(float height, float flat) {
    const float x = height / kBand;
    return x * x > 16.f ? height : height * (1.f - flat * std::exp(-x * x));
}
float unshored(float height, float flat) {
    if (flat <= 0 || std::abs(height) > 4 * kBand) return height;
    float v = height;
    for (int k = 0; k < 6; ++k) {
        const float x = v / kBand, e = flat * std::exp(-x * x);
        v -= glm::clamp((v * (1.f - e) - height) / (1.f - e * (1.f - 2.f * x * x)), -kBand, kBand);
    }
    return v;
}

void Relief::resize(glm::ivec2 from, glm::ivec2 to) {
    low = from;
    w = to.x - from.x + 1;
    h = to.y - from.y + 1;
    const auto n = std::size_t(w) * std::size_t(h);
    now.resize(n);
    was.resize(n);
    share.resize(n);
}

void Relief::drain() {
    const auto n = now.size();
    order.clear();
    order.reserve(n);
    down.assign(n, -1);
    run.assign(n, cell);
    area.assign(n, cell * cell);
    m_fill = now;
    m_seen.assign(n, 0);
    m_next.assign(n, -1);
    // The flood rises from the mouths inwards, always at its lowest place (priority flood after Barnes, Lehman and Mulla).
    // Levels of a few centimetres stand in for a sorted queue: the flood never falls back.
    constexpr float step = .04f;
    const auto [least, most] = std::ranges::minmax_element(now);
    const float bottom = *least;
    const int levels = int((*most - bottom) / step) + 2;
    m_first.assign(std::size_t(levels), -1);
    int level = 0;
    const auto push = [&](std::size_t k) {
        const int l = glm::clamp(int((m_fill[k] - bottom) / step), level, levels - 1);
        m_next[k] = m_first[std::size_t(l)];
        m_first[std::size_t(l)] = int(k);
        m_seen[k] = 1;
    };
    const auto mouth = [&](int x, int z) { return x == 0 || z == 0 || x == w - 1 || z == h - 1 || share[at(x, z)] <= 0; };
    static constexpr std::array<glm::ivec2, 8> ways{{{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            if (!mouth(x, z)) continue;
            // Only the mouths beside a cell that moves matter.
            bool beside = false;
            for (const auto d : ways) {
                const int i = x + d.x, j = z + d.y;
                beside |= i > 0 && j > 0 && i < w - 1 && j < h - 1 && share[at(i, j)] > 0;
            }
            m_seen[at(x, z)] = 2;
            if (beside) push(at(x, z));
        }
    // m_seen: 1 in the queue, 3 taken out, 2 a mouth in the middle of others.
    for (; level < levels; ++level)
        while (m_first[std::size_t(level)] >= 0) {
            const int k = m_first[std::size_t(level)];
            m_first[std::size_t(level)] = m_next[std::size_t(k)];
            const int x = k % w, z = k / w;
            m_seen[std::size_t(k)] = 3;
            order.push_back(k);
            const bool open = mouth(x, z);
            float best = 0;
            for (std::size_t d = 0; d < ways.size(); ++d) {
                const int i = x + ways[d].x, j = z + ways[d].y;
                if (i < 0 || j < 0 || i >= w || j >= h) continue;
                const auto q = at(i, j);
                if (m_seen[q] == 0) {
                    m_fill[q] = std::max(m_fill[q], m_fill[std::size_t(k)] + 1e-3f);
                    down[q] = k; // a way out for a hollow
                    run[q] = cell * (d % 2 ? 1.4142f : 1.f);
                    push(q);
                } else if (!open && m_seen[q] == 3) {
                    // The water takes the steepest way. Every cell sees its diagonals a little longer or shorter than its
                    // neighbours do, so channels wander and do not follow the grid.
                    const float length = d % 2 ? 1.05f + .85f * hash(low.x + x, low.y + z, 77) : 1.f;
                    const float s = (m_fill[std::size_t(k)] - m_fill[q]) / length;
                    if (s > best) best = s, down[std::size_t(k)] = int(q), run[std::size_t(k)] = cell * (d % 2 ? 1.4142f : 1.f);
                }
            }
            if (open) down[std::size_t(k)] = -1;
        }
    for (auto k = order.rbegin(); k != order.rend(); ++k)
        if (const int q = down[std::size_t(*k)]; q >= 0) area[std::size_t(q)] += area[std::size_t(*k)];
}

void Relief::mean(int reach, std::vector<float>& into) {
    const auto across = std::size_t(w + 1);
    m_sums.assign(across * std::size_t(h + 1), 0.);
    for (int z = 0; z < h; ++z) {
        double row = 0;
        for (int x = 0; x < w; ++x) {
            row += double(now[at(x, z)]);
            m_sums[std::size_t(z + 1) * across + std::size_t(x + 1)] = m_sums[std::size_t(z) * across + std::size_t(x + 1)] + row;
        }
    }
    into.resize(now.size());
    for (int z = 0; z < h; ++z) {
        const int a = std::max(0, z - reach), b = std::min(h, z + reach + 1);
        for (int x = 0; x < w; ++x) {
            const int c = std::max(0, x - reach), d = std::min(w, x + reach + 1);
            const auto sum = [&](int i, int j) { return m_sums[std::size_t(j) * across + std::size_t(i)]; };
            into[at(x, z)] = float((sum(d, b) - sum(c, b) - sum(d, a) + sum(c, a)) / double((b - a) * (d - c)));
        }
    }
}
} // namespace editor
