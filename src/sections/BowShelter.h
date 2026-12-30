#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>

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
    // rad that her shoulders open more than the engine's fan of water does (BowFan.h).
    float shoulder = 0.f;
    float crest = 1.f; // height of that fan over the engine's

    // The stem ahead of the origin and half her breadth, Z and height as above. Both repeat fineStem, fineBreadth and
    // bowWidth of shaders/bowwater.hlsl. Under the waterline the bottom goes in by 2.1 m for each metre down, as on a
    // deadrise of 25 degrees: an estimate.
    float stemAt(float y) const {
        if (entry.waterline > 0.f) return std::min(stem, entry.waterline + y * entry.lean);
        const float under = 1.f - std::clamp(y / deck, 0.f, 1.f);
        return stem - .75f * deck * under * under;
    }
    float breadth(float z, float y) const {
        const float below = 2.1f * std::min(y, 0.f);
        if (entry.waterline > 0.f) {
            const float h = std::clamp(y, 0.f, 1.5f), run = std::max(stemAt(y), .1f);
            const float t = std::clamp(1.f + z / run, 0.f, 1.f), v = 1.f - t;
            const auto& f = entry.fullness;
            const float section = (f.x + f.y * h) + entry.curvature * h * h * v +
                                  t * ((f.z + f.w * h) + t * (entry.nose.x + entry.nose.y * h));
            const float half = std::min(beam, std::max(0.f, entry.halfBeam + entry.flare * h + below));
            const float dz = t * run, blend = std::clamp(1.f - dz / std::max(.01f, 1.4f * h - .5f), 0.f, 1.f);
            const float tip = entry.nose.z * std::max(0.f, h - entry.nose.w) *
                              std::sqrt(std::clamp(dz / .04f, 0.f, 1.f)) * blend * blend;
            return half * t * (2.f - t + v * v * section) + tip;
        }
        const float s = std::clamp((z + stemAt(y)) / (.75f * stem), 0.f, 1.f);
        const float flare = .72f + .28f * std::clamp(2.f * y / deck, 0.f, 1.f);
        return std::max(beam * flare * std::sqrt(s * (2.f - s)) + below, 0.f);
    }
};

} // namespace demo
