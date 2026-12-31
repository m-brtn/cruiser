#pragma once

// The panes on which water runs (WetGlass.h), one table for each boat that has it: where they stand, what wipes them,
// where the air parts before them and what the roof over them does. A new boat needs a table here and nothing else for
// her glass. Frame of the boat, metres from the design waterline, the bow at -z.
#include "ExpressScreen.h"
#include "OpenScreen.h"
#include "ScreenWipers.h"
#include "SideGlass.h"
#include "WetPane.h"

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
        float side = 1.f;                          // -1 to port, +1 to starboard
        bool exposes = false;                      // open to the sky: rain falls on both of its faces
        int corner = 0;                            // rib where a wraparound wing turns from the front to the side

        bool wipes() const { return wiper || pantograph; }
        bool flank() const { return !still || corner != 0; }
        P areas(const WetPane& water, bool aft) const {
            if (!corner) return {water.covered(), water.area()};
            const auto& g = bent->whole;
            const P foot = g.node(corner, 0).uv, up = g.node(corner, 1).uv - foot;
            return water.areas(foot, (aft ? side : -side) * P(-up.y, up.x));
        }
        ScreenWipers::Edge edge(float share) const {
            return pantograph ? pantograph->edge(share, side) : ScreenWipers::edge(*wiper, share);
        }
        // m: the reach of the arm of its wiper, and where across the pane that swings from.
        P sweep() const {
            if (pantograph) return {ExpressWipers::reach, side * ExpressWipers::swings};
            return wiper ? P(wiper->reach, wiper->carry) : P(1.f, 0.f);
        }
        // The part of a push in the frame of the boat that acts along it, on bent glass at the zero of its chart, and
        // how that changes by the metre.
        P along(V push) const {
            return bent ? P(bent->across.base(push), bent->up.base(push)) : P(glm::dot(push, x), glm::dot(push, y));
        }
        std::array<P, 2> turns(V push) const { return {bent->across.change(push), bent->up.change(push)}; }
        glm::mat4 frame() const {
            if (bent) return glm::mat4(1.f); // its nodes lie in the boat
            return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(out, 0), glm::vec4(foot, 1));
        }
        P on(V at) const { return {glm::dot(at - foot, x), glm::dot(at - foot, y)}; }
        V at(P p) const { return foot + p.x * x + p.y * y; } // on flat glass
        // Up to where rain lands on it that falls with this velocity against the boat. The roof keeps off the rest.
        float under(V drops) const {
            constexpr float all = 1e9f;
            if (!eave) return all;
            const float down = -glm::dot(drops, y), in = -glm::dot(drops, out), stands = glm::dot(*eave - foot, out);
            if (in < 1e-3f || stands <= 0) return all;
            return glm::dot(*eave - foot, y) - down * stands / in;
        }
    };
    static constexpr std::size_t most = 12;
    std::vector<Pane> panes; // no more than `most`
    std::size_t main = 0;    // the one before the driver
    const ScreenGate::Posts* gate = nullptr; // in which the first pane of such a boat may stand (ScreenGate.h)
    V front{};        // the middle of the windscreen: the wind is that of this place
    float bow = 3.4f; // m from the stem to it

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
        p.side = g.foot.x < 0.f ? -1.f : 1.f;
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

    // The Sport Cruiser: one curved windscreen, which the water takes in two halves, each with a wiper of its own, and
    // two panes to a side. A moulding along the brow and the drip rails lead off most of what her roof sheds. Its
    // sliding pane lies nearly level, so nothing runs there: it keeps the drops of BoatWater.hlsli.
    static const BoatGlass& express() {
        static const BoatGlass one = laidOut(); // some 35 ms
        return one;
    }

    // An open boat with a gate in her windscreen. Her two wings run round the corners, and no wiper clears them.
    static BoatGlass open(const ScreenGate::Posts& posts, const OpenScreen::Ribs& ribs) {
        BoatGlass g;
        g.main = 1; // the starboard wing: both have their wheel there
        g.gate = &posts;
        g.front = .5f * (posts.sill + posts.head);
        g.bow = 2.f;
        const V up = glm::normalize(posts.head - posts.sill), across(-1, 0, 0);
        const float high = glm::distance(posts.head, posts.sill), half = OpenScreen::gate;
        const std::array<P, 4> corners{P(-half, 0), P(half, 0), P(half, high), P(-half, high)};
        Pane pane{.x = across,
                  .y = up,
                  .out = glm::cross(across, up),
                  .foot = posts.sill,
                  .corners = corners,
                  .clear = corners};
        // The air parts on the middle line and low, as before the other boats (an estimate).
        pane.still = P(0, .15f);
        pane.half = {1.05f, .8f};
        pane.texel = .001f;
        g.panes.push_back(pane);
        for (const float s : {1.f, -1.f}) {
            auto p = rolled(BentGlass::strip(ribs, s));
            p.side = s;
            // The first span that runs further aft than across starts the side. The two parts still share
            // one chart and one body of water. The starboard chart runs from the stern towards the gate.
            for (int j = 1; j < int(ribs.size()); ++j) {
                const V d = ribs[std::size_t(j)].foot - ribs[std::size_t(j - 1)].foot;
                if (d.z <= d.x) continue;
                p.corner = s > 0 ? int(ribs.size()) - j : j - 1;
                break;
            }
            p.still = P(s * ribs.front().foot.x, .15f);
            p.half = pane.half;
            p.texel = pane.texel;
            // Beyond its edge lies open air, through which a view bent there may go as well.
            p.corners = p.clear = {P(-3, -3), P(3, -3), P(3, 3), P(-3, 3)};
            g.panes.push_back(std::move(p));
        }
        for (auto& p : g.panes) p.exposes = true;
        return g;
    }
    // Gale 38: three windows across her wheelhouse, each with a wiper, four to a side, and the low glass before the open
    // helm above. The windows aft of them and the doors keep the drops of BoatWater.hlsli.
    static const BoatGlass& pilot() {
        static const BoatGlass one = pilotHouse();
        return one;
    }
    static constexpr std::size_t pilotUpper = 11; // that low glass
    // A folding top that is set up over her, a flat one here.
    struct Top {
        float fore = 0, aft = 0, half = 0, high = 0;
    };
    // What acts on each place of a pane of such a boat. air and drops: against her, pull: what weighs on the water, all
    // in her frame. Returns how many times the most exposed place gets the rain of level ground. How much of the wind
    // and the spray reaches the flanks is an estimate.
    static float exposed(WetPane::Air::Field& f, const Pane& pane, V air, V drops, V pull, const Top* top) {
        const auto put = [&](const BentGlass::Turn::At& n) {
            const float front = glm::smoothstep(0.f, .6f, std::abs(n.out.z));
            const V flat = glm::mix(.75f, 1.f, front) * air;
            bool dry = false;
            if (top && drops.y < -.1f) { // on the way back up a drop meets the cloth
                const V from = n.at + drops * ((top->high - n.at.y) / drops.y);
                dry = from.z > top->fore && from.z < top->aft && std::abs(from.x) < top->half;
            }
            f.at.push_back({.pull = {glm::dot(pull, n.across), glm::dot(pull, n.up)},
                            .wind = {glm::dot(flat, n.across), glm::dot(flat, n.up)},
                            .into = -glm::dot(air, n.out),
                            .rain = dry ? 0.f : std::abs(glm::dot(drops, n.out)) / 6.5f,
                            .spray = glm::mix(.45f, 1.f, front)});
        };
        f.at.clear();
        if (pane.bent) {
            const auto& t = pane.bent->turns;
            f.low = t.low, f.pace = BentGlass::Turn::pace, f.columns = t.columns, f.rows = t.rows;
            for (const auto& n : t.at) put(n);
        } else {
            f.low = pane.corners[0], f.columns = f.rows = 3;
            f.pace = .5f * std::max(pane.corners[2].x - f.low.x, pane.corners[2].y - f.low.y) + 1e-3f;
            for (int i = 0; i < 9; ++i) {
                const P p = f.low + f.pace * P(i % 3, i / 3);
                put({pane.foot + p.x * pane.x + p.y * pane.y, pane.x, pane.y, pane.out});
            }
        }
        float most = 0.f;
        for (const auto& n : f.at) most = std::max(most, n.rain);
        if (most > 0.f)
            for (auto& n : f.at) n.rain /= most;
        return most;
    }
    // The pane of the gate as the hinges have turned it.
    static Pane swung(Pane pane, const glm::mat4& pose) {
        const glm::mat3 turn(pose);
        pane.x = turn * pane.x, pane.y = turn * pane.y, pane.out = turn * pane.out;
        pane.foot = V(pose * glm::vec4(pane.foot, 1));
        return pane;
    }

