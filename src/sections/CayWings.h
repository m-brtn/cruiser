#pragma once

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace demo {

// One damped bending mode per half-wing. The published pose is the unloaded
// shape on the floats. Distances are in metres, port (+X) first.
struct CayWings {
    glm::vec2 tip{0}, rate{0};
    glm::vec2 loaded{0}, loadRate{0}; // lift alone, used for condensation
    glm::vec2 meanBend{0};
    static constexpr float root = 3.f, reach = 2.43f;

    void step(float dt, float load, float difference, glm::vec2 gust = {}) {
        // Estimates for a light, strut-braced wing. The spring follows signed
        // normal load, with a soft limit on the travel in aerobatics.
        constexpr float travel = .108f;
        const auto bend = [](float g) { return travel * std::tanh(g / 3.f); };
        const glm::vec2 target{bend(load + difference), bend(load - difference)};
        constexpr float decay = 11.f, frequency = 26.f; // per second, radians/s
        const float envelope = std::exp(-decay * dt);

        // The unsupported tips feel each gust before the whole aircraft responds.
        // Emphasise only quick changes. A loaded panel has less travel to spare.
        const auto local = target + .05f * gust;
        meanBend += (local - meanBend) * (1.f - envelope);
        const auto shake = .065f * (1.f - glm::abs(target) / travel) * glm::tanh((local - meanBend) / .045f);

        // Exact damped spring over this step, at constant load.
        const float c = envelope * std::cos(frequency * dt), s = envelope * std::sin(frequency * dt) / frequency;
        const auto follow = [&](glm::vec2& position, glm::vec2& velocity, glm::vec2 goal) {
            const auto offset = position - goal;
            position = goal + (c + decay * s) * offset + s * velocity;
            velocity = (c - decay * s) * velocity - (frequency * frequency + decay * decay) * s * offset;
        };
        follow(loaded, loadRate, target);
        follow(tip, rate, target + shake);
    }

    // At the end of the lift strut's fairing the skin leaves the fixed
    // section tangentially. The two rotations and identity, blended with
    // the weights in rig_cay.py, give quadratic rise and increasing slope.
    glm::mat4 bend(int i, float fraction) const {
        const float side = i == 0 ? 1.f : -1.f;
        const glm::vec3 pivot{side * (root + .5f * fraction * reach), 2.416f, 0};
        const float angle = side * (1.f + fraction) * .5f * std::asin(2.f * tip[i] / reach);
        const auto turn = glm::rotate(glm::translate(glm::mat4(1), pivot), angle, {0, 0, 1});
        return glm::translate(turn, -pivot);
    }
    glm::mat4 middle(int i) const { return bend(i, 0); }
    glm::mat4 outer(int i) const { return bend(i, 1); }
    // Carry a fixture or a contact point with the same skin as the mesh.
    glm::mat4 transform(float x) const {
        const int i = x > 0 ? 0 : 1;
        const float t = std::clamp((std::abs(x) - root) / reach, 0.f, 1.f);
        return glm::mat4((1.f - t) * (1.f - t)) + middle(i) * (2.f * t * (1.f - t)) + outer(i) * (t * t);
    }
};

} // namespace demo
