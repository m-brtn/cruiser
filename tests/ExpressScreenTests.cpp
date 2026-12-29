// The curved glass of the Sport Cruiser, its charts for the water and the pantographs on it (ExpressScreen.h).
#include "BoatGlass.h"
#include "WetPane.h"

#include <quench/assets/Model.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

namespace {
using namespace demo;
using V = glm::vec3;
using P = glm::vec2;

int failures = 0;
void check(bool ok, std::string_view what, double value = 0) {
    if (ok) return;
    ++failures;
    std::cerr << "FAIL " << what << "  " << value << '\n';
}

// Saltwind's Library/express_motion.py: places of Chart.place with their parameters, points and way up.
struct Spot {
    P chart, w;
    V at, up;
};
const Spot spots[]{
    {{0.00000f, 0.80000f}, {0.46347f, 0.39545f}, {0.63593f, 2.10571f, -2.21199f}, {-0.09336f, 0.40003f, 0.91173f}},
    {{0.55000f, 0.20000f}, {0.80347f, 0.00744f}, {1.19224f, 1.67999f, -2.61373f}, {-0.09122f, 0.42901f, 0.89868f}},
    {{0.62000f, 1.20000f}, {0.86225f, 0.50050f}, {1.15701f, 2.04230f, -1.69002f}, {-0.09634f, 0.37452f, 0.92220f}},
    {{-0.68000f, 0.30000f}, {0.00365f, 0.13651f}, {0.00528f, 1.92754f, -2.73554f}, {-0.07142f, 0.49606f, 0.86534f}},
    {{-0.60000f, 1.50000f}, {-0.02094f, 0.71864f}, {-0.02678f, 2.40368f, -1.64980f}, {-0.11784f, 0.30490f, 0.94507f}},
    {{0.30000f, 1.90000f}, {0.65306f, 0.90440f}, {0.80035f, 2.40733f, -1.12421f}, {-0.11842f, 0.30402f, 0.94528f}},
};
// The dip of the arms, both ends of the rubber on the chart and a point carried by the arm, the yoke, the three lengths of
// the blade and the link.
struct Mark {
    float share, dip;
    P low, high;
    std::array<V, 6> points;
};
constexpr std::array<std::pair<ExpressWipers::Part, V>, 6> probes{{{ExpressWipers::Arm, {.4f, .01f, .02f}},
                                                                   {ExpressWipers::Yoke, {.02f, .1f, -.005f}},
                                                                   {ExpressWipers::Middle, {.004f, .1f, .01f}},
                                                                   {ExpressWipers::Lower, {0, -.12f, .01f}},
                                                                   {ExpressWipers::Upper, {0, .17f, .01f}},
                                                                   {ExpressWipers::Link, {.6f, 0, 0}}}};
const Mark marks[]{
    {0.00000f, 0.06407f, {0.52403f, 0.19330f}, {0.54919f, 1.20190f}, {{{0.94894f, 1.85925f, -2.62686f}, {1.14790f, 1.93186f, -2.13270f}, {1.13443f, 1.91731f, -2.12892f}, {1.17395f, 1.70231f, -2.61936f}, {1.10278f, 2.08028f, -1.72475f}, {0.99483f, 1.87558f, -2.45703f}}}},
    {0.20000f, 0.01179f, {0.32496f, 0.32822f}, {0.34739f, 1.33160f}, {{{0.85498f, 1.92520f, -2.59395f}, {0.95821f, 2.06671f, -2.07009f}, {0.94515f, 2.05119f, -2.06590f}, {0.98550f, 1.83616f, -2.55625f}, {0.91204f, 2.20977f, -1.65991f}, {0.85932f, 1.97099f, -2.41211f}}}},
    {0.50000f, -0.01557f, {-0.01460f, 0.41818f}, {0.00798f, 1.41756f}, {{{0.69167f, 1.99044f, -2.58935f}, {0.62821f, 2.19755f, -2.06761f}, {0.61635f, 2.18116f, -2.06291f}, {0.65687f, 1.96220f, -2.55154f}, {0.58410f, 2.33520f, -1.65490f}, {0.62389f, 2.06389f, -2.41019f}}}},
    {0.80000f, 0.02811f, {-0.36260f, 0.36389f}, {-0.34121f, 1.36748f}, {{{0.52213f, 2.00540f, -2.63614f}, {0.28776f, 2.22149f, -2.16943f}, {0.27723f, 2.20650f, -2.16488f}, {0.31800f, 1.97405f, -2.64727f}, {0.24805f, 2.36551f, -1.75842f}, {0.38133f, 2.08159f, -2.48304f}}}},
    {1.00000f, 0.08728f, {-0.57335f, 0.25062f}, {-0.55705f, 1.26018f}, {{{0.41907f, 1.98780f, -2.69489f}, {0.08344f, 2.17959f, -2.29211f}, {0.07337f, 2.16660f, -2.28808f}, {0.11576f, 1.92150f, -2.76405f}, {0.04525f, 2.33375f, -1.88477f}, {0.23587f, 2.05258f, -2.57082f}}}},
};

void repeatsSaltwind() {
    for (const auto& spot : spots) {
        const auto p = ExpressScreen::place(spot.chart);
        check(glm::distance(p.w, spot.w) < 2e-4f, "a place on the chart", glm::distance(p.w, spot.w));
        check(glm::distance(ExpressScreen::at(p.w), spot.at) < 3e-4f, "where it lies", spot.chart.x);
        check(glm::distance(p.up, spot.up) < 2e-3f, "its way up", spot.chart.x);
        check(glm::distance(ExpressScreen::on(spot.w, {0, .8f}), spot.chart) < 1e-3f, "and back", spot.chart.x);
    }
    const auto& w = ExpressWipers::get();
    for (const auto& mark : marks) {
        check(std::abs(w.dip(mark.share) - mark.dip) < 5e-4f, "the arms dip", w.dip(mark.share) - mark.dip);
        for (const float side : {1.f, -1.f}) {
            const auto e = w.edge(mark.share, side);
            const P turn(side, 1);
            check(glm::distance(e.low * turn, mark.low) < 1e-3f && glm::distance(e.high * turn, mark.high) < 1e-3f,
                  "the rubber on the chart", mark.share);
        }
        const auto pose = w.pose(mark.share);
        const auto joints = w.palette(mark.share, 0.f);
        for (std::size_t i = 0; i < probes.size(); ++i) {
            const auto [part, p] = probes[i];
            check(glm::distance(pose[part](p), mark.points[i]) < 5e-4f, "place of a part",
                  glm::distance(pose[part](p), mark.points[i]));
            const V rest = w.rest()[part](p), mirror(-1, 1, 1);
            check(glm::distance(V(joints[part] * glm::vec4(rest, 1)), mark.points[i]) < 5e-4f, "a joint", mark.share);
            check(glm::distance(V(joints[part + ExpressWipers::Parts] * glm::vec4(rest * mirror, 1)),
                                mark.points[i] * mirror) < 5e-4f,
                  "its mirror image", mark.share);
        }
    }
}

// The rubber stays on the glass from end to end and on its own half.
void wipes(const BoatGlass::Pane& pane, const WetPane& water) {
    const auto low = pane.clear[0].y, high = pane.clear[2].y;
    float least = 1, most = 0;
    for (int i = 0; i <= 200; ++i) {
        const auto e = pane.edge(float(i) / 200.f);
        for (int k = 0; k <= 10; ++k)
            check(water.holds(glm::mix(e.low, e.high, .1f * float(k))), "the rubber stays on the glass", i);
        check(std::abs(glm::distance(e.low, e.high) - 1.f) < .01f, "a metre of rubber", glm::distance(e.low, e.high));
        check(pane.side * e.low.x > -.62f, "the blades of both sides keep apart", e.low.x);
        least = std::min(least, e.low.y), most = std::max(most, e.high.y);
    }
    check(low < high && most - least > 1.1f, "it wipes most of the height", most - least);
}

// The sheets lie in the exported panes at every level, and each corner of the water is a corner of the glass.
void inTheModel(const BoatGlass& boat, const std::filesystem::path& vessels) {
    constexpr V origin{0, -1.04f, .22755146f}; // HelmStation::express
    const auto readPane = [&](const char* name, int lod) {
        std::ifstream in(vessels / (std::string("sport-cruiser-") + name + "-lod" + std::to_string(lod) + ".qmodel"),
                         std::ios::binary);
        const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        return quench::assets::readModel(bytes);
    };
    constexpr std::array names{"port-screen", "stbd-screen", "port-pane", "port-pane", "stbd-pane", "stbd-pane"};
    for (std::size_t i = 0; i < boat.panes.size(); ++i)
        for (int lod = 0; lod < 4; ++lod) {
            const auto model = readPane(names[i], lod);
            check(bool(model), "her glass can be read", lod);
            if (!model) continue;
            const auto& sheet = boat.panes[i].bent->whole;
            // Every vertex of the pane on this chart lies on the sheet.
            float off = 0, reach = 0;
            for (const auto& mesh : model->meshes)
                for (const auto& v : mesh.vertices) {
                    const V p = v.position + origin;
                    float nearest = 1e9f;
                    const BentGlass::Node* node = nullptr;
                    for (const auto& n : sheet.nodes)
                        if (const float d = glm::distance(n.at, p); d < nearest) nearest = d, node = &n;
                    if (i >= 2 && nearest > .14f) continue; // of the other pane of this side
                    reach = std::max(reach, nearest);
                    off = std::max(off, std::abs(glm::dot(p - node->at, node->out)));
                }
            check(reach < .2f, "the sheet covers the pane, m", reach);
            check(off < .012f, "the pane lies on the sheet, m", off);
        }
}
} // namespace

