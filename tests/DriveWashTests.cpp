#include "Bowrider.h"
#include "DriveWash.h"
#include "DryTransom.h"
#include "FleetBoat.h"
#include "WashPlume.h"

#include <quench/assets/Model.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace demo;
using Drive = DriveWash::Drive;
using V = glm::vec3;
using M = glm::mat4;

auto read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
    return quench::assets::readModel(bytes);
}

bool lashings(const std::filesystem::path& dir, int level) {
    const auto model = read(dir / ("tiki-hinges-lod" + std::to_string(level) + ".qmodel"));
    if (!model || model->skins.size() != 1 || model->meshes.size() != 1 ||
        model->skins.front().joints != std::vector<std::string>{"Sternpost", "Port", "Starboard"})
        return false;
    const auto& rig = model->meshes.front();
    if (rig.skin != 0 || rig.skinning.size() != rig.vertices.size()) return false;
    for (int i = -24; i <= 24; ++i) {
        const auto turn = FleetBoat::tikiTurn(i / 48.f);
        const auto joints = FleetBoat::tikiLashings(turn);
        const auto travel = FleetBoat::tikiTravel(turn);
        for (const float x : {-1.7f, 1.7f}) {
            const V pin = FleetBoat::tikiLink + V(x, 0, 0);
            const auto stock = FleetBoat::tikiStock(turn, FleetBoat::tikiPivot(x));
            // An inclined pin must stay centred in the translating bearing,
            // including the vertical component at the two travel limits.
            if (glm::distance(V(stock * glm::vec4(pin, 1)), pin + travel) > .00001f) return false;
        }
        std::array<unsigned, 2> spans{};
        for (std::size_t j = 0; j < rig.vertices.size(); ++j) {
            const auto& skin = rig.skinning[j];
            const V local = rig.vertices[j].position;
            const V p = local - FleetBoat::tikiOrigin;
            const int side = int(p.x > 0);
            const auto pivot = FleetBoat::tikiPivot(side ? 1.7f : -1.7f);
            V q = -FleetBoat::tikiOrigin;
            float w = 0.f;
            for (int k = 0; k < 4; ++k) {
                if (!skin.weights[k]) continue;
                const auto bone = skin.joints[k];
                if (bone && bone != side + 1) return false;
                const float weight = skin.weights[k] / 65535.f;
                q += weight * V(joints[bone] * glm::vec4(local, 1));
                if (bone) w += weight;
            }
            const float edge = glm::dot(p - pivot, glm::normalize(glm::cross(V(1, 0, 0), FleetBoat::tikiAxis)));
            // Classify by radius to the inclined centreline. A point on
            // the lip of a thick cord may project over the centre plane.
            const bool bend = std::hypot(edge, p.x - pivot.x) < .006f;
            if (std::abs(w - (bend ? .5f : float(edge > 0))) > .00003f) return false;
            if (bend) ++spans[side];
            const V expected = pivot + V(turn * glm::vec4(p - pivot, 0));
            if (glm::distance(q, glm::mix(p, expected, w)) > .00001f) return false;
        }
        if (!spans[0] || spans[0] != spans[1]) return false;
    }
    return true;
}

// The sleeves of the Angler on their joints: at rest where they were modelled, then with both ends held by the well and
// by the cowl wherever the engine goes.
bool rigging(const std::filesystem::path& dir, int level) {
    const auto model = read(dir / ("angler-harness-lod" + std::to_string(level) + ".qmodel"));
    if (!model || model->skins.size() != 1 || model->meshes.size() != 1 ||
        model->skins.front().joints.size() != FleetBoat::sleeveJoints)
        return false;
    const auto& rig = model->meshes.front();
    if (rig.skin != 0 || rig.skinning.size() != rig.vertices.size()) return false;
    constexpr int bones = OutboardTilt::bones;
    struct Pose {
        float angle, tilt;
    };
    const auto limit = OutboardTilt::angler.limit;
    for (const auto pose : {Pose{0, 0}, Pose{FleetBoat::anglerLock, 0}, Pose{-FleetBoat::anglerLock, OutboardTilt::trimRange},
                            Pose{0, glm::radians(40.f)}, Pose{0, limit}}) {
        const auto joints = FleetBoat::riggingPose(pose.angle, pose.tilt);
        std::array<unsigned, 3> seen{};
        for (size_t j = 0; j < rig.vertices.size(); ++j) {
            const auto& skin = rig.skinning[j];
            const V p = rig.vertices[j].position;
            float along = 0, sum = 0;
            int engine = -1;
            V q{};
            for (int k = 0; k < 4; ++k) {
                if (skin.weights[k] == 0) continue;
                const float w = skin.weights[k] / 65535.f;
                if (skin.joints[k] >= joints.size() || (engine >= 0 && skin.joints[k] / bones != engine)) return false;
                engine = skin.joints[k] / bones;
                along += w * float(skin.joints[k] % bones);
                sum += w;
                q += w * V(joints[skin.joints[k]] * glm::vec4(p, 1));
            }
            if (std::abs(sum - 1) > .0001f) return false;
            const float x = FleetBoat::outboards[std::size_t(engine)];
            const bool still = pose.angle == 0 && pose.tilt == 0;
            const V from = p + FleetBoat::anglerBody, to = q + FleetBoat::anglerBody;
            const bool hull = along <= .001f, cowl = along >= bones - 1.001f;
            seen[std::size_t(engine)] |= hull ? 1 : cowl ? 2 : 4;
            if ((still || hull) && glm::distance(to, from) > .0003f) return false;
            if (cowl) {
                // It may turn about its own axis in the boot, but neither slides out of it nor leaves its middle.
                const V at(glm::inverse(FleetBoat::outboardPose(x, pose.angle, pose.tilt)) * glm::vec4(to, 1));
                const V boot = OutboardTilt::angler.plug + V(x, FleetBoat::outboardLift(x), 0), a = at + V(x, 0, 0) - boot,
                        b = from - boot;
                if (std::abs(a.z - b.z) > .0003f || std::abs(std::hypot(a.x, a.y) - std::hypot(b.x, b.y)) > .0003f)
                    return false;
            }
        }
        if (seen != std::array<unsigned, 3>{7, 7, 7}) return false;
    }
    return true;
}

