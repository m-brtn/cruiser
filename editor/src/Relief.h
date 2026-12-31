#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <vector>

// What water and slides do to a window of the map, and the noise that belongs to a place.
namespace editor {
float hash(int x, int z, std::uint32_t seed); // 0..1
float noise(glm::vec2 p, std::uint32_t seed); // -1..1, a cell per unit
float layers(glm::vec2 p, int octaves, std::uint32_t seed);

struct Dice {
    std::uint32_t state;
    explicit Dice(std::uint32_t seed) : state(seed * 0x9e3779b1u ^ 0x5bd1e995u) {
        if (!state) state = 1;
        for (int k = 0; k < 3; ++k) (void)next();
    }
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return float(state >> 8) * (1.f / 16777216.f);
    }
    float between(float a, float b) { return a + (b - a) * next(); }
};

inline std::uint8_t byteOf(float v) { return std::uint8_t(glm::clamp(v, 0.f, 1.f) * 255.f + .5f); }
inline glm::u8vec4 bytesOf(glm::vec4 v) { return {byteOf(v.x), byteOf(v.y), byteOf(v.z), byteOf(v.w)}; }
inline glm::vec4 shares(glm::u8vec4 v) { return glm::vec4(v) / 255.f; }

// Heights near the water take steps of their own: a shore rises a quarter to all of what the same brush gives a hill, so
// land that comes out of the sea has a beach before it and a shelf under it. flat: 0 leaves the heights as they are.
float shored(float height, float flat);
float unshored(float height, float flat);

// A window of the heights with room for what the water does there. The arrays keep their memory from dab to dab.
struct Relief {
    glm::ivec2 low{0}; // the first cell on the map
    int w = 0, h = 0;
    float cell = 4;
    std::vector<float> now, was; // metres, and at the start of the stroke
    std::vector<float> share;    // of a change that the cell takes, 0: it stays
    void resize(glm::ivec2 from, glm::ivec2 to); // both ends count
    std::size_t at(int x, int z) const { return std::size_t(z) * std::size_t(w) + std::size_t(x); }

    // The way of the water: from every cell that moves to the neighbour that it drains to, hollows filled first. The rim of
    // the window and the cells that stay are its mouths.
    void drain();
    std::vector<int> order; // a cell comes after the one that it drains to
    std::vector<int> down;  // -1: a mouth
    std::vector<float> run; // metres to that neighbour
    std::vector<float> area; // m2 that drain through the cell

    // The mean height within `reach` cells.
    void mean(int reach, std::vector<float>& into);

private:
    std::vector<float> m_fill;
    std::vector<int> m_next, m_first;
    std::vector<std::uint8_t> m_seen;
    std::vector<double> m_sums;
};
} // namespace editor
