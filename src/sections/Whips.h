#pragma once

// The whip aerials of a boat: rods of glass fibre, held at the foot, that bend in the wind and ring when she jolts.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace demo {

// A whip is a tapered cantilever. Its own shapes and frequencies follow from its length, its thickness, the stiffness and
// the weight of its tube (Euler and Bernoulli's beam, solved by Stodola's iteration when it is built). Two shapes each way
// carry everything one can see of it. Three things bend it: its weight, the jolts of the foot, and the drag of the air on
// every piece of it, which also stops the ringing. Nothing here is tuned to look lively: at 60 knots a rod of 1.6 m
// leans back by about a hand's breadth, and a wave makes the tip tremble by a few millimetres, four to seven times a second.
struct Whip {
    using V = glm::vec3;
    using M = glm::mat4;
    struct Rod {
        V foot, tip;     // of the part that is free to bend, metres in the frame of Saltwind's pack
        float base, end; // diameters, metres
    };

    static constexpr int joints = 7, pieces = 24, modes = 2;
    static constexpr float gravity = 9.81f, air = 1.225f; // m/s2, kg/m3
    // A tube of glass fibre with a wall of 2.2 mm around the conductor. Thinner ends are solid. The wall, the conductor's
    // weight and the losses are estimates. Marine aerials of 2.4 m measure 20 to 24 mm at the foot and 6 to 11 at the tip
    // (boatingmag.com, "BoatingLAB Tests: VHF Antennas"), so these rods are of the usual thickness for their length.
    static constexpr float stiff = 35e9f, dense = 1900.f, wall = .0022f, core = .04f; // Pa, kg/m3, m, kg/m
    static constexpr float cylinder = 1.15f;                                          // drag of a round rod across the wind
    static constexpr std::array<float, modes> loss{.012f, .02f};                      // of critical damping
    static constexpr float jolt = 8 * gravity; // a crash or a jump of the boat in a script

    Rod rod{};
    V axis{0, 1, 0};
    std::array<V, 2> sides{};
    float length = 1;
    std::array<float, modes> pulse{};                           // rad/s
    std::array<std::array<float, pieces + 1>, modes> shape{};   // metres of bend for a unit of the mode, weighted to 1 kg
    std::array<std::array<float, pieces + 1>, modes> slope{};
    std::array<float, pieces + 1> weigh{};                      // kg/m
    std::array<glm::vec2, modes> at{}, speed{};                 // across the rod, both ways

    explicit Whip(const Rod& r) : rod(r) {
        length = glm::distance(r.foot, r.tip);
        axis = (r.tip - r.foot) / length;
        sides[0] = glm::normalize(glm::cross(axis, V(0, 0, 1)));
        sides[1] = glm::cross(sides[0], axis);
        solve();
    }

    float thickness(float share) const { return glm::mix(rod.base, rod.end, share); }
    float tone(int mode) const { return pulse[mode] / glm::two_pi<float>(); } // Hz

    // How far the tip has left its place, metres in the boat's frame.
    V bend(float share = 1) const {
        const float f = share * pieces;
        const int i = std::min(int(f), pieces - 1);
        glm::vec2 out(0);
        for (int m = 0; m < modes; ++m) out += at[m] * glm::mix(shape[m][i], shape[m][i + 1], f - float(i));
        return sides[0] * out.x + sides[1] * out.y;
    }

    // All in the boat's frame. load: the pull on a kilogram at the foot, m/s2. turn, spin: her rate of turn and how it
    // changes, rad/s and rad/s2. wind: the air past the foot, m/s.
    void step(V load, V turn, V spin, V wind, float dt) {
        if (!(glm::length(load) + glm::length(turn) + glm::length(spin) + glm::length(wind) < 1e6f)) return;
        if (const float pull = glm::length(load); pull > jolt) load *= jolt / pull;
        if (const float most = jolt / length, pull = glm::length(spin); pull > most) spin *= most / pull;
        for (; dt > 0; dt -= tick) advance(load, turn, spin, wind, std::min(dt, tick));
    }

