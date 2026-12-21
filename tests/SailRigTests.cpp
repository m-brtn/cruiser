#include "SailPrint.h"
#include "SailRig.h"

#include <quench/assets/Model.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
using V = glm::vec3;
using Rig = demo::SailRig;

struct Wire {
    V a, b;

    bool crosses(V p, V q, V r) const {
        const auto d = b - a, x = q - p, y = r - p, e = a - p;
        const auto h = glm::cross(d, y);
        const float det = glm::dot(x, h);
        if (std::abs(det) < 1.e-9f) return false;
        const float u = glm::dot(e, h) / det;
        if (u < 0 || u > 1) return false;
        const auto k = glm::cross(e, x);
        const float v = glm::dot(d, k) / det;
        if (v < 0 || u + v > 1) return false;
        const float t = glm::dot(y, k) / det;
        return t > 0 && t < 1;
    }
};

// Fixed Saltwind shrouds, spreaders and backstay in waterline coordinates.
// Preserve the actual masthead offsets, especially at the head of the jib.
std::vector<Wire> standingRig(bool cat, int lod) {
    std::vector<Wire> lines;
    for (float s : {-1.f, 1.f}) {
        if (cat) {
            const float x = s * (lod == 0 ? .068f : (lod == 1 ? .061f : .058f));
            lines.push_back({{2.053f * s, lod < 2 ? .923f : .884f, 2.343f}, {x, 8.191f, -.439f}});
            lines.push_back({{1.961f * s, lod < 2 ? .998f : .958f, -2.651f}, {x, 8.191f, -.481f}});
        } else {
            const V end{.769f * s, 4.782f, -.453f};
            lines.push_back({{0, 4.709f, -.5f}, end});
            lines.push_back({{.933f * s, .654f, -.28f}, end});
            lines.push_back({end, {0, 8.385f, -.5f}});
            if (lod < 2) {
                lines.push_back({{.951f * s, .68f, .11f}, {0, 4.694f, -.50f}});
                lines.push_back({{.951f * s, .68f, -.718f}, {0, 4.694f, -.50f}});
            }
        }
    }
    if (!cat) {
        const V split{0, 2.426f, 2.509f};
        for (float s : {-1.f, 1.f}) lines.push_back({{s * .556f, .68f, 3.187f}, split});
        lines.push_back({split, {0, 8.608f, -.24f}});
    }
    return lines;
}

int checked = 0;
bool verify(const std::filesystem::path& path, bool cat, bool jib, int lod) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    const auto model = quench::assets::readModel(bytes);
    if (!model || model->meshes.empty()) return false;
    const demo::SailPrint print(cat, jib, model->meshes.size());
    const auto& mesh = model->meshes.at(print.part);
    if (mesh.skin < 0 || mesh.skinning.size() != mesh.vertices.size() || mesh.indices.empty()) return false;
    const V origin = cat ? V(0, .40f, 0) : V(0, 1.52f, -.3221f);
    const auto wires = standingRig(cat, lod);
    const auto plan = Rig::cut(cat, jib);
    const auto axis = glm::normalize(plan.axis);
    std::vector<V> points(mesh.vertices.size());

    // Both tacks with slack, filled, and temporarily backed sail during
    // the gybe. Apply the same quantised skin as the runtime.
    for (int step = -6; step <= 6; ++step) {
        const float sheet = plan.maxSheet() * float(step) / 6.f;
        const auto turn = glm::mat3(glm::rotate(glm::mat4(1), -sheet, axis));
        for (float load : {-1.f, 0.f, 1.f})
            for (float phase : {0.f, 1.6f, 3.2f, 4.8f}) {
                Rig rig;
                rig.fill = load;
                rig.phase = phase;
                rig.flutter = (jib ? .16f : .115f) * (1.f - .82f * std::abs(load));
                const auto poses = rig.pose(origin, plan, sheet);
                for (std::size_t n = 0; n < points.size(); ++n) {
                    const auto& skin = mesh.skinning[n];
                    V v(0);
                    for (int k = 0; k < 4; ++k)
                        if (skin.weights[k]) {
                            const auto p = poses.at(skin.joints[k]) * glm::vec4(mesh.vertices[n].position, 1);
                            v += V(p) * (float(skin.weights[k]) / 65535.f);
                        }
                    points[n] = plan.tack + turn * (v - origin - plan.tack);
                }
                // A wire test alone misses a collar dipping into the spar.
                // Check the spans too, since a chord cuts inside a round hoop.
                auto mastClear = [](V p) {
                    if (p.y > 7.7f || p.y < 1.6f) return true;
                    const float radius = p.y <= 4.657f ? glm::mix(.081f, .072f, (p.y - .967f) / (4.657f - .967f))
                                                       : glm::mix(.072f, .054f, (p.y - 4.657f) / (8.514f - 4.657f));
                    return std::hypot(p.x, p.z + .46f) >= radius + .001f;
                };
                const auto& indices = mesh.indices;
                for (std::size_t k = 0; k < indices.size(); k += 3) {
                    const V a = points.at(indices[k]), b = points.at(indices[k + 1]), c = points.at(indices[k + 2]);
                    if (cat && !jib) {
                        for (V p : {a, b, c, .5f * (a + b), .5f * (b + c), .5f * (c + a)})
                            if (!mastClear(p)) {
                                std::cerr << "Mast contact y=" << p.y << " at " << glm::degrees(sheet) << " deg\n";
                                return false;
                            }
                    }
                    for (const auto& line : wires)
                        if (line.crosses(a, b, c)) {
                            std::cerr << "Wire at " << line.a.x << ", " << line.a.z << " crossed at "
                                      << glm::degrees(sheet) << " degrees, fill " << load << ", phase " << phase
                                      << '\n';
                            return false;
                        }
                }
                ++checked;
            }
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    for (bool cat : {false, true})
        for (bool jib : {false, true})
            for (int lod = 0; lod < 4; ++lod) {
                auto member = std::string(cat ? "tiki-" : "sloop-22-") + (jib ? "jib" : "main") + "-lod" +
                              std::to_string(lod) + ".qmodel";
                if (!verify(std::filesystem::path(argv[1]) / member, cat, jib, lod)) {
                    std::cerr << "Check " << member << '\n';
                    return 1;
                }
            }
    std::cout << checked << " skinned sail poses checked against the standing rig\n";
}
