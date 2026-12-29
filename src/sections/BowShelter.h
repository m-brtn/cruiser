#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>

namespace demo {

// Hull and glazing in waterline metres. Z increases towards the stern.
struct BowShelter {
    float beam = 1.f, stem = 3.f, deck = .8f; // half beam, stem ahead of the origin, deck at the bow
    // Half width, sill (Y, Z), Z offset of the top from the sill, roof height and after end.
    float width = 0.f, foot = 0.f, front = 0.f, rake = 0.f, top = 0.f, aft = 0.f;
    float gate = 0.f; // half the opening of a gate in the glass that stands open
    // Optional forward sections for a fine entry. Other boats keep the rounded section.
    struct Entry {
        float waterline = 0.f, lean = 0.f, halfBeam = 0.f, flare = 0.f;
        glm::vec4 fullness{0.f}; // first two terms of the breadth correction, each linear in height
        glm::vec4 nose{0.f};     // third term, widening rate and height where the stem rounds off
        float curvature = 0.f;   // quadratic flare at the stem, fading aft
    } entry;
    // An open upper helm has a short, curved deflector. Leave the air above it clear.
    struct Deflector {
        float width = 0.f, foot = 0.f, front = 0.f, top = 0.f;
        float rake = 0.f, sweep = 0.f, aft = 0.f;
    } upper;
    // Five measured places on the starboard skin, mirrored to port.
    // Boats without measured stations use the buoyancy hull.
    using Probes = std::array<glm::vec3, 5>;
    const Probes* probes = nullptr;
};

} // namespace demo
