#pragma once

// A small flock belongs to a stretch of water, even when the eye turns away.
// Survey only nearby squares, and keep the result until the boat has passed.
#include "GullFlock.h"

#include <array>
#include <functional>
#include <optional>
#include <span>

namespace demo::gulls {

using Ground = std::function<float(glm::vec2)>;

struct Shore {
    glm::vec2 at, out;
};

// A small island with water all the way round it.
struct Islet {
    glm::vec2 centre;
    float radius; // of a circle over the water
};
std::optional<Islet> islet(glm::vec2 inside, const Ground& ground);
// The one behind a stretch of shore, if a bird can come down from the circle to the water there.
std::optional<Islet> islet(glm::vec2 at, glm::vec2 out, const Ground& ground);

struct Cove {
    glm::vec2 at;
    Flock flock;
    Conditions weather;
};

struct Coast {
    static constexpr int groups = 3, neighbours = 3;
    // The final slot is for the single bird at the end of a crossing.
    std::array<std::optional<Cove>, groups + 1> coves;
    std::optional<Bird> passing;
    unsigned crossings = 0;

    explicit Coast(std::uint32_t key);
    // Keeps away from the homes of the large flocks.
    void visit(glm::vec3 eye, std::span<const glm::vec2> homes, const Ground& ground, float visibleRange = 0.f);
    void step(float dt, const Conditions& boat, std::span<const glm::vec2> homes, const Ground& ground);
    bool active() const;

private:
    std::uint32_t seed, route;
    // The survey is fixed for the whole voyage. Cache negative
    // results too, so crossing open water costs only one new strip.
    struct Square {
        std::optional<glm::ivec2> tile;
        std::optional<Shore> shore;
    };
    static constexpr int width = 5;
    std::array<Square, width * width> chart;
    glm::vec3 lastEye{1e6f};
    float wait, duration = 0, keep = 495.f;
    float pick(float lo, float hi);
    bool cross(const Conditions& boat, const Ground& ground);
};
} // namespace demo::gulls
