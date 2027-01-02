#pragma once

// The land between a wave and the ear. A surf behind a headland is heard over its crest or round its end, softer and
// without its treble, the more so the longer that detour is (Maekawa, and Kurze and Anderson after him, for screens of any
// kind). It asks the depths that the surf itself stands on, land being a depth below 0, and knows no place of any map.
//
// Moles, quays, ships and houses are not in those depths, so they do not muffle anything yet.
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>

namespace demo::surf {

struct Shade {
    float loss = 0;    // dB
    float low = 20000; // Hz: what is over it stays behind
};

// What a detour of so many metres takes. Maekawa's curve begins with 5 dB where the land just touches the line. Here it
// begins at nothing and is there after a hand's breadth, so that no wave jumps when the eye rounds a cape.
inline Shade shadeOf(float detour) {
    constexpr float most = 24, wave = 1.37f; // dB, as much as one crest can take, and the wave length at 250 Hz
    const float loss = std::min(10.f * std::log10(1.f + 40.f * std::max(detour, 0.f) / wave), most);
    return {loss, 20000.f * std::pow(.03f, loss / most)}; // down to 600 Hz
}

class Hills {
public:
    using Depth = std::function<float(glm::vec2)>;

    // Every frame, before the questions. Places that are known are looked up anew in turn, a few a frame, once the ear has
    // moved by a part of their distance.
    void listen(const Depth& depth, float level, glm::vec3 ear) {
        if (glm::distance(ear, m_ear) > 30) m_known.clear();
        m_depth = depth ? &depth : nullptr;
        m_level = level, m_ear = ear, m_asked = 0, ++m_frame;
        if (!m_depth || m_known.empty()) return;
        for (std::size_t n = 0, all = m_known.bucket_count(); n < all && m_asked < kAsk; ++n) {
            m_next = (m_next + 1) % all;
            for (auto it = m_known.begin(m_next); it != m_known.end(m_next); ++it) {
                auto& known = it->second;
                if (glm::distance(known.ear, ear) > std::max(1.5f, .03f * glm::distance(known.wave, ear))) known.ear = ear, known.shade = between(known.wave);
            }
        }
        if (m_frame % 600 == 0) std::erase_if(m_known, [&](const auto& k) { return m_frame - k.second.asked > 600; });
    }

    // The way from a wave at the water to the ear as it is now.
    Shade between(glm::vec3 wave) { return m_depth ? shadeOf(detour(wave)) : Shade{}; }

    // The same for a place that is asked about again and again, near enough.
    Shade about(glm::vec3 wave) {
        if (!m_depth) return {};
        const glm::ivec2 cell(glm::floor(glm::vec2(wave.x, wave.z) / kCell));
        const auto [it, fresh] = m_known.try_emplace(std::uint64_t(std::uint32_t(cell.x)) << 32 | std::uint32_t(cell.y));
        auto& known = it->second;
        if (fresh) known.wave = wave, known.ear = m_ear, known.shade = between(wave);
        known.asked = m_frame;
        return known.shade;
    }
    int asked() const { return m_asked; } // questions about the ground since listen()
    void clear() { m_known.clear(); }

    // How much longer the shortest way past the land is than the straight one (m): over it or round either end of it.
    float detour(glm::vec3 wave) {
        wave.y += kBurst;
        const glm::vec3 way = wave - m_ear;
        const float flat = glm::length(glm::vec2(way.x, way.z)), straight = glm::length(way);
        if (flat < 2 * kFoot) return 0;
        const int steps = std::clamp(int(flat / 3.f), 6, kSteps);
        const auto at = [&](int k) { return m_ear + way * (float(k) / float(steps)); };
        const auto past = [&](glm::vec3 p) { return glm::distance(m_ear, p) + glm::distance(p, wave) - straight; };
        const auto over = [&](glm::vec3 p) { // m of land over this point
            ++m_asked;
            return m_level - (*m_depth)({p.x, p.z}) - p.y;
        };
        std::array<int, kSteps> blocked;
        int count = 0;
        float best = 0;
        for (int k = 1; k < steps; ++k) {
            if (flat * (1.f - float(k) / float(steps)) < kFoot) break; // the stone that it strikes is not in its way
            auto p = at(k);
            const float high = over(p);
            if (high <= 0) continue;
            blocked[std::size_t(count++)] = k;
            p.y += high;
            best = std::max(best, past(p));
        }
        if (!count) return 0;
        best = std::min(best, kLongest);
        const glm::vec3 side = glm::vec3(-way.z, 0, way.x) / flat;
        for (const float turn : {-1.f, 1.f}) best = std::min(best, around(std::span(blocked.data(), std::size_t(count)), steps, best, turn * side, at, past, over));
        return best;
    }

private:
    static constexpr float kCell = 8;      // m
    static constexpr float kBurst = 1.5f;  // m over the water: the middle of what sounds
    static constexpr float kFoot = 4;      // m of ground at the wave that do not count
    static constexpr float kLongest = 9;   // m: a longer detour takes no more
    static constexpr int kSteps = 32;
    static constexpr int kAsk = 400; // questions in a frame, each of some 0.1 us

    // As a string that is pulled tight round that end: its corner lies where the land reaches out farthest.
    float around(std::span<const int> blocked, int steps, float best, glm::vec3 side, auto&& at, auto&& past, auto&& over) {
        float longest = 0, wide = 0, corner = 0;
        for (const int k : blocked) {
            const float t = float(k) / float(steps);
            const float string = wide <= 0 ? 0.f : wide * (t < corner ? t / corner : (1.f - t) / (1.f - corner));
            const auto p = at(k);
            if (string > 0 && over(p + string * side) <= 0) continue;
            float in = string, out = std::max(2.f, 1.5f * string);
            while (over(p + out * side) > 0) {
                in = out, out *= 1.7f;
                if (past(p + in * side) >= best) return best;
            }
            for (int i = 0; i < 2; ++i) {
                const float middle = .5f * (in + out);
                (over(p + middle * side) > 0 ? in : out) = middle;
            }
            if (const float d = past(p + out * side); d > longest) longest = d, wide = out, corner = t;
            if (longest >= best) return best;
        }
        return longest;
    }

    struct Known {
        glm::vec3 wave{0}, ear{0};
        Shade shade;
        std::uint32_t asked = 0; // in which frame
    };
    std::unordered_map<std::uint64_t, Known> m_known;
    const Depth* m_depth = nullptr;
    float m_level = 0;
    glm::vec3 m_ear{1e9f};
    std::size_t m_next = 0;
    std::uint32_t m_frame = 0;
    int m_asked = 0;
};

} // namespace demo::surf
