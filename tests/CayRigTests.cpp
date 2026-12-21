#include "CayRig.h"

#include <quench/assets/Model.h>

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace demo;
using V = glm::vec3;
using Rig = CayRig;

bool close(V a, V b) { return glm::distance(a, b) < .00001f; }

bool verify(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    const auto model = quench::assets::readModel(bytes);
    if (!model || model->skins.size() != 1) return false;
    const auto& skin = model->skins.front();
    CayFlight f;
    Rig rig;
    if (!rig.animate(f, skin)) return false;
    const auto bind = [&](int j) { return -V(skin.inverseBindMatrices[j][3]); };
    const auto moved = [&](int j, V p) { return V(rig.palette[j] * glm::vec4(p, 1.f)); };

    // The cooker merges by material. Every original rigid part still
    // needs live vertices and the authored single weight at every cut.
    std::array<std::vector<V>, Rig::count> vertices;
    for (const auto& mesh : model->meshes) {
        // Every vertex of every published cut must fit the fully lit
        // interior even with the sample shifted towards a wingtip.
        const V halfExtent = (V(8, 4, 8) - V(1.f + .3f)) * Rig::exteriorProbeSpacing;
        for (const auto& v : mesh.vertices) {
            const auto offset = glm::abs(v.position - V(0, CayFlight::cg, 0));
            if (!glm::all(glm::lessThan(offset, halfExtent))) {
                std::cerr << "Outside probe coverage at " << v.position.x << ", " << v.position.y << ", "
                          << v.position.z << '\n';
                return false;
            }
        }
        if (mesh.skin < 0) continue;
        if (mesh.skin != 0 || mesh.skinning.size() != mesh.vertices.size()) return false;
        for (size_t i = 0; i < mesh.vertices.size(); ++i) {
            const auto& w = mesh.skinning[i];
            if (w.joints[0] >= Rig::count || w.weights[0] != 65535 || w.weights[1] || w.weights[2] || w.weights[3])
                return false;
            vertices[w.joints[0]].push_back(mesh.vertices[i].position);
        }
    }
    for (int j = 0; j < Rig::count; ++j) {
        if (vertices[j].empty()) {
            std::cerr << "No vertices at " << skin.joints[j] << '\n';
            return false;
        }
    }
    const auto touches = [&](int j, V target, float radius) {
        return std::any_of(vertices[j].begin(), vertices[j].end(),
                           [&](V p) { return glm::distance(p, target) < radius; });
    };
    for (int i = 0; i < 2; ++i) {
        const float side = i ? -1.f : 1.f;
        const int post = Rig::post + i, rudder = 8 + i, lead = Rig::lead + i, hoist = Rig::hoist + i;
        const V p = bind(post), at = p + V(0, .241f, -.087f);
        const V horn = p + V(side * .103f, .241f, 0);
        const V tab = p + V(-side * .033f, -.088f, -.089f);
        if (!close(p, V(side * 1.08f, .173f, -2.467f)) || !close(p, bind(rudder)) ||
            !close(bind(lead), V(side * 1.183f, .414f, -.715f)) ||
            !close(bind(hoist), p + V(-side * .033f, .196f, -.018f)))
            return false;
        if (!touches(Rig::link, at, .012f) || !touches(post, at, .012f) || !touches(rudder, p, .016f) ||
            !touches(post, p, .016f) || !touches(hoist, tab, .003f) || !touches(hoist, bind(hoist), .003f) ||
            !touches(lead, bind(lead), .003f) || !touches(lead, horn, .011f))
            return false;
        for (int steer = -8; steer <= 8; ++steer) {
            f.rudder = steer / 8.f;
            for (int step = 0; step <= 24; ++step) {
                f.floatRudder = step / 24.f;
                if (!rig.animate(f, skin)) return false;
                for (int j : {post, rudder, Rig::link, lead, hoist}) {
                    const float det = glm::determinant(glm::mat3(rig.palette[j]));
                    if (!(det > .25f && det < 1.2f)) return false;
                }
                // Independent anchors, no cable or tie bar detaches, even
                // while changing the pedal during retraction.
                if (!close(moved(post, p), p) || !close(moved(rudder, p), p) ||
                    !close(moved(post, at), moved(Rig::link, at)) || !close(moved(lead, bind(lead)), bind(lead)) ||
                    !close(moved(lead, horn), moved(post, horn)) ||
                    !close(moved(hoist, bind(hoist)), moved(post, bind(hoist))) ||
                    !close(moved(hoist, tab), moved(rudder, tab)))
                    return false;
                const V aft = moved(Rig::link, at) - p;
                const V heel = moved(rudder, p - V(0, .32f, 0)) - p;
                const float yaw = glm::degrees(std::atan2(-aft.x, -aft.z));
                const float tilt = glm::degrees(std::atan2(std::hypot(heel.x, heel.z), -heel.y));
                if (std::abs(yaw - 32.f * f.rudder * f.floatRudder) > .001f ||
                    std::abs(tilt - 71.f * (1.f - f.floatRudder)) > .001f)
                    return false;
            }
        }
    }
    if (!close(bind(7), V(0, 1.574f, 2.312f))) return false;
    for (int i = 0; i != 2; ++i) {
        const int wheel = 10 + i;
        const V axis(i ? .267f : -.267f, 1.518f, .498f);
        if (!close(bind(wheel), axis)) return false;
        // Test a point on the steering shaft and one on the grip. The bearing
        // is fixed to the panel while the wheel turns and slides through it.
        for (int pitch = -2; pitch <= 2; ++pitch) {
            for (int roll = -8; roll <= 8; ++roll) {
                f.elevator = pitch / 2.f;
                f.aileron = roll / 8.f;
                if (!rig.animate(f, skin)) return false;
                const V hub = axis - V(0, 0, f.elevator * .055f);
                const float a = glm::radians(f.aileron * 62.f);
                if (!close(moved(wheel, axis), hub) ||
                    !close(moved(wheel, axis + V(.1f, 0, 0)), hub + .1f * V(std::cos(a), std::sin(a), 0)))
                    return false;
            }
        }
    }
    const V centre = bind(Rig::compass);
    if (!close(centre, V(0, 1.936f, .927f))) return false;
    for (int step = -1; step <= 721; ++step) {
        const int heading = step <= 360 ? step : 720 - step;
        const float h = glm::radians(float(heading));
        f.yaw = glm::pi<float>() - h;
        if (!rig.animate(f, skin)) return false;
        // The visible mark must arrive on the pilot-facing side under the
        // fixed index, including 359 to 0 and both directions across east.
        const V mark = centre + .03f * V(std::sin(h), 0, -std::cos(h));
        if (!close(moved(Rig::compass, centre), centre) ||
            !close(moved(Rig::compass, mark), centre - V(0, 0, .03f)))
            return false;
    }
    auto broken = skin;
    std::swap(broken.joints[10], broken.joints[11]);
    if (rig.animate(f, broken)) return false;
    broken = skin;
    std::swap(broken.joints[24], broken.joints[Rig::compass]);
    if (rig.animate(f, broken)) return false;
    broken = skin;
    std::swap(broken.joints[8], broken.joints[Rig::post]);
    if (rig.animate(f, broken)) return false;
    broken = skin;
    broken.inverseBindMatrices[Rig::hoist][3] = glm::vec4(-bind(Rig::post) - V(-.033f, -.088f, -.089f), 1);
    return !rig.animate(f, broken);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    for (int i = 0; i < 4; ++i) {
        const auto suffix = i ? "-lod" + std::to_string(i) : std::string();
        if (!verify(std::filesystem::path(argv[1]) / ("Cay172Flight" + suffix + ".qmodel"))) {
            std::cerr << "Cay float rig failed on cut " << i << '\n';
            return 1;
        }
    }
    std::cout << "Cay 172: 3400 rudder poses, 680 yoke poses and 2892 compass readings passed\n";
    return 0;
}