// The swivel brackets go with their engines, the rams stay on their pins.
bool tiltGear(const std::filesystem::path& dir, int level) {
    const auto model = read(dir / ("angler-tilt-lod" + std::to_string(level) + ".qmodel"));
    if (!model || model->skins.size() != 1 || model->skins.front().joints.size() != FleetBoat::gearJoints) return false;
    const float tilt = OutboardTilt::angler.limit;
    const auto joints = FleetBoat::gearPose(tilt);
    std::array<unsigned, FleetBoat::gearJoints> count{};
    for (const auto& mesh : model->meshes) {
        if (mesh.skin != 0 || mesh.skinning.size() != mesh.vertices.size()) return false;
        for (size_t j = 0; j < mesh.vertices.size(); ++j) {
            const auto& skin = mesh.skinning[j];
            const auto k = skin.joints[0];
            if (skin.weights[0] != 65535 || k >= joints.size()) return false;
            ++count[k];
            if (k % OutboardTilt::gears != 0) continue;
            const float x = FleetBoat::outboards[k / OutboardTilt::gears];
            const V p = mesh.vertices[j].position, at = p + FleetBoat::anglerBody - V(x, 0, 0);
            const V goal(FleetBoat::outboardPose(x, 0, tilt) * glm::vec4(at, 1));
            if (glm::distance(V(joints[k] * glm::vec4(p, 1)) + FleetBoat::anglerBody, goal) > .0001f) return false;
        }
    }
    for (size_t k = 0; k < count.size(); ++k)
        if ((count[k] == 0) != (level == 3 && k % OutboardTilt::gears == 3)) return false;
    return true;
}

// The Rivaro's rigging sleeve: fast on the hull, fast in the cowl, the joints in between only bend.
bool bowriderHose(const quench::assets::ModelData& model) {
    constexpr int bones = OutboardTilt::bones;
    if (model.meshes.size() != 1 || model.skins.size() != 1 || model.skins.front().joints.size() != std::size_t(bones))
        return false;
    const auto& hose = model.meshes.front();
    if (hose.skin != 0 || hose.skinning.size() != hose.vertices.size()) return false;
    const OutboardTilt::Sleeve sleeve(OutboardTilt::rivaro);
    struct Pose {
        float tilt, steer;
    };
    for (const Pose pose : {Pose{0, 0}, Pose{0, Bowrider::lock}, Pose{0, -Bowrider::lock},
                            Pose{OutboardTilt::trimRange, Bowrider::lock}, Pose{OutboardTilt::rivaro.limit, 0}}) {
        const auto joints = sleeve.pose(pose.tilt, pose.steer);
        const auto leg = OutboardTilt::engine(OutboardTilt::rivaro, pose.tilt, pose.steer);
        const bool still = pose.tilt == 0 && pose.steer == 0;
        unsigned seen = 0;
        for (size_t j = 0; j < hose.vertices.size(); ++j) {
            const auto& skin = hose.skinning[j];
            const V p = hose.vertices[j].position + Bowrider::driveOrigin;
            V q(0);
            float along = 0, sum = 0;
            for (int k = 0; k < 4; ++k) {
                const float w = skin.weights[k] / 65535.f;
                if (skin.joints[k] >= bones) return false;
                along += w * float(skin.joints[k]);
                sum += w;
                q += w * V(joints[skin.joints[k]] * glm::vec4(p, 1));
            }
            if (std::abs(sum - 1) > .0001f) return false;
            const bool hull = along <= .001f, cowl = along >= bones - 1.001f;
            seen |= hull ? 1 : cowl ? 2 : 4;
            if ((still || hull) && glm::distance(q, p) > .0003f) return false;
            if (cowl) {
                const V a = V(glm::inverse(leg) * glm::vec4(q, 1)) - OutboardTilt::rivaro.plug,
                        b = p - OutboardTilt::rivaro.plug;
                if (std::abs(a.z - b.z) > .0003f || std::abs(std::hypot(a.x, a.y) - std::hypot(b.x, b.y)) > .0003f)
                    return false;
            }
        }
        if (seen != 7) return false;
    }
    return true;
}

