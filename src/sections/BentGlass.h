#pragma once

// A pane that is not flat, rolled out for the water on it. WetPane.h follows the water on a flat chart in metres, and a
// sheet of nodes says where each place of the chart lies on the glass and which way it faces there.
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace demo {

struct BentGlass {
    using V = glm::vec3;
    using P = glm::vec2;

    // Frame of the boat. `across` runs to starboard or aft and `up` up the glass, as the chart's x and y do.
    struct Node {
        V at, across, up, out;
        P uv; // on the chart
    };
    // Rows of nodes from the lower edge to the upper one.
    struct Sheet {
        int columns = 0, rows = 0;
        std::vector<Node> nodes;
        // A pane in one plane, in its own metres.
        static Sheet flat(const std::array<P, 4>& corners) {
            Sheet s{2, 2, {}};
            for (const std::size_t i : {0u, 1u, 3u, 2u})
                s.nodes.push_back({V(corners[i], 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, corners[i]});
            return s;
        }
        const Node& node(int x, int y) const { return nodes[std::size_t(y * columns + x)]; }
        std::array<P, 4> corners() const {
            return {node(0, 0).uv, node(columns - 1, 0).uv, node(columns - 1, rows - 1).uv, node(0, rows - 1).uv};
        }
    };
    // How a direction changes over the chart: at its zero, and by the metre across and up.
    struct Way {
        std::array<V, 3> of{};
        // The part of a push that acts along it: at the zero of the chart, and its change.
        float base(V push) const { return glm::dot(of[0], push); }
        P change(V push) const { return {glm::dot(of[1], push), glm::dot(of[2], push)}; }
    };

    // A pane that is only a little bent, on the plane that lies along it. `at` takes the share along its foot and up.
    // The chart's x runs forward to starboard and aft to port, as on SideGlass.h. A metre on it is one on the glass
    // within a hundredth or two.
    template <class Face>
    static Sheet along(const Face& at, int columns, int rows, V middle, V x, V y) {
        Sheet s{columns, rows, {}};
        const V out = glm::cross(x, y);
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < columns; ++i) {
                const P w(float(i) / float(columns - 1), float(j) / float(rows - 1));
                constexpr float h = 1e-3f;
                const V p = at(w), a = at(w + P(h, 0)) - at(w - P(h, 0)), b = at(w + P(0, h)) - at(w - P(0, h));
                V n = glm::normalize(glm::cross(a, b));
                if (glm::dot(n, out) < 0) n = -n;
                const V across = glm::normalize(x - n * glm::dot(x, n));
                s.nodes.push_back(
                    {p, across, glm::cross(n, across), n, {glm::dot(p - middle, x), glm::dot(p - middle, y)}});
            }
        return s;
    }
    // One straight line across a pane that turns a corner, from its foot to its brow.
    struct Rib {
        V foot, brow;
    };
    // Glass between such ribs lies flat without any stretch: triangle by triangle, as the model has them. The first rib
    // stands upright at the zero of the chart. The chart's x runs forward to starboard and aft to port here too. The
    // ribs are those of the starboard side, `side` -1 takes their mirror image.
    static BentGlass strip(std::span<const Rib> ribs, float side) {
        const auto at = [&](V p) { return V(side * p.x, p.y, p.z); };
        const int n = int(ribs.size());
        Sheet s{n, 2, std::vector<Node>(std::size_t(2 * n))};
        const auto node = [&](int i, int up) -> Node& { return s.nodes[std::size_t(up * n + i)]; };
        for (int i = 0; i < n; ++i)
            node(i, 0).at = at(ribs[std::size_t(i)].foot), node(i, 1).at = at(ribs[std::size_t(i)].brow);
        // The third corner of a triangle: on the chart it lies as far from the other two as on the glass, on the side
        // away from the gate.
        const auto lay = [&](const Node& a, const Node& b, Node& c) {
            const V ab = b.at - a.at, ac = c.at - a.at;
            const float base = glm::length(ab), along = glm::dot(ac, ab) / base;
            const P e = (b.uv - a.uv) / base, off = P(e.y, -e.x) * -side; // from foot to brow, aft lies on one hand
            c.uv = a.uv + e * along + off * glm::length(ac - ab * (along / base));
        };
        node(0, 0).uv = P(0);
        node(0, 1).uv = P(0, glm::distance(node(0, 0).at, node(0, 1).at));
        // On each triangle the chart's x and y have one direction in space, a node takes the mean of those around it.
        const auto faces = [&](Node& a, Node& b, Node& c) {
            const glm::mat2 flat = glm::inverse(glm::mat2(b.uv - a.uv, c.uv - a.uv));
            const V ab = b.at - a.at, ac = c.at - a.at;
            const V x = ab * flat[0][0] + ac * flat[0][1], y = ab * flat[1][0] + ac * flat[1][1];
            for (Node* k : {&a, &b, &c}) k->across += x, k->up += y;
        };
        for (int i = 0; i + 1 < n; ++i) {
            lay(node(i, 0), node(i, 1), node(i + 1, 0));
            lay(node(i + 1, 0), node(i, 1), node(i + 1, 1));
            faces(node(i, 0), node(i, 1), node(i + 1, 0));
            faces(node(i + 1, 0), node(i, 1), node(i + 1, 1));
        }
        for (auto& k : s.nodes) {
            k.out = glm::normalize(glm::cross(k.across, k.up));
            k.across = glm::normalize(k.across - k.out * glm::dot(k.across, k.out));
            k.up = glm::cross(k.out, k.across);
        }
        // The chart's x runs forward to starboard: from the last rib to the first.
        if (side > 0)
            for (int up = 0; up < 2; ++up) std::reverse(&node(0, up), &node(0, up) + n);
        BentGlass g;
        g.whole = g.clear = std::move(s);
        g.bound();
        g.turn();
        return g;
    }

    // Round a corner the ways turn by up to a right angle. Then a coarse grid over the chart holds them. Off the glass
    // it goes on with those of the nearest place on it.
    struct Turn {
        P low{};
        int columns = 0, rows = 0;
        struct At {
            V at, across, up, out;
        };
        std::vector<At> at;
        static constexpr float pace = .05f; // m
    };
    Turn turns; // empty where `across` and `up` below will do
    void turn() {
        P low(1e9f), high(-1e9f);
        for (const auto& n : whole.nodes) low = glm::min(low, n.uv), high = glm::max(high, n.uv);
        turns.low = low;
        turns.columns = int(std::ceil((high.x - low.x) / Turn::pace)) + 2;
        turns.rows = int(std::ceil((high.y - low.y) / Turn::pace)) + 2;
        turns.at.clear();
        for (int y = 0; y < turns.rows; ++y)
            for (int x = 0; x < turns.columns; ++x) {
                const P p = low + Turn::pace * P(x, y);
                // The two ribs beside it, and its share of the way from the one to the other.
                float nearest = 1e9f;
                Turn::At best{};
                const auto off = [&](int i) { // m from the line of a rib, to one side of it
                    const P a = whole.node(i, 0).uv, d = glm::normalize(whole.node(i, 1).uv - a);
                    return glm::dot(p - a, P(d.y, -d.x));
                };
                const auto reach = [&](int i) { // m from the rib itself
                    const P a = whole.node(i, 0).uv, d = whole.node(i, 1).uv - a;
                    return glm::distance(p, a + d * std::clamp(glm::dot(p - a, d) / glm::dot(d, d), 0.f, 1.f));
                };
                for (int i = 0; i + 1 < whole.columns; ++i) {
                    const float a = off(i), b = off(i + 1);
                    const float share = std::abs(a - b) > 1e-6f ? std::clamp(a / (a - b), 0.f, 1.f) : 0.f;
                    const float far = glm::mix(reach(i), reach(i + 1), share);
                    if (far >= nearest) continue;
                    nearest = far;
                    const Node &l = whole.node(i, 0), &r = whole.node(i + 1, 0);
                    best = {glm::mix(glm::mix(l.at, r.at, share),
                                     glm::mix(whole.node(i, 1).at, whole.node(i + 1, 1).at, share), .5f),
                            glm::normalize(glm::mix(l.across, r.across, share)),
                            glm::normalize(glm::mix(l.up, r.up, share)), glm::normalize(glm::mix(l.out, r.out, share))};
                }
                turns.at.push_back(best);
            }
    }

    // Its outline from the edge of the whole sheet, and the ways.
    void bound() {
        const auto& s = whole;
        outline.clear();
        for (int x = 0; x < s.columns; ++x) outline.push_back(s.node(x, 0).uv);
        for (int y = 1; y < s.rows; ++y) outline.push_back(s.node(s.columns - 1, y).uv);
        for (int x = s.columns - 2; x >= 0; --x) outline.push_back(s.node(x, s.rows - 1).uv);
        for (int y = s.rows - 2; y > 0; --y) outline.push_back(s.node(0, y).uv);
        settle();
    }

    std::vector<P> outline; // of the water, against the clock seen from the cabin
    Sheet whole, clear;     // to its edge, and what its print leaves open from the inside
    Way across, up;

    // Fits the ways to the nodes of the whole sheet, by least squares.
    void settle() {
        const float n = float(whole.nodes.size());
        P mean(0);
        for (const auto& p : whole.nodes) mean += p.uv / n;
        glm::mat2 spread(0.f);
        std::array<V, 6> sums{};
        for (const auto& p : whole.nodes) {
            const P d = p.uv - mean;
            spread += glm::mat2(d * d.x, d * d.y);
            sums[0] += p.across / n, sums[1] += p.across * d.x, sums[2] += p.across * d.y;
            sums[3] += p.up / n, sums[4] += p.up * d.x, sums[5] += p.up * d.y;
        }
        const glm::mat2 turn = glm::inverse(spread);
        const auto way = [&](V middle, V x, V y) {
            const V dx = turn[0][0] * x + turn[0][1] * y, dy = turn[1][0] * x + turn[1][1] * y;
            return Way{{middle - dx * mean.x - dy * mean.y, dx, dy}};
        };
        across = way(sums[0], sums[1], sums[2]);
        up = way(sums[3], sums[4], sums[5]);
    }
};

} // namespace demo
