// The windscreens of the open boats with a gate: the wings that unroll round their corners, the pane that swings and
// what the air, the rain and a folding top do to the water on them (OpenScreen.h, BoatGlass::open).
#include "BoatGlass.h"
#include "WetPane.h"

#include <quench/assets/Model.h>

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

struct Boat {
    std::string_view name;
    const ScreenGate::Posts& posts;
    const OpenScreen::Ribs& ribs;
    V origin; // of her pack from the waterline
};
const Boat boats[]{{"jet-190", ScreenGate::jet, OpenScreen::jet, {0, -.34f, 0}},
                   {"bowrider", ScreenGate::bowrider, OpenScreen::bowrider, {0, -.385f, .019442f}}};

void unrolls(const Boat& boat, const BoatGlass& glass) {
    for (std::size_t i = 1; i < glass.panes.size(); ++i) {
        const float side = i == 1 ? 1.f : -1.f;
        const auto& pane = glass.panes[i];
        const auto& s = pane.bent->whole;
        float area = 0;
        for (int x = 0; x + 1 < s.columns; ++x) {
            const std::array<const BentGlass::Node*, 4> n{&s.node(x, 0), &s.node(x + 1, 0), &s.node(x, 1),
                                                          &s.node(x + 1, 1)};
            // All edges and the diagonal along which it was laid out keep their length.
            for (const auto& [a, b] :
                 {std::pair{0, 1}, {2, 3}, {0, 2}, {1, 3}, side > 0 ? std::pair{0, 3} : std::pair{1, 2}}) {
                const float ratio = glm::distance(n[a]->uv, n[b]->uv) / glm::distance(n[a]->at, n[b]->at);
                check(std::abs(ratio - 1.f) < 2e-3f, "a metre is a metre", ratio);
            }
            const P d = n[3]->uv - n[0]->uv, e = n[2]->uv - n[1]->uv;
            check(d.x * e.y - d.y * e.x > 0, "no piece is turned over", x);
            area += .5f * (d.x * e.y - d.y * e.x);
        }
        for (const auto& n : s.nodes) {
            check(std::abs(glm::dot(n.across, n.up)) < 1e-4f && std::abs(glm::length(n.up) - 1.f) < 1e-4f, "true axes");
            check(n.out.y > -.05f && n.out.x * side > -.02f, "it faces out", n.out.x);
            check(n.at.x * side > 0, "on its own side", n.at.x);
        }
        // Beside the gate it faces ahead, at its end abeam.
        const auto &fore = s.node(side > 0 ? s.columns - 1 : 0, 0), &aft = s.node(side > 0 ? 0 : s.columns - 1, 0);
        check(fore.out.z < -.55f && std::abs(aft.out.z) < .15f && aft.at.z > fore.at.z + 1.5f, "round the corner",
              aft.out.z);
        check(glm::length(fore.uv) < 1e-5f && aft.uv.x * side < -1.f, "aft lies to one hand", aft.uv.x);
        const WetPane water{std::span<const P>(pane.bent->outline), 1};
        check(std::abs(water.area() - area) < .02f * area, "the water covers it", water.area() / area);
        const auto& other = glass.panes[3 - i].bent->whole;
        for (int x = 0; x < s.columns; ++x)
            for (int y = 0; y < 2; ++y)
                check(glm::distance(s.node(x, y).uv * P(-1, 1), other.node(s.columns - 1 - x, y).uv) < 1e-4f,
                      "both sides alike", x);
        std::cout << boat.name << ": " << area << " m2 of glass, " << water.columns() << " x " << water.rows()
                  << " cells\n";
    }
}

quench::Result<quench::assets::ModelData> read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    return quench::assets::readModel(bytes);
}