    // Joints from the foot to the tip in the frame of the pack: the identity for a straight rod.
    void pose(M* out) const {
        float drop = 0; // the bent rod does not get longer
        int done = 0;
        for (int k = 0; k < joints; ++k) {
            const float s = float(k) / (joints - 1);
            const int i = k * pieces / (joints - 1);
            for (; done < i; ++done) {
                const V d = lean(done), e = lean(done + 1);
                drop += .25f * (glm::dot(d, d) + glm::dot(e, e)) * length / pieces;
            }
            const V home = rod.foot + axis * (s * length), way = glm::normalize(axis + lean(i));
            const V n = glm::cross(axis, way);
            const glm::quat turn = glm::normalize(glm::quat(1 + glm::dot(axis, way), n.x, n.y, n.z));
            out[k] = glm::translate(glm::translate(M(1), home + bend(s) - axis * drop) * glm::mat4_cast(turn), -home);
        }
    }

private:
    static constexpr float tick = 1.f / 120.f;

    V lean(int i) const {
        glm::vec2 out(0);
        for (int m = 0; m < modes; ++m) out += at[m] * slope[m][i];
        return sides[0] * out.x + sides[1] * out.y;
    }

    void solve() {
        const float ds = length / pieces;
        std::array<float, pieces + 1> hold; // N m2
        for (int i = 0; i <= pieces; ++i) {
            const float r = .5f * thickness(float(i) / pieces), hole = std::max(r - wall, 0.f);
            hold[i] = stiff * glm::quarter_pi<float>() * (r * r * r * r - hole * hole * hole * hole);
            weigh[i] = dense * glm::pi<float>() * (r * r - hole * hole) + core;
        }
        const auto share = [](int i) { return i == 0 || i == pieces ? .5f : 1.f; };
        for (int m = 0; m < modes; ++m) {
            auto& y = shape[m];
            for (int i = 0; i <= pieces; ++i) {
                const float s = float(i) / pieces;
                y[i] = m ? s * s * (s - .75f) : s * s;
            }
            for (int round = 0; round < 40; ++round) {
                // Keep out the shapes that are known, and weigh this one to a kilogram.
                for (int k = 0; k <= m; ++k) {
                    float sum = 0;
                    for (int i = 0; i <= pieces; ++i) sum += share(i) * weigh[i] * y[i] * shape[k][i] * ds;
                    const float scale = 1 / std::sqrt(std::max(sum, 1e-20f));
                    for (int i = 0; i <= pieces; ++i) y[i] = k < m ? y[i] - sum * shape[k][i] : y[i] * scale;
                }
                // The bend under its own inertia: shear and moment from the tip down, slope and shape from the foot up.
                std::array<float, pieces + 1> moment{};
                float shear = 0;
                for (int i = pieces - 1; i >= 0; --i) {
                    const float more = .5f * ds * (weigh[i] * y[i] + weigh[i + 1] * y[i + 1]);
                    moment[i] = moment[i + 1] + ds * (shear + .5f * more);
                    shear += more;
                }
                std::array<float, pieces + 1> next{};
                auto& t = slope[m];
                t[0] = 0;
                for (int i = 1; i <= pieces; ++i) {
                    t[i] = t[i - 1] + .5f * ds * (moment[i - 1] / hold[i - 1] + moment[i] / hold[i]);
                    next[i] = next[i - 1] + .5f * ds * (t[i - 1] + t[i]);
                }
                float sum = 0;
                for (int i = 0; i <= pieces; ++i) sum += share(i) * weigh[i] * y[i] * next[i] * ds;
                pulse[m] = 1 / std::sqrt(std::max(sum, 1e-12f));
                for (float& v : t) v *= pulse[m] * pulse[m];
                for (float& v : next) v *= pulse[m] * pulse[m];
                y = next;
            }
        }
    }

    void advance(V load, V turn, V spin, V wind, float dt) {
        const float ds = length / pieces;
        std::array<glm::vec2, modes> force{};
        const auto across = [&](V v) { return glm::vec2(glm::dot(v, sides[0]), glm::dot(v, sides[1])); };
        const V reach = -glm::cross(spin, axis) - glm::cross(turn, glm::cross(turn, axis)), sweep = glm::cross(turn, axis);
        const glm::vec2 pull = across(load), more = across(reach), flow = across(wind), swing = across(sweep);
        for (int i = 1; i <= pieces; ++i) {
            const float s = float(i) * ds, d = thickness(float(i) / pieces);
            glm::vec2 past = flow - s * swing;
            for (int m = 0; m < modes; ++m) past -= speed[m] * shape[m][i];
            const glm::vec2 sum =
                (weigh[i] * (pull + s * more) + .5f * air * cylinder * d * glm::length(past) * past) * (i == pieces ? .5f : 1.f) * ds;
            for (int m = 0; m < modes; ++m) force[m] += shape[m][i] * sum;
        }
        for (int m = 0; m < modes; ++m) {
            // The exact course of a damped swing under a steady pull, so that a long tick cannot blow it up.
            const float w = pulse[m], z = loss[m] * w, wd = w * std::sqrt(1 - loss[m] * loss[m]);
            const float fade = std::exp(-z * dt), c = std::cos(wd * dt), n = std::sin(wd * dt);
            const glm::vec2 rest = force[m] / (w * w), a = at[m] - rest, b = (speed[m] + z * a) / wd;
            at[m] = rest + fade * (a * c + b * n);
            speed[m] = fade * ((b * wd - z * a) * c - (a * wd + z * b) * n);
        }
        // No rod of this kind bends further than this without breaking.
        const float far = glm::length(bend()), most = .4f * length;
        if (far > most)
            for (auto& a : at) a *= most / far;
    }
};

