#pragma once

// The water that a hull under way turns aside at her shoulders: two of the engine's fans, each on its own side of her.
//
// quench::render::BowSpray sets both roots at a fixed distance from the middle line, where a hull that runs level cuts
// the water. A bow that goes into a wave is cut higher up and farther forward, and there her flare makes her much
// wider: on Gale 38 the fans then stood up to 0.77 m inside her and came out through the belting and the side deck. So
// each side has a fan of its own here. It keeps the place and the strength that the engine gives it on the plane, goes
// forward along her raked stem as the bow goes under, and moves out until its foot lies outside the hull where the sea
// stands on her side at this moment (BowShelter::breadth, from the models).
#include "BowShelter.h"

#include <quench/render/BowSpray.h>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>

namespace demo {

class BowFan {
public:
    using Scene = quench::render::Scene;
    using Input = quench::render::BowSprayInput;
    using Profile = quench::render::BowSprayProfile;
    using Height = std::function<float(glm::vec2)>;

    // `fitted` false: one pair as the engine has it, for the small boats of a chart.
    quench::Result<void> create(Scene& scene, quench::render::SurfaceId surface, std::uint32_t budget, bool fitted) {
        m_fitted = fitted;
        for (std::size_t i = 0; i < (fitted ? 2u : 1u); ++i)
            if (auto r = m_sides[i].create(scene, surface, budget); !r) return r;
        return {};
    }
    void reset(Scene& scene) {
        for (std::size_t i = 0; i < used(); ++i) m_sides[i].reset(scene);
    }
    void finishFrame(Scene& scene, bool submerged) {
        for (std::size_t i = 0; i < used(); ++i) m_sides[i].finishFrame(scene, submerged);
    }
    int sheets() const {
        int all = 0;
        for (std::size_t i = 0; i < used(); ++i) all += m_sides[i].sheets();
        return all;
    }
    std::uint32_t drops(const Scene& scene) const {
        std::uint32_t all = 0;
        for (std::size_t i = 0; i < used(); ++i) all += m_sides[i].drops(scene);
        return all;
    }
    // m that the foot of a side stands farther out than on a hull with upright sides.
    float moved(int side) const { return m_moved[std::size_t(side)]; }

    // 0..1: how far the sea has fallen away from her side `age` s after a blow at `speed` m/s. Such a blow drives it
    // down (SlamBurst::splash), and as a wave of some 5 m it is back in a good second. The fan has nothing to come
    // off for that long. It hung over the pit as a white bar. The times are an estimate that suits the pictures.
    static float pit(float age, float speed) {
        return glm::smoothstep(1.7f, 2.2f, speed) * glm::smoothstep(.08f, .24f, age) *
               (1.f - glm::smoothstep(.80f, 1.25f, age));
    }

