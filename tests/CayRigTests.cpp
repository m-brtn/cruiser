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

// Pointers, gyros and levers move as the pilot sees them: +X is to port, on the left from the seat.
bool dials(Rig& rig, const quench::assets::ModelSkin& skin) {
    CayFlight f;
    CayDials d;
    const auto bind = [&](int j) { return -V(skin.inverseBindMatrices[j][3]); };
    // Where the tip of a pointer at rest at twelve o'clock stands now, clockwise.
    const auto clockwise = [&](int j) {
        const V p = V(rig.palette[j] * glm::vec4(bind(j) + V(0, .03f, 0), 1)) - bind(j);
        return glm::degrees(std::atan2(-p.x, p.y));
    };
    const auto reads = [&](int j, float degrees) {
        const float off = std::remainder(clockwise(j) - degrees, 360.f);
        if (std::abs(off) > .05f) std::cerr << Rig::names[j] << " stands " << off << " degrees off\n";
        return std::abs(off) <= .05f;
    };
    f.parkEngine();
    for (int i = 0; i < 600; ++i) d.update(f, .1f, {0, -1852.f}, 15 * 60 + 20, 42.);
    if (d.powered || !rig.animate(f, d, skin)) return false;
    if (!reads(Rig::tachometer, -135) || !reads(Rig::suction, -120) || !reads(Rig::airspeed, 0) ||
        !reads(Rig::climb, -90) || !reads(Rig::fuelLeft, -33) || !reads(Rig::oilPressure, -33) ||
        !reads(Rig::key, -62) || !reads(Rig::hour, 100) || !reads(Rig::minute, 120) || !reads(Rig::second, 252))
        return false;
    // Cruise at 100 knots and 2500 rpm, 2350 feet up, climbing, in a right turn towards a station abeam to the west.
    f = {};
    f.afloat = false;
    f.rpm = 2500.f;
    f.speed = 100.f / 1.94384f;
    f.altitude = 2350.f / 3.28084f;
    f.climb = 500.f / 196.85f;
    f.yaw = glm::pi<float>(); // north
    f.bank = glm::radians(20.f);
    f.pitch = glm::radians(5.f);
    f.readAttitude();
    f.attitude = glm::angleAxis(f.yaw, V(0, 1, 0)) * glm::angleAxis(-glm::radians(5.f), V(1, 0, 0)) *
                 glm::angleAxis(glm::radians(20.f), V(0, 0, 1));
    f.bank = glm::radians(20.f);
    f.pitch = glm::radians(5.f);
    f.yaw = glm::pi<float>();
    f.velocity = {0, 0, -f.speed};
    d.reset();
    for (int i = 0; i < 1200; ++i) d.update(f, .1f, {-1852.f, 0}, 0, 0.);
    if (!rig.animate(f, d, skin)) return false;
    if (!d.powered || !reads(Rig::airspeed, 168) || !reads(Rig::hundreds, 126) || !reads(Rig::thousands, 84.6f) ||
        !reads(Rig::climb, -47) || !reads(Rig::tachometer, 57.857f) || !reads(Rig::bearing, -90) ||
        !reads(Rig::key, 30))
        return false;
    // The pumps stay in the green: 4.5 to 5.4 inches and 60 to 90 pounds.
    const float suction = (clockwise(Rig::suction) + 120.f) / 24.f, oil = (clockwise(Rig::oilPressure) + 33.f) / .66f;
    if (suction < 4.5f || suction > 5.4f || oil < 60.f || oil > 90.f) return false;
    // Banked to the right the horizon turns to the left, and it sinks as the nose comes up.
    if (!reads(Rig::ring, -20)) return false;
    const V face = V(rig.palette[Rig::ball] * glm::vec4(bind(Rig::ball) - V(0, 0, .0335f), 1)) - bind(Rig::ball);
    if (face.y > -.002f) return false;
    // Two seconds of a flat turn to the left at three degrees a second: the aircraft symbol lowers its left wing to the
    // mark and the ball slides to the right.
    f.bank = 0;
    f.attitude = glm::angleAxis(f.yaw, V(0, 1, 0));
    for (int i = 0; i < 400; ++i) {
        f.yaw += glm::radians(.03f);
        f.attitude = glm::angleAxis(f.yaw, V(0, 1, 0));
        const auto way = f.forward();
        f.velocity = f.speed * V(way.x, 0, way.y);
        d.update(f, .01f, {-1852.f, 0}, 0, 0.);
    }
    if (!rig.animate(f, d, skin)) return false;
    const V drop = V(rig.palette[Rig::slip] * glm::vec4(bind(Rig::slip) - V(0, .05f, 0), 1)) - bind(Rig::slip);
    if (std::abs(clockwise(Rig::turn) + 20.f) > .3f || drop.x > -.005f) {
        std::cerr << "Turn " << clockwise(Rig::turn) << ", ball " << drop.x << '\n';
        return false;
    }
    // Levers: a right rudder presses the right pedals, full throttle goes in, the flaps lower their switch.
    f.rudder = 1;
    f.throttle = 1;
    f.flapStep = 4;
    f.floatRudder = 0;
    for (int i = 0; i < 20; ++i) d.update(f, .1f, {-1852.f, 0}, 0, 0.);
    if (!rig.animate(f, d, skin)) return false;
    const auto moved = [&](int j, V arm) { return V(rig.palette[j] * glm::vec4(bind(j) + arm, 1)) - bind(j) - arm; };
    return moved(Rig::pedals + 1, {0, .12f, 0}).z > .02f && moved(Rig::pedals, {0, .12f, 0}).z < -.02f &&
           std::abs(moved(Rig::throttle, V(0)).z - .072f) < .0001f &&
           std::abs(moved(Rig::flapLever, V(0)).y + .042f) < .0001f &&
           moved(Rig::rudderLever, {0, .186f, .08f}).z < -.08f;
}

