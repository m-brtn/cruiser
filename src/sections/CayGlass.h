#pragma once

// The glass of the Cay 172 and the air on it, for the water that runs there (WetPane.h, WetGlass.h): the moulded
// windscreen in one piece, two windows to a side, the rear screen and the two lights in the roof. No wiper clears them.
// The slipstream and the air of the flight do, as on the real ones, which have none either.
//
// Frame of the cabin (PilotHead::cabin), metres over the keels: starboard +X, up +Y, tail +Z. The unit test cay_glass
// compares the panes with the exported model at every level.
#include "BoatGlass.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace demo {

struct CayGlass {
    using V = glm::vec3;
    using P = glm::vec2;
    enum Pane : std::size_t { Screen, StarboardDoor, StarboardQuarter, PortDoor, PortQuarter, Rear, StarboardLight, PortLight, Count };

    static const BoatGlass& get() {
        static const BoatGlass one = laidOut();
        return one;
    }

    // What the air does to her, in the frame of the cabin.
    struct Flow {
        V air{};        // m/s against her, without what her own propeller adds
        V down{0, -6.5f, 0}; // m/s at which the rain falls through the air
        float wash = 0;      // m/s that the propeller adds
    };
    // The air behind the propeller. It pushes hardest while she stands, and fades as she catches up with its pitch.
    // From the momentum of a disc: some 2400 N at 2300 rpm on the spot (an estimate for a Cessna 172 on floats).
    static float slipstream(float rpm, float speed) {
        const float turns = std::max(rpm, 0.f) / 60.f, still = 37.f / 2300.f * std::max(rpm, 0.f);
        const float way = std::max(speed, 0.f), ends = 1.62f * turns; // m/s at which this pitch no longer pulls
        const float pulls = ends > 1.f ? std::max(1.f - way / ends, 0.f) : 0.f;
        return std::sqrt(way * way + still * still * pulls) - way;
    }
    // How far the air spreads the drops on her glass into a film and takes it off, 0 to 1, at so many m/s. They still stand
    // as she lifts off at some 50 knots, and little is left to see of them from 100 knots on (an estimate).
    static float thins(float fast) { return glm::smoothstep(16.f, 64.f, fast); }

    // What acts on each place of a pane. Returns how many times its most exposed place gets the rain of level ground.
    // How the air follows the cabin is an estimate: it speeds up over the brow, and it leaves the rear screen in slow
    // eddies.
    static float exposed(WetPane::Air::Field& f, std::size_t which, const BoatGlass::Pane& pane, const Flow& flow, V pull) {
        const auto& t = pane.bent->turns;
        const V drops = flow.air + flow.down;
        const float fast = std::max(flow.air.z, 0.f);
        f.low = t.low, f.pace = BentGlass::Turn::pace, f.columns = t.columns, f.rows = t.rows;
        f.at.clear();
        for (const auto& n : t.at) {
            // The slipstream turns with the propeller, over her roof to starboard.
            const P from(n.at.x, n.at.y - hub);
            const V air = flow.air + flow.wash * V(.13f * from.y, -.13f * from.x, 1.f);
            const V along = air - n.out * glm::dot(air, n.out);
            float share = .9f, stray = .012f;
            if (which == Screen) share = glm::mix(.7f, 1.05f, glm::smoothstep(1.90f, 2.35f, n.at.y));
            if (which == Rear) share = .45f, stray = .008f;
            // The wing is a roof until she flies, then the rain comes in under it from ahead.
            const V came = n.at + drops * ((under - n.at.y) / std::min(drops.y, -.1f));
            const bool dry = n.at.y < under && came.z > leading && came.z < trailing && std::abs(came.x) < span;
            const float lands = std::max(0.f, -glm::dot(drops, n.out)) * (dry ? 0.f : 1.f) + stray * fast;
            f.at.push_back({.pull = {glm::dot(pull, n.across), glm::dot(pull, n.up)},
                            .wind = share * P(glm::dot(along, n.across), glm::dot(along, n.up)),
                            .into = which == Screen ? std::max(0.f, -glm::dot(air, n.out)) : 0.f,
                            .rain = lands / 6.5f,
                            .spray = which == Screen ? glm::smoothstep(0.f, .5f, -n.out.z) + .1f : .12f});
        }
        float most = 0.f;
        for (const auto& n : f.at) most = std::max(most, n.rain);
        if (most > 0.f)
            for (auto& n : f.at) n.rain /= most;
        return most;
    }

private:
    static constexpr float hub = 1.574f;                                   // m, of the propeller
    static constexpr float under = 2.42f, span = 5.3f;                     // m, of the wing
    static constexpr float leading = -.67f, trailing = .94f;               // z of its edges over the cabin
    struct Point {
        short x, y, z;
        constexpr V at(float side = 1.f) const { return 1e-3f * V(side * float(x), y, z); }
    };
#include "CayGlassTable.inc"

    // Both halves of a screen, from the points of the starboard one.
    template <std::size_t N>
    static BentGlass whole(const std::array<Point, N>& half, int columns) {
        const int rows = int(N) / columns;
        std::vector<V> all;
        for (int y = 0; y < rows; ++y)
            for (int x = 1 - columns; x < columns; ++x)
                all.push_back(half[std::size_t(y * columns + std::abs(x))].at(x < 0 ? -1.f : 1.f));
        return BentGlass::laid(all, 2 * columns - 1, inside);
    }
    // A pane to one side. The chart's x runs forward to starboard and aft to port, on the roof to starboard on both.
    template <std::size_t N>
    static BentGlass one(const std::array<Point, N>& points, int columns, float side) {
        const std::size_t wide = std::size_t(columns);
        std::vector<V> all;
        for (std::size_t i = 0; i < N; ++i)
            all.push_back(points[side < 0 ? i - i % wide + (wide - 1 - i % wide) : i].at(side));
        return BentGlass::laid(all, columns, inside, true);
    }
    static constexpr V inside{0, 1.9f, .1f};

    static BoatGlass laidOut() {
        BoatGlass g;
        g.main = Screen;
        g.front = {0, 2.1f, -1.f};
        const auto put = [&](BentGlass glass, float texel) {
            auto p = BoatGlass::rolled(std::move(glass));
            p.texel = texel;
            p.exposes = true;
            // Beside its edge stand the sills and the posts, which the picture shows by itself.
            p.corners = p.clear = {P(-3, -3), P(3, -3), P(3, 3), P(-3, 3)};
            g.panes.push_back(std::move(p));
        };
        put(whole(screen, 14), .0008f);
        // The air parts on the middle line, where the cowling meets the glass.
        g.panes.back().still = P(0);
        g.panes.back().half = {1.1f, .9f};
        for (const float side : {1.f, -1.f}) {
            put(one(front, 10, side), .0010f);
            put(one(quarter, 10, side), .0012f);
        }
        put(whole(rear, 10), .0013f);
        for (const float side : {1.f, -1.f}) put(one(lens, 5, side), .0010f);
        return g;
    }
};

} // namespace demo