// Each corner of the exported glass lies on a pane, at every level.
void inTheModel(const Boat& boat, const BoatGlass& glass, const std::filesystem::path& vessels) {
    for (int lod = 0; lod < 4; ++lod)
        for (const auto* part : {"-hull", "-gate"}) {
            const auto model =
                read(vessels / (std::string(boat.name) + part + "-lod" + std::to_string(lod) + ".qmodel"));
            check(bool(model), "her glass can be read", lod);
            if (!model) continue;
            float off = 0, reach = 0;
            int count = 0;
            for (const auto& mesh : model->meshes) {
                if (model->materials.at(mesh.material).name != "Cruiser / Screen") continue;
                for (const auto& v : mesh.vertices) {
                    const V p = v.position + boat.origin;
                    ++count;
                    if (part[1] == 'g') {
                        const auto& pane = glass.panes[0];
                        const P at = pane.on(p);
                        off = std::max(off, std::abs(glm::dot(p - pane.foot, pane.out)));
                        reach = std::max({reach, std::abs(at.x) - pane.corners[1].x, -at.y, at.y - pane.corners[2].y});
                        continue;
                    }
                    const auto& s = glass.panes[p.x > 0 ? 1 : 2].bent->whole;
                    float nearest = 1e9f;
                    const BentGlass::Node* node = nullptr;
                    for (const auto& n : s.nodes)
                        if (const float d = glm::distance(n.at, p); d < nearest) nearest = d, node = &n;
                    reach = std::max(reach, nearest);
                    off = std::max(off, std::abs(glm::dot(p - node->at, node->out)));
                }
            }
            check(count >= 4, "she has glass there", count);
            check(off < .013f, "it lies on its pane, m", off);
            // The second level has corners of its own between two ribs.
            check(reach < .09f, "the pane covers it, m", reach);
        }
}

void air(const BoatGlass& glass) {
    using Field = WetPane::Air::Field;
    Field f;
    const V weight(0, -9.81f, 0), ahead(0, 0, 14.f), rest(0, -6.5f, 0), fast(0, -6.5f, 14.f);
    const auto at = [&](const BoatGlass::Pane& pane, P p, auto what) { return f.mixed(p, what); };
    for (std::size_t i = 1; i < 3; ++i) {
        const auto& pane = glass.panes[i];
        const auto& s = pane.bent->whole;
        const auto place = [&](int rib) {
            const int x = i == 1 ? s.columns - 1 - rib : rib;
            return .5f * (s.node(x, 0).uv + s.node(x, 1).uv);
        };
        const P fore = place(2), side = place(24);
        check(BoatGlass::exposed(f, pane, ahead, fast, weight, nullptr) > 1.f, "the front meets the rain");
        check(at(pane, fore, &Field::Push::into) > 8.f && std::abs(at(pane, side, &Field::Push::into)) < 3.f,
              "the flank lies along the air", at(pane, side, &Field::Push::into));
        check(at(pane, fore, &Field::Push::rain) > 3.f * at(pane, side, &Field::Push::rain), "and gets less",
              at(pane, side, &Field::Push::rain));
        // Everywhere the weight draws the water down the glass, and on the flank the air drives it aft.
        check(at(pane, fore, &Field::Push::pull).y < -5.f, "down in front", at(pane, fore, &Field::Push::pull).y);
        const P down = at(pane, side, &Field::Push::pull), aft = at(pane, side, &Field::Push::wind);
        check(glm::length(down) > 8.f, "down on the flank", glm::length(down));
        check(glm::length(aft) > 9.f && aft.x * (i == 1 ? -1.f : 1.f) > 4.f, "aft on the flank", aft.x);
        // At rest nothing falls through the folding top. Fast ahead the rain comes in under its front.
        const BoatGlass::Top top{-1.985f, 1.22f, 1.f, 2.02f};
        check(BoatGlass::exposed(f, pane, {}, rest, weight, &top) == 0.f || at(pane, fore, &Field::Push::rain) == 0.f,
              "dry under the top");
        check(BoatGlass::exposed(f, pane, ahead, fast, weight, &top) > 0.f && at(pane, fore, &Field::Push::rain) > .3f,
              "wet at speed", at(pane, fore, &Field::Push::rain));
        // The water adds up on such a chart too.
        WetPane water{std::span<const P>(pane.bent->outline), 7};
        const float most = BoatGlass::exposed(f, pane, ahead, fast, weight, nullptr);
        for (int k = 0; k < 600; ++k) {
            WetPane::Air on{.rain = .0097f * most,
                            .spray = k == 60 ? 20.f : 0.f,
                            .still = pane.still.value_or(P(0)),
                            .half = pane.half};
            on.field = &f;
            water.step(1 / 60.f, on);
        }
        const double balance = water.landed() - water.drained() - water.water();
        check(water.landed() > 0 && std::abs(balance) < .02 * water.landed(), "it adds up", balance / water.landed());
    }
}

