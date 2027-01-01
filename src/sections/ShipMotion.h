#pragma once

// How a large ship stirs in the sea at her place. Heave, pitch and roll are three damped oscillators with the periods of a hull of her
// size. What drives them is the sea averaged over her length and her beam, so waves shorter than she is cancel under her: the swell
// that rocks a catamaran of 24 m hardly moves a liner of 290 m. Knows neither the renderer nor the section.
//
// Roll: 2 C B / sqrt(GM) with C = .373 + .023 B/d - .043 L/100, International Code on Intact Stability 2008, part A, 2.3.4.
// Heave: the mass of the ship and of the water that moves with her on the stiffness of her waterplane. The added mass of a section is that
// of half a circle on her beam, pi/8 rho B^2 (strip theory), for each hull of a catamaran on its own. Pitch takes some .95 of it. Damping,
// block coefficients and the metacentric height of a ship without one are estimates. Alongside, the friction of the fenders and the stretch
// of the lines take way from her roll: some .3 of the weight that leans on a fender at half her beam is as much as two to four degrees of
// her own stability (estimate for the ferries). A ship that lies fast therefore hardly swings up in waves of her own period.
#include "ShipPlan.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace demo::bay {

struct ShipMotion {
    glm::vec3 period{10, 6, 6};           // s, of roll, pitch and heave
    glm::vec3 damping{.08f, .35f, .38f};  // of the critical one
    static constexpr glm::vec3 held{.22f, .08f, .08f}; // and what comes to it alongside
    float length = 60, beam = 12;
    int along = 5;                        // stations from bow to stern

    glm::vec3 at{0}, rate{0}; // roll to starboard and the bow up, rad, and heave, m
    glm::vec3 pull{0};        // what the sea asks for now

    static ShipMotion of(const ShipPlan::Hull& h) {
        ShipMotion m;
        m.length = h.length, m.beam = h.beam;
        m.along = std::clamp(int(std::lround(h.length / 8.f)), 3, 9);
        const auto shape = shapeOf(h.kind);
        m.damping.x = shape.roll;
        const float gm = h.gm > 0 ? h.gm : shape.gm * h.beam;
        const float block = h.mass > 0 ? std::clamp(h.mass / (1.025f * h.length * h.beam * h.draught), .2f, .95f) : shape.block;
        // The waterplane fills more of its box than the hull does of hers.
        const float plane = std::min(.95f, block + .15f * float(shape.hulls) * shape.width);
        const float c = .373f + .023f * h.beam / h.draught - .043f * h.length / 100.f;
        const float added = glm::pi<float>() / 8.f * .8f * h.beam * float(shape.hulls) * shape.width * shape.width;
        const float heave = glm::two_pi<float>() * std::sqrt((block * h.draught + added) / (plane * 9.81f));
        const glm::vec3 worked{2.f * c * h.beam / std::sqrt(gm), .95f * heave, heave};
        for (int k = 0; k < 3; ++k) m.period[k] = h.periods[k] > 0 ? h.periods[k] : worked[k];
        return m;
    }

    // What the sea asks of her: the mean level under her and the mean slopes along and across. level(ahead, starboard) is the height of the
    // sea over the mean one, metres from her middle.
    template <class Sea> void feel(Sea&& level) {
        float area = 0, mean = 0, lift = 0, lever = 0, heel = 0, width = 0;
        for (int i = 0; i < along; ++i) {
            const float s = along > 1 ? 2.f * float(i) / float(along - 1) - 1.f : 0.f;
            const float w = 1.f - .7f * s * s * s * s; // she narrows at the ends
            const float x = .47f * length * s, y = .40f * beam * w;
            const float port = level(x, -y), keel = level(x, 0.f), starboard = level(x, y);
            const float h = (port + starboard + keel) / 3.f;
            area += w, mean += w * h;
            lift += w * x * h, lever += w * x * x;
            heel += w * y * (port - starboard), width += 2.f * w * y * y;
        }
        pull = {heel / width, lift / lever, mean / area};
    }

    // The exact answer of an oscillator to a pull that holds for dt, so a long frame cannot blow it up. fast: she lies against fenders.
    void step(float dt, bool fast = false) {
        if (dt <= 0) return;
        for (int k = 0; k < 3; ++k) {
            const float w = glm::two_pi<float>() / period[k], z = std::min(.9f, damping[k] + (fast ? held[k] : 0.f)), d = w * std::sqrt(1.f - z * z);
            const float off = at[k] - pull[k], b = (rate[k] + z * w * off) / d;
            const float fade = std::exp(-z * w * dt), c = std::cos(d * dt), s = std::sin(d * dt);
            at[k] = pull[k] + fade * (off * c + b * s);
            rate[k] = fade * (rate[k] * c - (z * rate[k] + w * off) * w / d * s);
        }
    }
    void settle() { at = pull, rate = glm::vec3(0); }

    // Her frame in the world. place: of her middle on the map, yaw: the bow to -z at 0, anticlockwise from above.
    glm::mat4 pose(glm::vec2 place, float yaw, float sea) const {
        const glm::vec3 forward(-std::sin(yaw), 0, -std::cos(yaw)), right(std::cos(yaw), 0, -std::sin(yaw));
        const auto up = glm::normalize(glm::vec3(0, 1, 0) - forward * at.y + right * at.x);
        const auto ahead = glm::normalize(forward - up * glm::dot(forward, up));
        return {glm::vec4(glm::cross(ahead, up), 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(place.x, sea + at.z, place.y, 1)};
    }

    // The most that a point of her has moved since a pose, in metres.
    float moved(const glm::mat4& from, const glm::mat4& to, float top) const {
        const auto shift = glm::length(glm::vec3(to[3] - from[3]));
        const auto turn = glm::max(glm::length(to[2] - from[2]) * .5f * length, glm::length(to[1] - from[1]) * std::max(top, .5f * beam));
        return shift + turn;
    }

    // The angle in radians that lays the far end of a plate down at a height: the bow ramp of a craft that stirs at a landing. hinge: across
    // her, in her frame. reach: of the plate ahead of it.
    static float lay(const glm::mat4& pose, glm::vec3 hinge, float reach, float height) {
        const float up = reach * pose[1].y, ahead = -reach * pose[2].y; // the height that its end gains standing up, and lying ahead
        const float wanted = height - (pose * glm::vec4(hinge, 1)).y;
        return std::asin(glm::clamp(wanted / std::hypot(up, ahead), -1.f, 1.f)) - std::atan2(ahead, up);
    }

private:
    struct Shape {
        std::string_view kind;
        float block, gm; // of the box around the hull, and the metacentric height over the beam
        float roll;      // its damping: bilge keels give a ship some .08, hard chines and a skeg a small craft twice that, two hulls far more
        int hulls = 1;
        float width = 1; // of one hull, over the whole beam
    };
    static Shape shapeOf(std::string_view kind) {
        constexpr Shape shapes[]{{"feeder", .66f, .045f, .08f}, {"coaster", .72f, .07f, .09f}, {"liner", .62f, .065f, .10f}, // she has fins as well
                                 {"ferry", .60f, .16f, .09f}, {"tug", .52f, .14f, .14f}, {"pilot", .42f, .24f, .2f}, {"barge", .90f, .55f, .2f},
                                 {"landing-craft", .72f, .38f, .18f}, {"fishing-boat", .45f, .18f, .16f}, {"catamaran", .36f, .9f, .35f, 2, .3f}};
        for (const auto& s : shapes)
            if (s.kind == kind) return s;
        return {kind, .5f, .2f, .15f};
    }
};
} // namespace demo::bay
