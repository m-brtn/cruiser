#pragma once

// The folding top on the Jet 190's wake tower: how its bows, props and cloth move.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// Saltwind has the same formulas and constants in Library/bimini_motion.py, and its jet_check.py measures the
// clearances with them. Points are (forward, up) in metres in the side view of the boat, up from the design water
// plane. Angles run from forward to up. The model stands with its top set up.
struct BiminiTop {
    using V = glm::vec3;
    using P = glm::vec2;
    using M = glm::mat4;
    // The straps come off, the front bow meets its stop, the props lock, they are let go, the straps close.
    enum class Touch { None, Free, Reach, Taut, Loose, Stowed };

    static constexpr float time = 7.f;     // s from stowed to set up
    static constexpr float gather = .45f;  // s to turn round on the way
    static constexpr float reached = .70f; // share at which the front bow stands
    static constexpr int rows = 49, ridge = 24;
    static constexpr P mainPin{-.7365f, 1.2512f}, frontPin{-.15f, 1.5434f}, propPin{-.6948f, 1.6160f};
    static constexpr P furled{-.895f, 2.025f};                         // main crown under the arch
    static constexpr float nest = .072f, jaw = .25f, eye = .60f;       // m from the roll, along the bows
    static constexpr float aft = -1.220f, fore = 1.985f, top = 2.020f; // crowns, set up
    static constexpr float tube = .0125f, clothHalf = .0015f;          // m, radius of the bows and half the cloth
    static constexpr float roll = .0495f, hem = .0175f;                // m, radius around the main crown

    bool open = false; // the crew's wish
    float share = 0;   // of the way
    float rate = 0;    // shares per second

    bool moving() const { return open ? share < 1 : share > 0; }

    // Puts the top somewhere along its way at once, at rest.
    void place(float at) {
        share = glm::clamp(at, 0.f, 1.f);
        open = share > .5f;
        rate = 0;
    }

    // A new wish on the way takes the top from where it is.
    Touch advance(float dt) {
        if (!moving()) {
            rate = 0;
            return Touch::None;
        }
        const float before = share, goal = (open ? 1.f : -1.f) / time;
        // The formulas ease both ends by themselves. Only a change of mind on the way needs a turn.
        if (share == 0 || share == 1) rate = goal;
        rate += glm::clamp(goal - rate, -2 * dt / (time * gather), 2 * dt / (time * gather));
        share = glm::clamp(share + rate * dt, 0.f, 1.f);
        if (before == 0 && share > 0) return Touch::Free;
        if (before == 1 && share < 1) return Touch::Loose;
        if (!moving()) {
            rate = 0;
            return open ? Touch::Taut : Touch::Stowed;
        }
        return before < reached && share >= reached ? Touch::Reach : Touch::None;
    }

    struct Row {
        P at{};
        float angle = 0;
    };
    struct Shape {
        P main{}, front{}, mid{}, jawPin{}, eyePin{}; // crowns and the two pins that ride on the bows
        float mainAngle = 0, frontAngle = 0, midAngle = 0;
        float radius = 0, out = 0; // m, of the roll and of cloth off it
        std::array<Row, rows> cloth{};
    };
    // The palette of the canvas: a joint for every row and the last one for the roll.
    using Palette = std::array<M, rows + 1>;
    struct Pose {
        M main, middle, front, sleeve, rod;
        Palette cloth;
    };