    // `deck` is the pose of the waterline frame that `shape` was measured in. `input.hull` may be shifted along it.
    // `pits`: of the port and the starboard side.
    glm::vec2 update(Scene& scene, const Input& input, const glm::mat4& deck, const BowShelter& shape, glm::vec2 pits,
                     const Height& height) {
        m_moved = {};
        const glm::vec2 forward(-input.hull[2].x, -input.hull[2].z);
        if (!m_fitted || !input.enabled || glm::dot(forward, forward) < 1e-6f) {
            glm::vec2 loads(1.f);
            for (std::size_t i = 0; i < used(); ++i) loads = m_sides[i].update(scene, input, height);
            return loads;
        }
        const auto heading = glm::normalize(forward);
        const glm::vec2 right(-heading.y, heading.x);
        const auto toHull = glm::inverse(deck);
        const Form form = formOf(input.profile);
        glm::vec2 loads(0.f);
        for (std::size_t i = 0; i < 2; ++i) {
            const float side = i ? 1.f : -1.f;
            // How deep she is at her chine, as the engine takes it.
            const glm::vec3 chine(input.hull *
                                  glm::vec4(side * form.probe.x * input.scale.x, 0, -form.probe.y * input.scale.z, 1));
            const float rise = (height({chine.x, chine.z}) - chine.y) / input.scale.y;
            const Foot foot = place(input, form, toHull, deck, shape, height, heading, right, side, rise);
            m_moved[i] = foot.moved;

            // A level hull that puts the engine's root there. It asks for the sea at both chines first: this one
            // answers with the depth above, the other stands dry.
            const auto ahead = turned(heading, side * shape.shoulder);
            const auto out = side * glm::vec2(-ahead.y, ahead.x);
            const auto root = engineRoot(input.profile, rise);
            const auto origin = foot.at - ahead * (root.y * input.scale.z) - out * (root.x * input.scale.x);
            const float level = input.hull[3].y;
            Input own = input;
            own.scale.y *= shape.crest;
            own.speed = glm::mix(input.speed, std::min(input.speed, form.speeds.x), pits[int(i)]);
            own.hull = glm::mat4(glm::vec4(-ahead.y, 0, ahead.x, 0), glm::vec4(0, 1, 0, 0),
                                 glm::vec4(-ahead.x, 0, -ahead.y, 0), glm::vec4(origin.x, level, origin.y, 1));
            const auto fore = origin + ahead * (form.probe.y * input.scale.z);
            const auto mine = fore + out * (form.probe.x * input.scale.x);
            const auto other = fore - out * (form.probe.x * input.scale.x);
            const auto same = [](glm::vec2 a, glm::vec2 b) {
                return std::abs(a.x - b.x) + std::abs(a.y - b.y) < .004f;
            };
            loads[int(i)] = m_sides[i].update(scene, own, [&](glm::vec2 p) {
                if (same(p, mine)) return level + rise * own.scale.y;
                if (same(p, other)) return level - 100.f;
                return height(p);
            })[int(i)];
        }
        return loads;
    }

private:
    // Of BowSpray.cpp: the chine probe, the size of the sheet, the speeds it grows between and its flare.
    struct Form {
        glm::vec2 probe, size, speeds;
        float flare;
    };
    static Form formOf(Profile profile) {
        switch (profile) {
        case Profile::Runabout: return {{.84f, 2.1f}, {.63f, .58f}, {1.6f, 7.f}, 0.f};
        case Profile::Displacement: return {{2.2f, 15.f}, {1.30f, 1.75f}, {1.3f, 6.8f}, .10f};
        default: return {{1.35f, 3.85f}, {1.f, 1.f}, {1.8f, 8.6f}, 0.f};
        }
    }
    static glm::vec2 engineRoot(Profile profile, float rise) {
        if (profile == Profile::Runabout) {
            const float t = std::clamp(-rise / .32f, 0.f, 1.f);
            return {.63f - .12f * t, 2.f - .88f * t};
        }
        const float retreat = std::clamp(-rise * 1.75f, -.45f, 1.3f);
        if (profile == Profile::Displacement) return {1.8f + .35f * retreat, 16.f - retreat};
        return {.94f + .25f * retreat, 4.48f - retreat};
    }
    static glm::vec2 turned(glm::vec2 v, float angle) {
        const float c = std::cos(angle), s = std::sin(angle);
        return {c * v.x + s * v.y, c * v.y - s * v.x};
    }

    struct Foot {
        glm::vec2 at{0.f};
        float moved = 0.f; // m, outwards
    };
    static Foot place(const Input& input, const Form& form, const glm::mat4& toHull, const glm::mat4& deck,
                      const BowShelter& shape, const Height& height, glm::vec2 heading, glm::vec2 right, float side,
                      float rise) {
        // A dry chine: the engine's own place. Deeper than her design waterline she is cut along the rake of the stem.
        const auto root = engineRoot(input.profile, std::min(rise, 0.f));
        const glm::vec3 stem(deck * glm::vec4(0, 0, -shape.stemAt(0.f), 1));
        const float bow = std::max(height({stem.x, stem.z}) - stem.y, 0.f);
        const glm::vec2 straight = side * right;
        glm::vec2 at = glm::vec2(input.hull[3].x, input.hull[3].z) +
                       heading * (root.y * input.scale.z + shape.stemAt(bow) - shape.stemAt(0.f)) +
                       straight * (root.x * input.scale.x);
        const auto ahead = turned(heading, side * shape.shoulder);
        const auto out = side * glm::vec2(-ahead.y, ahead.x);
        const float run = glm::smoothstep(form.speeds.x, form.speeds.y, input.speed);
        const float length = 3.65f * form.size.y * input.scale.z * (.57f + .48f * run);
        // The lower edge of the sheet runs away from her as it goes aft, on a slow boat less.
        const float opens = .52f * form.size.x * input.scale.x * (.49f + .96f * run) +
                            length * form.flare * input.scale.x / input.scale.z;
        float moved = 0.f;
        for (int pass = 0; pass < 2; ++pass) {
            float inside = 0.f;
            for (const float v : {.08f, .2f, .35f, .5f, .65f}) {
                const auto p = at - ahead * (length * v) + out * (opens * v);
                const glm::vec3 local(toHull * glm::vec4(p.x, height(p), p.y, 1));
                inside = std::max(inside, shape.breadth(local.z, local.y) - side * local.x);
            }
            at += straight * inside;
            moved += inside;
        }
        return {at, moved};
    }

    std::size_t used() const { return m_fitted ? 2 : 1; }

    std::array<quench::render::BowSpray, 2> m_sides{};
    std::array<float, 2> m_moved{};
    bool m_fitted = false;
};

} // namespace demo