bool bowriderDrive(const std::filesystem::path& dir, int level) {
    const auto suffix = "-lod" + std::to_string(level) + ".qmodel";
    for (const std::string part :
         {"bowrider-mount", "bowrider-tilt", "bowrider-drive", "bowrider-prop", "bowrider-harness"}) {
        const auto model = read(dir / (part + suffix));
        if (!model || model->meshes.empty()) return false;
        // Check the cooked node translation in the same frame as the wake and the steering pivot.
        V lo(1e3f), hi(-1e3f);
        float radius = 0.f;
        std::array<unsigned, OutboardTilt::gears> gear{};
        for (const auto& mesh : model->meshes) {
            if (mesh.lods.empty() || mesh.lods.front().indexCount == 0) return false;
            const auto& coating = model->materials.at(mesh.material);
            if (coating.name != "Rivaro / Enamel" || coating.baseColorTexture != "materials/marine/marine_rivaro.ktx2")
                return false;
            for (const auto& vertex : mesh.vertices) {
                const V p = vertex.position + Bowrider::driveOrigin;
                lo = glm::min(lo, p);
                hi = glm::max(hi, p);
                if (part == "bowrider-prop") radius = std::max(radius, glm::length(glm::vec2(p - Bowrider::shaft)));
            }
            for (const auto& skin : mesh.skinning)
                if (part == "bowrider-tilt") {
                    if (skin.weights[0] != 65535 || skin.joints[0] >= gear.size()) return false;
                    ++gear[skin.joints[0]];
                }
        }
        if (part == "bowrider-prop") {
            if (std::abs(radius - Bowrider::propRadius) > .002f ||
                lo.z > Bowrider::shaft.z || hi.z < Bowrider::shaft.z)
                return false;
            // All the way up, the lowest blade clears the design waterline.
            const V up(OutboardTilt::tilt(OutboardTilt::rivaro, OutboardTilt::rivaro.limit) *
                       glm::vec4(Bowrider::shaft, 1));
            if (up.y < Bowrider::propRadius) return false;
        } else if (part == "bowrider-harness") {
            if (!bowriderHose(*model)) return false;
        } else if (part == "bowrider-tilt") {
            // The farthest cut leaves out the short trim rods.
            if (!gear[0] || !gear[1] || !gear[2] || (gear[3] == 0) != (level == 3)) return false;
        } else if (part == "bowrider-mount") {
            if (lo.z >= Bowrider::swivel.z || lo.y >= OutboardTilt::rivaro.hinge.x || hi.y <= .4f) return false;
        } else if (lo.y >= Bowrider::shaft.y - Bowrider::propRadius || hi.y <= Bowrider::swivel.y) {
            return false;
        }
    }
    return true;
}

bool auxiliaryDrive(const std::filesystem::path& dir, int level, bool cat) {
    const auto& motor = cat ? FleetBoat::tikiMotor : FleetBoat::sloopMotor;
    const std::string prefix = cat ? "tiki-" : "sloop-22-";
    const float blade = cat ? .115f : .112f;
    const auto body = glm::translate(M(1), V(0, FleetBoat::hullCentre, 0));
    const V hub = DriveWash::sample(body, {.outlet = motor.outlet()}, 0.f, 1.f).hub;
    for (const std::string part : {"mount", "drive", "prop"}) {
        const auto model = read(dir / (prefix + part + "-lod" + std::to_string(level) + ".qmodel"));
        if (!model || model->meshes.empty()) return false;
        // Check a moving blade against the actual wake source after restoring the pack origin.
        const auto pose = part == "prop" ? motor.rotor(M(1), 1.17f) : glm::translate(M(1), motor.origin);
        V lo(1e3f), hi(-1e3f);
        float radius = 0.f;
        for (const auto& mesh : model->meshes) {
            if (mesh.lods.empty() || mesh.lods.front().indexCount == 0) return false;
            const auto& coating = model->materials.at(mesh.material);
            if (coating.name != "Rivaro / Sail" ||
                coating.baseColorTexture != "materials/marine/marine_rivaro_sail.ktx2")
                return false;
            for (const auto& vertex : mesh.vertices) {
                const V p = V(pose * glm::vec4(vertex.position, 1.f)) - hub;
                lo = glm::min(lo, p);
                hi = glm::max(hi, p);
                if (part == "prop") radius = std::max(radius, glm::length(glm::vec2(p)));
            }
        }
        if (lo.x >= 0.f || hi.x <= 0.f) return false;
        if (part == "prop" && (std::abs(radius - blade) > .002f || lo.z >= 0.f || hi.z <= 0.f)) return false;
        if (part == "drive" && (lo.y >= -blade || hi.y <= .8f)) return false;
        if (part == "mount" && (lo.y <= 0.f || hi.z >= 0.f)) return false;
    }
    return true;
}

bool placement(const std::filesystem::path& dir, int level, float x) {
    const auto suffix = "-lod" + std::to_string(level) + ".qmodel";
    const auto model = read(dir / ("angler-prop" + suffix));
    const auto unit = read(dir / ((x == 0 ? "angler-centre" : "angler-drive") + suffix));
    if (!model || model->meshes.empty() || !unit || unit->meshes.size() != 1) return false;
    const auto& leg = unit->meshes.front();
    const auto& coating = unit->materials.at(leg.material);
    if (coating.baseColorTexture != "materials/marine/marine_outboard.ktx2") return false;
    // The cowl spans the single Offshore wrap. Unprinted hardware samples its white patch.
    constexpr glm::vec2 patch(96.f / 4096.f, 948.f / 1024.f);
    bool hasHardware = false, hasLowerCowl = false;
    for (const auto& v : leg.vertices) {
        if (glm::distance(v.uv, patch) < .001f) {
            hasHardware = true;
        } else {
            if (!(v.uv.y >= .171f && v.uv.y <= .863f)) return false;
            if (v.uv.y > .85f) hasLowerCowl = true;
        }
    }
    if (!hasHardware || !hasLowerCowl) return false;
    const V hub = FleetBoat::anglerHub(x);
    const auto place = FleetBoat::anglerRotor(M(1), x, 0.f);
    float radius = 0, start = 10.f;
    for (const auto& mesh : model->meshes) {
        for (const auto& v : mesh.vertices) {
            const V p(place * glm::vec4(v.position, 1));
            const float r = glm::length(glm::vec2(p - hub));
            radius = std::max(radius, r);
            start = std::min(start, p.z);
        }
    }

    // Conservative envelope over a complete rotor revolution. A leg triangle
    // can intersect the turning blades only if its axial span reaches their
    // front. Exclude only the hub bore and faces strictly outside the disc.
    constexpr float bore = .059f;
    float halfWidth = 0, axle = 0, caseEnd = 0, plate = 10.f, skeg = 0.f;
    for (size_t i = 0; i < leg.indices.size(); i += 3) {
        V lo(1e3f), hi(-1e3f);
        float extent = 0;
        for (int j = 0; j < 3; ++j) {
            const auto& v = leg.vertices[leg.indices[i+j]];
            const auto p = FleetBoat::anglerOrigin(x) + v.position;
            const auto r = glm::length(glm::vec2(p - hub));
            extent = std::max(extent, r);
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
            halfWidth = std::max(halfWidth, std::abs(p.x));
            if (r < .031f && p.z > 4.99f) axle = std::max(axle, p.z);
            if (std::abs(p.x) > .115f && p.z > 5.12f) plate = std::min(plate, p.y - hub.y);
            skeg = std::min(skeg, p.y - hub.y);
        }
        const V near = glm::clamp(hub, lo, hi);
        if (extent >= bore && glm::length(glm::vec2(near - hub)) <= radius)
            caseEnd = std::max(caseEnd, hi.z);
    }
    const float gap = FleetBoat::outboards.back() * std::cos(FleetBoat::anglerLock) - 2.f * std::max(radius, halfWidth);
    const float edge = start - caseEnd;
    std::cout << "LOD " << level << (x == 0 ? " XXL" : " XL") << " diameter " << radius * 2
              << " shaft overlap " << axle-start << " blade gap " << edge << " motor gap " << gap
              << " tip gap " << plate-radius << " skeg " << skeg << '\n';
    return std::abs(radius * 2 - FleetBoat::anglerDiameter) < .001f && axle - start > .018f &&
           axle - start < .045f && edge > .005f && edge < .04f && gap > .02f &&
           plate - radius > .015f && plate - radius < .045f && skeg < -.25f && skeg > -.265f;
}