    // `lift` bellies the cloth upward, as the air does under way (1/m).
    static Shape shape(float share, float lift = 0) {
        const auto& f = frame();
        Shape s = bows(f, share);
        float radius = roll;
        Run run;
        float chord = 0, out = f.length;
        for (int i = 0; i < 4; ++i) {
            run = lay(s, share, radius);
            float extra = 0;
            measure(run, chord, extra);
            if (chord + extra > f.length) {
                // All of it is out. The main bow pulls the rest of the sag flat.
                const float left = std::max(0.f, f.length - chord);
                if (extra > 0) run.sag *= std::sqrt(left / extra);
                extra = left;
            }
            out = std::min(f.length, std::max(f.stowed, chord + extra));
            radius = std::sqrt(roll * roll - (roll * roll - hem * hem) * (out - f.stowed) / (f.length - f.stowed));
        }
        s.radius = radius;
        s.out = out;
        const float skin = radius + clothHalf * (1 - 2 * std::max(side(share), 0.f));
        const float sag = run.sag - lift;
        const int spans = run.count - 1;
        std::array<float, 2> turn{}, length{};
        for (int k = 0; k < spans; ++k) {
            turn[k] = bearing(run.at[k + 1], run.at[k]);
            length[k] = glm::distance(run.at[k + 1], run.at[k]);
        }
        const float crest = .5f * (turn[0] - 4 * sag * length[0] + turn[spans - 1] + 4 * sag * length[spans - 1]);
        for (int i = 0; i < rows; ++i) {
            const float at = f.stations[i];
            if (at > out + 1e-6f) {
                // Still on the roll. It sinks under the skin of the roll within a hand's width.
                const float t = run.leave - (at - out) / radius;
                s.cloth[i] = {ray(s.main, glm::mix(skin, radius * .72f, ease((at - out) / .08f)), t),
                              t + glm::half_pi<float>()};
                continue;
            }
            const float along = at * chord / out;
            const int k = spans > 1 && along > length[0] ? 1 : 0;
            const float d = length[k], t = std::min(1.f, (along - (k ? length[0] : 0.f)) / d);
            const float drop = 4 * sag * d * d * t * (1 - t);
            float angle = turn[k] + 4 * sag * d * (1 - 2 * t);
            // Turn over the middle bow within one row to either side.
            const float near = (k ? t : 1 - t) * d * rows / f.length;
            if (spans > 1 && near < 1) angle = glm::mix(crest, angle, near);
            s.cloth[i] = {glm::mix(run.at[k], run.at[k + 1], t) + drop * P(std::sin(turn[k]), -std::cos(turn[k])),
                          angle};
        }
        return s;
    }

    // Matrices in the boat's frame that take the members from the way they are modelled.
    static Pose pose(float share, float lift = 0) {
        static const Shape rest = shape(1);
        const Shape now = shape(share, lift);
        const float prop = bearing(propPin, now.eyePin) - bearing(propPin, rest.eyePin);
        Pose p{.main = swing(mainPin, mainPin, now.mainAngle - rest.mainAngle),
               .middle = swing(rest.jawPin, now.jawPin, now.midAngle - rest.midAngle),
               .front = swing(frontPin, frontPin, now.frontAngle - rest.frontAngle),
               .sleeve = swing(propPin, propPin, prop),
               .rod = swing(rest.eyePin, now.eyePin, prop),
               .cloth = {}};
        for (int i = 0; i < rows; ++i)
            p.cloth[i] = swing(rest.cloth[i].at, now.cloth[i].at, now.cloth[i].angle - rest.cloth[i].angle);
        p.cloth[rows] = swing(rest.main, now.main, now.mainAngle - rest.mainAngle, now.radius / hem);
        return p;
    }

    // The air under the cloth at a speed through it (m/s), with a slow tremble. It takes hold once the cloth is taut:
    // on the way up the lamp and the arch leave no room above it. Everything repeats after `tremble` seconds.
    static constexpr float tremble = 10 * glm::pi<float>();
    static float lift(float share, float speed, float seconds) {
        const float q = std::min(speed * speed / 380.f, 1.6f) * ease((share - .86f) / .14f);
        return q * (.022f + .0045f * std::sin(9.4f * seconds) + .003f * std::sin(23.f * seconds + 1.3f));
    }

private:
    struct Run {
        std::array<P, 3> at{}; // front hem, the middle bow if the cloth is over it, the roll
        int count = 2;
        float sag = 0, leave = 0;
    };
    // What follows from the constants: lengths and swings of the main, front and middle bows, and the cut of the cloth.
    struct Rig {
        std::array<float, 3> bow{}, down{}, up{};
        float length = 0, stowed = 0; // m of cloth, all of it and what shows beside the full roll
        std::array<float, rows> stations{};
    };

