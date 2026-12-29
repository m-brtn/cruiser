#pragma once

// The panes on which water runs (WetGlass.h), one table for each boat that has it: where they stand, what wipes them,
// where the air parts before them and what the roof over them does. A new boat needs a table here and nothing else for
// her glass. Frame of the boat, metres from the design waterline, the bow at -z.
#include "ScreenWipers.h"
#include "SideGlass.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace demo {

struct BoatGlass {
    using V = glm::vec3;
    using P = glm::vec2;

    struct Pane {
        V x, y, out, foot;               // across, up, off its outer face, and where the first two are 0
        std::array<P, 4> corners, clear; // its outline, and what one sees through from the inside
        const ScreenWipers::Unit* wiper = nullptr;
        // Where the air from ahead parts and from there to the edge of the front. None: the pane lies along the air.
        std::optional<P> still;
        P half{1, 1};
        float lee = 1.f, takes = 1.f; // of the wind and of the spray that get there
        float runoff = 0.f;           // of what the roof sheds
        float texel = .0006f;         // m, of the map of heights
        std::optional<V> eave;        // the edge of a roof that stands out over it

        glm::mat4 frame() const {
            return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(out, 0), glm::vec4(foot, 1));
        }
        P on(V at) const { return {glm::dot(at - foot, x), glm::dot(at - foot, y)}; }
        // Up to where rain lands on it that falls with this velocity against the boat. The roof keeps off the rest.
        float under(V drops) const {
            constexpr float all = 1e9f;
            if (!eave) return all;
            const float down = -glm::dot(drops, y), in = -glm::dot(drops, out), stands = glm::dot(*eave - foot, out);
            if (in < 1e-3f || stands <= 0) return all;
            return glm::dot(*eave - foot, y) - down * stands / in;
        }
    };
    static constexpr std::size_t most = 8;
    std::vector<Pane> panes; // no more than `most`
    std::size_t main = 0;    // the one before the driver
    V front{};               // the middle of the windscreen: the wind is that of this place

    static Pane wiped(const ScreenWipers::Unit& u) {
        return {.x = u.x,
                .y = u.y,
                .out = u.out,
                .foot = u.shaft,
                .corners = u.glass,
                .clear = u.clear,
                .wiper = &u,
                .still = ScreenWipers::parts(u),
                .half = u.front};
    }
    static Pane plain(const SideGlass& g) {
        return {.x = g.x,
                .y = g.y,
                .out = g.out,
                .foot = g.foot,
                .corners = g.corners,
                .clear = g.corners,
                .texel = .00075f};
    }
    // Along the side of a house. Past the pillar the air runs slower, and less of a sea and of the spray gets there.
    // Both shares are estimates.
    static Pane side(const SideGlass& g) {
        Pane p = plain(g);
        p.lee = .65f, p.takes = .5f;
        return p;
    }

    // Two windscreens and three windows to a side, under a roof that ends flush with them.
    static BoatGlass squall() {
        BoatGlass g;
        g.main = 1;
        g.front = {0, 1.55f, -2.4f};
        for (const auto& u : ScreenWipers::squall) g.panes.push_back(wiped(u));
        for (int i = 0; i < SideGlass::panes; ++i) {
            g.panes.push_back(side(SideGlass::of(i)));
            g.panes.back().runoff = 1.f;
        }
        return g;
    }

    // The console of the Angler: the sight pane with the wiper, the vent above its rail and a pane to each side. Her
    // hardtop stands out over all of them, so it sheds its water clear of the glass and keeps off steep rain. The bent
    // corners between them keep the drops of BoatWater.hlsli.
    static BoatGlass angler() {
        BoatGlass g;
        g.front = {0, 1.9f, -.70f};
        const auto& sight = ScreenWipers::angler[0];
        const V eave(0, 2.47f, -1.12f);
        g.panes.push_back(wiped(sight));
        g.panes.back().eave = eave;
        // Above the rail, on the same plane.
        const auto at = [&](float x, float up) { return sight.shaft + sight.x * (x - sight.shaft.x) + sight.y * up; };
        constexpr float low = .691f, high = .825f, half = .644f;
        auto vent =
            plain(SideGlass::flat({at(half, low), at(-half, low), at(-half, high), at(half, high)}, at(0, low)));
        vent.still = vent.on(at(0, ScreenWipers::parts(sight).y));
        vent.half = sight.front;
        vent.eave = eave;
        g.panes.push_back(vent);
        for (const float s : {-1.f, 1.f}) {
            const V aft(s * .705f, 1.505f, -.101f), fore(s * .705f, 1.505f, -.768f), over(s * .705f, 2.337f, -.510f),
                back(s * .705f, 2.337f, -.168f);
            const std::array<V, 4> corners =
                s > 0 ? std::array{aft, fore, over, back} : std::array{fore, aft, back, over};
            g.panes.push_back(side(SideGlass::flat(corners, V(s * .705f, 1.9f, -.4f))));
            g.panes.back().eave = V(s * 1.085f, 2.46f, -.4f);
        }
        return g;
    }
};

} // namespace demo