bool triple() {
    FleetBoat a;
    a.type = FleetBoat::Angler;
    a.dynamics.foils.resize(4);
    a.dynamics.drives.resize(3);
    const M hull = glm::rotate(glm::rotate(glm::translate(M(1), V(7, .23f, -3)), 1.15f, V(0, 1, 0)),
                               .36f, V(0, 0, 1));
    const M body = glm::translate(hull, V(0, .1f, 0));
    for (int k = -64; k <= 64; ++k) {
        const float helm = k / 64.f;
        for (auto& d : a.dynamics.drives) d.helm = FleetBoat::anglerLock;
        a.setControls(1.f / 120, .82f, helm, 12, 0);
        for (int mask = 0; mask < 8; ++mask) {
            V sum{};
            float strength = 0;
            for (int i = 0; i < 3; ++i) {
                auto& d = a.dynamics.drives[i];
                d.rpm = 1.f;
                d.load = (mask & (1 << i)) ? 6400.f - 400.f * i : 0.f;
                const auto swivel = hull * FleetBoat::outboardPose(FleetBoat::outboards[i], a.control.helm * d.helm);
                const auto centre = glm::vec4(FleetBoat::anglerPropCentre(), 1);
                const V hub(FleetBoat::anglerRotor(swivel, FleetBoat::outboards[i], k * .5f) * centre);
                if (glm::distance(hub, V(body * glm::vec4(d.outlet, 1))) > .00001f) return false;
                sum += hub * (d.load / 8200.f);
                strength += d.load / 8200.f;
            }
            const auto w = DriveWash::measure(body, a.dynamics.drives, a.control.helm, 1.f / 8200.f, .38f);
            const auto& s = w.surface;
            if (std::abs((s.thrust.x + s.thrust.y) * 1.5f - strength) > .00001f) return false;
            const V port(s.port.x, s.rotorY.x, s.port.y), star(s.starboard.x, s.rotorY.y, s.starboard.y);
            if (glm::distance((port * s.thrust.x + star * s.thrust.y) * 1.5f, sum) > .00002f) return false;
            if ((w.streams[2].strength > 0) != bool(mask & 2)) return false;
            if (mask == 1 && s.thrust.y != 0.f) return false;
            if (mask == 4 && s.thrust.x != 0.f) return false;
        }
    }
    return true;
}

bool singleJetMount(const std::filesystem::path& dir, int level) {
    const auto suffix = "-lod" + std::to_string(level) + ".qmodel";
    const auto hull = read(dir / ("jet-190-hull" + suffix));
    const auto nozzle = read(dir / ("jet-190-nozzle" + suffix));
    if (!hull || !nozzle) return false;
    FleetBoat boat;
    boat.type = FleetBoat::Jet;
    const V edge = boat.transomEdge({{0, -.1f, 0}, 5.35f, 2.18f, .34f});
    bool onPlate = false;
    for (const auto& m : hull->meshes)
        for (const auto& v : m.vertices)
            if (glm::distance(v.position - cockpit::jetOrigin, edge) < .00015f) onPlate = true;
    if (!onPlate) return false;

    // At the last section of the steering nozzle, check the inner lip all the way around.
    const V mouth = FleetBoat::singleJet + FleetBoat::singleScale * FleetBoat::throat;
    V sum(0);
    int n = 0;
    for (const auto& m : nozzle->meshes)
        for (const auto& v : m.vertices) {
            const V delta = v.position - cockpit::jetOrigin - mouth;
            if (std::abs(delta.z) > .00015f) continue;
            const float gap = glm::length(glm::vec2(delta)) - FleetBoat::singleBore;
            if (gap < -.00015f) return false;
            if (gap > .00015f) continue;
            sum += delta;
            ++n;
        }
    return n >= 12 && glm::length(sum) < .00015f * n;
}