bool verify(const std::filesystem::path& path, bool far) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    const auto model = quench::assets::readModel(bytes);
    if (!model || model->skins.size() != 1) return false;
    const auto& skin = model->skins.front();
    CayFlight f;
    CayDials d;
    Rig rig;
    if (!rig.animate(f, d, skin)) return false;
    const auto bind = [&](int j) { return -V(skin.inverseBindMatrices[j][3]); };
    const auto moved = [&](int j, V p) { return V(rig.palette[j] * glm::vec4(p, 1.f)); };

    // Load the wings in opposite directions and deflect both ailerons. Compare the
    // cooked weights with the bend used for the lights and the water contacts.
    CayFlight loaded;
    loaded.wings.tip[0] = .12f;
    loaded.wings.tip[1] = -.12f;
    loaded.aileron = 1.f;
    Rig bent;
    if (!bent.animate(loaded, d, skin)) return false;
    std::array<std::vector<V>, Rig::count> vertices;
    for (const auto& mesh : model->meshes) {
        // Every vertex of every published cut must fit the fully lit
        // interior even with the sample shifted towards a wingtip.
        const V halfExtent = (V(8, 4, 8) - V(1.f + .3f)) * Rig::exteriorProbeSpacing;
        for (const auto& v : mesh.vertices) {
            if (mesh.skin < 0 && std::abs(v.position.x) > CayWings::root) {
                std::cerr << "Unbound wing fitting at " << v.position.x << '\n';
                return false;
            }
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
            const V p = mesh.vertices[i].position;
            const int side = p.x < 0;
            const bool aileron = w.joints[0] == Rig::aileron + side;
            if (std::abs(p.x) <= CayWings::root) {
                // Every rigid part keeps its single weight, including the inboard wing.
                if (w.joints[0] > Rig::wingRoot || w.weights[0] != 65535 ||
                    w.weights[1] || w.weights[2] || w.weights[3])
                    return false;
                vertices[w.joints[0]].push_back(p);
                continue;
            }
            if ((!aileron && w.joints[0] != Rig::wingRoot) ||
                w.joints[1] != (aileron ? Rig::aileronMiddle : Rig::wingMiddle) + side ||
                w.joints[2] != (aileron ? Rig::aileronOuter : Rig::wingOuter) + side ||
                w.weights[0] + w.weights[1] + w.weights[2] != 65535 || w.weights[3])
                return false;
            V actual(0.f);
            for (int k = 0; k < 3; ++k) {
                if (!w.weights[k]) continue;
                vertices[w.joints[k]].push_back(p);
                actual += V(bent.palette[w.joints[k]] * glm::vec4(p, 1)) * (w.weights[k] / 65535.f);
            }
            const auto hinge = aileron ? bent.palette[Rig::aileron + side] : Rig::M(1);
            const V expected = V(loaded.wings.transform(p.x) * hinge * glm::vec4(p, 1));
            if (!close(actual, expected)) {
                std::cerr << "Wing skin off by " << glm::distance(actual, expected) << " m at " << p.x << '\n';
                return false;
            }
        }
    }
    for (int j = 0; j < Rig::count; ++j) {
        // The far cuts leave out what stands on the panel and the floor. Nothing else may go.
        if (vertices[j].empty() != (far && Rig::panel(j))) {
            std::cerr << "Unexpected vertices or none at " << skin.joints[j] << '\n';
            return false;
        }
    }
    const auto touches = [&](int j, V target, float radius) {
        return std::any_of(vertices[j].begin(), vertices[j].end(),
                           [&](V p) { return glm::distance(p, target) < radius; });
    };
    for (int i = 0; i < 2; ++i) {
        const float side = i ? -1.f : 1.f;
        const int post = Rig::post + i, rudder = Rig::waterRudder + i, lead = Rig::lead + i, hoist = Rig::hoist + i;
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
                if (!rig.animate(f, d, skin)) return false;
                for (int j : std::initializer_list<int>{post, rudder, Rig::link, lead, hoist}) {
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
    if (!close(bind(Rig::propeller), V(0, 1.574f, 2.312f))) return false;
    for (int i = 0; i != 2; ++i) {
        const int wheel = Rig::yoke + i;
        const V axis(i ? .238f : -.238f, 1.572f, .498f);
        if (!close(bind(wheel), axis)) return false;
        // Test a point on the steering shaft and one on the grip. The bearing
        // is fixed to the panel while the wheel turns and slides through it.
        for (int pitch = -2; pitch <= 2; ++pitch) {
            for (int roll = -8; roll <= 8; ++roll) {
                f.elevator = pitch / 2.f;
                f.aileron = roll / 8.f;
                if (!rig.animate(f, d, skin)) return false;
                const V hub = axis - V(0, 0, f.elevator * .055f);
                const float a = glm::radians(f.aileron * 62.f);
                if (!close(moved(wheel, axis), hub) ||
                    !close(moved(wheel, axis + V(.1f, 0, 0)), hub + .1f * V(std::cos(a), std::sin(a), 0)))
                    return false;
            }
        }
    }
    if (!dials(rig, skin)) {
        std::cerr << "The panel reads wrong\n";
        return false;
    }
    f = {};
    const V centre = bind(Rig::compass);
    if (!close(centre, V(0, 1.926f, .927f))) return false;
    for (int step = -1; step <= 721; ++step) {
        const int heading = step <= 360 ? step : 720 - step;
        const float h = glm::radians(float(heading));
        f.yaw = glm::pi<float>() - h;
        if (!rig.animate(f, d, skin)) return false;
        // The visible mark must arrive on the pilot-facing side under the
        // fixed index, including 359 to 0 and both directions across east.
        const V mark = centre + .03f * V(std::sin(h), 0, -std::cos(h));
        if (!close(moved(Rig::compass, centre), centre) || !close(moved(Rig::compass, mark), centre - V(0, 0, .03f)))
            return false;
    }
    auto broken = skin;
    std::swap(broken.joints[Rig::yoke], broken.joints[Rig::yoke + 1]);
    if (rig.animate(f, d, broken)) return false;
    broken = skin;
    std::swap(broken.joints[Rig::ball], broken.joints[Rig::compass]);
    if (rig.animate(f, d, broken)) return false;
    broken = skin;
    std::swap(broken.joints[Rig::waterRudder], broken.joints[Rig::post]);
    if (rig.animate(f, d, broken)) return false;
    broken = skin;
    broken.inverseBindMatrices[Rig::hoist][3] = glm::vec4(-bind(Rig::post) - V(-.033f, -.088f, -.089f), 1);
    return !rig.animate(f, d, broken);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    for (int i = 0; i < 4; ++i) {
        const auto suffix = i ? "-lod" + std::to_string(i) : std::string();
        if (!verify(std::filesystem::path(argv[1]) / ("Cay172Flight" + suffix + ".qmodel"), i >= 2)) {
            std::cerr << "Cay float rig failed on cut " << i << '\n';
            return 1;
        }
    }
    std::cout << "Cay 172: 3400 rudder poses, 680 yoke poses and 2892 compass readings passed\n";
    return 0;
}
