#pragma once

// Where the sea breaks on flat shores around the eye, and when. Quench follows the steep ones (quench/water/Surf.h) and
// leaves a beach to the wash of its picture, so the sound finds the breakers of a beach by itself: on the same depths, from
// the same surface, with the same lee. It knows no place of any map.
#include <quench/water/Surf.h>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demo::surf {

// A piece of a flat shore.
struct Stretch {
    glm::vec2 at{0}, out{1, 0}; // on the waterline at rest, and the unit way from there to the sea
    float length = 0;           // m
    float flat = 1;             // 0..1: how much of it is a beach. The rest is the steep shore's
    std::array<float, 6> depth{}; // m, at Beaches::kProfile from the waterline

    float wave = 0;    // m, the significant height where it breaks, with the lee
    float far = 12;    // m from the waterline to that place ...
    float deep = 1;    // ... and its depth
    float slope = .05f; // up to there
    float open = 1;     // 0..1: what the land on the way leaves of its energy at the ear
    double shared = -1e9;
    quench::water::BandShares left{};

    // The crest that comes, as Surf follows it.
    bool seen = false, struck = true;
    float height = 0, low = 0, high = 0, steepest = 0, half = 0;
    int turn = 0; // of the wash
    bool turned = false;

    glm::vec2 breaks() const { return at + far * out; }
};

// A crest that fell over on a beach.
struct Breaker {
    glm::vec2 at{0};
    float wave = 0;  // m from its trough to its crest
    float slope = 0;
    float length = 0; // m of the shore
};
// A wash of the picture that starts up the sand (waterWashTurns of Quench's water.hlsl).
struct Wash {
    glm::vec2 at{0};
    float wave = 0, height = 1; // of the sea there, and 0.66..1 of this wash
    float period = 5; // s
    int turn = 0;
};

class Beaches {
public:
    static constexpr std::array<float, 6> kProfile{2.5f, 5.f, 10.f, 20.f, 40.f, 80.f}; // m
    static constexpr float kReach = 640, kNear = 160; // m: how far they are known, and how far single breakers are heard

    // Every frame. `surf` lends its description of the coast. dt: what the surface moved on by, 0 while it stands still or jumped.
    void update(const quench::water::SurfDesc& coast, const quench::water::Waves& waves, const quench::water::Surface& surface, glm::vec3 eye, float dt);
    void clear();

    std::span<const Breaker> breakers() const { return m_breakers; } // of the last update
    std::span<const Wash> washes() const { return m_washes; }
    template <class Visit> void each(Visit&& visit) const {
        for (const auto& tile : m_tiles)
            for (const auto& s : tile.stretches) visit(s);
    }
    template <class Visit> void each(Visit&& visit) {
        for (auto& tile : m_tiles)
            for (auto& s : tile.stretches) visit(s);
    }
    bool settled() const { return m_settled; }
    int asked() const { return m_asked; } // questions about the ground in the last update

    // The washes at a place, counted as the picture counts them.
    static float turns(glm::vec2 xz, double time, float period);

private:
    static constexpr float kSide = 128; // m of a tile
    struct Tile {
        glm::ivec2 key{0};
        int cells = 0; // a side
        std::vector<Stretch> stretches;
    };
    void follow(const quench::water::SurfDesc& coast, glm::vec2 eye);
    void build(Tile& tile, int cells, const quench::water::SurfDesc& coast);
    void share(Stretch& s, const quench::water::Waves& waves, const quench::water::Surface& surface, double now) const;

    std::vector<Tile> m_tiles;
    std::vector<Stretch*> m_active; // the ones whose breakers are heard
    std::vector<Breaker> m_breakers;
    std::vector<Wash> m_washes;
    double m_chosen = -1e9;
    std::size_t m_next = 0;
    int m_asked = 0;
    bool m_settled = false;
};

} // namespace demo::surf
