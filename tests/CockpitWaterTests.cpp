#include "CockpitWater.h"
#include "FleetBoat.h"
#include "HarbourBoat.h"
#include "PilotDrive.h"
#include "PilotDryHull.h"

#include <quench/assets/Model.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace demo;
using namespace demo::cockpit;

auto readHull(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = in.tellg();
    std::vector<std::uint8_t> bytes;
    if (size > 0) {
        bytes.resize(static_cast<std::size_t>(size));
        if (!in.seekg(0).read(reinterpret_cast<char*>(bytes.data()), size)) bytes.clear();
    }
    auto model = quench::assets::readModel(bytes);
    if (!model) std::cerr << "Cannot load " << path << " (" << model.error() << ")\n";
    return model;
}

// Cross the published skin at water heights in the local boat frame.
// This remains valid as the hull and its dry volume pitch and roll together.
constexpr int stations = 256, levels = 24;
struct Slice {
    float height{};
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

    // Visit each triangle once. Only heights in (lowest, highest] can
    // cross an edge under the strict comparison below.
    static void include(std::span<Slice> slices, const auto& mesh, glm::vec3 origin, const Cut& c) {
        for (std::size_t k = 0; k + 2 < mesh.indices.size(); k += 3) {
            glm::vec3 v[3], hit[2];
            for (int i = 0; i < 3; ++i) v[i] = mesh.vertices.at(mesh.indices[k + i]).position - origin;
            const auto [low, high] = std::minmax({v[0].y, v[1].y, v[2].y});
            if (low >= slices.back().height || high < slices.front().height) continue;
            auto s = std::ranges::upper_bound(slices, low, {}, &Slice::height);
            for (; s != slices.end() && s->height <= high; ++s) {
                const float y = s->height;
                unsigned n = 0;
                for (int i = 0; i < 3; ++i) {
                    const auto a = v[i], b = v[(i + 1) % 3];
                    if ((a.y < y) != (b.y < y)) hit[n++] = glm::mix(a, b, (y - a.y) / (b.y - a.y));
                }
                if (n == 2) s->segment(hit[0], hit[1], c);
            }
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
        return std::abs(x) < glm::mix(halfWidth(jet, k, y), halfWidth(jet, k + 1, y), u - k);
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
    // the keel or above the head of the windscreen's posts.
    if (inside(0, .24f, 1.55f) || inside(0, -.34f, 0) || inside(0, 1.60f, 0) || !inside(0, 1.40f, 0)) {
        std::cerr << "Jet 190 cut extends past the cockpit\n";
        return false;
    }
    return true;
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

int checks = 0;
bool verify(const std::string& tag, const Cut& c, glm::vec3 origin, const quench::assets::ModelData& hull,
            const quench::assets::ModelData* trim = nullptr, const Tunnel& tunnel = {}) {
    if (c.bottom >= c.top || c.bow >= c.stern) return false;
    float margin = 100.f;
    std::array<Slice, levels + 1> slices{};
    for (int level = 0; level <= levels; ++level)
        slices[level].height = glm::mix(c.bottom, c.top - c.brim, float(level) / levels);
    for (const auto& mesh : hull.meshes) Slice::include(slices, mesh, origin, c);
    // Fixed portlights and the rub rail close the two openings in the paint.
    // The running surface can change level independently.
    if (trim) {
        for (const auto& mesh : trim->meshes) {
            const auto& finish = trim->materials.at(mesh.material).name;
            if (finish == "Cruiser / Bonded glass" || finish == "Cruiser / Stainless" ||
                finish == "Cruiser / Fittings")
                Slice::include(slices, mesh, origin, c);
        }
    }
    for (auto& s : slices) {
        if (tunnel.stern != tunnel.bow) tunnel.close(s, s.height, c);
        for (int i = 0; i <= stations; ++i) {
            const float index = 4.f * i / stations;
            const int k = std::min(3, int(index));
            const float width = glm::mix(halfWidth(c, k, s.height), halfWidth(c, k + 1, s.height), index - k);
            if (width < 0) continue; // ahead of a raked stem: nothing is cut there
            margin = std::min(margin, std::min(s.left[i], s.right[i]) - width);
            if (width <= 0 || margin < .02f) {
                std::cerr << tag << " margin " << margin << " m at height " << s.height << ", station " << i << '\n';
                return false;
            }
            checks += 2;
        }
    }
    std::cout << tag << " minimum clearance " << margin << " m\n";
    return true;
}

bool checkModel(const std::filesystem::path& dir, std::string name, const Cut& c, glm::vec3 origin,
                std::string fittings = {}) {
    for (int lod = 0; lod < 4; ++lod) {
        const auto suffix = "-lod" + std::to_string(lod) + ".qmodel";
        const auto model = readHull(dir / (name + suffix));
        if (!model || model->meshes.empty()) {
            std::cerr << "Missing hull " << name + suffix << '\n';
            return false;
        }
        if (fittings.empty()) {
            if (!verify(name + suffix, c, origin, *model)) return false;
            continue;
        }
        const auto trim = readHull(dir / (fittings + suffix));
        if (!trim || trim->meshes.empty()) return false;
        if (!verify(name + suffix, c, origin, *model, &*trim)) return false;
    }
    return true;
}

// Check every exported pane against the shelter used by bowwater.hlsl.
// The lower windscreen leans forward. The upper one leans aft and turns
// back at the ends. A single rectangular box would close the open bridge.
bool pilotGlass(const std::filesystem::path& dir, int lod) {
    constexpr auto& s = pilotBow;
    constexpr auto& u = s.upper;
    constexpr glm::vec3 origin{0, 1.30f, 0};
    int vertices = 0;
    for (std::string_view part : {"screen-port", "screen-centre", "screen-stbd", "door", "aft-port", "aft-stbd",
                                  "side-forward-port", "side-mid-port", "side-quarter-port", "side-after-port",
                                  "side-forward-stbd", "side-mid-stbd", "side-quarter-stbd", "side-after-stbd",
                                  "deflector", "return-port", "return-stbd", "fore-hatch"}) {
        const auto tag = "pilot-boat-" + std::string(part) + "-lod" + std::to_string(lod) + ".qmodel";
        const auto model = readHull(dir / tag);
        if (!model) return false;
        const int before = vertices;
        for (const auto& mesh : model->meshes) {
            if (model->materials.at(mesh.material).name != "Cruiser / Glazing") continue;
            for (const auto& vertex : mesh.vertices) {
                const auto p = vertex.position - origin;
                bool sheltered;
                if (part == "fore-hatch") {
                    // Exterior face of the acrylic, 31 mm above the tilted
                    // seat. Allow a 1 mm tolerance on the export.
                    const auto n = glm::normalize(glm::vec3(0, 1, -.259f));
                    const float plane = glm::dot(n, p - glm::vec3(0, 1.563f, -1.834f));
                    sheltered = std::abs(plane - .031f) < .001f && p.y > pilotHatch.top &&
                                std::abs(p.x) < pilotHatch.widths[0] &&
                                p.z > pilotHatch.bow && p.z < pilotHatch.stern;
                } else if (part == "deflector") {
                    const float x = p.x / u.width, h = (p.y - u.foot) / (u.top - u.foot);
                    const float z = u.front + u.rake * h + u.sweep * x * x;
                    sheltered = std::abs(x) <= 1.001f && h >= -.001f && h <= 1.001f &&
                                std::abs(p.z - z) < .001f && p.z < u.aft;
                } else {
                    const float h = (p.y - s.foot) / (s.top - s.foot);
                    const float depth = p.z - s.front - s.rake * h;
                    sheltered = std::abs(p.x) <= s.width && h >= 0.f && h <= 1.f && p.z <= s.aft &&
                                depth >= 0.f && (!part.starts_with("screen") || depth < .012f);
                }
                if (!sheltered) {
                    std::cerr << tag << " outside the spray shelter at " << p.x << ", " << p.y << ", " << p.z << '\n';
                    return false;
                }
                ++vertices;
            }
        }
        if (vertices - before < 4) {
            std::cerr << "Missing pane in " << tag << '\n';
            return false;
        }
    }
    std::cout << "Pilot L" << lod << " glass vertices inside the spray shelter " << vertices << '\n';
    return true;
}

// Compare the drop origins with both sides of the actual moulding, from
// the waterline to just under the side decks. Ignore the rubber fender.
bool pilotBreadths(const quench::assets::ModelData& hull, glm::vec3 origin, int lod) {
    std::array<Slice, levels + 1> slices{};
    const Cut bow{.001f, 1.28f, -pilotBow.stem, 0.f, {}};
    for (int i = 0; i <= levels; ++i) slices[i].height = glm::mix(bow.bottom, bow.top, float(i) / levels);
    for (const auto& mesh : hull.meshes) {
        const auto& finish = hull.materials.at(mesh.material).name;
        if (finish == "Pilot / Lining" || finish == "Pilot / Belting" ||
            finish == "Cruiser / Cordage" || finish == "Cruiser / Stainless") continue;
        Slice::include(slices, mesh, origin, bow);
    }
    float sum = 0.f, worst = 0.f;
    int samples = 0;
    constexpr auto& e = pilotBow.entry;
    for (const auto& slice : slices) {
        // fineBreadth in bowwater.hlsl, at and above the design waterline.
        const float h = slice.height;
        const float stem = std::min(pilotBow.stem, e.waterline + h * e.lean);
        const float beam = std::min(pilotBow.beam, e.halfBeam + h * e.flare);
        for (int i = 0; i <= stations; ++i) {
            const float z = glm::mix(bow.bow, bow.stern, float(i) / stations);
            const float t = std::clamp(1.f + z / stem, 0.f, 1.f);
            const float shape = (e.fullness.x + e.fullness.y * h) + e.curvature * h * h * (1.f - t) +
                                t * ((e.fullness.z + e.fullness.w * h) + t * (e.nose.x + e.nose.y * h));
            const float dz = t * stem;
            const float blend = std::max(0.f, 1.f - dz / std::max(.01f, 1.4f * h - .5f));
            const float tip = e.nose.z * std::max(0.f, h - e.nose.w) * std::sqrt(std::min(1.f, dz / .04f));
            const float width = beam * t * (2.f - t + (1.f - t) * (1.f - t) * shape) + tip * blend * blend;
            for (float actual : {slice.left[i], slice.right[i]}) {
                if (actual == 0.f) continue;
                const float error = std::abs(actual - width);
                worst = std::max(worst, error);
                sum += error;
                ++samples;
            }
        }
    }
    if (samples < 10000) return false;
    std::cout << "Pilot L" << lod << " bow breadth samples " << samples << " mean error " << sum / samples
              << " m, maximum " << worst << " m\n";
    return sum / samples < .01f && worst < .04f;
}

// The narrow forefoot rises sharply. A station copied from the buoyancy
// box can meet a wave while the actual shell is still clear of it.
// Intersect a vertical line with the lowest triangle. Centreline probes
// lie on shared edges, including the seam at the foot of the skeg.
float bottomHeight(const quench::assets::ModelData& hull, glm::vec3 origin, glm::vec3 probe) {
    float bottom = 100.f;
    for (const auto& mesh : hull.meshes) {
        for (std::size_t k = 0; k + 2 < mesh.indices.size(); k += 3) {
            const auto vertex = [&](int i) { return mesh.vertices.at(mesh.indices[k + i]).position - origin; };
            const auto a = vertex(0), b = vertex(1) - a, c = vertex(2) - a, p = probe - a;
            const float area = b.x * c.z - c.x * b.z;
            if (std::abs(area) < 1e-10f) continue;
            const float u = (p.x * c.z - p.z * c.x) / area;
            const float v = (b.x * p.z - b.z * p.x) / area;
            constexpr float eps = 1e-5f;
            if (u >= -eps && v >= -eps && u + v <= 1.f + eps)
                bottom = std::min(bottom, a.y + u * b.y + v * c.y);
        }
    }
    return bottom;
}

bool pilotContacts(const quench::assets::ModelData& hull, glm::vec3 origin, int lod) {
    float worst = 0.f;
    auto check = [&](glm::vec3 probe) {
        const float error = std::abs(bottomHeight(hull, origin, probe) - probe.y);
        worst = std::max(worst, error);
        if (error <= .006f) return true;
        std::cerr << "Pilot L" << lod << " probe off the bottom by " << error << " m at "
                  << probe.x << ", " << probe.z << '\n';
        return false;
    };
    for (auto point : *pilotBow.probes)
        for (const float side : {-1.f, 1.f})
            if (!check({side * point.x, point.y, point.z})) return false;
    for (auto point : PilotDrive::keel)
        if (!check(point)) return false;
    std::cout << "Pilot L" << lod << " maximum bow and keel probe error " << worst << " m\n";
    return true;
}

// Measured attitudes on the way onto the plane and at steady throttle in
// pilot_trial. Follow the flat-water root in Quench's BowSpray::update
// back into the hull frame. It should just touch the moulding on each side.
bool pilotSpray(const quench::assets::ModelData& hull, glm::vec3 origin, int lod) {
    struct Run { float knots, heave, pitch; };
    constexpr Run runs[]{{4.1f, .03768f, .251f}, {7.8f, .01029f, 1.633f}, {9.3f, .02567f, 2.585f},
                         {11.5f, .07990f, 3.396f}, {14.7f, .20272f, 3.644f}, {17.6f, .31589f, 3.617f},
                         {19.7f, .37171f, 2.938f}, {21.8f, .40578f, 2.558f}, {24.6f, .41078f, 2.360f}};
    float worst = 0.f;
    for (auto [speed, heave, pitch] : runs) {
        const float s = std::sin(glm::radians(pitch)), c = std::cos(glm::radians(pitch));
        const float shift = pilotRetreat(heave - s * pilotSprayDatum.z);
        const float lift = heave - s * (shift - 3.85f * pilotSprayScale.z);
        const float slide = std::clamp(lift * 1.75f / pilotSprayScale.y, -.45f, 1.30f);
        const float along = c * shift - (4.48f - slide) * pilotSprayScale.z;
        const float across = (.94f + .25f * slide) * pilotSprayScale.x;
        for (const float side : {-1.f, 1.f}) {
            const glm::vec3 at{side * across, s * along - c * heave, c * along + s * heave};
            worst = std::max(worst, std::abs(bottomHeight(hull, origin, at) - at.y));
            if (worst > .045f) {
                std::cerr << "Pilot L" << lod << " spray root off the hull by " << worst << " m at " << speed << " kn\n";
                return false;
            }
        }
    }
    std::cout << "Pilot L" << lod << " maximum spray root error " << worst << " m\n";
    return true;
}

// Project onto the moving axes exactly where the water shader makes the cut.
// Check the full height of the raised house as well as the low well abaft it.
// Work on the cooked faces. The cover and sole ship in different files
// but share one 1.04 x 2.44 m chart. Check full runs past the aft steps,
// including the part of the grey streak that the seat bases used to hide.
bool pilotPlanks(const auto& model, glm::vec3 origin, bool lid, int lod) {
    using Span = std::pair<float, float>;
    constexpr float first = 2.13f, last = 3.18f, tolerance = .00005f;
    constexpr std::array offsets{.402f, .481f, .537f, .546f, .558f, .683f, .821f, 1.01f};
    std::array<std::vector<Span>, 2 * offsets.size()> runs;
    int top = 0;
    for (const auto& m : model.meshes) {
        if (model.materials.at(m.material).name != "Pilot / Cabin sole") continue;
        for (std::size_t k = 0; k + 2 < m.indices.size(); k += 3) {
            const auto v = [&](int i) -> const auto& { return m.vertices.at(m.indices[k + i]); };
            const auto at = [&](int i) { return v(i).position - origin; };
            const auto flat = [&](int i) { return std::abs(at(i).y - .624f) < tolerance; };
            if (!flat(0) || !flat(1) || !flat(2)) continue;
            ++top;
            for (int i = 0; i < 3; ++i) {
                const auto p = at(i);
                const glm::vec2 uv{.5f + p.x / 1.04f, .5f + p.z / 2.44f};
                if (glm::distance(v(i).uv, uv) > tolerance) {
                    std::cerr << "Pilot L" << lod << " broken plank projection at " << p.x << ", " << p.z << '\n';
                    return false;
                }
            }
            if (lid) continue;
            for (std::size_t j = 0; j < runs.size(); ++j) {
                const float x = offsets[j / 2] * (j % 2 ? 1.f : -1.f);
                float begin = last, end = first;
                for (int i = 0; i < 3; ++i) {
                    const auto a = at(i), b = at((i + 1) % 3);
                    if ((x < a.x) == (x < b.x)) continue;
                    const float z = std::clamp(glm::mix(a.z, b.z, (x - a.x) / (b.x - a.x)), first, last);
                    begin = std::min(begin, z);
                    end = std::max(end, z);
                }
                if (end > begin) runs[j].emplace_back(begin, end);
            }
        }
    }
    if (!top || lid) return top > 0;
    for (auto& run : runs) {
        std::sort(run.begin(), run.end());
        float covered = first;
        for (auto [a, b] : run) {
            if (std::abs(a - covered) > tolerance) {
                std::cerr << "Pilot L" << lod << " gap or double skin at " << covered << " to " << a << '\n';
                return false;
            }
            covered = b;
        }
        if (covered < last - tolerance) return false;
    }
    std::cout << "Pilot L" << lod << " continuous aft floor strips " << runs.size() << '\n';
    return true;
}

bool pilotSoles(const std::filesystem::path& dir) {
    const auto pose = glm::rotate(glm::rotate(glm::translate(glm::mat4(1), glm::vec3(132, 2, -448)),
                                              .43f, glm::vec3(0, 0, 1)), -.28f, glm::vec3(1, 0, 0));
    const auto volume = pilotHull(pose, [](glm::vec3) { return 12.f; });
    const auto low = pilotHull(pose, [](glm::vec3) { return -12.f; });
    const auto dry = [&](const auto& cut, glm::vec3 local) {
        const auto p = glm::vec3(glm::inverse(cut.transform) * pose * glm::vec4(local, 1));
        return insidePilot(cut, p);
    };
    // The foredeck remains wet to the heel of the reverse-raked screens.
    // Bring a crest up the glass on the heeled boat, with the surface
    // sloping both ways. Keep the extension within 50 mm of its intersection.
    for (float x : {-1.14f, 0.f, 1.14f}) {
        if (dry(low, {x, 1.54f, -1.26f}) || !dry(low, {x, 1.54f, -1.20f})) return false;
        for (int i = 0; i <= 24; ++i) {
            const float y = glm::mix(1.637f, 2.354f, i / 24.f);
            const float z = -1.215f - .721f * (y - 1.637f);
            const auto peak = pose * glm::vec4(x, y, z, 1);
            for (float slope : {-.31f, 0.f, .31f}) {
                const auto cut = pilotHull(pose, [&](glm::vec3 p) {
                    const auto local = glm::inverse(pose) * glm::vec4(p, 1);
                    return peak.y - std::abs(local.x - x) + slope * (p.z - peak.z);
                });
                if (!dry(cut, {x, y, z + .01f}) || dry(cut, {x, y, z - .05f}) ||
                    !dry(cut, {x, 1.f, 5.22f}) || dry(cut, {x, 1.f, 5.26f})) {
                    std::cerr << "Pilot crest at x " << x << " height " << y << " slope " << slope
                              << " reaches " << pilotCabin.stern - 2.f * cut.halfLength << " for glass at " << z << '\n';
                    return false;
                }
            }
        }
    }
    if (!dry(volume, {0, 2.038f, .550f}) || !dry(volume, HarbourBoat::pilotOverview) ||
        dry(volume, {0, 4.152f, 1.864f}) || dry(volume, HarbourBoat::bridgeOverview) ||
        dry(volume,{1.27f, 1.8f, 0}) || dry(volume,{0, 2.55f, 0})) return false;
    for (const float side : {-1.f, 1.f}) {
        for (int i = 0; i <= 28; ++i) {
            const float y = glm::mix(.61f, 2.345f, float(i)/28.f);
            const float rake = std::max(0.f, y-1.637f);
            for (float z : {-1.19f-.721f*rake, 0.f, 3.24f-.56f*rake})
                if (!dry(volume,{side*1.192f,y,z})) return false;
        }
        // Keep water out from under the aft deck and leave a boarding
        // sea visible above it, including in the recovery gate.
        for (int i = 0; i <= 32; ++i) {
            const float z = glm::mix(3.32f,5.216f,i/32.f);
            if (!dry(volume,{side*1.506f,.603f,z}) || !dry(volume,{side*1.506f,1.008f,z}) ||
                dry(volume,{side*.38f,1.023f,z}) || dry(volume,{side*.38f,-.062f,z}) ||
                dry(volume,{side*1.58f,.91f,z})) return false;
        }
        if (dry(volume,{side*1.93f,.99f,1}) || dry(volume,{side*1.12f,.98f,5.63f}) ||
            dry(volume,{side*1.08f,-.965f,4.32f})) return false;
        // Both extreme screen reaches must leave the same dry region
        // under the opening. Leave the sides and top of the lid exposed.
        for (const auto& cut : {volume, low}) {
            for (float z : {-3.26f, -2.53f, -2.49f, -2.46f, -2.0f, -1.236f, -.80f}) {
                const float x = z < -2.50f ? .72f : 1.032f;
                if (!dry(cut,{side*x,.006f,z}) || !dry(cut,{side*x,1.158f,z}) ||
                    dry(cut,{side*x,-.07f,z})) return false;
            }
            if (!dry(cut,{side*.236f,1.49f,-1.90f}) || dry(cut,{0,1.54f,-2.066f}) ||
                dry(cut,{side*.35f,1.47f,-1.92f}) || dry(cut,{side*.56f,1.41f,-2.82f})) return false;
        }
    }
    constexpr glm::vec3 origin{0, 1.30f, 0};
    Cut lower = pilotCabin;
    lower.top = pilotAft.top;
    Cut extended = lower;
    extended.bow = pilotFront - pilotRake * (pilotHead - pilotSill);
    for (int lod = 0; lod < 4; ++lod) {
        if (!pilotGlass(dir, lod)) return false;
        int floors = 0, lowerSole = 0, lid = 0, wells = 0;
        for (std::string_view part : {"pilot-boat-deck", "pilot-boat-sole-lid", "pilot-boat"}) {
            const auto tag = std::string(part) + "-lod" + std::to_string(lod) + ".qmodel";
            const auto model = readHull(dir / tag);
            if (!model || model->meshes.empty()) return false;
            if (part != "pilot-boat" && !pilotPlanks(*model, origin, part == "pilot-boat-sole-lid", lod)) return false;
            if (part == "pilot-boat") {
                if (!pilotContacts(*model, origin, lod) || !pilotSpray(*model, origin, lod) ||
                    !pilotBreadths(*model, origin, lod) ||
                    !verify(tag + " plinth", lower, origin, *model) ||
                    !verify(tag + " screen", extended, origin, *model) ||
                    !verify(tag + " galley", pilotGalley, origin, *model) ||
                    !verify(tag + " berths", pilotBerth, origin, *model) ||
                    !verify(tag + " aft deck", pilotAft, origin, *model))
                    return false;
            }
            for (const auto& mesh : model->meshes) {
                const auto& name = model->materials.at(mesh.material).name;
                if (name != "Pilot / Cabin sole" && name != "Pilot / Deck grip") continue;
                for (const auto& vertex : mesh.vertices) {
                    const auto p = vertex.position - origin;
                    if (name == "Pilot / Cabin sole") {
                        const bool forward = p.y < .50f;
                        if (!dry(low, p) || !dry(volume, p) || !dry(low, {p.x, forward ? 1.15f : 2.f, p.z})) {
                            std::cerr << tag << " sole outside the cut at " << p.x << ", " << p.y << ", " << p.z << '\n';
                            return false;
                        }
                        if (part == "pilot-boat-sole-lid") ++lid;
                        else if (forward) ++lowerSole;
                        else ++floors;
                    } else if (p.y > 1.02f && p.y < 1.098f && std::abs(p.x) < 1.18f &&
                               p.z > 3.32f && p.z < 4.74f) {
                        auto under = glm::vec3(p.x, 1.00f, p.z);
                        if (!dry(low, under) || !dry(volume, under) || dry(volume, p)) return false;
                        ++wells;
                    }
                }
            }
        }
        std::cout << "Pilot L" << lod << " dry wheelhouse, cover, forecabin and aft deck vertices "
                  << floors << ", " << lid << ", " << lowerSole << ", " << wells << '\n';
        if (floors < 12 || lid < 12 || lowerSole < 12 || wells < 8) return false;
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
            const auto model = readHull(file);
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
        Slice skin{.height = s.bottom};
        for (const auto& mesh : model.meshes) Slice::include({&skin, 1}, mesh, squallOrigin, span);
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
    const auto file = [](int lod) { return "squall-33-hull-lod" + std::to_string(lod) + ".qmodel"; };
    const auto checkLevel = [&](const auto& hull, int lod) {
        for (float height = -.44f; height < widest; height += .035f) {
            Cut slice = squall;
            slice.vee = 0;
            slice.bottom = height - .005f;
            slice.top = height + .005f;
            for (int k = 0; k < 5; ++k) slice.widths[k] = halfWidth(squall, k, height + .005f);
            if (!verify(file(lod), slice, squallOrigin, hull, nullptr, {-3.80f, -3.64f, -.44f, -.24f})) return false;
        }
        return squallSteps(hull, lod);
    };
    for (int lod = 3; lod > 0; --lod) {
        const auto level = readHull(dir / file(lod));
        if (!level || !checkLevel(*level, lod)) return false;
    }
    const auto model = readHull(dir / file(0));
    if (!model || !checkLevel(*model, 0)) return false;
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
                      pilotSoles(argv[1]) &&
                      anglerJoints(argv[1]) &&
                      checkModel(argv[1], "angler-hull", angler, anglerOrigin) && jetWalkway() &&
                      checkModel(argv[1], "jet-190-hull", jet, jetOrigin) &&
                      checkModel(argv[1], "sloop-22", sloop, sloopOrigin) &&
                      checkModel(argv[1], "thunder-hull", thunder, thunderOrigin) && squallSoles(argv[1]);
    if (!pass) return 1;
    std::cout << checks << " port and starboard clearance checks\n";
}