bool reversingGear(const std::filesystem::path& dir, int level) {
    FleetBoat boat;
    boat.type = FleetBoat::Thunder;
    boat.dynamics.drives.resize(2);
    for (auto& d : boat.dynamics.drives) d.helm = .39f;
    const auto at = [](const M& t, V p) { return V(t * glm::vec4(p, 1)); };
    const M hull =
        glm::rotate(glm::rotate(glm::translate(M(1), V(2, -.19f, -3)), -.58f, V(0, 1, 0)), -.24f, V(0, 0, 1));
    const M body = glm::translate(hull, V(0, .1f, 0));
    for (size_t i = 0; i < FleetBoat::jets.size(); ++i) {
        const V p = FleetBoat::jets[i];
        const V axle = p + FleetBoat::scoopPin;
        const V outboard(i ? .278f : -.278f, 0, 0);
        const V base = axle + outboard + FleetBoat::cylinderPin;
        const V tip = axle + outboard + FleetBoat::pistonPin;
        const std::string suffix = "-" + std::to_string(i) + "-lod" + std::to_string(level) + ".qmodel";
        // Inspect the actual stern hardware, including the bore at the last
        // cross-section. Vertices may be repeated at a hard normal split.
        V centre(0);
        int n = 0;
        for (std::string member : {"nozzle", "sleeve", "rod", "bucket"}) {
            const auto part = read(dir / ("thunder-" + member + suffix));
            if (!part || part->meshes.empty()) return false;
            const auto a = member == "sleeve" ? base : member == "rod" ? tip : axle;
            const float radius = member == "bucket" ? .0165f : .011f;
            int eye = 0;
            for (const auto& mesh : part->meshes)
                for (const auto& v : mesh.vertices) {
                    const V q = v.position - cockpit::thunderOrigin;
                    const V d = q - a;
                    if (std::abs(std::hypot(d.y, d.z) - radius) < .00015f &&
                        (member == "bucket" || std::abs(d.x) < .019f))
                        ++eye;
                    if (member == "nozzle" && std::abs(q.z - p.z - .344f) < .00015f &&
                        std::abs(glm::length(glm::vec2(q - p)) - .126f) < .00015f) {
                        centre += q;
                        ++n;
                    }
                }
            if (member != "nozzle" && eye < 8) return false;
        }
        if (n < 12) return false;
        centre /= float(n);
        if (glm::distance(centre, p + FleetBoat::throat) > .00015f) return false;
        for (int k = -12; k <= 12; ++k) {
            boat.setControls(1.f / 60.f, .75f, k / 12.f, 0, 0);
            const auto& d = boat.dynamics.drives[i];
            const M turn = hull * FleetBoat::nozzlePose(p, boat.control.helm * d.helm);
            if (glm::distance(at(turn, centre), at(body, d.outlet)) > .00016f) return false;
            for (int j = 0; j <= 32; ++j) {
                const auto link = FleetBoat::reverser(turn, p, j / 32.f);
                const V a = at(link.cylinder, base), b = at(link.piston, tip);
                if (glm::distance(at(turn, axle), at(link.gate, axle)) > .00001f ||
                    glm::distance(at(turn, base), a) > .00001f || glm::distance(at(link.gate, tip), b) > .00001f)
                    return false;
                const V direction = glm::normalize(b - a);
                const V rest = glm::normalize(tip - base);
                if (glm::distance(direction, glm::mat3(link.cylinder) * rest) > .00002f ||
                    glm::distance(direction, glm::mat3(link.piston) * rest) > .00002f)
                    return false;
                const float overlap = .233f + .230f - glm::distance(a, b);
                if (overlap < .028f || overlap > .17f) return false;
            }
        }
    }
    return true;
}

// The hull rides on the moving face: the water pushes back until the hull climbs as fast as the crest closes in,
// eases off on the way down, and never pulls. A dry or a resting hull gets nothing added.
bool jetCrest() {
    FleetBoat boat;
    boat.type = FleetBoat::Jet;
    boat.dynamics.mass = 1410.f;
    boat.dynamics.hulls.push_back({{0, -.1f, 0}, 5.35f, 2.18f, .34f, .0082f, 9.f});
    const float weight = boat.dynamics.mass * 9.81f;
    const V ahead(0, 0, -1);
    const auto sample = [&](float slope, float speed, float support, float climb = 0.f, float swell = 0.f) {
        FleetBoat::Dynamics::Motion body;
        body.position.y = FleetBoat::hullCentre;
        body.velocity = speed * ahead + V(0, climb, 0);
        boat.loads = {};
        boat.loads.force.y = support;
        boat.waterjetRide(body, {}, ahead, speed, [&](V p) {
            return quench::Buoyancy::Water{.height = -slope * p.z, .velocity = V(0, swell, 0)};
        });
        return boat.loads.force;
    };
    const auto along = [&](V force) { return glm::dot(force, ahead); };
    const V flat = sample(0, 12, weight), rising = sample(.15f, 12, weight), steep = sample(.75f, 12, weight);
    if (rising.y <= flat.y || along(rising) >= along(flat) || steep.y <= rising.y || steep.y >= 3.f * weight)
        return false;
    const V falling = sample(-.15f, 12, weight), drop = sample(-.75f, 12, weight);
    if (falling.y >= flat.y || drop.y < 0.f || along(drop) < 0.f) return false;
    // At the pace of the face the ride is that of flat water. A swell lifts a boat that lies still.
    if (glm::distance(sample(.15f, 12, weight, 1.8f), flat) > .01f * weight) return false;
    if (sample(0, 0, weight, 0, 1.f).y <= weight || sample(.15f, 0, weight) != V(0, weight, 0)) return false;
    if (sample(.15f, 12, 0) != V(0)) return false;

    // A crest gives way under a hull that it already throws up. The jet's own thrust stays.
    const auto thrown = [&](float climb) {
        FleetBoat::Dynamics::Motion body;
        body.velocity = V(0, climb, 0);
        boat.loads = {};
        boat.loads.propulsion.y = 700.f;
        boat.loads.force.y = 700.f + weight;
        boat.crestGivesWay(body);
        return boat.loads.force.y - 700.f;
    };
    return thrown(-3) == weight && thrown(2) == weight && thrown(4) < weight &&
           std::abs(thrown(9) - .25f * weight) < .001f * weight;
}

