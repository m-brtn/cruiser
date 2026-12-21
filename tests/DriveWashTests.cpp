#include "DriveWash.h"
#include "FleetBoat.h"

#include <quench/assets/Model.h>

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

bool rigging(const std::filesystem::path& dir, int level) {
    const auto model = read(dir / ("angler-harness-lod" + std::to_string(level) + ".qmodel"));
    if (!model || model->skins.size() != 1 || model->meshes.size() != 1 ||
        model->skins.front().joints != std::vector<std::string>{"Well", "Port", "Keel", "Starboard", "Slack"})
        return false;
    const auto& rig = model->meshes.front();
    if (rig.skin != 0 || rig.skinning.size() != rig.vertices.size()) return false;
    constexpr auto axes = FleetBoat::outboards;
    std::array<unsigned, 3> sockets{};
    // Validate both clamps and the deformable span of every hose.
    for (size_t j = 0; j < rig.vertices.size(); ++j) {
        const auto& vertex = rig.vertices[j];
        const auto& skin = rig.skinning[j];
        const int motor = int(std::round(vertex.position.x / axes.back()));
        if (motor < -1 || motor > 1) return false;
        const int i = motor + 1;
        const float x = axes[i];
        // Quantisation may reorder equal weights in the cooked skin.
        std::array<float, 5> w{};
        for (int k = 0; k < 4; ++k) {
            if (skin.joints[k] >= w.size()) return false;
            w[skin.joints[k]] += skin.weights[k] / 65535.f;
        }
        const float t = w[i + 1];
        if (std::abs(w.back() - t * (1.f - t)) > .00005f || std::abs(w[0] - (1.f - t) * (1.f - t)) > .00005f)
            return false;
        const V p = vertex.position + FleetBoat::anglerBody;
        if (p.z < 4.096f || p.z > 4.414f || std::abs(p.x - x) > .141f) return false;
        if (t == 0.f) {
            // Fixed cuff is a circle centred on the physical deck fitting,
            // independent of the catalog bounds used to centre the export.
            const V root{x - .087f, .739f, 4.128f};
            if (std::abs(p.y - root.y) > .0003f || std::abs(glm::distance(p, root) - .026f) > .0026f) return false;
            sockets[i] |= 1;
        }
        if (t == 1.f && p.z > 4.35f) sockets[i] |= 2;
        if (t > .25f && t < .75f) sockets[i] |= 4;
        for (float angle : {-.38f, 0.f, .38f}) {
            const auto pose = FleetBoat::riggingPose(angle);
            const auto goal = FleetBoat::outboardPose(x, angle) * glm::vec4(p - V(x, 0, 0), 1);
            const float travel = 4.f * t * (1.f - t) * angle * (.063f - .178f * angle);
            const V flex = glm::mix(p, V(goal), t) + V(0, travel, 0);
            V q = FleetBoat::anglerBody;
            for (size_t k = 0; k < w.size(); ++k) q += w[k] * V(pose[k] * glm::vec4(vertex.position, 1));
            if (glm::distance(q, flex) > .00002f) return false;
            // Keep the entire moving conduit above the transom return.
            if (q.z > 4.23f && q.z < 4.27f && q.y < .778f) return false;
        }
    }
    return sockets == std::array<unsigned, 3>{7, 7, 7};
}

bool placement(const std::filesystem::path& dir, int level, float x) {
    const auto suffix = "-lod" + std::to_string(level) + ".qmodel";
    const auto model = read(dir / ("angler-prop" + suffix));
    const auto unit = read(dir / ((x == 0 ? "angler-centre" : "angler-drive") + suffix));
    if (!model || model->meshes.empty() || !unit || unit->meshes.size() != 1) return false;
    const auto& leg = unit->meshes.front();
    const auto& coating = unit->materials.at(leg.material);
    if (coating.baseColorTexture != "materials/marine/marine_outboard.ktx2") return false;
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
            if (!(v.uv.y > 0.f && v.uv.y < .5f)) return false;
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
    const float gap = FleetBoat::outboards.back() * std::cos(.38f) - 2.f * std::max(radius, halfWidth);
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
        for (auto& d : a.dynamics.drives) d.helm = .38f;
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

// A head sea changes the closing speed even if the craft has zero heave.
// A flat surface, a falling face and a dry bow must add no such impulse.
bool jetCrest() {
    FleetBoat boat;
    boat.type = FleetBoat::Jet;
    boat.dynamics.mass = 1410.f;
    boat.dynamics.hulls.push_back({{0, -.1f, 0}, 5.35f, 2.18f, .34f, .0082f, 9.f});
    const float weight = boat.dynamics.mass * 9.81f;
    const V ahead(0, 0, -1);
    const auto sample = [&](float slope, float height, float speed, float support) {
        FleetBoat::Dynamics::Motion body;
        body.position.y = FleetBoat::hullCentre + height;
        body.velocity = speed * ahead;
        boat.loads = {};
        boat.loads.force.y = support;
        boat.waterjetRide(body, {}, ahead, speed, [&](V p) { return -slope * p.z; });
        return boat.loads.force;
    };
    const V flat = sample(0, 0, 12, weight);
    const V rising = sample(.15f, 0, 12, weight);
    const V steep = sample(.75f, 0, 12, weight);
    return rising.y > flat.y && glm::dot(rising, ahead) < glm::dot(flat, ahead) &&
           steep.y > rising.y && steep.y < 2.f * weight &&
           sample(-.15f, 0, 12, weight) == flat && sample(.15f, 1, 12, weight) == flat &&
           sample(.15f, 0, 12, 0) == V(0) && sample(.15f, 0, 0, weight) == V(0, weight, 0);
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
} // namespace

int main(int argc, char** argv) {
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
    for (int i = 0; i < 4; ++i) {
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
        for (const float x : FleetBoat::outboards)
            if (!placement(argv[1], i, x)) return 1;
    }
    std::cout << "6,600 Thunder deflector states, 196 Tiki steering poses, 1,032 helm and load states, four rotor and "
                 "harness levels and jet bucket direction passed\n";
}
