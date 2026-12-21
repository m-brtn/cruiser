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

bool placement(const std::filesystem::path& dir, int level, float x) {
    const auto suffix = "-lod" + std::to_string(level) + ".qmodel";
    const auto model = read(dir / ("tiki-prop" + suffix));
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
                const auto centre = glm::vec4(FleetBoat::tikiShaft + FleetBoat::tikiOrigin, 1);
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
    if (!jets()) {
        std::cerr << "Jet steering or reverse failed\n";
        return 1;
    }
    for (int i = 0; i < 4; ++i)
        for (const float x : FleetBoat::outboards)
            if (!placement(argv[1], i, x)) return 1;
    std::cout << "1,032 helm and load states, four rotor levels and jet bucket direction passed\n";
}
