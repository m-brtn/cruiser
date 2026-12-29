#pragma once

#include "Berth.h"
#include "CruiserMenu.h"
#include "Demo.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace demo::harbour {
// The channel between the eastern cays runs west. Use the same course on
// the chart and at the helm so a departure here looks along the passage.
inline constexpr glm::vec2 southwestKeys{-1650, -1040};
inline bool inKeysPass(glm::vec2 p) {
    return p.x >= -2500 && p.x <= -1510 && std::abs(p.y - southwestKeys.y) <= 38;
}
inline float bayYaw(glm::vec2 p, float usual) { return inKeysPass(p) ? 90.f : usual; }

inline constexpr std::array home{
    Berth{0, {6, -163}, 4, {1.88f, 6.7f}},
    Berth{5, {-32, -162}, -19, {1.3f, 3.3f}},
    Berth{6, {-52, -264}, 8, {3.85f, 18.5f}},
    Berth{7, {103, -238}, 14, {1.37f, 2.45f}},
    Berth{CruiserMenu::jet, {62, -186}, -13, {1.16f, 2.77f}},
    Berth{CruiserMenu::sloop, {-17, -225}, 2, {1.13f, 3.2f}},
    Berth{CruiserMenu::tiki, {34, -215}, -6, {2.26f, 3.96f}},
    Berth{CruiserMenu::spark, {40, -156}, -20, {.54f, 1.30f}},
    Berth{CruiserMenu::pilot, {-100, -185}, 15, {2.194f, 5.85f}},
    Berth{CruiserMenu::angler, {18, -272}, -18, {1.32f, 4.45f}},
    Berth{CruiserMenu::thunder, {66, -281}, 17, {1.33f, 7.05f}},
    Berth{CruiserMenu::squall, {-66, -205}, 10, {1.43f, 5.94f}},
};

// The short fleet of the archipelago: five craft at anchor in its home waters.
// The Cay points north-west, 50 m clear of the canopies on both sides of its takeoff run.
inline constexpr std::array isles{
    Berth{0, {-4, 2}, 10, {1.88f, 6.7f}},
    Berth{CruiserMenu::jet, {-20, -12}, 18, {1.16f, 2.77f}},
    Berth{5, {-1, -21}, 12, {1.3f, 3.3f}},
    Berth{CruiserMenu::angler, {-16, 16}, 6, {1.32f, 4.45f}},
    Berth{7, {-43, 1}, 15, {1.37f, 2.45f}},
};

// Beside the great bay the same five and the Squall 33 lie just inside its mouth instead, off the eastern headland and
// some 200 m from the woods. Each points up the bay with more than 1.8 km of open water ahead.
inline constexpr std::array greatBay{
    Berth{0, {2339, -2329}, 20, {1.88f, 6.7f}},
    Berth{CruiserMenu::jet, {2323, -2343}, 24, {1.16f, 2.77f}},
    Berth{5, {2341, -2352}, 22, {1.3f, 3.3f}},
    Berth{CruiserMenu::angler, {2327, -2315}, 16, {1.32f, 4.45f}},
    Berth{7, {2300, -2330}, 15, {1.37f, 2.45f}},
#if !CRUISER_ISLES_ONLY // the browser's build comes without her
    Berth{CruiserMenu::squall, {2362, -2334}, 22, {1.43f, 5.94f}},
#endif
};

// Each map has its own departure headings. Angler stays at anchor for the yard.
#if !CRUISER_ISLES_ONLY
inline constexpr std::array menuBay{
    greatBay[0], greatBay[1], greatBay[2], greatBay[3], greatBay[4], greatBay[5],
    Berth{CruiserMenu::pilot, {2358, -2312}, 20, home[8].half}};
inline constexpr std::array menuKeys{
    isles[0], isles[1], isles[2], isles[3], isles[4],
    Berth{CruiserMenu::squall, {18, -6}, 18, greatBay[5].half},
    Berth{CruiserMenu::pilot, {12, 16}, 12, home[8].half}};
#endif

inline constexpr int index(int route, std::span<const Berth> berths = home) {
    for (int i = 0; i < int(berths.size()); ++i)
        if (berths[i].route == route) return i;
    return 0; // dawn, storm, night and Saltwind all use the sport cruiser
}

// Lift away from the deck before crossing the pier. Interpolate the orbit
// angles on their shortest arc, including turns through north. At both ends
// the view matches the live camera, including the quay clearance correction.
struct Transfer {
    OrbitCamera start{};
    float elapsed = 0, duration = 0, rise = 0;

    bool active() const { return elapsed < duration; }

    void begin(const OrbitCamera& from, const OrbitCamera& to) {
        start = from;
        const float span = glm::distance(from.eye(), to.eye());
        duration = std::clamp(1.3f + .12f * std::sqrt(span), 1.6f, 4.f);
        rise = std::clamp(8.f + .39f * span, 13.f, 145.f);
        elapsed = 0;
    }

    void advance(OrbitCamera& view, float dt) {
        elapsed += dt;
        if (!active()) return;
        const float u = glm::smoothstep(0.f, 1.f, elapsed / duration);
        const float arc = 4.f * u * (1.f - u);
        const float yaw = start.yaw + u * std::remainder(view.yaw - start.yaw, glm::two_pi<float>());
        const auto pitch = [](const OrbitCamera& c) { return std::max(c.pitch, c.clearancePitch); };
        const float tilt = glm::mix(pitch(start), pitch(view), u);
        const float d = glm::mix(start.distance, view.distance, u);
        const float horizontal = d * std::cos(tilt) + arc * rise * .49f;
        const float vertical = d * std::sin(tilt) + arc * rise;
        view.pitch = std::atan2(vertical, horizontal);
        view.yaw = yaw;
        view.clearancePitch = OrbitCamera{}.clearancePitch;
        view.distance = std::hypot(horizontal, vertical);
        view.target = glm::mix(start.target, view.target, glm::smoothstep(.07f, .93f, u));
        view.fovY = glm::mix(start.fovY, view.fovY, u) + arc * glm::radians(7.f);
        view.minFovX = glm::mix(start.minFovX, view.minFovX, u);
        const auto up = glm::mix(start.up, view.up, glm::smoothstep(0.f, .4f, u));
        view.up = glm::dot(up, up) > .0001f ? glm::normalize(up) : glm::vec3(0, 1, 0);
    }
};
} // namespace demo::harbour