bool jets() {
    std::array<Drive, 2> d{};
    for (auto& j : d) {
        j.type = quench::BoatDynamics::Propulsion::Waterjet;
        j.helm = .39f;
    }
    d[0].load = 0.f;
    d[1].load = 4400.f;
    const auto b = DriveWash::measure(M(1), d, 1.f, 1.f / 8800.f, .38f);
    if (b.surface.thrust.x != 0.f || std::abs(b.surface.thrust.y - .5f) > .00001f || b.surface.direction.x <= 0.f) return false;
    d[1].load = -4500.f;
    const auto single = [&] { return DriveWash::measure(M(1), std::span(d).subspan(1), 0.f, .0002f, .19f); };
    if (single().surface.direction.y < .99f || single().surface.thrust.y != 0) return false;
    d[1].bucket = 1.f;
    if (single().surface.direction.y > -.99f) return false;
    d[1].bucket = 1.f / 1.52f;
    if (single().surface.thrust.x > .000001f || !std::isfinite(single().surface.direction.y)) return false;
    d[1].type = quench::BoatDynamics::Propulsion::Propeller;
    d[1].rpm = -.5f;
    return single().surface.direction.y < -.99f;
}

// The record behind an aerated stream: water keeps the way it left, whatever the outlet or the frame rate does since.
bool streams() {
    using demo::WashPlume;
    const auto close = [](V a, V b, float by) { return glm::distance(a, b) < by; };
    const V still(0);
    // A boat at 12 m/s that swings its nozzle, at 120 and at 30 frames a second.
    const auto swing = [&](int rate) {
        WashPlume s;
        for (int k = 1; k <= 2 * rate; ++k) {
            const float t = float(k) / float(rate), helm = .4f * std::sin(2.f * t);
            s.follow({.mouth = V(0, -.3f, -12.f * t),
                      .velocity = V(16.f * std::sin(helm), 0, 16.f * std::cos(helm) - 12.f),
                      .strength = std::min(t, 1.f)},
                     still, 1.f / float(rate));
        }
        return s;
    };
    const auto fine = swing(120), slow = swing(30);
    for (float age = .05f; age < 1.8f; age += .05f) {
        const auto a = fine.water(age), b = slow.water(age);
        if (!close(a.at, b.at, .03f) || std::abs(a.strength - b.strength) > .03f) return false;
    }
    // Hard over: what left before the turn holds its line. Then the pump stops and the stream runs out.
    WashPlume s;
    const auto run = [&](V aim, float strength, V current, float flight, int frames) {
        for (int k = 0; k < frames; ++k)
            s.follow({.velocity = 14.f * aim + current, .strength = strength, .flight = flight}, current, 1.f / 60.f);
    };
    run(V(0, 0, 1), 1.f, still, 0.f, 60);
    run(V(1, 0, 0), 1.f, still, 0.f, 24);
    const auto old = s.water(.8f), young = s.water(.2f);
    if (std::abs(old.at.x) > .02f || old.at.z < 1.f || std::abs(young.at.z) > .02f || young.at.x < .5f) return false;
    s.starve(still, still, 1.f / 60.f);
    if (!s.flowing()) return false;
    for (int k = 0; k < 180; ++k) s.starve(still, still, 1.f / 60.f);
    if (s.flowing()) return false;
    // Water that has left keeps its pace, so its width, when the nozzle of a boat under way comes up for air.
    s.clear();
    float ahead = 0.f;
    const auto sail = [&](float strength, float flight, int frames) {
        for (int k = 0; k < frames; ++k, ahead += .1f)
            s.follow({.mouth = V(0, -.1f, -ahead),
                      .velocity = V(0, 0, strength > 0.f ? 8.f : 0.f),
                      .strength = strength,
                      .flight = flight},
                     still, 1.f / 60.f);
    };
    std::array<float, 40> ages;
    for (std::size_t k = 0; k < ages.size(); ++k) ages[k] = .05f * float(k);
    sail(1.f, 0.f, 150);
    const auto before = s.pace(ages);
    if (std::abs(before.through - 8.f) > .1f || before.share < .5f || before.share > .65f) return false;
    for (int k = 0; k < 20; ++k) {
        sail(0.f, .06f, 1);
        const auto now = s.pace(ages);
        if (std::abs(now.through - before.through) > .3f || std::abs(now.share - before.share) > .03f) return false;
    }
    // A tidal stream takes all of it along.
    s.clear();
    run(V(0, 0, 1), 1.f, V(.6f, 0, 0), 0.f, 90);
    if (std::abs(s.water(1.f).at.x - .6f) > .02f) return false;
    // A nozzle in the air: its water falls until it strikes the surface. Then it skims along and rides on it.
    s.clear();
    run(V(0, 0, 1), 1.f, still, .2f, 90);
    const auto flies = s.water(.15f), lands = s.water(.2f), floats = s.water(.4f);
    if (flies.landed || !lands.landed || !floats.landed || flies.strength != 1.f || floats.strength != 1.f ||
        std::abs(lands.at.y + .196f) > .01f || std::abs(floats.at.y - lands.at.y) > .1f)
        return false;
    const auto risen = [](const V&) { return .5f; };
    if (s.afloat(flies, risen) != flies.at || !close(s.afloat(floats, risen), floats.at + V(0, .5f, 0), 1e-4f))
        return false;
    // At speed the jet must still land in the same place. Mixing with the
    // surrounding water slows only the part that has passed the strike.
    s.clear();
    for (int k = 0; k < 90; ++k)
        s.follow({.velocity = V(0, 0, 14), .strength = 1.f, .flight = .2f, .mixing = 4.5f}, still, 1.f / 60.f);
    const auto wet = s.water(.4f);
    if (!close(s.water(.15f).velocity, flies.velocity, 1e-4f) || !close(s.water(.2f).at, lands.at, 1e-4f) ||
        wet.at.z <= lands.at.z || wet.at.z >= floats.at.z || wet.velocity.z >= .6f * floats.velocity.z)
        return false;
    // The water that closes behind a hull carries the bands of its screws in. Seen from the water they stay streams.
    s.clear();
    for (int k = 0; k < 120; ++k)
        s.follow({.velocity = V(0, 0, 14), .strength = 1.f, .gather = V(.6f, 0, 0)}, still, 1.f / 60.f);
    if (s.water(.02f).gathered.x > .1f || std::abs(s.water(1.2f).gathered.x - .6f) > .01f ||
        s.water(1.2f).at.x != 0.f || s.shown(s.water(1.2f), risen).x != 0.f)
        return false;
    // At 16 m/s on a 40 m turn the screw has already left the tangent by over 3 m
    // after a second. Its bubbles stay on the arc while the excess velocity dies.
    const V tide(.6f, 0, .1f);
    const auto hub = [](float angle) { return V(40.f * (1.f - std::cos(angle)), -.3f, -40.f * std::sin(angle)); };
    for (const int rate : {30, 60, 120}) {
        s.clear();
        for (int k = -2 * rate; k <= 0; ++k) {
            const float a = .4f * float(k) / float(rate);
            s.follow({.mouth = hub(a),
                      .velocity = tide + 6.f * V(-std::sin(a), 0, std::cos(a)),
                      .radius = .18f,
                      .strength = 1.f,
                      .mixing = 3.2f},
                     tide, 1.f / float(rate));
        }
        const auto fresh = s.water(.05f), trail = s.water(1.f);
        if (fresh.velocity.z < 4.f || trail.strength < .99f || trail.at.x < 3.f ||
            glm::distance(trail.at, hub(-.4f) + tide) > 1.65f ||
            glm::length(glm::vec2(trail.velocity.x - tide.x, trail.velocity.z - tide.z)) > .2f)
            return false;
        // Move the idle drive across the old track. Only the tide and buoyancy
        // should carry the same parcel any appreciable distance now.
        for (int k = 1; k <= rate / 2; ++k)
            s.starve(V(6.f, -.3f, -6.f) * (2.f * float(k) / float(rate)), tide, 1.f / float(rate));
        const auto remnant = s.water(1.5f);
        if (s.water(.2f).strength > 0.f || remnant.strength < .99f ||
            !close(remnant.at, trail.at + .5f * tide + V(0, .11f, 0), .06f))
            return false;
    }
    // The strip of billows repeats without a seam, across the slices too.
    quench::JobSystem jobs;
    const auto pixels = WashPlume::noise(jobs);
    constexpr int n = WashPlume::kNoise, tile = WashPlume::kTile;
    if (pixels.size() != std::size_t(4 * WashPlume::kStrip * n)) return false;
    const auto texel = [&](int x, int y, int z) {
        return &pixels[std::size_t(4 * (z * tile + x + WashPlume::kStrip * y))];
    };
    for (int z = 0; z < n; ++z)
        for (int y = 0; y < n; ++y) {
            if (!std::equal(texel(0, y, z), texel(0, y, z) + 4, texel(n, y, z)) ||
                !std::equal(texel(n + 1, y, z), texel(n + 1, y, z) + 4, texel(1, y, z)))
                return false;
            for (int x = 0; x < tile; ++x)
                if (!std::equal(texel(x, y, z) + 2, texel(x, y, z) + 4, texel(x, y, (z + 1) % n))) return false;
        }
    return true;
}