int main(int argc, char** argv) {
    repeatsSaltwind();
    const auto from = std::chrono::steady_clock::now();
    const auto boat = BoatGlass::express();
    const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
    std::cout << "the glass of the Sport Cruiser is laid out in " << took << " ms\n";
    check(boat.panes.size() <= BoatGlass::most, "a boat has a few panes", double(boat.panes.size()));
    for (const auto& pane : boat.panes) {
        const auto begins = std::chrono::steady_clock::now();
        const WetPane water{std::span<const P>(pane.bent->outline), 1};
        const double lays = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begins).count();
        const auto& s = pane.bent->whole;
        std::cout << water.area() << " m2, " << water.columns() << " x " << water.rows() << " cells, " << lays << " ms\n";
        check(water.holds(s.node(s.columns / 2, s.rows / 2).uv), "it holds its middle");
        for (const auto& n : s.nodes) {
            check(n.up.y > .2f, "up is up", n.up.y); // the brow lies nearly flat
            check(std::abs(glm::dot(n.across, n.up)) < 1e-3f && std::abs(glm::dot(n.across, n.out)) < 1e-3f, "true axes");
            // The ways of the whole pane stand for those at its nodes.
            const V pull(0, -9.81f, 0);
            const P there(glm::dot(pull, n.across), glm::dot(pull, n.up));
            const P by = pane.along(pull) + P(glm::dot(pane.turns(pull)[0], n.uv), glm::dot(pane.turns(pull)[1], n.uv));
            check(glm::distance(there, by) < 1.5f, "the weight along the glass, m/s2", glm::distance(there, by));
        }
        // A metre on the chart is one on the glass.
        for (int y = 0; y < s.rows; ++y)
            for (int x = 1; x < s.columns; ++x) {
                const auto &a = s.node(x - 1, y), &b = s.node(x, y);
                const float ratio = glm::distance(a.uv, b.uv) / glm::distance(a.at, b.at);
                check(std::abs(ratio - 1.f) < .03f, "a metre is a metre", ratio);
            }
        if (pane.wipes()) wipes(pane, water);
    }
    if (argc > 1) inTheModel(boat, argv[1]);
    if (!failures) std::cout << "express_screen passed\n";
    return failures ? 1 : 0;
}