void swings(const Boat& boat, const BoatGlass& glass) {
    const auto shut = BoatGlass::swung(glass.panes[0], ScreenGate::pose(boat.posts, 0)[0]),
               open = BoatGlass::swung(glass.panes[0], ScreenGate::pose(boat.posts, 1)[0]);
    check(glm::distance(shut.foot, boat.posts.sill) < 1e-5f && shut.out.z < -.5f, "shut it stands in the screen");
    check(glm::dot(shut.out, open.out) < -.99f, "open it lies on its face", glm::dot(shut.out, open.out));
    check(open.foot.x < -.45f && glm::dot(open.y, shut.y) > .999f, "over the port wing", open.foot.x);
    const auto half = BoatGlass::swung(glass.panes[0], ScreenGate::pose(boat.posts, .5f)[0]);
    check(std::abs(glm::determinant(glm::mat3(half.frame())) - 1.f) < 1e-4f, "on its way it keeps its shape");
    // The weight draws the water down it wherever it stands.
    for (const auto& pane : {shut, half, open}) check(pane.along({0, -9.81f, 0}).y < -5.f, "down the pane");
}

// The glass before the open helm of Gale 38: one piece, open to the sky, without a gate.
void flybridge(const std::filesystem::path& vessels) {
    const auto& glass = BoatGlass::pilot();
    check(!glass.gate && glass.panes.size() == BoatGlass::pilotUpper + 1, "she has twelve");
    for (std::size_t i = 0; i < glass.panes.size(); ++i)
        check(glass.panes[i].exposes == (i == BoatGlass::pilotUpper), "one glass under the sky", double(i));
    const auto& pane = glass.panes[BoatGlass::pilotUpper];
    const auto& s = pane.bent->whole;
    for (const auto& n : s.nodes) check(n.out.z < -.8f && n.out.y > .3f, "it faces ahead and up", n.out.z);
    const V middle = s.node(s.columns / 2, 0).at;
    check(std::abs(middle.x) < 1e-4f && std::abs(pane.along({0, -9.81f, 0}).x) < 1.f, "upright", middle.x);

    // Rain at rest and under way lands on it, and the water adds up. Fast ahead the air holds it up against its weight.
    WetPane::Air::Field f;
    const V weight(0, -9.81f, 0);
    const P mid = .5f * (s.node(s.columns / 2, 0).uv + s.node(s.columns / 2, 1).uv);
    for (const float speed : {0.f, 12.f}) {
        const V ahead(0, 0, speed), drops(0, -6.5f, speed);
        const float most = BoatGlass::exposed(f, pane, ahead, drops, weight, nullptr);
        check(most > (speed > 0 ? 1.5f : .3f), "the rain meets it", most);
        check(f.mixed(mid, &WetPane::Air::Field::Push::pull).y < -7.f, "down the pane");
        WetPane water{std::span<const P>(pane.bent->outline), 3};
        for (int k = 0; k < 900; ++k) {
            WetPane::Air on{.rain = .0097f * most, .still = pane.still.value_or(P(0)), .half = pane.half};
            on.field = &f;
            water.step(1 / 60.f, on);
        }
        const double balance = water.landed() - water.drained() - water.dried() - water.water();
        check(water.drops().size() > 100, "drops stand on it", double(water.drops().size()));
        check(std::abs(balance) < 1e-4 * water.landed() + .5, "it adds up", balance / water.landed());
    }
    if (vessels.empty()) return;
    for (int lod = 0; lod < 4; ++lod) {
        const auto model = read(vessels / ("pilot-boat-deflector-lod" + std::to_string(lod) + ".qmodel"));
        check(bool(model), "her glass can be read", lod);
        if (!model) continue;
        float off = 0;
        int count = 0;
        for (const auto& mesh : model->meshes)
            for (const auto& v : mesh.vertices) {
                float nearest = 1e9f;
                for (const auto& n : s.nodes) nearest = std::min(nearest, glm::distance(n.at, v.position - V(0, 1.3f, 0)));
                off = std::max(off, nearest);
                ++count;
            }
        check(count >= 4 && off < .002f, "its corners are those of the model, m", off);
    }
}
} // namespace

int main(int argc, char** argv) {
    for (const auto& boat : boats) {
        const auto glass = BoatGlass::open(boat.posts, boat.ribs);
        check(glass.panes.size() == 3 && glass.gate == &boat.posts, "a gate between two wings");
        unrolls(boat, glass);
        air(glass);
        swings(boat, glass);
        if (argc > 1) inTheModel(boat, glass, argv[1]);
    }
    flybridge(argc > 1 ? argv[1] : "");
    if (!failures) std::cout << "open_screen passed\n";
    return failures ? 1 : 0;
}