private:
    static BoatGlass pilotHouse() {
        BoatGlass g;
        g.main = 1;
        g.front = {0, 2.f, -1.5f};
        g.bow = 4.3f;
        // The windows lean forward under a brow, 6 cm ahead of their heads. So steep rain passes them, and the air that comes
        // from ahead parts high up and drives the water down. Where it parts is an estimate.
        for (const auto& u : ScreenWipers::pilot) {
            g.panes.push_back(wiped(u));
            auto& p = g.panes.back();
            p.still->y = .60f;
            p.texel = .00065f;
            p.eave = V(0, 2.35f, -1.833f);
        }
        // To starboard, z and y of each: the lower corner aft and forward, the upper one forward and aft.
        constexpr std::array<std::array<P, 4>, 4> sides{{
            {P(-.1050f, 1.8607f), P(-.9541f, 1.8276f), P(-1.2759f, 2.2910f), P(-.1050f, 2.3367f)},
            {P(.6615f, 1.8765f), P(.0965f, 1.8545f), P(.0965f, 2.3355f), P(.6615f, 2.3575f)},
            {P(1.4310f, 1.9105f), P(.8950f, 1.8895f), P(.8950f, 2.3635f), P(1.4310f, 2.3845f)},
            {P(2.2305f, 1.9433f), P(1.7035f, 1.9227f), P(1.7035f, 2.3847f), P(2.2305f, 2.4053f)},
        }};
        for (const float s : {-1.f, 1.f})
            for (std::size_t i = 0; i < sides.size(); ++i) {
                std::array<V, 4> at;
                for (std::size_t k = 0; k < 4; ++k) at[k] = V(s * 1.237f, sides[i][k].y, sides[i][k].x);
                if (s < 0) at = {at[1], at[0], at[3], at[2]};
                g.panes.push_back(side(SideGlass::flat(at, V(s * 1.237f, 2.1f, .5f))));
                auto& p = g.panes.back();
                p.eave = V(s * 1.289f, 2.47f, .5f); // the moulding of the deck above
                p.lee = i ? .5f : .65f, p.takes = i ? .3f : .5f;
                p.texel = .001f;
            }
        // It stands on the brow, so the air parts below it and carries the water up and over. Of a sea over the bow little
        // gets 4 m up. Both are estimates.
        const auto ribs = OpenScreen::flybridge();
        auto p = rolled(BentGlass::strip(ribs, 1.f));
        const auto& s = p.bent->whole;
        p.still = s.node(s.columns / 2, 0).uv - P(0, .25f);
        p.half = {1.05f, .59f};
        p.takes = .15f;
        p.texel = .00065f; // as fine as the width of the map allows: with 1 mm the drops blurred away on it
        p.corners = p.clear = {P(-3, -3), P(3, -3), P(3, 3), P(-3, 3)}; // open air beyond its edge
        p.exposes = true;
        g.panes.push_back(std::move(p));
        return g;
    }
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
                p.side = s;
                p.lee = aft ? .5f : .65f, p.takes = aft ? .3f : .5f;
                p.runoff = .15f;
                p.texel = .0014f;
                g.panes.push_back(std::move(p));
            }
        return g;
    }
};

} // namespace demo
