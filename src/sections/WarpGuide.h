#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace demo::bay {
// Coordinates in the horizontal plane of the pier are distance along
// the pier and distance out from its centre. Heights are above mean sea.
struct WarpGuide {
    float pile, pad, radius, sag;
    std::array<glm::vec2, 3> rim; // outer edge and top of each timber or strip
    struct Section {
        float back, front, half, top;
    } plate, rubber;

    // Trace the plan of the span to the last point over a pad. The outer
    // three quarters of the D section have an elliptical cross section.
    float exit(glm::vec3 eye, glm::vec3 travel, Section part, bool round) const {
        const float side = part.half + radius;
        const float first = std::max(0.f, (part.back - radius - eye.z) / travel.z);
        float last = std::min(1.f, (part.front + radius - eye.z) / travel.z);
        if (last <= first) return 0.f;
        if (std::abs(travel.x) > .0001f) {
            const float centre = -eye.x / travel.x, width = side / std::abs(travel.x);
            last = std::min(last, centre + width);
            if (last <= std::max(first, centre - width)) return 0.f;
        } else if (std::abs(eye.x) > side)
            return 0.f;
        const float base = part.back + .25f * (part.front - part.back);
        if (!round || eye.z + last * travel.z <= base) return last;
        // In the frame of a unit circle, project its centre onto the
        // line and take the far end of the chord.
        const glm::vec2 radii(side, part.front + radius - base);
        const auto start = glm::vec2(eye.x, eye.z - base) / radii;
        const auto run = glm::vec2(travel.x, travel.z) / radii;
        const float d = glm::dot(run, run), t = -glm::dot(start, run) / d;
        const auto near = start + t * run;
        const float square = 1.f - glm::dot(near, near);
        if (square <= 0.f) return 0.f;
        const float end = t + std::sqrt(square / d);
        return end > first ? std::min(last, end) : 0.f;
    }

    // Geometric support for the visible line. No additional force on the
    // hull. X is relative to the nearest D section, Y is above sea level.
    glm::vec4 bend(glm::vec3 eye, glm::vec3 travel) const {
        // Include the line radius and a few millimetres for the varying
        // plank ends and the distance between rings on a coarser line.
        const float height = radius + .004f;
        if (travel.z < .001f || eye.y + std::min(0.f, travel.y) - .25f * sag >= rim[0].y + height) return {};
        std::array<glm::vec2, 5> contacts;
        unsigned count = 0;
        const auto support = [&](float t, float top) {
            if (t <= 0.f || t >= 1.f) return;
            const float lift = top + height - eye.y - t * travel.y + sag * t * (1.f - t);
            if (lift > 0.f) contacts[count++] = {t, lift};
        };
        for (const auto& edge : rim) support((edge.x + radius - eye.z) / travel.z, edge.y);
        support(exit(eye, travel, plate, false), plate.top);
        support(exit(eye, travel, rubber, true), rubber.top);
        if (!count) return {};

        // The two lines of sight from the eye and cleat touch the first
        // and last support. A third tangent bridges the contacts between
        // them. Their lower envelope is concave and fixes both ends.
        glm::vec2 left = contacts[0], right = left;
        for (unsigned i = 1; i < count; ++i) {
            const auto p = contacts[i];
            if (p.y * left.x > left.y * p.x) left = p;
            if (p.y * (1.f - right.x) > right.y * (1.f - p.x)) right = p;
        }
        const float slope = right.x > left.x + .0001f ? (right.y - left.y) / (right.x - left.x) : 0.f;
        float intercept = 0.f;
        for (unsigned i = 0; i < count; ++i) intercept = std::max(intercept, contacts[i].y - slope * contacts[i].x);
        return {left.y / left.x, right.y / (1.f - right.x), slope, -1.f - intercept};
    }
};
} // namespace demo::bay
