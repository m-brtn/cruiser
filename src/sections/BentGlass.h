#pragma once

// A pane that is not flat, rolled out for the water on it. WetPane.h follows the water on a flat chart in metres, and a
// sheet of nodes says where each place of the chart lies on the glass and which way it faces there.
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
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
            for (const std::size_t i : {0u, 1u, 3u, 2u}) s.nodes.push_back({V(corners[i], 0), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, corners[i]});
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
                s.nodes.push_back({p, across, glm::cross(n, across), n, {glm::dot(p - middle, x), glm::dot(p - middle, y)}});
            }
        return s;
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
