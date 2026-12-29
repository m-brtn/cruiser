#pragma once

// The panes on which water runs (WetGlass.h), one table for each boat that has it: where they stand, what wipes them,
// where the air parts before them and what the roof over them does. A new boat needs a table here and nothing else for
// her glass. Frame of the boat, metres from the design waterline, the bow at -z.
#include "ExpressScreen.h"
#include "ScreenWipers.h"
#include "SideGlass.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

#include <array>
#include <cstddef>
#include <memory>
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
        // Glass that is not flat (BentGlass.h). Then the four above say how it lies in its middle, and the corners are
        // those of its chart.
        std::shared_ptr<const BentGlass> bent;
        const ExpressWipers* pantograph = nullptr; // what wipes it
        float side = 1.f;                          // of the boat on which that stands

        bool wipes() const { return wiper || pantograph; }
        ScreenWipers::Edge edge(float share) const {
            return pantograph ? pantograph->edge(share, side) : ScreenWipers::edge(*wiper, share);
        }
        // m: the reach of the arm of its wiper, and where across the pane that swings from.
        P sweep() const {
            if (pantograph) return {ExpressWipers::reach, side * ExpressWipers::swings};
            return wiper ? P(wiper->reach, wiper->carry) : P(1.f, 0.f);
        }
        // The part of a push in the frame of the boat that acts along it, on bent glass at the zero of its chart, and how
        // that changes by the metre.
        P along(V push) const {
            return bent ? P(bent->across.base(push), bent->up.base(push)) : P(glm::dot(push, x), glm::dot(push, y));
        }
        std::array<P, 2> turns(V push) const { return {bent->across.change(push), bent->up.change(push)}; }
        glm::mat4 frame() const {
            if (bent) return glm::mat4(1.f); // its nodes lie in the boat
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

    static Pane rolled(BentGlass glass) {
        const auto& s = glass.whole;
        const auto& n = s.node(s.columns / 2, s.rows / 2);
        Pane p{.x = n.across, .y = n.up, .out = n.out, .foot = n.at - n.across * n.uv.x - n.up * n.uv.y};
        p.corners = s.corners();
        p.clear = glass.clear.corners();
        p.bent = std::make_shared<const BentGlass>(std::move(glass));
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

    // The Sport Cruiser: one curved windscreen, which the water takes in two halves, each with a wiper of its own, and two
    // panes to a side. A moulding along the brow and the drip rails lead off most of what her roof sheds. Its sliding pane
    // lies nearly level, so nothing runs there: it keeps the drops of BoatWater.hlsli.
    static const BoatGlass& express() {
        static const BoatGlass one = laidOut(); // some 35 ms
        return one;
    }

private:
    static BoatGlass laidOut() {
        BoatGlass g;
        g.main = 1;
        g.front = {0, 2.2f, -2.3f};
        for (const float s : {-1.f, 1.f}) {
            auto p = rolled(ExpressScreen::half(s));
            p.pantograph = &ExpressWipers::get();
            p.side = s;
            // The air parts on the middle line and low, as before the other boats (an estimate).
            p.still = P(-s * .62f, .35f);
            p.half = {1.45f, 1.9f};
            p.runoff = .25f;
            p.texel = .0011f;
            g.panes.push_back(std::move(p));
        }
        for (const float s : {-1.f, 1.f})
            for (const bool aft : {false, true}) {
                auto p = rolled(ExpressScreen::flank(s, aft));
                p.lee = aft ? .5f : .65f, p.takes = aft ? .3f : .5f;
                p.runoff = .15f;
                p.texel = .0014f;
                g.panes.push_back(std::move(p));
            }
        return g;
    }
};

} // namespace demo
