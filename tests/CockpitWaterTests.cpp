#include "CockpitWater.h"
#include "FleetBoat.h"
#include "HarbourBoat.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>

namespace {
using namespace demo;
using namespace demo::cockpit;

// Cross the published skin at water heights in the local boat frame.
// This remains valid as the hull and its dry volume pitch and roll together.
constexpr int stations = 256, levels = 24;
struct Slice {
    std::array<float, stations + 1> left{}, right{};

    void segment(glm::vec3 a, glm::vec3 b, const Cut& c) {
        if (a.z > b.z) std::swap(a, b);
        if (a.z == b.z || b.z < c.bow || a.z > c.stern) return;
        const float dz = (c.stern - c.bow) / stations;
        // Two faces that share an edge round its crossing differently. Without the margin a station between them is
        // lost.
        const int start = std::max(0, int(std::ceil((a.z - c.bow) / dz - 1e-3f)));
        const int end = std::min(stations, int(std::floor((b.z - c.bow) / dz + 1e-3f)));
        for (int i = start; i <= end; ++i) {
            const float x = glm::mix(a.x, b.x, (c.bow + dz * i - a.z) / (b.z - a.z));
            left[i] = std::max(left[i], -x);
            right[i] = std::max(right[i], x);
        }
    }

    void include(const auto& mesh, glm::vec3 origin, float y, const Cut& c) {
        for (std::size_t k = 0; k + 2 < mesh.indices.size(); k += 3) {
            glm::vec3 v[3], hit[2];
            for (int i = 0; i < 3; ++i) v[i] = mesh.vertices.at(mesh.indices[k + i]).position - origin;
            unsigned n = 0;
            for (int i = 0; i < 3; ++i) {
                const auto a = v[i], b = v[(i + 1) % 3];
                if ((a.y < y) != (b.y < y)) hit[n++] = glm::mix(a, b, (y - a.y) / (b.y - a.y));
            }
            if (n == 2) segment(hit[0], hit[1], c);
        }
    }
};

// The outside clearance test also accepts a cut that ends below a crest.
// Check the occupied side of the skin too, from the sole to just below the
// gunwale, including both sides of the chairs and the centre passage.
bool jetWalkway() {
    const auto inside = [](float x, float y, float z) {
        if (z <= jet.bow || z >= jet.stern || y <= jet.bottom || y >= jet.top) return false;
        const float u = 4.f * (z - jet.bow) / (jet.stern - jet.bow);
        const int k = std::min(int(u), 3);
        return std::abs(x) < glm::mix(jet.widths[k], jet.widths[k + 1], u - k);
    };
    for (int i = 0; i <= 100; ++i) {
        const float z = glm::mix(-1.24f, .86f, i * .01f);
        const float x = z < -.6f ? .23f : .84f;
        for (const float side : {-x, x})
            if (!inside(side, .174f, z) || !inside(side, .735f, z)) {
                std::cerr << "Jet 190 exposed cockpit at " << side << ", " << z << '\n';
                return false;
            }
    }
    // The aft step is open to the sea. Do not mask water on it, below
    // the keel or above the top of the coaming.
    if (inside(0, .24f, 1.55f) || inside(0, -.34f, 0) || inside(0, .86f, 0)) {
        std::cerr << "Jet 190 cut extends past the cockpit\n";
        return false;
    }
    return true;
}

int checks = 0;
bool verify(const std::string& tag, const Cut& c, auto add) {
    if (c.bottom >= c.top || c.bow >= c.stern) return false;
    float margin = 100.f;
    for (int level = 0; level <= levels; ++level) {
        const float y = glm::mix(c.bottom, c.top - c.brim, float(level) / levels);
        Slice s;
        add(s, y);
        for (int i = 0; i <= stations; ++i) {
            const float index = 4.f * i / stations;
            const int k = std::min(3, int(index));
            const float width = glm::mix(c.widths[k], c.widths[k + 1], index - k);
            if (width < 0) continue; // ahead of a raked stem: nothing is cut there
            margin = std::min(margin, std::min(s.left[i], s.right[i]) - width);
            if (width <= 0 || margin < .02f) {
                std::cerr << tag << " margin " << margin << " m at height " << y << ", station " << i << '\n';
                return false;
            }
            checks += 2;
        }
    }
    std::cout << tag << " minimum clearance " << margin << " m\n";
    return true;
}

bool legacy(const std::string& tag, const Cut& c, const auto&... meshes) {
    return verify(tag, c, [&](Slice& s, float y) { (s.include(meshes, glm::vec3(0), y, c), ...); });
}

// The tunnel of a bow thruster runs through the hull from side to side. The skin beside it stands for it.
struct Tunnel {
    float bow = 0, stern = 0, bottom = 0, top = 0;
    void close(Slice& s, float y, const Cut& c) const {
        if (y < bottom || y > top) return;
        const auto station = [&](float z) {
            return std::clamp(int(std::floor((z - c.bow) / (c.stern - c.bow) * stations)), 0, stations);
        };
        for (int i = station(bow) + 1, ahead = i - 1; i <= station(stern); ++i) {
            s.left[i] = std::max(s.left[i], s.left[ahead]);
            s.right[i] = std::max(s.right[i], s.right[ahead]);
        }
    }
};

bool checkModel(const std::filesystem::path& dir, std::string name, const Cut& c, glm::vec3 origin,
                std::string fittings = {}, const Tunnel& tunnel = {}) {
    for (int lod = 0; lod < 4; ++lod) {
        const auto suffix = "-lod" + std::to_string(lod) + ".qmodel";
        const auto read = [&](const std::string& part) {
            std::ifstream in(dir / (part + suffix), std::ios::binary);
            const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
            return quench::assets::readModel(bytes);
        };
        const auto model = read(name);
        if (!model || model->meshes.empty()) {
            std::cerr << "Missing hull " << name + suffix << '\n';
            return false;
        }
        // Fixed portlights and the rub rail close the two openings in
        // the paint. The running surface can change level independently.
        auto include = [&](Slice& s, float y) {
            for (const auto& mesh : model->meshes) s.include(mesh, origin, y, c);
            if (tunnel.stern != tunnel.bow) tunnel.close(s, y, c);
        };
        if (fittings.empty()) {
            if (!verify(name + suffix, c, include)) return false;
            continue;
        }
        const auto trim = read(fittings);
        if (!trim || trim->meshes.empty()) return false;
        if (!verify(name + suffix, c, [&](Slice& s, float y) {
                include(s, y);
                for (const auto& mesh : trim->meshes) {
                    const auto& finish = trim->materials.at(mesh.material).name;
                    if (finish == "Cruiser / Bonded glass" || finish == "Cruiser / Stainless" ||
                        finish == "Cruiser / Fittings")
                        s.include(mesh, origin, y, c);
                }
            }))
            return false;
    }
    return true;
}

// The port, starboard and masthead optics travel in the same model as
// the Angler skin. Check their colours and seat locations independently
// of the open boundary between the coaming and deck.
bool navigationOptics(const auto& mesh) {
    std::array<unsigned, 3> samples{};
    for (const auto& v : mesh.vertices) {
        const auto p = v.position - anglerOrigin;
        if (std::abs(p.x) < .06f) {
            if (std::abs(p.y - 2.987f) > .039f || std::abs(p.z + .44f) > .052f || std::min(v.color.r, v.color.g) < .7f)
                return false;
            ++samples[2];
        } else {
            const bool port = p.x < 0.f;
            const float r = glm::length(glm::vec2{std::abs(p.x) - 1.091f, p.z + .44f});
            if (std::abs(p.y - 2.553f) > .03f || r < .075f || r > .083f || (v.color.r > v.color.g) != port)
                return false;
            ++samples[port ? 0 : 1];
        }
    }
    return std::ranges::all_of(samples, [](auto n) { return n >= 12; });
}

// The shell is one continuous member from the pad to the sheer.
// Merge the duplicate corners at hard edges and UV breaks to find its
// open boundary. Every such edge must have a matching cap in the deck.
bool anglerJoints(const std::filesystem::path& dir) {
    using Point = std::array<int, 3>;
    using Edge = std::pair<Point, Point>;
    for (int lod = 0; lod < 4; ++lod) {
        std::map<Edge, int> hull, deck;
        bool optics = false;
        auto inspect = [&](const char* name, auto& edges) -> bool {
            const auto file = dir / ("angler-" + std::string(name) + "-lod" + std::to_string(lod) + ".qmodel");
            std::ifstream in(file, std::ios::binary);
            const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
            const auto model = quench::assets::readModel(bytes);
            if (!model || model->meshes.empty()) return false;
            for (const auto& m : model->meshes) {
                if (model->materials.at(m.material).name == "Cruiser / Lens") {
                    if (optics || !navigationOptics(m)) return false;
                    optics = true;
                    continue;
                }
                auto point = [&](size_t i) {
                    const auto v = glm::round((m.vertices[m.indices[i]].position - anglerOrigin) * 10000.f);
                    return Point{int(v.x), int(v.y), int(v.z)};
                };
                for (size_t t = 0; t + 2 < m.indices.size(); t += 3)
                    for (int k = 0; k < 3; ++k) {
                        auto a = point(t + k), b = point(t + (k + 1) % 3);
                        if (b < a) std::swap(a, b);
                        if (a != b) ++edges[{a, b}];
                    }
            }
            return true;
        };
        if (!inspect("hull", hull) || !optics || !inspect("deck", deck)) return false;
        int contacts = 0, missing = 0;
        for (auto& [edge, num] : hull) {
            if (num == 2) continue;
            const auto [a, b] = edge;
            // Along the sheer, and down the cut in the transom to the sill of the engine well.
            const bool well = std::min(a[2], b[2]) >= 42000;
            if (num == 1 && deck.contains(edge) && std::min(a[1], b[1]) >= (well ? 4050 : 6200)) {
                ++contacts;
                continue;
            }
            if (missing++ < 5)
                std::cerr << "Hull joint " << num << " at " << a[0] << " " << a[1] << " " << a[2] << " to " << b[0]
                          << " " << b[1] << " " << b[2] << '\n';
        }
        std::cout << "Angler L" << lod << " shared cap edges " << contacts << ", unmatched " << missing << '\n';
        if (missing || contacts < 46) return false;
    }
    return true;
}
// Check the actual strips sent to Quench. Both cameras share the deck but the centres of their cuts differ.
bool squallSteps(const auto& model, int lod) {
    const auto outside = squall.fit(glm::mat4(1.f)), inside = squallCabin.fit(glm::mat4(1.f));
    const auto covered = [](const auto& hull, glm::vec3 p) {
        p -= glm::vec3(hull.transform[3]);
        if (std::abs(p.y) >= hull.halfHeight) return false;
        const float x = std::abs(p.x);
        for (const auto& s : hull.shelves)
            if (p.y > s.bottom && p.z > s.bow && p.z < s.stern && x < s.outer &&
                x >= s.inner + s.innerSlope * (p.z - s.bow))
                return true;
        return false;
    };
    // Test the edges of the foam, including the corners of the slanting steps. A check at the middle of
    // each triangle can miss the whole exposed strip beside the tube.
    int seen[2]{};
    for (const auto& mesh : model.meshes) {
        if (model.materials.at(mesh.material).name != "Cruiser / Squall trim") continue;
        for (const auto& v : mesh.vertices) {
            const auto p = v.position - squallOrigin;
            const bool aisle = p.z > .18f && p.z < 2.85f && p.y > -.027f && p.y < -.012f && std::abs(p.x) > .85f;
            const bool upper = p.z > 3.04f && p.z < 3.54f && p.y > .54f && p.y < .57f && std::abs(p.x) < 1.07f;
            const bool lower = p.z > 3.60f && p.z < 3.9f && p.y > .17f && p.y < .19f;
            if (!aisle && !upper && !lower) continue;
            if (!covered(outside, p) || !covered(inside, p)) {
                std::cerr << "Squall 33 L" << lod << " exposed tread at " << p.x << ", " << p.y << ", " << p.z << '\n';
                return false;
            }
            seen[p.x > 0] |= aisle ? 1 : upper ? 2 : 4;
        }
    }
    if (seen[0] != 7 || seen[1] != 7) {
        std::cerr << "Squall 33 L" << lod << " missing aisle or step samples\n";
        return false;
    }
    // At its lowest edge each strip must start inside the skin or tube, even at the last station.
    for (const auto& s : squallDeck) {
        Cut span{};
        span.bow = s.bow;
        span.stern = s.stern;
        Slice skin;
        for (const auto& mesh : model.meshes) skin.include(mesh, squallOrigin, s.bottom, span);
        for (int i = 0; i <= stations; ++i)
            if (std::min(skin.left[i], skin.right[i]) < s.outer + .02f) {
                std::cerr << "Squall 33 L" << lod << " cut outside the skin at height " << s.bottom << ", station " << i
                          << '\n';
                return false;
            }
    }
    // Keep the sea below the steps, in the engine gap, along the slant and behind the tubes.
    for (auto p : {glm::vec3{.80f, .12f, 3.72f}, {.58f, .3f, 3.58f}, {.72f, .22f, 3.82f}, {1.15f, .22f, 4.30f}})
        if (covered(outside, p) || covered(inside, p)) {
            std::cerr << "Squall 33 cut in open water at " << p.x << ", " << p.y << ", " << p.z << '\n';
            return false;
        }
    return true;
}

// Her soles lie under the waterline: no sea may stand on any of them. At every height the cut has to keep inside her
// skin, or a hole would show beside her vee.
bool squallSoles(const std::filesystem::path& dir) {
    const float widest = Rib::tubes.back().centre.y + FleetBoat::hullCentre;
    for (float height = -.44f; height < widest; height += .035f) {
        Cut slice = squall;
        slice.vee = 0;
        slice.bottom = height - .005f;
        slice.top = height + .005f;
        for (int k = 0; k < 5; ++k) slice.widths[k] = halfWidth(squall, k, height + .005f);
        if (!checkModel(dir, "squall-33-hull", slice, squallOrigin, {}, {-3.80f, -3.64f, -.44f, -.24f})) return false;
    }
    const auto across = [](const Cut& cut, float z, float height) {
        const float u = 4.f * (z - cut.bow) / (cut.stern - cut.bow);
        const int k = std::clamp(int(u), 0, 3);
        return glm::mix(halfWidth(cut, k, height), halfWidth(cut, k + 1, height), u - k);
    };
    // From the widest place of the tube upward the edge stands on its outer side: over its crown and short of its beam.
    for (const auto& tube : Rib::tubes) {
        const float z = tube.centre.z;
        if (z < -1.9f || z > squall.stern) continue; // ahead of that the deck closes the box
        const float width = across(squall, z, widest);
        if (width < tube.centre.x || width > tube.centre.x + Rib::tubeRadius) {
            std::cerr << "Squall 33 cut beside her tube at " << z << '\n';
            return false;
        }
    }
    // Both cuts end over the crest, the one for an eye in the wheelhouse at its roof.
    const float crest = Rib::tubes.back().centre.y + FleetBoat::hullCentre + Rib::tubeRadius;
    if (squall.top < crest + .2f || squallCabin.top < 1.9f) return false;
    const auto read = [&](int lod) {
        std::ifstream in(dir / ("squall-33-hull-lod" + std::to_string(lod) + ".qmodel"), std::ios::binary);
        const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        return quench::assets::readModel(bytes);
    };
    for (int lod = 3; lod > 0; --lod) {
        const auto level = read(lod);
        if (!level || !squallSteps(*level, lod)) return false;
    }
    const auto model = read(0);
    if (!model || !squallSteps(*model, 0)) return false;
    // From inside the box ends behind the walls of the wheelhouse and the cabin, up to the height of a man's chest.
    for (const auto& m : model->meshes) {
        if (model->materials.at(m.material).name != "Cruiser / Squall cabin") continue;
        for (const auto& vertex : m.vertices) {
            const auto p = vertex.position - squallOrigin;
            if (p.y > 1.1f || p.y < squallCabin.bottom || p.z > .5f) continue;
            const float u = 4.f * (p.z - squallCabin.bow) / (squallCabin.stern - squallCabin.bow);
            const int k = std::clamp(int(u), 0, 3);
            if (u < 0 || std::abs(p.x) > glm::mix(squallCabin.widths[k], squallCabin.widths[k + 1], u - k) - .015f) {
                std::cerr << "Squall 33 wall outside the cut at " << p.x << ", " << p.y << ", " << p.z << '\n';
                return false;
            }
        }
    }
    // The well in her bow. Its sole lies 5 cm above the waterline, so a crest stands in it whenever the bow digs in.
    // Five stations cannot follow the round of her bow: a strip of 12 cm at most along the side of the well stays
    // uncut.
    int well = 0;
    for (const auto& m : model->meshes) {
        if (model->materials.at(m.material).name != "Cruiser / Squall trim") continue;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            glm::vec3 v[3];
            for (int k = 0; k < 3; ++k) v[k] = m.vertices[m.indices[t + k]].position - squallOrigin;
            const auto n = glm::cross(v[1] - v[0], v[2] - v[0]);
            const auto c = (v[0] + v[1] + v[2]) / 3.f;
            if (n.y < .9f * glm::length(n) || c.y < 0 || c.y > .1f || c.z > -3.5f) continue;
            for (const auto& p : v) {
                if (p.z < squall.bow - .07f || std::abs(p.x) > across(squall, p.z, p.y) + .125f) {
                    std::cerr << "Squall 33 bow well outside the cut at " << p.x << ", " << p.y << ", " << p.z << '\n';
                    return false;
                }
            }
            ++well;
        }
    }
    if (well < 2) return false;
    int soles = 0;
    for (const auto& m : model->meshes) {
        if (model->materials.at(m.material).name != "Cruiser / Squall trim") continue;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            glm::vec3 v[3];
            for (int k = 0; k < 3; ++k) v[k] = m.vertices[m.indices[t + k]].position - squallOrigin;
            const auto c = (v[0] + v[1] + v[2]) / 3.f, n = glm::cross(v[1] - v[0], v[2] - v[0]);
            // The foam on the soles from the cabin to the after end of the roof.
            if (n.y < .9f * glm::length(n) || c.y > 0 || c.z < -3.7f || c.z > .5f) continue;
            const float u = 4.f * (c.z - squallCabin.bow) / (squallCabin.stern - squallCabin.bow);
            const int k = std::clamp(int(u), 0, 3);
            const float width = glm::mix(squallCabin.widths[k], squallCabin.widths[k + 1], u - k);
            if (u < 0 || c.y < squallCabin.bottom || std::abs(c.x) > width + .02f) { // its edge lies under the tube
                std::cerr << "Squall 33 sole outside the cut at " << c.x << ", " << c.y << ", " << c.z << '\n';
                return false;
            }
            ++soles;
        }
    }
    std::cout << "Squall 33 dry soles " << soles << " faces\n";
    return soles > 20;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const bool pass = checkModel(argv[1], "bowrider-hull", launch, launchOrigin) &&
                      checkModel(argv[1], "sport-cruiser-shell", sport, sportOrigin, "sport-cruiser") &&
                      legacy("Pilot", pilot, HarbourBoat(HarbourBoat::Pilot).mesh) && anglerJoints(argv[1]) &&
                      checkModel(argv[1], "angler-hull", angler, anglerOrigin) && jetWalkway() &&
                      checkModel(argv[1], "jet-190-hull", jet, jetOrigin) &&
                      checkModel(argv[1], "sloop-22", sloop, sloopOrigin) &&
                      checkModel(argv[1], "thunder-hull", thunder, thunderOrigin) && squallSoles(argv[1]);
    if (!pass) return 1;
    std::cout << checks << " port and starboard clearance checks\n";
}