// The pair that a boat carries, port first. tools/assets/rig_vessels.py hangs the rods of the models on these joints.
struct Whips {
    using V = glm::vec3;
    using M = glm::mat4;
    static constexpr int joints = 2 * Whip::joints;
    using Pair = std::array<Whip::Rod, 2>;

    static constexpr Pair pilot{Whip::Rod{V(-.679f, 4.938f, 2.400f), V(-.733f, 6.322f, 2.543f), .0168f, .0076f},
                                Whip::Rod{V(.679f, 4.938f, 2.400f), V(.733f, 6.322f, 2.543f), .0168f, .0076f}};
    static constexpr Pair angler{Whip::Rod{V(-.799f, 2.8462f, .9525f), V(-.979f, 4.2771f, 1.6084f), .0162f, .008f},
                                 Whip::Rod{V(.7995f, 2.8517f, .9385f), V(.9615f, 4.1267f, 1.387f), .0162f, .008f}};
    static constexpr Pair sport{Whip::Rod{V(-1.083f, 2.757f, 3.874f), V(-1.1314f, 4.3237f, 3.9478f), .0254f, .011f},
                                Whip::Rod{V(1.083f, 2.757f, 3.874f), V(1.1314f, 4.3237f, 3.9478f), .0254f, .011f}};
    static constexpr Pair squall{Whip::Rod{V(-.675f, 2.2075f, .7295f), V(-.675f, 3.7032f, 1.3338f), .0182f, .007f},
                                 Whip::Rod{V(.675f, 2.2075f, .7295f), V(.675f, 3.7032f, 1.3338f), .0182f, .007f}};

    std::array<Whip, 2> rods;
    std::optional<V> pace, turning; // of the feet at the last tick, in the world, and her rate of turn in her own frame
    double when = -1;               // the scene's clock when they last moved

    explicit Whips(const Pair& p) : rods{Whip(p[0]), Whip(p[1])} {}

    // shift: from the pack to the frame in which the body's middle stands at the origin. wind: in the world.
    void step(V velocity, V angular, const glm::mat3& axes, V shift, V wind, float dt) {
        const auto local = glm::transpose(axes);
        const V foot = shift + .5f * (rods[0].rod.foot + rods[1].rod.foot), now = velocity + glm::cross(angular, axes * foot);
        const V turn = local * angular;
        const V gain = (now - pace.value_or(now)) / dt, spin = (turn - turning.value_or(turn)) / dt;
        pace = now;
        turning = turn;
        for (auto& w : rods) {
            const V beside = w.rod.foot + shift - foot;
            w.step(local * (V(0, -Whip::gravity, 0) - gain) - glm::cross(spin, beside), turn, spin,
                   local * (wind - now) - glm::cross(turn, beside), dt);
        }
    }

    // On a boat that no physics moves, only the wind and the weight bend them.
    void rest(const glm::mat3& axes, V wind, float dt) {
        const auto local = glm::transpose(axes);
        pace.reset();
        turning.reset();
        for (auto& w : rods) w.step(local * V(0, -Whip::gravity, 0), V(0), V(0), local * wind, std::clamp(dt, 0.f, .1f));
    }

    // origin: where the drawn model stands against the pack.
    std::array<M, joints> pose(V origin = V(0)) const {
        std::array<M, joints> out;
        rods[0].pose(out.data());
        rods[1].pose(out.data() + Whip::joints);
        if (origin != V(0))
            for (auto& m : out) m = glm::translate(glm::translate(M(1), origin) * m, -origin);
        return out;
    }

    float swing() const { return std::max(glm::length(rods[0].bend()), glm::length(rods[1].bend())); }
};

} // namespace demo