    static float ease(float t) {
        t = glm::clamp(t, 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }
    static P ray(P p, float r, float a) { return p + r * P(std::cos(a), std::sin(a)); }
    static float bearing(P from, P to) { return std::atan2(to.y - from.y, to.x - from.x); }

    // Turns a part about a pin across the boat while the pin travels.
    static M swing(P from, P to, float angle, float stretch = 1) {
        M m = glm::translate(M(1), V(0, to.y, -to.x));
        m = glm::rotate(m, angle, V(1, 0, 0));
        if (stretch != 1) m = glm::scale(m, V(1, stretch, stretch));
        return glm::translate(m, V(0, -from.y, from.x));
    }

    // The front bow leads, the main one swings aft under the arch and tightens the cloth last.
    static Shape bows(const Rig& rig, float share) {
        const float reach = ease(share / reached);
        const float haul = .94f * ease((share - .42f) / .44f) + .06f * ease((share - .86f) / .14f);
        Shape s;
        s.mainAngle = glm::mix(rig.down[0], rig.up[0], haul);
        s.frontAngle = glm::mix(rig.down[1], rig.up[1], reach);
        s.midAngle = glm::mix(rig.down[2], rig.up[2], reach);
        s.jawPin = ray(frontPin, jaw, s.frontAngle);
        s.eyePin = ray(mainPin, eye, s.mainAngle);
        s.main = ray(mainPin, rig.bow[0], s.mainAngle);
        s.front = ray(frontPin, rig.bow[1], s.frontAngle);
        s.mid = ray(s.jawPin, rig.bow[2], s.midAngle);
        return s;
    }

    // The cloth pays out from under the roll (1), clear of the lamp. Set up it lies on top of the main bow (-1).
    static float side(float share) { return 1 - 2 * ease((share - .84f) / .13f); }
    // 1 while the cloth hangs between the bows. The last of the main bow's swing pulls it flat.
    static float loose(float share) { return ease(share / .25f) * (1 - ease((share - .86f) / .14f)); }

    // The cloth from the front hem to the roll. A run of length d hangs d*d*sag below its chord in the middle. One sag
    // serves both runs, so nothing jumps when the middle bow meets the cloth.
    static Run lay(const Shape& s, float share, float radius) {
        const float over = side(share), slack = loose(share);
        const float skin = radius + clothHalf * (1 - 2 * std::max(over, 0.f));
        const float stand = tube + clothHalf + .0015f + .005f * slack;
        float a = bearing(s.main, s.front);
        const P head = s.front + (hem + clothHalf) * P(-std::sin(a), std::cos(a));
        Run run;
        run.at = {head, s.main};
        for (int i = 0; i < 5; ++i) {
            // Tangent to the roll at the slope that the cloth has there.
            const P next = run.at[run.count - 2], last = run.at[run.count - 1];
            run.leave = bearing(last, next) - 4 * run.sag * glm::distance(last, next) - over * glm::half_pi<float>();
            const P tail = ray(s.main, skin, run.leave);
            a = bearing(tail, head);
            const float d = glm::distance(tail, head);
            const P along(std::cos(a), std::sin(a)), up(-along.y, along.x);
            run.sag = std::sqrt(.375f * .010f * slack) / d;
            const P crest = s.mid + stand * up - tail;
            const float t = glm::dot(crest, along) / d;
            if (t > 0 && t < 1) {
                const float rise = std::max(glm::dot(crest, up), -4 * run.sag * d * d * t * (1 - t));
                run.at = {head, tail + t * d * along + rise * up, tail};
                run.count = 3;
            } else {
                run.at = {head, tail};
                run.count = 2;
            }
        }
        return run;
    }
    static void measure(const Run& run, float& chord, float& extra) {
        chord = extra = 0;
        for (int k = 0; k + 1 < run.count; ++k) {
            const float d = glm::distance(run.at[k], run.at[k + 1]);
            chord += d;
            extra += d * d * d * run.sag * run.sag * (8.f / 3);
        }
    }

    static const Rig& frame() {
        static const Rig rig = [] {
            Rig r;
            const auto stow = [&](int i, P pin, P crown) {
                r.down[i] = bearing(pin, crown);
                r.bow[i] = glm::distance(pin, crown);
            };
            stow(0, mainPin, furled);
            r.up[0] = glm::pi<float>() - std::acos((mainPin.x - aft) / r.bow[0]);
            stow(1, frontPin, ray(furled, nest, glm::radians(10.f)));
            r.up[1] = std::asin((fore - frontPin.y) / r.bow[1]);
            stow(2, ray(frontPin, jaw, r.down[1]), ray(furled, nest, glm::radians(-40.f)));
            r.up[2] = glm::pi<float>() - std::asin((top - frontPin.y - jaw * std::sin(r.up[1])) / r.bow[2]);

            float extra = 0;
            const Run flat = lay(bows(r, 1), 1, hem);
            measure(flat, r.length, extra);
            const float front = glm::distance(flat.at[0], flat.at[1]);
            for (int i = 0; i < rows; ++i)
                r.stations[i] =
                    i < ridge ? front * i / ridge : glm::mix(front, r.length, float(i - ridge) / (rows - 1 - ridge));
            measure(lay(bows(r, 0), 0, roll), r.stowed, extra);
            return r;
        }();
        return rig;
    }
};

} // namespace demo
