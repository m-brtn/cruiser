#pragma once

#include "HullWind.h"

#include <quench/physics/BoatDynamics.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo {

// A boat that has been left at anchor. Only the player's boat has a body, so this one moves in the plane of the water by
// herself: she drifts, turns and is held by the bow. The water resists her as it does under way (BoatDynamics), and the
// wind on her is the same too (HullWind). Heave, pitch and roll come from the waves where she is drawn.
//
// An estimate is the give of a rode that is not drawn. hull_wind_left compares her with the full model of the Squall 33.
struct AtAnchor {
    using V2 = glm::vec2;
    using V3 = glm::vec3;

    quench::BoatDynamics hull;
    HullWind wind{};
    glm::vec2 size{}; // beam and length at the waterline, m
    float centre = 0; // of her body over the waterline, m
    V2 at{};          // x and z
    float yaw = 0;    // rad, the bow to -z at 0, anticlockwise from above
    V2 way{};         // m/s
    float spin = 0;   // rad/s
    V2 anchor{};      // of a boat without ground tackle of her own
    float rode = 0;   // m from there to her bow when it is taut. 0: her own chain holds her

    V2 ahead() const { return {-std::sin(yaw), -std::cos(yaw)}; }
    V2 starboard() const { return {std::cos(yaw), -std::sin(yaw)}; }
    V2 bow() const { return at + .5f * size.y * ahead(); }
    // The speed of a place on her, `arm` from her origin.
    V2 speed(V2 arm) const { return way + spin * V2(arm.y, -arm.x); }

    // The rode takes the strain softly, as the chain of a real one lifts off the bed.
    V2 strain() const {
        if (rode <= 0) return {};
        const V2 line = anchor - bow();
        const float far = glm::length(line), taut = far - .8f * rode;
        if (taut <= 0) return {};
        const V2 to = line / far;
        const float opens = -glm::dot(speed(bow() - at), to);
        return to * std::max(0.f, hull.mass * (.2f * taut + .3f * opens));
    }

    // pull: what holds her, a force at `arm` from her origin. tenMetresUp: the wind there. current: of the water.
    void step(float dt, V3 tenMetresUp, V2 pull, V2 arm, V3 current) {
        const quench::BoatDynamics::Motion body{
            {0, centre, 0}, glm::angleAxis(yaw, V3(0, 1, 0)), {way.x, 0, way.y}, {0, spin, 0}};
        const auto flat = [current](V3) { return quench::Buoyancy::Water{.velocity = current}; };
        const auto water = hull.step(dt, body, {}, V3(0), flat);
        const auto blows = wind.push(tenMetresUp, body.velocity, body.rotation, centre);
        const V3 force = water.force + blows.force + V3(pull.x, 0, pull.y);
        const float torque = water.torque.y + blows.torque.y + arm.y * pull.x - arm.x * pull.y;
        way += dt / hull.mass * V2(force.x, force.z);
        spin += dt * torque * 12.f / (hull.mass * glm::dot(size, size));
        at += dt * way;
        yaw = std::remainder(yaw + dt * spin, glm::two_pi<float>());
    }
    void step(float dt, V3 tenMetresUp, V3 current) { step(dt, tenMetresUp, strain(), bow() - at, current); }

    // How far she may reach from her anchor in each direction: to the shallows, a quay or a rock.
    struct Room {
        static constexpr int ways = 48;
        V2 from{};
        std::array<float, ways> free{};
        static V2 way(int i) {
            const float a = glm::two_pi<float>() * float(i) / ways;
            return {std::cos(a), std::sin(a)};
        }
        bool holds(V2 p) const {
            const V2 d = p - from;
            const float a = std::atan2(d.y, d.x) / glm::two_pi<float>() * ways + 2.f * ways;
            const int low = int(a) % ways;
            return glm::length(d) < std::min(free[low], free[(low + 1) % ways]);
        }
        // Free for `reach` metres within 50 degrees of where the wind drives her.
        bool open(V2 downwind, float reach) const {
            for (int i = 0; i < ways; ++i)
                if (glm::dot(way(i), downwind) > .64f && free[i] < reach) return false;
            return true;
        }
    } room;

    // Her outline at the waterline: the bow, the quarters and the middle of either side.
    std::array<V2, 6> outline() const {
        const V2 l = .5f * size.y * ahead(), b = .5f * size.x * starboard();
        return {at + l, at - l, at - l + b, at - l - b, at + b, at - b};
    }
    bool clear() const {
        return std::ranges::all_of(outline(), [this](V2 p) { return room.holds(p); });
    }
    // The way between the middle lines of two hulls, less half their beams.
    static float gap(V2 a, V2 aHalf, V2 b, V2 bHalf, float halfBeams) {
        const auto point = [](V2 p, V2 at, V2 half) { // to a line from at - half to at + half
            const float l = glm::dot(half, half), t = l > 0 ? glm::clamp(glm::dot(p - at, half) / l, -1.f, 1.f) : 0.f;
            return glm::distance(p, at + t * half);
        };
        const float cross = aHalf.x * bHalf.y - aHalf.y * bHalf.x;
        if (std::abs(cross) > 1e-6f) {
            const V2 d = b - a;
            const float s = (d.x * bHalf.y - d.y * bHalf.x) / cross, t = (d.x * aHalf.y - d.y * aHalf.x) / cross;
            if (std::abs(s) <= 1 && std::abs(t) <= 1) return -halfBeams;
        }
        return std::min({point(a + aHalf, b, bHalf), point(a - aHalf, b, bHalf), point(b + bHalf, a, aHalf),
                         point(b - bHalf, a, aHalf)}) -
               halfBeams;
    }
    // She has touched something: back to where she was, with hardly any way left.
    void stop(V2 was, float heading) {
        at = was;
        yaw = heading;
        way *= -.1f;
        spin *= -.1f;
    }
};

} // namespace demo