// The water that a screw throws astern carries its thrust (actuator disc), so a sailing boat's outboard throws it
// slowly and a boat under way slower than one at the quay. Pumps and small outboards leave the whitest tracks.
bool slipstream() {
    for (const float diameter : {.23f, .38f})
        for (const float thrust : {60.f, 312.f, 6700.f})
            for (const float speed : {0.f, .8f, 2.85f, 15.f}) {
                const Drive d{.diameter = diameter, .load = thrust};
                const float gain = std::sqrt(speed * speed + DriveWash::push(d)) - speed;
                const float disc = .7854f * diameter * diameter;
                if (std::abs(1025.f * disc * (speed + .5f * gain) * gain / thrust - 1.f) > .01f) return false;
            }
    const auto foam = [](quench::BoatDynamics::Propulsion type, float radius) {
        const std::array drives{Drive{.type = type, .load = 300.f}};
        return DriveWash::measure(M(1), drives, 0.f, .001f, radius).surface.foam;
    };
    using enum quench::BoatDynamics::Propulsion;
    return foam(Propeller, .38f) == 1.f && foam(Propeller, .23f) > 3.f && foam(Waterjet, .38f) > 2.f;
}

// Each texel of the plume's tiles comes from its own column, row and slices, the borders from the other side.
bool noiseTiles() {
    constexpr int n = WashPlume::kNoise, tile = WashPlume::kTile, strip = WashPlume::kStrip;
    // Two volumes, so that every byte names its place: column and row, then row and slice.
    for (const bool deep : {false, true}) {
        std::vector<glm::vec2> field;
        field.reserve(std::size_t(n * n * n));
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    field.push_back(glm::vec2(deep ? glm::ivec2(y, z) : glm::ivec2(x, y)) / 255.f);
        const auto pixels = WashPlume::tiles(field);
        if (pixels.size() != std::size_t(strip * n * 4)) return false;
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < tile; ++x) {
                    const int column = x == 0 ? n - 1 : x == n + 1 ? 0 : x - 1, after = (z + 1) % n;
                    const std::array want = deep ? std::array{y, z, y, after} : std::array{column, y, column, y};
                    for (int i = 0; i < 4; ++i)
                        if (int(pixels[std::size_t(4 * (z * tile + x + strip * y) + i)]) != want[std::size_t(i)])
                            return false;
                }
    }
    return true;
}
} // namespace

