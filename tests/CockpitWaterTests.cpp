#include "Bowrider.h"
#include "CockpitWater.h"
#include "Cruiser.h"
#include "HarbourBoat.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <iostream>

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
        const int start = std::max(0, int(std::ceil((a.z - c.bow) / dz)));
        const int end = std::min(stations, int(std::floor((b.z - c.bow) / dz)));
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

int checks = 0;
bool verify(const std::string& tag, const Cut& c, auto add) {
    if (c.bottom >= c.top || c.bow >= c.stern) return false;
    float margin = 100.f;
    for (int level = 0; level <= levels; ++level) {
        const float y = glm::mix(c.bottom, c.top, float(level) / levels);
        Slice s;
        add(s, y);
        for (int i = 0; i <= stations; ++i) {
            const float index = 4.f * i / stations;
            const int k = std::min(3, int(index));
            const float width = glm::mix(c.widths[k], c.widths[k + 1], index - k);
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

bool checkModel(const std::filesystem::path& dir, std::string name, const Cut& c, glm::vec3 origin) {
    for (int lod = 0; lod < 4; ++lod) {
        const std::string file = name + "-lod" + std::to_string(lod) + ".qmodel";
        std::ifstream in(dir / file, std::ios::binary);
        const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        const auto model = quench::assets::readModel(bytes);
        if (!model || model->meshes.empty()) {
            std::cerr << "Missing hull " << file << '\n';
            return false;
        }
        if (!verify(file, c, [&](Slice& s, float y) {
                for (const auto& mesh : model->meshes) s.include(mesh, origin, y, c);
            }))
            return false;
    }
    return true;
}
// The shell is one continuous member from the pad to the sheer.
// Merge the duplicate corners at hard edges and UV breaks to find its
// open boundary. Every such edge must have a matching cap in the deck.
bool anglerJoints(const std::filesystem::path& dir) {
    using Point = std::array<int,3>;
    using Edge = std::pair<Point,Point>;
    for (int lod = 0; lod < 4; ++lod) {
        std::map<Edge,int> hull, deck;
        auto inspect = [&](const char* name, auto& edges) -> bool {
            const auto file = dir / ("angler-" + std::string(name) + "-lod" + std::to_string(lod) + ".qmodel");
            std::ifstream in(file, std::ios::binary);
            const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
            const auto model = quench::assets::readModel(bytes);
            if (!model || model->meshes.empty()) return false;
            for (const auto& m : model->meshes) {
                auto point = [&](size_t i) {
                    const auto v = glm::round((m.vertices[m.indices[i]].position - anglerOrigin) * 10000.f);
                    return Point{int(v.x), int(v.y), int(v.z)};
                };
                for (size_t t = 0; t + 2 < m.indices.size(); t += 3)
                    for (int k = 0; k < 3; ++k) {
                        auto a = point(t+k), b = point(t+(k+1)%3);
                        if (b < a) std::swap(a,b);
                        if (a != b) ++edges[{a,b}];
                    }
            }
            return true;
        };
        if (!inspect("hull", hull) || !inspect("deck", deck)) return false;
        int contacts = 0, missing = 0;
        for (auto& [edge,num] : hull) {
            if (num == 2) continue;
            const auto [a,b] = edge;
            if (num == 1 && deck.contains(edge) && std::min(a[1],b[1]) >= 6200) {
                ++contacts;
                continue;
            }
            if (missing++ < 5)
                std::cerr << "Hull joint " << num << " at " << a[0] << " " << a[1] << " " << a[2]
                          << " to " << b[0] << " " << b[1] << " " << b[2] << '\n';
        }
        std::cout << "Angler L" << lod << " shared cap edges " << contacts << ", unmatched " << missing << '\n';
        if (missing || contacts < 46) return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const Cruiser boat;
    const bool pass = legacy("Bowrider", launch, Bowrider().shell) &&
                      legacy("Sport Cruiser", sport, boat.paint, boat.portlight, boat.metal, boat.fittings) &&
                      legacy("Pilot", pilot, HarbourBoat(HarbourBoat::Pilot).mesh) &&
                      anglerJoints(argv[1]) && checkModel(argv[1], "angler-hull", angler, anglerOrigin) &&
                      checkModel(argv[1], "jet-190-hull", jet, jetOrigin) &&
                      checkModel(argv[1], "sloop-22", sloop, sloopOrigin) &&
                      checkModel(argv[1], "thunder-hull", thunder, thunderOrigin);
    if (!pass) return 1;
    std::cout << checks << " port and starboard clearance checks\n";
}
