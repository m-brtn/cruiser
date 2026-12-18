#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>

namespace demo::strategy {

// The wave solver follows a single 128 m patch. Keep the older, aerated
// water in world space so the fleet can leave wakes in separate places.
struct Foam {
    static constexpr float lifetime = 16.f;
    struct Plume {
        glm::vec2 offset;
        float width, density;
    };
    struct Parcel {
        glm::vec2 at;
        float heading, width, spacing, strength;
        double born;
        glm::vec2 crossFlow;

        // A little lateral shear separates neighbouring patches. Use age
        // rather than frame increments so pause and replay give the same shape.
        Plume spread(float age) const {
            const float t = glm::clamp(age / lifetime, 0.f, 1.f);
            const float mixing = age * glm::smoothstep(0.f, 3.f, age);
            const float radius = width + .23f * age + .59f * mixing;
            const float dilution = std::sqrt((width + 1.f) / (radius + 1.f));
            return {crossFlow * mixing, radius, dilution * (1.f - glm::smoothstep(.38f, 1.f, t))};
        }
    };
    struct Track {
        std::deque<Parcel> parcels;
        glm::vec2 last{};
        bool emitting = false;
    };
    // Bowrider, cruiser, yacht, then the two floats and two wing tips.
    std::array<Track, 7> tracks;
    glm::vec2 drift{};
    double time = 0;

    void advance(double now, glm::vec2 current) {
        if (now < time) *this = {};
        drift += current * float(now - time);
        time = now;
        for (auto& track : tracks) {
            auto& tail = track.parcels;
            while (!tail.empty() && now - tail.front().born >= lifetime) tail.pop_front();
        }
    }

    void emit(int source, glm::vec2 at, glm::vec2 axis, float width, float speed) {
        auto& track = tracks[source];
        if (speed <= 1.f) {
            track.emitting = false;
            return;
        }
        // Sample by distance travelled through the water, not once per frame.
        at -= drift;
        constexpr std::size_t capacity = 128;
        const float spacing = std::max(glm::clamp(.85f * width, 2.4f, 4.f), speed * lifetime / capacity);
        if (track.emitting && glm::distance(at, track.last) < spacing) return;
        track.last = at;
        track.emitting = true;
        if (track.parcels.size() == capacity) track.parcels.pop_front();
        const float heading = std::atan2(axis.x, axis.y);
        const glm::vec2 across(std::cos(heading), -std::sin(heading));
        const float shear = .26f * std::sin(.51f * at.x + .37f * at.y) + .16f * std::sin(.72f * at.y - .26f * at.x);
        track.parcels.push_back({at, heading, width, spacing, glm::smoothstep(1.f, 7.f, speed), time, across * shear});
    }
};

} // namespace demo::strategy