// What the wake map makes of the depth it is handed: it presses the draught aside by what is missing to 1.
bool dryTransom() {
    const auto dry = [](float depth, float speed) { return quench::shader::quenchTransomDry(depth, speed); };
    for (const float share : {.05f, .3f, .5f, .8f, .97f})
        for (const float speed : {3.f, 7.f, 14.f})
            if (std::abs(dry(demo::DryTransom::depthFor(share, speed), speed) - share) > .002f) return false;
    // On the plane, at the hump and at a walk in calm water nothing changes.
    for (const auto [depth, speed] : {std::pair{.44f, 11.f}, {.9f, 7.2f}, {.7f, 2.f}, {.7f, 0.f}}) {
        demo::DryTransom steady;
        for (int i = 0; i < 600; ++i)
            if (steady.depth(depth, speed, false, 1.f / 60.f) != depth) return false;
    }
    // Gale 38 against a storm, every quarter of a second: the stern digs in, leaves the sea and lands again.
    constexpr std::array<std::pair<float, float>, 14> ride{{{.44f, 9.3f}, {.46f, 10.f}, {.83f, 9.6f}, {1.21f, 8.2f},
                                                            {1.42f, 6.4f}, {1.49f, 5.3f}, {1.4f, 5.f}, {.46f, 5.4f},
                                                            {0.f, 5.6f}, {0.f, 5.6f}, {.68f, 5.9f}, {1.54f, 6.4f},
                                                            {1.77f, 6.9f}, {1.65f, 7.3f}}};
    demo::DryTransom stern;
    float before = 1.f, bare = 0.f;
    for (std::size_t i = 0; i < ride.size(); ++i) {
        const auto [immersed, speed] = ride[i];
        const bool aloft = immersed <= 0.f;
        const float handed = stern.depth(immersed, speed, aloft, .25f);
        const float now = aloft ? 1.f : dry(handed, speed);
        if (handed > immersed || before - now > .06f) return false;
        if (i) bare = std::max(bare, dry(ride[i - 1].first, ride[i - 1].second) - dry(immersed, speed));
        before = now;
    }
    if (bare < .4f) return false; // without it the map changes its mind at once
    // Off the plane she floats again.
    for (int i = 0; i < 1800; ++i) stern.depth(.7f, 1.5f, false, 1.f / 60.f);
    return stern.held < .02f && stern.depth(.7f, 1.5f, false, 1.f / 60.f, true) == .7f && stern.held == 0.f;
}

int main(int argc, char** argv) {
    if (!dryTransom()) {
        std::cerr << "A transom that was dry fills at once\n";
        return 1;
    }
    if (argc != 2) return 1;
    if (!triple()) {
        std::cerr << "Triple outboard alignment or strength failed\n";
        return 1;
    }
    if (!jetCrest()) {
        std::cerr << "Jet 190 crest response failed\n";
        return 1;
    }
    if (!jets()) {
        std::cerr << "Jet steering or reverse failed\n";
        return 1;
    }
    if (!slipstream()) {
        std::cerr << "The speed of a screw's wash or its foam failed\n";
        return 1;
    }
    if (!streams()) {
        std::cerr << "Aerated stream record failed\n";
        return 1;
    }
    if (!noiseTiles()) {
        std::cerr << "The tiles of the plume's noise are out of place\n";
        return 1;
    }
    for (int i = 0; i < 4; ++i) {
        if (!singleJetMount(argv[1], i)) {
            std::cerr << "Jet 190 ride plate or nozzle LOD " << i << " failed\n";
            return 1;
        }
        if (!reversingGear(argv[1], i)) {
            std::cerr << "Thunder nozzle or reverser LOD " << i << " failed\n";
            return 1;
        }
        if (!lashings(argv[1], i)) {
            std::cerr << "Rudder lashing LOD " << i << " failed\n";
            return 1;
        }
        if (!rigging(argv[1], i)) {
            std::cerr << "Outboard harness LOD " << i << " failed\n";
            return 1;
        }
        if (!tiltGear(argv[1], i)) {
            std::cerr << "Tilt gear LOD " << i << " failed\n";
            return 1;
        }
        if (!bowriderDrive(argv[1], i)) {
            std::cerr << "Bowrider drive placement or finish LOD " << i << " failed\n";
            return 1;
        }
        for (bool cat : {false, true}) {
            if (!auxiliaryDrive(argv[1], i, cat)) {
                std::cerr << (cat ? "Tiki" : "Sloop") << " auxiliary placement or finish LOD " << i << " failed\n";
                return 1;
            }
        }
        for (const float x : FleetBoat::outboards)
            if (!placement(argv[1], i, x)) return 1;
    }
    std::cout << "6,600 Thunder deflector states, 196 Tiki steering poses, 1,032 helm and load states, four rotor and "
                 "harness levels, jet bucket direction and stream records passed\n";
}
