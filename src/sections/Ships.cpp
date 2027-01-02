#include "Ships.h"

#include "Demo.h"
#include "Gloss.h"
#include "LampGlares.h"
#include "ShipBerths.h"

#include <quench/core/Log.h>
#include <quench/physics/PhysicsWorld.h>
#include <quench/render/MeshBuilder.h>

// clang-format off
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
// clang-format on

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>

namespace demo::bay {
using namespace quench;
using namespace quench::render;
using shiplamps::Circuit;

namespace {
// The kinds of ships.hlsl.
enum : int { LensKind = 1, PaneKind = 2, PictureKind = 3, SaloonKind = 4, PoolKind = 5, DisplayKind = 6, LegendKind = 7, MeterKind = 8, CardKind = 9, LiningKind = 10 };

constexpr float kVisible = .15f;    // pixels that a ship may be off her true place before her models follow
constexpr int kStarts = 64;         // parts that begin to load in one frame
constexpr std::size_t kLights = 40; // real lights of all ships together
constexpr int kLeast = 10;          // of them, whatever the lamps on shore take
constexpr float kTurning = 3.f, kSliding = .2f; // of cranes and ramps, degrees and metres in a second (estimates)
constexpr float kPlate = .08f;      // of a ramp below its hinge, as Saltwind's landing craft has it

// From the nearest face of a box, for a point in its frame.
float beyond(glm::vec3 p, glm::vec3 middle, glm::vec3 half) { return glm::length(glm::max(glm::abs(p - middle) - half, glm::vec3(0))); }

glm::vec3 inFrame(const glm::mat4& pose, glm::vec3 p) { return glm::transpose(glm::mat3(pose)) * (p - glm::vec3(pose[3])); }

// Ready with all its maps, or a white hull would show for a moment.
bool complete(const SceneAssets& assets, ModelInstanceId id) {
    const auto& model = assets.model(id);
    return model.ready() &&
           std::ranges::none_of(model->textures(), [](const auto& map) { return map.state() == assets::AssetState::Loading; });
}

// What a lamp throws on the deck around it. Estimates from the relative power of the fittings. A lamp in a room stops short of the
// deck below it.
struct Throw {
    float range, intensity, reach; // metres, and metres from which the eye sees none of it
};
std::optional<Throw> thrown(const ShipPlan::Lamp& lamp) {
    switch (lamp.circuit) {
    case Circuit::AnchorWhite: return Throw{2.5f, .45f, 90};
    case Circuit::Step: return Throw{1.4f, .1f * lamp.watts, 20};
    case Circuit::Saloon: return Throw{3.6f, .78f * lamp.watts, 180};
    case Circuit::Passage: return Throw{3.2f, .1f * lamp.watts, 90};
    case Circuit::Cabin:
    case Circuit::Bridge: return Throw{3.2f, .3f * lamp.watts, 90};
    case Circuit::Funnel:
    case Circuit::Deck:
    case Circuit::Cargo:
    case Circuit::Gangway: return Throw{std::clamp(1.4f * std::sqrt(lamp.watts), 3.f, 30.f), 1.2f * lamp.watts, 320};
    default: return {};
    }
}
} // namespace

Ships::Ship* Ships::find(std::string_view id) {
    const auto found = std::ranges::find_if(m_ships, [&](const Ship& s) { return s.id() == id; });
    return found == m_ships.end() ? nullptr : &*found;
}

Result<void> Ships::load(Scene& scene, SceneAssets& assets, SurfaceId surface) {
    auto plan = ShipPlan::load();
    if (!plan) return Error{"ships/ships.txt: " + plan.error()};
    m_plan = std::move(*plan);
    m_surface = surface;
    m_families.resize(m_plan.hulls.size());
    for (std::size_t h = 0; h < m_plan.hulls.size(); ++h) {
        const auto& hull = m_plan.hulls[h];
        for (const auto& part : hull.parts) m_hullOf[part.model] = h;
        for (const auto& room : hull.rooms) m_families[h].fields.push_back(assets.loadTexture(room.field + ".ktx2"));
        if (auto r = glare(scene, h); !r) return r;
    }
    for (std::size_t k = 0; k < kLights; ++k) m_lights.push_back({.id = scene.addLight({.intensity = 0.f})});

    m_ships.reserve(m_plan.ships.size());
    for (const auto& row : m_plan.ships) {
        auto& ship = m_ships.emplace_back();
        ship.row = &row;
        ship.hull = &m_plan.hullOf(row);
        ship.present = false;
        ship.motion = ShipMotion::of(*ship.hull);
        ship.slots.assign(ship.hull->lamps.size(), -1);
        for (const auto& part : row.parts) m_hullOf[part.model] = row.hull;
        int number = 0;
        for (const auto* parts : {&ship.hull->parts, &row.parts})
            for (const auto& part : *parts)
                for (const auto& place : part.places) {
                    const auto local = place.pose();
                    const auto middle = glm::vec3(local * glm::vec4(.5f * (part.low + part.high), 1)), size = .5f * (part.high - part.low);
                    const glm::vec3 half = glm::abs(glm::vec3(local[0])) * size.x + glm::abs(glm::vec3(local[1])) * size.y + glm::abs(glm::vec3(local[2])) * size.z;
                    // Keep fitted layers on one level, from the paint on a hull down to the cloth on a chair.
                    using Instrument = Member::Instrument;
                    auto instrument = Instrument::None;
                    if (ship.hull->display.model == part.model) instrument = Instrument::Display;
                    else if (ship.hull->display.meters == part.model) instrument = Instrument::Meters;
                    else if (part.joint >= 0 && ship.hull->joints[std::size_t(part.joint)].control.thruster()) instrument = Instrument::Lever;
                    const auto twin = std::ranges::find_if(ship.members, [&](const Member& m) {
                        return m.joint == part.joint && m.when == part.when && m.levels == part.levels && m.reach == part.reach && m.middle == middle && m.half == half &&
                               m.local == local && m.instrument == instrument;
                    });
                    if (twin != ship.members.end() && !twin->flag && !part.model.ends_with("-flag")) {
                        twin->cuts.push_back({.model = part.model, .tint = part.tint});
                        continue;
                    }
                    ship.members.push_back({.cuts = {{.model = part.model, .tint = part.tint}}, .local = local, .middle = middle, .half = half, .levels = part.levels,
                                            .reach = part.reach, .joint = part.joint, .number = number++, .when = part.when,
                                            .flag = part.model.ends_with("-flag"),
                                            .beyondHull = part.joint >= 0 && ship.hull->joints[std::size_t(part.joint)].beyondHull(), .instrument = instrument});
                }
        for (const auto& far : row.far) {
            m_hullOf[far.model] = row.hull;
            ship.wholes.push_back({.cuts = {{.model = far.model}}, .middle = .5f * (far.low + far.high), .half = .5f * (far.high - far.low), .levels = far.levels,
                                   .reach = far.from, .when = far.when});
        }
        const auto& family = m_families[row.hull];
        for (std::size_t k = 0; k < family.cards.size(); ++k) {
            auto card = family.cards[k];
            card.instance = scene.addInstance({.mesh = family.meshes[k], .material = m_glow, .visible = false, .castsShadows = false, .rayTraced = false});
            ship.cards.push_back(card);
        }
    }
    for (const auto& place : roadstead) {
        auto* ship = find(place.ship);
        if (!ship) return Error{std::format("{} lies at anchor and is not in ships.txt", place.ship)};
        ship->at = place.at;
        ship->yaw = place.yaw;
        ship->state = State::Anchor;
        ship->present = true;
    }
    return {};
}

// One card for each lens that one sees from afar, all of them in a single draw call. The vertex stage of ships.hlsl folds those up that
// are dark or look away, and gives the others the size that the glare of a lamp has for the eye.
Result<void> Ships::glare(Scene& scene, std::size_t number) {
    const auto& hull = m_plan.hulls[number];
    auto& family = m_families[number];
    if (!m_glow)
        m_glow = scene.addMaterial({.surface = m_surface, .roughness = 1, .blend = BlendMode::AlphaBlend, .shadows = ShadowMode::None,
                                    .params = {glm::vec4(CardKind, 0, 0, 0)}, .name = "Ships / Glare"});
    for (int joint = -1; joint < int(hull.joints.size()); ++joint) {
        MeshData cards;
        std::uint32_t circuits = 0;
        for (const auto& lamp : hull.lamps) {
            if (lamp.joint != joint || lamp.circuit == Circuit::Step || lamp.circuit == Circuit::Search) continue; // of a step one sees the tread
            circuits |= shiplamps::bit(lamp.circuit);
            glm::vec3 glow, way = lamp.glowOnly ? glm::vec3(0, -1, 0) : lamp.aim;
            if (shiplamps::marks(lamp.circuit)) {
                const float b = glm::radians(lamp.bearing);
                way = {std::sin(b), 0, -std::cos(b)};
                glow = lamp.circuit == Circuit::PortSide        ? LampGlares::red
                       : lamp.circuit == Circuit::StarboardSide ? LampGlares::green
                       : lamp.circuit == Circuit::Towing        ? glm::vec3(4.2f, 2.5f, .12f)
                       : lamp.circuit == Circuit::Signal        ? 3.f * lamp.colour / std::max({lamp.colour.r, lamp.colour.g, lamp.colour.b, .01f})
                                                                : LampGlares::white;
            } else
                glow = 9.5f * std::min(.82f, .52f * std::sqrt(lamp.watts / 15.f)) * lamp.colour;
            const auto first = std::uint32_t(cards.vertices.size());
            const float code = float(lamp.circuit + 32u * (lamp.when & 7u)), arc = lamp.glowOnly ? 0.f : std::round(2.f * lamp.arc);
            for (const glm::vec2 corner : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)})
                cards.vertices.push_back({lamp.at + glm::vec3(.125f * corner, 0), way, corner + 4.f * glm::vec2(code, arc), {glow, 1}});
            cards.indices.insert(cards.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
        }
        if (cards.vertices.empty()) continue;
        // The cards grow with the distance. Two empty triangles tell the culling how far.
        for (const float far : {-40.f, 40.f}) {
            const auto base = std::uint32_t(cards.vertices.size());
            cards.vertices.push_back({glm::vec3(far), {0, 1, 0}, {0, 0}, glm::vec4(0)});
            cards.indices.insert(cards.indices.end(), {base, base, base});
        }
        const auto mesh = scene.addMesh(cards.desc("lamps of " + hull.id));
        if (!mesh) return Error{mesh.error()};
        family.meshes.push_back(*mesh);
        family.cards.push_back({.joint = joint, .circuits = circuits});
    }
    return {};
}

bool Ships::finish(std::string_view path, MaterialDesc& m, SurfaceId cloth) const {
    if (!path.starts_with("ships/")) return false;
    dress(path.substr(6), m, cloth);
    if (const auto relief = m_plan.relief.find(m.name); relief != m_plan.relief.end() && (!m.surface || m.surface == m_surface)) {
        m.surface = m_surface;
        m.params[0].w = relief->second;
    }
    return true;
}

void Ships::dress(std::string_view path, MaterialDesc& m, SurfaceId cloth) const {
    const auto found = m_hullOf.find(path.substr(0, path.rfind("-lod")));
    const std::string_view name = m.name;
    const ShipPlan::Room* room = nullptr;
    std::size_t field = 0;
    if (found != m_hullOf.end()) {
        const auto& rooms = m_plan.hulls[found->second].rooms;
        // A moving control keeps the same light field as the fixed parts of its desk.
        const bool handle = name == "Liner / Power handle" || name == "Liner / Wheel grip" || name == "Liner / Helm order" ||
                            name.starts_with("Liner / Thrust ");
        auto at = handle ? std::ranges::find(rooms, Circuit::Bridge, &ShipPlan::Room::circuit)
                         : std::ranges::find(rooms, found->first, &ShipPlan::Room::model);
        if (at == rooms.end()) at = std::ranges::find(rooms, std::string_view{}, &ShipPlan::Room::model);
        if (at != rooms.end()) {
            room = &*at;
            field = std::size_t(at - rooms.begin());
        }
    }
    auto lightRoom = [&] {
        m.waterLight = false;
        m.textures[3] = m_families[found->second].fields[field]->texture();
        m.params[0].z = room->daylight;
        m.params[1] = glm::vec4(room->low, room->twin);
        m.params[2] = glm::vec4(room->high, float(room->circuit));
    };
    if (name == "Ships / Lens") {
        m.surface = m_surface;
        m.params[0].x = LensKind;
        if (room && room->daylight) lightRoom(); // daylight on the opal glass of an unlit lamp
        return;
    }
    if (name.ends_with("Flag") || name.ends_with("Bunting")) {
        m.surface = cloth;
        return;
    }
    gloss::finish(m);
    if (name.ends_with("Window") || name.ends_with(" window")) { // dark glass, no room behind it
        m.surface = m_surface;
        m.params[0] = {PaneKind, Circuit::Cabin, m.textures[0] ? 0.f : 1.f, 0}; // without a map: framed() of import_ships.py
        m.waterLight = false;
        return;
    }
    if (name == "Liner / Bridge LCD") {
        m.surface = m_surface;
        m.params[0] = {DisplayKind, 0, 0, 0};
        m.waterLight = false;
        return;
    }
    if (name == "Liner / Clear" && path.starts_with("ship-liner-searchlight-463-lod")) {
        // The cover and lamp envelope are closed shells. Each interface contributes its own reflection.
        m = gloss::clearGlass(m);
        m.doubleSided = false;
        m.clearCoatReflectance = .042f;
        return;
    }
    if (name == "Liner / Clear" && room && room->circuit == Circuit::Bridge) {
        m = gloss::clearGlass(m); // clear guard over the power key
        return;
    }
    if ((name == "Liner / Bridge keys" || name == "Liner / Helm order" || name == "Liner / Thrust meters") && room) {
        m.surface = m_surface;
        m.params[0] = {name == "Liner / Thrust meters" ? MeterKind : LegendKind, 0, 0, 0};
        m.textures[1] = m.textures[3]; // backlit ink. The switches have uniform metalness and roughness
        lightRoom();
        return;
    }
    if (name == "Liner / Instruments" || name == "Liner / Coffee Print") { // backlit by day too, independently of the cabin lamps
        m.waterLight = false;
        return;
    }
    if (name == "Liner / Pool" || name == "Liner / Basin" || name == "Liner / Lining") {
        const bool deep = name == "Liner / Basin";
        m.surface = m_surface;
        m.params[0] = {name == "Liner / Lining" ? LiningKind : PoolKind, Circuit::Passage, deep, 0};
        if (deep) {
            m.clearCoat = 1.f;
            m.clearCoatRoughness = .045f;
            m.clearCoatReflectance = .0204f; // one air to water interface
        }
        m.waterLight = false;
        return;
    }
    if (m.textures[3]) { // rows of windows, or the boards of a promenade under its lamps
        m.surface = m_surface;
        const auto circuit = name == "Liner / Colours" ? Circuit::Funnel : name.ends_with("Teak") ? Circuit::Passage : Circuit::Cabin;
        m.params[0] = {PictureKind, circuit, 1, 0};
        m.waterLight = false;
    }
    // Saltwind's bay-glass texture uses alpha 0.4 for clear laminate and 1 for the ceramic border.
    if (name.ends_with("Glazing")) m.paneOpacity = .4f;
    if (name.ends_with("Seat shell")) m.waterLight = false;
    if (!room) return;
    // Only opaque surfaces receive the light of the saloon. The glazing keeps its own reflection and transmission, also of the view out on
    // the far side.
    const bool enamel = name.ends_with("/ Enamel") && !room->twin; // the ceiling of a catamaran
    const bool interior = !room->model.empty() && !name.ends_with("/ Glass") && !name.ends_with("/ Hopper") && !name.ends_with("/ Clear");
    if (interior || enamel || name.starts_with("Liner / Saloon ") || name.ends_with("Dry cabin") || name.ends_with("Painted plate") ||
        name.ends_with("Nonslip deck") || name.ends_with("Working decks")) {
        m.surface = m_surface;
        m.params[0] = {SaloonKind, enamel, 0, 0};
        lightRoom();
    }
}

void Ships::drop(SceneAssets& assets, Member& member) {
    for (auto& cut : member.cuts) {
        if (member.loading >= 0) assets.removeModel(cut.next);
        if (member.lod >= 0) assets.removeModel(cut.shown);
        cut.next = cut.shown = {};
    }
    member.lod = member.loading = -1;
}

bool Ships::dock(SceneAssets& assets, Port& port, std::string_view who, std::span<const Plate> boats) {
    const auto berths = port.shipBerths();
    auto found = shipberths::arrange(m_plan, berths, who, [&](const ShipPlan::Ship& row) {
        const auto* ship = find(row.id);
        return ship->present && ship->berth < 0; // at anchor or on her way
    });
    if (!found) return false;
    m_port = &port;
    for (std::size_t b = 0; b < berths.size(); ++b) {
        if ((*found)[b] < 0) continue;
        const auto& hull = *m_ships[std::size_t((*found)[b])].hull;
        const Plate place{port.frame().world(berths[b].lie(hull.length, hull.beam)), .5f * glm::vec2(hull.beam, hull.length), port.frame().yaw(berths[b].bow - 90.f)};
        if (std::ranges::any_of(boats, [&](const Plate& boat) { return meet(place, boat, .1f); })) (*found)[b] = -1;
    }
    shipberths::alone(berths, *found);
    for (std::size_t s = 0; s < m_ships.size(); ++s) {
        auto& ship = m_ships[s];
        const auto at = std::ranges::find(*found, int(s));
        const int berth = at == found->end() ? -1 : int(at - found->begin());
        if (berth < 0) {
            if (ship.berth >= 0) show(assets, ship, false), ship.berth = -1;
            continue;
        }
        const auto& b = berths[std::size_t(berth)];
        ship.berth = berth;
        ship.at = port.frame().world(b.lie(ship.hull->length, ship.hull->beam));
        ship.yaw = port.frame().yaw(b.bow - 90.f); // the plan counts from its X axis, a ship looks to -Z
        ship.speed = ship.turning = 0;
        // Bow on to a landing a craft takes ballast aft until the hinge of her ramp comes over the edge. Two degrees at most, an estimate.
        ship.land = b.side == SitePlan::ShipBerth::Side::Bow ? b.deck.value_or(0.f) : 0.f;
        ship.trim = 0;
        for (const auto& j : ship.hull->joints)
            if (ship.land > 0 && j.name == "ramp") ship.trim = std::asin(std::clamp((ship.land + kPlate - j.pivot.y) / std::abs(j.pivot.z), 0.f, .035f));
        ship.afloat = false;
        enter(ship, State::Port);
        show(assets, ship, true);
    }
    for (std::size_t b = 0; b < berths.size(); ++b) port.call(b, (*found)[b] >= 0);
    for (auto& ship : m_ships) cast(assets, ship); // rig() lays them anew
    return true;
}

// ---- her lines

namespace {
constexpr float kCatalog = .021f; // thickness of the yard's rope
constexpr glm::vec4 kUsed{.60f, .565f, .48f, 1}; // on the white of its nylon: sun, salt and the decks of some hundred ports (estimate)

// Where she lies in still water.
glm::mat4 atRest(const Ships::Ship& ship) {
    return glm::rotate(glm::translate(glm::mat4(1), {ship.at.x, 0, ship.at.y}), ship.yaw, glm::vec3(0, 1, 0));
}
} // namespace

glm::vec3 Ships::eyeOf(const Ship::Warp& warp) const {
    return warp.host < 0 ? warp.line.eye + glm::vec3(0, m_level, 0) : m_ships[std::size_t(warp.host)].world(warp.line.eye);
}

void Ships::cast(SceneAssets& assets, Ship& ship) {
    for (auto& warp : ship.warps)
        for (auto& part : warp.pieces) m_cordage.stream(assets, part, glm::mat4(1), 1e6f);
    ship.warps.clear();
    ship.moored = ship.rigged = false;
}

void Ships::moor(Ship& ship) {
    ship.moored = true;
    const auto& hull = *ship.hull;
    const auto& site = m_port->site();
    const auto& berth = m_port->shipBerths()[std::size_t(ship.berth)];
    const auto rest = atRest(ship);
    std::vector<shiplines::Post> posts;
    int host = -1;
    if (berth.beside < 0) {
        for (const auto& p : m_port->posts()) posts.push_back({p.neck, p.radius, p.holds});
    } else {
        const auto found = std::ranges::find(m_ships, berth.beside, &Ship::berth); // between her and the quay
        if (found == m_ships.end()) return;
        host = int(found - m_ships.begin());
        posts = shiplines::chocks(*found->hull, found->at, found->yaw, ship.at);
    }
    using Side = SitePlan::ShipBerth::Side;
    shiplines::Berthed berthed{.hull = hull, .at = ship.at, .yaw = ship.yaw, .port = berth.side != Side::Starboard, .starboard = berth.side != Side::Port,
                               .posts = posts, .taken = std::vector<int>(posts.size())};
    for (const auto& other : m_ships)
        for (const auto& warp : other.warps) {
            if (warp.host != host) continue; // of other posts
            ++berthed.taken[std::size_t(warp.line.post)];
            const auto lip = other.at + warp.line.chock.x * glm::vec2(-other.ahead().y, other.ahead().x) - warp.line.chock.z * other.ahead(), eye = glm::vec2(eyeOf(warp).x, eyeOf(warp).z);
            berthed.spans.push_back({lip, eye});
        }
    shiplines::look(berthed, site.wharves, [&](glm::vec3 p) { return site.struck(p); });
    const float d = hull.rope;
    for (const auto& line : shiplines::lay(berthed)) {
        auto& warp = ship.warps.emplace_back();
        warp.line = line;
        warp.host = host;
        const auto from = glm::vec3(rest * glm::vec4(line.chock, 1));
        const auto* w = shiplines::quayUnder(site.wharves, line.eye);
        const float t = w ? shiplines::crossing(*w, {from.x, from.z}, {line.eye.x, line.eye.z}).at : 1.f;
        // A rope that comes from high over the quay never touches its edge.
        if (w && t < 1 && glm::mix(from.y, line.eye.y, t) < w->deck + 1.f) warp.over = *w;
        const auto edge = shiplines::edgeOf(warp.over ? w : nullptr, from, line.eye, d);
        const float piece = 4.f * d / kCatalog;
        warp.count = {std::max(1, int(std::ceil(1.03f * glm::distance(from, edge) / piece))),
                      warp.over ? std::max(1, int(std::ceil(1.03f * glm::distance(edge, line.eye) / piece))) : 0};
        warp.pieces.resize(std::size_t(warp.count[0] + warp.count[1] + 1));
        if (host >= 0) warp.line.eye = inFrame(atRest(m_ships[std::size_t(host)]), line.eye);
    }
    static constexpr std::array uses{"head", "breast", "spring", "stern", "any"};
    std::string list;
    for (const auto& warp : ship.warps) {
        const auto from = glm::vec3(rest * glm::vec4(warp.line.chock, 1)), to = host < 0 ? warp.line.eye : glm::vec3(atRest(m_ships[std::size_t(host)]) * glm::vec4(warp.line.eye, 1));
        const auto a = shiplines::angle({from.x, from.z}, {to.x, to.z}, to.y - from.y, ship.ahead(), (warp.line.chock.x < 0 ? -1.f : 1.f) * glm::vec2(-ship.ahead().y, ship.ahead().x));
        const auto p = m_port->frame().local(glm::vec2(to.x, to.z));
        list += std::format("\n  {} at {:.1f} {:.1f}: bollard {:.1f} {:.1f}, {:.0f} m, {:.0f} deg ahead of square, {:.0f} steep{}", uses[std::size_t(warp.line.use)], warp.line.chock.x,
                            warp.line.chock.z, p.x, p.y, a.run, a.off, a.steep, warp.over ? ", over the edge" : "");
    }
    log::info("demo", "{} lies at {} with {} lines{}", ship.name(), berth.name, ship.warps.size(), list);
}

void Ships::rig(SceneAssets& assets, const Port::Rope& rope, const View& view) {
    m_cordage.folder = "yard";
    m_cordage.waiting = 0;
    ropes = 0;
    for (auto& ship : m_ships)
        if (ship.fast() && !ship.moored) moor(ship);
    for (auto& ship : m_ships) {
        if (ship.warps.empty()) {
            if (!ship.fast()) ship.moored = false;
            continue;
        }
        const float d = ship.hull->rope, k = d / kCatalog;
        // From there on a rope is less than a third of a pixel.
        const float reach = std::min(450.f, 3.f * d * view.pixelScale);
        const auto* host = ship.warps.front().host < 0 ? nullptr : &m_ships[std::size_t(ship.warps.front().host)];
        const bool tied = ship.fast() && (!host || host->fast()), moved = !ship.rigged || ship.waved || (host && host->waved);
        ship.rigged = true;
        for (auto& warp : ship.warps) {
            const auto& line = warp.line;
            const auto from = ship.world(line.chock), eye = eyeOf(warp);
            const bool near = tied && std::min(glm::distance(view.eye, from), glm::distance(view.eye, eye)) < 1.2f * reach;
            const auto lift = glm::vec3(0, view.level, 0);
            const auto edge = shiplines::edgeOf(warp.over ? &*warp.over : nullptr, from - lift, eye - lift, d) + lift;
            const std::array<glm::vec3, 2> start{from, edge};
            // Some thirty times as long as the rope is thick, and never longer than the way from the edge.
            const auto last = eye - (warp.over ? edge : from);
            const float whole = glm::length(last), splice = std::clamp(28.f * d, line.radius + .15f, .85f * whole);
            const std::array<glm::vec3, 2> end{warp.over ? edge : eye - splice / whole * last, eye - splice / whole * last};
            const float pull = near ? shiplines::pull(glm::distance(from, edge) + (warp.over ? whole : 0.f), line.length, d) : 1.f;
            std::size_t n = 0;
            const auto show = [&](glm::vec3 a, glm::vec3 b, glm::vec3 custom) {
                auto& part = warp.pieces[n++];
                if (part.name.empty()) part.name = rope.model, part.detail = .17f * k, part.reach = reach;
                if (!near && part.lod < 0 && part.loading < 0) return;
                const auto run = glm::normalize(b - a), side = glm::normalize(glm::vec3(run.z, 0, -run.x)), up = glm::cross(run, side);
                const auto pose = glm::translate(glm::mat4(glm::vec4(k * side, 0), glm::vec4(k * up, 0), glm::vec4(k * run, 0), glm::vec4(a, 1)), rope.pivot);
                const bool change = m_cordage.stream(assets, part, pose, near ? glm::distance(view.eye, .5f * (a + b)) : 1e6f);
                if (part.lod < 0) return;
                ++ropes;
                if (!change && !moved) return;
                assets.setTransform(part.model, pose, change);
                assets.setInstanceColor(part.model, kUsed, glm::vec4(custom, n == warp.pieces.size() ? 4 : 3));
            };
            for (std::size_t c = 0; c < 2; ++c) {
                const int count = warp.count[c];
                const auto chord = end[c] - start[c];
                const float length = glm::length(chord), hang = shiplines::sag(length, pull, d);
                const auto at = [&](float u) { return start[c] + u * chord - glm::vec3(0, 4.f * hang * u * (1.f - u), 0); };
                for (int i = 0; i < count; ++i) {
                    const auto a = at(float(i) / float(count)), b = at(float(i + 1) / float(count));
                    const bool splicing = i + 1 == count && (c == 1 || warp.count[1] == 0);
                    show(a, b, {hang / float(count * count) / k, glm::distance(a, b) / k, splicing ? .3f : 0.f});
                }
            }
            show(end[1], eye, {splice / k, line.radius / k, 0});
        }
        if (!tied) cast(assets, ship);
    }
    waiting += m_cordage.waiting;
}

bool Ships::set(SceneAssets& assets, std::string_view name, std::string_view value) {
    const auto cut = value.find('=');
    Ship* one = cut == value.npos ? nullptr : find(value.substr(0, cut));
    if (cut != value.npos) {
        if (!one || !one->present) return false;
        value.remove_prefix(cut + 1);
    }
    const auto each = [&](auto&& f) {
        for (auto& ship : m_ships)
            if (one ? one == &ship : ship.present && ship.berth >= 0) f(ship);
        return true;
    };
    if (name == "ship_state") {
        const auto state = value == "sea" ? State::Sea : value == "port" ? State::Port : State::Anchor;
        if (state == State::Anchor && value != "anchor") return false;
        return each([&](Ship& ship) { enter(ship, state); });
    }
    if (name != "ship_speed" && name != "ship_turn") return false;
    const auto number = parseFloat(value);
    if (!number || !std::isfinite(*number)) return false;
    return each([&](Ship& ship) {
        if (name == "ship_speed") ship.speed = .514444f * *number;
        else ship.turning = -glm::radians(*number / 60.f); // degrees per minute to starboard
        if (*number == 0.f) return;
        if (ship.berth >= 0) m_port->call(std::size_t(std::exchange(ship.berth, -1)), false);
        enter(ship, State::Sea);
    });
}

void Ships::show(SceneAssets& assets, Ship& ship, bool present) {
    if (ship.present == present) return;
    ship.present = present;
    ship.afloat = false;
    if (present) return;
    for (auto& member : ship.members) drop(assets, member);
    for (auto& whole : ship.wholes) drop(assets, whole);
    ship.afar = -1;
    ship.lit = false;
    ship.burning = 0;
    ship.away = 1e9f;
    ship.drawn = glm::mat4(0);
    ship.roof = {};
    for (const auto& card : ship.cards) assets.scene().setVisible(card.instance, false);
    for (auto& slot : ship.slots)
        if (slot >= 0) {
            auto& light = m_lights[std::size_t(std::exchange(slot, std::int8_t(-1)))];
            light.used = false;
            light.desc.intensity = 0;
            assets.scene().setLight(light.id, light.desc);
        }
}

void Ships::enter(Ship& ship, State state) {
    ship.state = state; // stream() takes away what she shows no more, as soon as the other parts are there
}

// ---- how she floats

void Ships::move(Ship& ship, const View& view, const Sea& sea) {
    const auto& hull = *ship.hull;
    if (view.dt > 0 && (ship.speed != 0 || ship.turning != 0)) {
        ship.yaw = std::remainder(ship.yaw + ship.turning * view.dt, glm::two_pi<float>());
        ship.at += ship.speed * view.dt * ship.ahead();
    }
    const auto feel = [&] {
        const auto ahead = ship.ahead(), starboard = glm::vec2(-ahead.y, ahead.x);
        ship.motion.feel([&](float x, float y) { return sea(ship.at + x * ahead + y * starboard); });
    };
    if (!ship.afloat) {
        feel();
        ship.motion.settle();
        ship.owed = 0;
        ship.afloat = true;
    }
    // Her stir is below a pixel from afar. Ask the sea less often then, but several times in each wave.
    const float pixels = view.pixelScale / std::max(ship.away, 1.f);
    ship.owed += view.dt;
    if (ship.owed > 0 && ship.owed >= std::clamp(.1f / pixels - .025f, 0.f, .25f)) {
        feel();
        ship.motion.step(std::exchange(ship.owed, 0.f), ship.fast());
    }
    if (!ship.fast()) ship.trim = std::max(0.f, ship.trim - .0005f * view.dt); // the ballast goes forward again, in half a minute
    auto lies = ship.motion;
    lies.at.y += ship.trim;
    ship.pose = lies.pose(ship.at, ship.yaw, view.level);
    ship.away = beyond(inFrame(ship.pose, view.eye), {0, .5f * (hull.top - hull.draught), 0}, .5f * glm::vec3(hull.beam, hull.top + hull.draught, hull.length));
}

// The angle, in degrees, that brings the toe of a ramp down on the land, whatever she does.
float Ships::onLand(const Ship& ship, std::size_t joint, float level) {
    const auto& j = ship.hull->joints[joint];
    float reach = 0;
    for (const auto& m : ship.members)
        if (m.joint == int(joint)) reach = std::max(reach, j.pivot.z - m.middle.z + m.half.z);
    return reach > 0 ? glm::degrees(ShipMotion::lay(ship.pose, j.pivot, reach, level + ship.land + kPlate)) : j.rest[std::size_t(ship.state)];
}

// Her cranes, ramps, scanners, shafts and rudders. True if one of them has moved.
bool Ships::turn(Ship& ship, const View& view) {
    const float dt = view.dt;
    const auto& joints = ship.hull->joints;
    if (joints.empty()) return false;
    const bool first = ship.joints.empty(), near = ship.away < 600.f;
    bool change = first;
    if (first) {
        ship.joints.resize(joints.size(), glm::mat4(1));
        ship.turned.resize(joints.size());
        ship.phase.resize(joints.size());
        ship.changed.resize(joints.size());
    }
    std::optional<float> rain, cover;
    std::optional<glm::vec2> apparent;
    for (std::size_t k = 0; k < joints.size(); ++k) {
        using Way = ShipPlan::Joint::Way;
        const auto& j = joints[k];
        float rest = j.rest[std::size_t(ship.state)], spin = 0;
        const float was = ship.turned[k];
        if (j.way == Way::Turn && ship.state != State::Port) spin = j.spin; // a scanner
        if (j.way == Way::Shaft) spin = j.spin * ship.speed / .514444f;
        // Hard over she turns through .57 of her length for each length that she makes (IMO MSC.137(76) allows a circle of five lengths,
        // most ships need three and a half).
        if (j.way == Way::Helm) rest = -j.spin * std::clamp(ship.turning * ship.hull->length / (.57f * std::max(1.f, std::abs(ship.speed))), -1.f, 1.f);
        float most = (j.way == Way::Slide ? kSliding : j.helmRate > 0 ? j.helmRate : kTurning) * dt;
        if (ship.land > 0 && ship.state == State::Port && j.name == "ramp") { // it lies on the landing while she stirs
            rest = onLand(ship, k, view.level);
            if (std::abs(rest - was) < .02f) rest = was;
            if (std::abs(rest - was) < 3.f) most = 3.f;
        }
        if (j.way == Way::Wipe) {
            // One sample for the bridge. A berthed ship parks the blades. Beyond their last level no carriage moves.
            const auto at = ship.world(j.pivot);
            if (glm::distance(at, view.eye) * 900.f > (1.1f * j.wiper.reach + 2.f) * view.pixelScale) {
                ship.phase[k] = ship.turned[k] = 0;
            } else {
                if (!rain) rain = ship.state == State::Sea && view.rain ? view.rain(at) : 0.f;
                ship.turned[k] = j.wiper.advance(ship.phase[k], *rain, dt);
            }
        } else if (j.way == Way::Cover) {
            if (!cover) {
                const auto at = ship.world(j.pivot);
                if (glm::distance(at, view.eye) * 900.f > (1.1f * j.cover.reach + 26.f) * view.pixelScale) {
                    ship.roof = {};
                    cover = 0;
                } else {
                    cover = ship.roof.advance(j.cover, ship.state == State::Sea, view.rain ? view.rain(at) : 0.f, dt);
                }
            }
            ship.turned[k] = j.cover.travel * *cover;
        } else if (j.way == Way::Scanner || j.way == Way::Cups || j.way == Way::Vane) {
            const auto at = ship.world(j.pivot);
            if (glm::distance(at, view.eye) * 900.f > (1.1f * j.mast.reach + 2.2f) * view.pixelScale) {
                ship.phase[k] = 0;
            } else if (j.way == Way::Scanner) {
                ship.turned[k] = j.mast.scan(ship.phase[k], was, j.spin, ship.state != State::Port, dt);
            } else {
                if (!apparent) {
                    const auto travel = ship.speed * ship.ahead();
                    const auto wind = view.wind ? view.wind(at) : glm::vec3(0);
                    const auto local = glm::transpose(glm::mat3(ship.pose)) * (wind - glm::vec3(travel.x, 0, travel.y));
                    apparent = glm::vec2(local.x, local.z);
                }
                ship.turned[k] = j.way == Way::Vane ? j.mast.vane(was, *apparent, dt)
                                                    : j.mast.cups(ship.phase[k], was, j.spin, glm::length(*apparent), dt);
            }
        } else if (j.way == Way::Control) {
            const auto& c = j.control;
            const float knots = ship.speed / .514444f;
            float command = knots;
            if (c.thruster()) command = ship.state == State::Sea ? c.transverse(-glm::degrees(ship.turning) * 60.f, knots) : 0.f;
            else if (c.input == ShipControl::Input::Rudder) command = ship.turned[std::size_t(c.rudder)];
            ship.turned[k] = !first && near ? c.advance(was, command, dt) : c.order(command);
        } else if (spin != 0)
            ship.turned[k] = near ? std::remainder(was + 6.f * spin * dt, 360.f) : was;
        else if (first || !near)
            ship.turned[k] = rest;
        else if (j.way != Way::Shaft)
            ship.turned[k] += glm::clamp(rest - was, -most, most);
        ship.changed[k] = first || ship.turned[k] != was || (j.parent >= 0 && ship.changed[std::size_t(j.parent)]);
        change |= ship.changed[k];
    }
    if (!change) return false;
    for (std::size_t k = 0; k < joints.size(); ++k) { // a parent comes before its children
        const auto& j = joints[k];
        if (!ship.changed[k]) continue;
        using Way = ShipPlan::Joint::Way;
        const bool slides = j.way == Way::Slide || j.way == Way::Wipe || j.way == Way::Cover;
        auto own = glm::translate(glm::mat4(1), slides ? ship.turned[k] * j.axis : j.pivot);
        if (!slides) own = glm::translate(glm::rotate(own, glm::radians(ship.turned[k]), j.axis), -j.pivot);
        ship.joints[k] = j.parent < 0 ? own : ship.joints[std::size_t(j.parent)] * own;
    }
    return true;
}

// ---- what one sees of her

// The level of one member. The old cut stays until the next one has arrived with its maps. True if it has changed.
bool Ships::pick(SceneAssets& assets, const Ship& ship, Member& m, float distance, bool visible) {
    int want = std::max(0, m.lod);
    while (want < 3 && distance > m.levels[std::size_t(want)]) ++want;
    while (want > 0 && distance < .85f * m.levels[std::size_t(want - 1)]) --want;
    if (m.loading >= 0 && m.loading != want) {
        for (auto& cut : m.cuts) assets.removeModel(std::exchange(cut.next, {}));
        m.loading = -1;
    }
    if (want == m.lod) return false;
    const auto pose = [&] { return ship.pose * (m.joint < 0 ? m.local : ship.joints[std::size_t(m.joint)] * m.local); };
    if (m.loading < 0) {
        if (m_startsLeft <= 0) return ++waiting, false;
        for (auto& cut : m.cuts) {
            --m_startsLeft;
            cut.next = assets.addModel(assets.loadModel(std::format("ships/{}-lod{}.qmodel", cut.model, want)), pose(), false);
        }
        m.loading = want;
    }
    if (!std::ranges::all_of(m.cuts, [&](const auto& cut) { return complete(assets, cut.next); })) return ++waiting, false;
    for (auto& cut : m.cuts) {
        if (m.lod >= 0) assets.removeModel(cut.shown);
        cut.shown = std::exchange(cut.next, {});
        assets.setTransform(cut.shown, pose(), true);
        assets.setInstanceColor(cut.shown, glm::vec4(cut.tint, 1), m.data(ship.burning));
        assets.setVisible(cut.shown, visible);
    }
    m.lod = want;
    m.loading = -1;
    return true;
}

// A flag stands out from its halyard by the wind that she feels, and that is the wind of her own way too. The cloth is that of the flags on
// shore (yard.hlsl, Site::stream), which hangs by its left edge.
void Ships::fly(SceneAssets& assets, const Ship& ship, Member& m, const View& view) {
    if (m.lod < 0) return;
    const auto foot = ship.world(glm::vec3(m.local[3]));
    const auto wind = view.wind(foot);
    const auto air = glm::vec2(wind.x, wind.z) - ship.speed * ship.ahead();
    const float speed = glm::length(air);
    if (speed > .015f) { // in a calm it keeps its last bearing
        const float aim = std::atan2(-air.y, air.x), turn = std::remainder(aim - m.bearing, glm::two_pi<float>());
        const float sweep = speed * view.dt / glm::mix(.3f, 1.68f, glm::smoothstep(.55f, 4.65f, speed));
        m.bearing = view.cut || std::abs(turn) <= sweep ? aim : m.bearing + std::copysign(sweep, turn);
    }
    const auto at = foot + (m.half.x + .025f) * glm::vec3(std::cos(m.bearing), 0, -std::sin(m.bearing)); // its middle, with the width of the collars
    const auto pose = glm::rotate(glm::translate(glm::mat4(1), at), m.bearing, glm::vec3(0, 1, 0));
    for (const auto& cut : m.cuts) {
        assets.setTransform(cut.shown, pose, view.cut);
        assets.setInstanceColor(cut.shown, glm::vec4(1), {view.night, speed, .341f * m.local[3].z, 1});
    }
}

ShipDisplay Ships::repeater(const Ship& ship) const {
    const auto& d = ship.hull->display;
    const auto scanner = std::size_t(d.scanner);
    ShipDisplay r;
    r.live = ship.state != State::Port && ship.phase[scanner] > 0;
    r.bearing = ship.turned[scanner] + d.bearing;
    r.rpm = ship.hull->joints[std::size_t(d.shaft)].spin * ship.speed / .514444f;
    r.rudder = ship.turned[std::size_t(d.rudder)];
    if (r.live) {
        const auto ahead = ship.ahead();
        for (const auto& other : m_ships)
            if (other.present && &other != &ship) r.contact(other.at - ship.at, ahead);
    }
    return r;
}

void Ships::stream(SceneAssets& assets, Ship& ship, const View& view, bool switched, bool turned) {
    auto& scene = assets.scene();
    const bool moved = ship.motion.moved(ship.drawn, ship.pose, ship.hull->top) * view.pixelScale > kVisible * std::max(ship.away, 1.f);
    if (moved) ship.drawn = ship.pose;
    ship.waved = moved;
    const float zoom = 900.f / view.pixelScale;
    const auto eye = inFrame(ship.pose, view.eye);
    const auto changed = [&](int joint) { return turned && joint >= 0 && ship.changed[std::size_t(joint)]; };
    const auto place = [&](const Member& m) {
        if (m.lod < 0) return;
        const auto pose = ship.pose * (m.joint < 0 ? m.local : ship.joints[std::size_t(m.joint)] * m.local);
        for (const auto& cut : m.cuts) assets.setTransform(cut.shown, pose, view.cut);
        ++written;
    };
    const auto colour = [&](const Member& m) {
        if (m.lod < 0) return;
        for (const auto& cut : m.cuts) assets.setInstanceColor(cut.shown, glm::vec4(cut.tint, 1), m.data(ship.burning));
    };
    const auto reveal = [&](const Member& m) {
        if (m.lod >= 0)
            for (const auto& cut : m.cuts) assets.setVisible(cut.shown, true);
    };

    const auto distance = [&](const Member& m) {
        const auto centre = m.beyondHull ? glm::vec3(ship.joints[std::size_t(m.joint)] * glm::vec4(m.middle, 1.f)) : m.middle;
        return zoom * beyond(eye, centre, m.half);
    };
    const auto gone = [&](const Member& m, float d) {
        return !shiplamps::shows(m.when, ship.state, view.night) || (m.reach > 0 && d > m.reach * (m.lod < 0 ? 1.f : 1.1f));
    };

    // Roof panels and radar arrays span the change to the whole model. Each has its own range.
    // What is there stays until the other has arrived with its maps.
    int want = -1;
    for (int k = 0; k < int(ship.wholes.size()); ++k)
        if (shiplamps::shows(ship.wholes[std::size_t(k)].when, ship.state, view.night)) want = k;
    if (want >= 0 && ship.away * zoom <= ship.wholes[std::size_t(want)].reach * (ship.afar >= 0 ? .86f : 1.f)) want = -1;
    for (int k = 0; k < int(ship.wholes.size()); ++k)
        if (k != want && k != ship.afar) drop(assets, ship.wholes[std::size_t(k)]);
    if (want >= 0) {
        auto& whole = ship.wholes[std::size_t(want)];
        pick(assets, ship, whole, ship.away * zoom, ship.afar == want);
        if (ship.afar != want && whole.lod >= 0) {
            reveal(whole);
            if (ship.afar >= 0) drop(assets, ship.wholes[std::size_t(ship.afar)]);
            for (auto& m : ship.members)
                if (!m.beyondHull) drop(assets, m);
            ship.afar = want;
        }
        for (auto& m : ship.members) {
            if (m.beyondHull) {
                const auto d = distance(m);
                if (gone(m, d)) drop(assets, m);
                else pick(assets, ship, m, d, true);
            }
            if (m.flag) {
                fly(assets, ship, m, view);
            } else {
                if (moved || changed(m.joint)) place(m);
                if (switched) colour(m);
            }
        }
    } else {
        const int before = waiting;
        bool stale = false;
        for (auto& m : ship.members) {
            const auto d = distance(m);
            if (gone(m, d)) {
                stale |= m.lod >= 0 || m.loading >= 0;
                continue;
            }
            pick(assets, ship, m, d, m.beyondHull || ship.afar < 0);
            if (m.flag) {
                fly(assets, ship, m, view);
                continue;
            }
            if (moved || changed(m.joint)) place(m);
            bool refresh = switched;
            using Instrument = Member::Instrument;
            if (m.lod >= 0 && m.instrument != Instrument::None) {
                glm::vec3 data = m.readings;
                if (m.instrument == Instrument::Display && m.lod < 3) data = repeater(ship).pack();
                if (m.instrument == Instrument::Meters) {
                    const auto& d = ship.hull->display;
                    const auto pitch = [&](int k) {
                        return ship.turned[std::size_t(k)] / ship.hull->joints[std::size_t(k)].control.limit;
                    };
                    data = {pitch(d.bow), pitch(d.stern), 0};
                }
                if (m.instrument == Instrument::Lever) {
                    const auto k = std::size_t(m.joint);
                    const auto axis = ship.hull->joints[k].axis;
                    data = {glm::radians(ship.turned[k]), std::atan2(-axis.x, -axis.z), -.5f};
                }
                refresh |= data != std::exchange(m.readings, data);
            }
            if (refresh) colour(m);
        }
        if (waiting == before && stale)
            for (auto& m : ship.members)
                if (gone(m, distance(m))) drop(assets, m);
        if (waiting == before && ship.afar >= 0) {
            for (const auto& m : ship.members) reveal(m);
            drop(assets, ship.wholes[std::size_t(ship.afar)]);
            ship.afar = -1;
        }
    }
    if (ship.afar >= 0 && moved) place(ship.wholes[std::size_t(ship.afar)]);
    if (ship.afar >= 0 && switched) colour(ship.wholes[std::size_t(ship.afar)]);

    // Her lamps show as soon as there is a hull to carry them.
    const bool lit = ship.afar >= 0 || ship.lod() >= 0;
    for (const auto& card : ship.cards) {
        const bool on = lit && (ship.burning & card.circuits) != 0;
        if (switched || lit != ship.lit) {
            scene.setVisible(card.instance, on);
            scene.setInstanceColor(card.instance, glm::vec4(1), {0, view.level, 1, float(ship.burning)});
        }
        if (on && (moved || switched || lit != ship.lit || changed(card.joint)))
            scene.setTransform(card.instance, card.joint < 0 ? ship.pose : ship.pose * ship.joints[std::size_t(card.joint)], view.cut);
    }
    ship.lit = lit;
}

void Ships::update(SceneAssets& assets, const View& view, const Sea& sea) {
    waiting = written = 0;
    m_startsLeft = kStarts;
    m_level = view.level;
    for (auto& ship : m_ships) {
        if (ship.berth >= 0) m_port->call(std::size_t(ship.berth), ship.fast());
        if (!ship.present) continue;
        move(ship, view, sea);
        const auto burning = shiplamps::burning(ship.state, view.night);
        const bool switched = burning != std::exchange(ship.burning, burning), turned = turn(ship, view);
        stream(assets, ship, view, switched, turned);
    }
}

// ---- the lamps that light her

void Ships::light(Scene& scene, const View& view) {
    struct Candidate {
        Ship* ship;
        std::size_t lamp;
        float target, weight;
        Throw light;
    };
    thread_local std::vector<Candidate> found;
    found.clear();
    const auto forward = glm::normalize(view.target - view.eye);
    for (auto& ship : m_ships) {
        const bool near = ship.present && ship.burning && ship.away < 320.f;
        if (!near && !ship.shining) continue;
        ship.shining = false;
        const auto& plan = ship.hull->lamps;
        for (std::size_t k = 0; k < plan.size(); ++k) {
            const auto& lamp = plan[k];
            if (lamp.glowOnly) continue;
            float weight = 0, target = 0;
            const auto light = near && (ship.burning & shiplamps::bit(lamp.circuit)) && (lamp.when & shiplamps::bit(ship.state)) ? thrown(lamp) : std::nullopt;
            if (light) {
                const auto delta = ship.world(lamp.joint < 0 ? lamp.at : glm::vec3(ship.joints[std::size_t(lamp.joint)] * glm::vec4(lamp.at, 1))) - view.eye;
                const float distance = glm::length(delta);
                target = 1.f - glm::smoothstep(.65f * light->reach, light->reach, distance);
                // As the lamps on shore are ranked (Site::light): broad pools before small ones, and little for what lies behind the eye.
                const float front = glm::smoothstep(0.f, std::max(1.f, .5f * distance), glm::dot(delta, forward) + light->range);
                // On a flight of stairs the tread is close enough to resolve even when a row of
                // saloon lights behind the bulkhead fills the budget. Raise its rank within one flight.
                // Keep the 1.4 m beam, the 20 m cutoff and the same number of live lights.
                const float rank = lamp.circuit == Circuit::Step ? glm::mix(100.f, light->reach, glm::smoothstep(6.f, 12.f, distance))
                                                                : light->reach;
                const float size = rank / std::max(1.f, distance);
                weight = target * glm::mix(.02f, 1.f, front) * std::sqrt(std::sqrt(light->intensity)) * size * size;
            }
            if (weight > 0) {
                found.push_back({&ship, k, target, weight, *light});
                ship.shining = true;
            } else if (ship.slots[k] >= 0) {
                auto& held = m_lights[std::size_t(std::exchange(ship.slots[k], std::int8_t(-1)))];
                held.used = false;
                held.desc.intensity = 0;
                scene.setLight(held.id, held.desc);
            }
        }
    }
    const auto budget = std::size_t(std::clamp(view.lampSlots, kLeast, int(m_lights.size())));
    // A threshold that runs on avoids a jump when two lamps change their rank.
    float threshold = 0;
    if (found.size() > budget) {
        m_weights.clear();
        for (const auto& c : found) m_weights.push_back(c.weight);
        std::nth_element(m_weights.begin(), m_weights.begin() + std::ptrdiff_t(budget), m_weights.end(), std::greater{});
        threshold = m_weights[budget];
    }
    lamps = 0;
    for (const bool release : {true, false}) // first the slots that come free
        for (const auto& c : found) {
            const float gain = threshold > 0 ? c.target * glm::smoothstep(threshold, 1.4f * threshold, c.weight) : c.target;
            auto& slot = c.ship->slots[c.lamp];
            if (release != (gain <= 0)) continue;
            if (release) {
                if (slot < 0) continue;
                auto& held = m_lights[std::size_t(std::exchange(slot, std::int8_t(-1)))];
                held.used = false;
                held.desc.intensity = 0;
                scene.setLight(held.id, held.desc);
                continue;
            }
            const auto& lamp = c.ship->hull->lamps[c.lamp];
            if (slot < 0) {
                const auto empty = std::ranges::find(m_lights, false, &Light::used);
                if (empty == m_lights.end()) continue;
                slot = std::int8_t(empty - m_lights.begin());
                empty->used = true;
                empty->desc = {.type = lamp.throws() ? LightType::Spot : LightType::Point,
                               .color = lamp.colour,
                               .intensity = -1,
                               .range = c.light.range,
                               .innerAngle = .55f * .5f * lamp.spread,
                               .outerAngle = .5f * lamp.spread,
                               .castsShadows = false,
                               .sourceRadius = lamp.radius};
            }
            ++lamps;
            auto& light = m_lights[std::size_t(slot)];
            auto desc = light.desc;
            const auto pose = lamp.joint < 0 ? c.ship->pose : c.ship->pose * c.ship->joints[std::size_t(lamp.joint)];
            desc.position = glm::vec3(pose * glm::vec4(lamp.at, 1));
            if (lamp.throws()) desc.direction = glm::mat3(pose) * lamp.aim;
            desc.intensity = gain * c.light.intensity;
            // The shadow maps belong to the lamps on shore as soon as one of them has a map.
            desc.castsShadows = lamp.circuit == Circuit::Saloon && !view.mapped;
            if (desc.intensity == light.desc.intensity && desc.castsShadows == light.desc.castsShadows && glm::distance(desc.position, light.desc.position) < .002f)
                continue;
            light.desc = desc;
            scene.setLight(light.id, desc);
        }
}

// ---- contact

void Ships::follow(PhysicsWorld& world, glm::vec2 boat, float dt) {
    for (auto& ship : m_ships) {
        const bool has = ship.body != ~0u;
        const bool near = ship.present && ship.afloat && glm::distance(ship.at, boat) < .5f * ship.hull->length + (has ? 190.f : 150.f);
        if (!near && !has) continue;
        auto& bodies = world.bodies();
        const auto q = glm::normalize(glm::quat_cast(glm::mat3(ship.pose)));
        const JPH::RVec3 at(ship.pose[3].x, ship.pose[3].y, ship.pose[3].z);
        const JPH::Quat turn(q.x, q.y, q.z, q.w);
        // Cranes, ramps and covers that rest elsewhere in another state make another shape.
        const bool other = has && ship.shaped != ship.state && std::ranges::any_of(ship.hull->boxes, [&](const ShipPlan::Box& b) {
            return !(b.when & shiplamps::bit(ship.shaped)) != !(b.when & shiplamps::bit(ship.state));
        });
        // Put at another berth she is there at once. Moved there by the solver she would sweep the boats out of the harbour.
        const bool elsewhere = has && JPH::Vec3(bodies.GetPosition(JPH::BodyID(ship.body)) - at).Length() > 5.f;
        if (!near || other || elsewhere) {
            const JPH::BodyID id(std::exchange(ship.body, ~0u));
            bodies.RemoveBody(id);
            bodies.DestroyBody(id);
            if (!near) continue;
        }
        if (ship.body != ~0u) {
            if (dt > 0) bodies.MoveKinematic(JPH::BodyID(ship.body), at, turn, dt);
            continue;
        }
        JPH::StaticCompoundShapeSettings shape;
        for (const auto& b : ship.hull->boxes)
            if (b.when & shiplamps::bit(ship.state))
                shape.AddShape({b.at.x, b.at.y, b.at.z}, JPH::Quat::sRotation(JPH::Vec3::sAxisY(), b.yaw) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), b.pitch),
                               new JPH::BoxShape({b.half.x, b.half.y, b.half.z}));
        if (shape.mSubShapes.empty()) continue;
        const auto made = shape.Create();
        if (made.HasError()) {
            log::error("demo", "{}: {}", ship.id(), made.GetError().c_str());
            continue;
        }
        const JPH::BodyCreationSettings body(made.Get(), at, turn, JPH::EMotionType::Kinematic, PhysicsLayers::kMoving);
        ship.body = bodies.CreateAndAddBody(body, JPH::EActivation::Activate).GetIndexAndSequenceNumber();
        ship.shaped = ship.state;
    }
}

void Ships::leave(PhysicsWorld& world) {
    for (auto& ship : m_ships) {
        if (ship.body == ~0u) continue;
        const JPH::BodyID id(std::exchange(ship.body, ~0u));
        world.bodies().RemoveBody(id);
        world.bodies().DestroyBody(id);
    }
}

// Her boxes on the map, over the water at rest. Her roll is left out: it moves them by centimetres.
std::vector<Site::Block> Ships::blocks(const Ship& ship) const {
    std::vector<Site::Block> out;
    for (const auto& b : ship.hull->boxes) {
        if (!(b.when & shiplamps::bit(ship.state))) continue;
        const auto at = ship.world(b.at);
        out.push_back({.at = {at.x, b.at.y, at.z}, .half = b.half, .pitch = 0, .yaw = ship.yaw + b.yaw});
    }
    return out;
}

void Ships::fenders(PhysicsWorld& world, const JPH::BodyID& boat, Site::Hull hull, float mass) {
    const auto at = world.bodies().GetCenterOfMassPosition(boat);
    for (const auto& ship : m_ships)
        if (ship.body != ~0u && glm::distance(ship.at, {float(at.GetX()), float(at.GetZ())}) < .5f * ship.hull->length + 14.f)
            Site::fend(world, boat, hull, mass, blocks(ship), closest, ship.speed * ship.ahead());
}

std::vector<perch::Bulk> Ships::bulks() const {
    std::vector<perch::Bulk> out;
    for (const auto& ship : m_ships) {
        if (!ship.present || ship.berth >= 0) continue;
        const float c = std::cos(ship.yaw), s = std::sin(ship.yaw);
        for (const auto& b : ship.hull->boxes)
            if (b.when & shiplamps::bit(ship.state))
                out.push_back({{ship.at.x + c * b.at.x + s * b.at.z, b.at.y, ship.at.y + c * b.at.z - s * b.at.x}, b.half, ship.yaw + b.yaw});
    }
    if (!m_port) return out;
    for (const auto& berth : m_port->shipBerths()) {
        const ShipPlan::Hull* largest = nullptr;
        for (const auto& hull : m_plan.hulls)
            if (shipberths::fits(hull, berth) && (!largest || hull.length > largest->length)) largest = &hull;
        if (!largest) continue;
        const auto at = m_port->frame().world(berth.lie(largest->length, largest->beam));
        out.push_back({{at.x, .5f * (largest->top - largest->draught), at.y}, .5f * glm::vec3(largest->beam, largest->top + largest->draught, largest->length),
                       m_port->frame().yaw(berth.bow - 90.f)});
    }
    return out;
}

bool Ships::hits(glm::vec3 point) const {
    return std::ranges::any_of(m_ships, [&](const Ship& ship) {
        if (!ship.present || glm::distance(ship.at, {point.x, point.z}) > .5f * ship.hull->length + 10.f) return false;
        const auto p = inFrame(ship.pose, point + glm::vec3(0, m_level, 0));
        return std::ranges::any_of(ship.hull->boxes, [&](const ShipPlan::Box& b) {
            if (!(b.when & shiplamps::bit(ship.state))) return false;
            const auto turn = glm::quat_cast(glm::rotate(glm::rotate(glm::mat4(1), b.yaw, glm::vec3(0, 1, 0)), b.pitch, glm::vec3(1, 0, 0)));
            return glm::all(glm::lessThan(glm::abs(glm::inverse(turn) * (p - b.at)), b.half));
        });
    });
}

bool Ships::covers(const Plate& boat, float slack) const {
    return std::ranges::any_of(m_ships, [&](const Ship& ship) {
        if (!ship.present || glm::distance(ship.at, boat.at) > .5f * ship.hull->length + glm::length(boat.half)) return false;
        return std::ranges::any_of(blocks(ship), [&](const Site::Block& b) {
            return b.at.y - b.half.y < 2.f && meet(boat, {{b.at.x, b.at.z}, {b.half.x, b.half.z}, b.yaw}, slack);
        });
    });
}

float Ships::free(glm::vec3 from, glm::vec3 to, float air) const {
    float free = 1;
    const float length = glm::distance(from, to);
    for (const auto& ship : m_ships) {
        if (!ship.present || glm::distance(ship.at, {from.x, from.z}) > .5f * ship.hull->length + length + 10.f) continue;
        for (const auto& b : ship.hull->boxes) {
            if (!(b.when & shiplamps::bit(ship.state))) continue;
            const auto back = glm::inverse(glm::quat_cast(glm::rotate(glm::rotate(glm::mat4(1), b.yaw, glm::vec3(0, 1, 0)), b.pitch, glm::vec3(1, 0, 0))));
            const auto a = back * (inFrame(ship.pose, from) - b.at), run = back * (inFrame(ship.pose, to) - b.at) - a;
            const auto half = b.half + air;
            float in = 0, out = 1;
            for (int k = 0; k < 3; ++k) {
                if (std::abs(run[k]) < 1e-5f) {
                    if (std::abs(a[k]) > half[k]) in = 2;
                    continue;
                }
                const float s = (-half[k] - a[k]) / run[k], t = (half[k] - a[k]) / run[k];
                in = std::max(in, std::min(s, t));
                out = std::min(out, std::max(s, t));
            }
            if (in <= out && in > 0) free = std::min(free, in);
        }
    }
    return free;
}

std::optional<double> Ships::value(std::string_view name) const {
    const auto burning = [&](Circuit circuit) {
        double n = 0;
        each([&](const Ship& s) {
            if (s.burning & shiplamps::bit(circuit))
                n += double(std::ranges::count_if(s.hull->lamps, [&](const auto& l) { return l.circuit == circuit && (l.when & shiplamps::bit(s.state)); }));
        });
        return n;
    };
    if (name == "traffic_ferry_lod") return find("ro-ro-channel") ? find("ro-ro-channel")->lod() : -1;
    if (name == "traffic_cat_lod") return find("bay-sunreach") ? find("bay-sunreach")->lod() : -1;
    if (name == "traffic_fields") {
        int n = 0;
        for (const auto& f : m_families) n += int(std::ranges::count_if(f.fields, [](const auto& field) { return field && field.ready(); }));
        return n;
    }
    if (name == "traffic_anchors") return burning(Circuit::AnchorWhite);
    if (name.starts_with("ships_")) {
        name.remove_prefix(6);
        if (name == "present") return double(std::ranges::count(m_ships, true, &Ship::present));
        if (name == "waiting") return waiting;
        if (name == "written") return written;
        if (name == "lights") return lamps;
        if (name == "clearance") return closest;
        if (name == "ropes") return ropes;
        if (name == "bodies") return double(std::ranges::count_if(m_ships, [](const Ship& s) { return s.body != ~0u; }));
        for (int c = 0; c < int(Circuit::Count); ++c)
            if (name == shiplamps::names[c]) return burning(Circuit(c));
        return {};
    }
    if (!name.starts_with("ship_")) return {};
    name.remove_prefix(5);
    const auto cut = name.rfind('_');
    if (cut == name.npos) return {};
    const auto* ship = find(name.substr(0, cut));
    if (!ship) return {};
    const auto what = name.substr(cut + 1);
    if (what == "here") return ship->present;
    if (what == "lod") return ship->afar >= 0 ? 4 + ship->wholes[std::size_t(ship->afar)].lod : ship->lod();
    if (what == "parts") return double(std::ranges::count_if(ship->members, [](const Member& m) { return m.lod >= 0; }));
    if (what == "steplights") {
        int active = 0;
        for (std::size_t k = 0; k < ship->slots.size(); ++k)
            if (ship->slots[k] >= 0 && ship->hull->lamps[k].circuit == Circuit::Step) ++active;
        return active;
    }
    if (what == "roof") {
        for (const auto& j : ship->hull->joints)
            if (j.way == ShipPlan::Joint::Way::Cover) return ship->roof.opening(j.cover.ramp);
        return {};
    }
    if (what == "lever" || what == "wheel" || what == "bowpitch" || what == "sternpitch") {
        using Input = ShipControl::Input;
        const auto input = what == "lever" ? Input::Speed : what == "wheel" ? Input::Rudder : what == "bowpitch" ? Input::Bow : Input::Stern;
        for (std::size_t k = 0; k < ship->turned.size(); ++k) {
            const auto& j = ship->hull->joints[k];
            if (j.way == ShipPlan::Joint::Way::Control && j.control.input == input) return ship->turned[k];
        }
        return {};
    }
    if (what == "sweep" || what == "rpm" || what == "rudder" || what == "targets") {
        if (ship->hull->display.model.empty() || ship->turned.empty()) return {};
        const auto r = repeater(*ship);
        if (what == "sweep") return r.live ? std::fmod(r.bearing + 720.f, 360.f) : -1.f;
        if (what == "rpm") return r.rpm;
        if (what == "rudder") return r.rudder;
        return double(std::ranges::count_if(r.targets, [](const auto& t) { return t.distance <= ShipDisplay::range; }));
    }
    if (what == "scanners" || what == "cups" || what == "vane") {
        using Way = ShipPlan::Joint::Way;
        int moving = 0;
        for (std::size_t k = 0; k < ship->turned.size(); ++k) {
            const auto way = ship->hull->joints[k].way;
            if (way == Way::Scanner && ship->phase[k] > 0) ++moving;
            if (way == Way::Cups && what == "cups") return ship->phase[k];
            if (way == Way::Vane && what == "vane") return ship->turned[k];
        }
        if (what == "scanners") return moving;
        return {};
    }
    if (what == "wipers") {
        int moving = 0;
        for (std::size_t k = 0; k < ship->turned.size(); ++k)
            if (ship->hull->joints[k].way == ShipPlan::Joint::Way::Wipe && ship->turned[k] > 0) ++moving;
        return moving;
    }
    if (what == "roll") return glm::degrees(ship->motion.at.x);
    if (what == "pitch") return glm::degrees(ship->motion.at.y);
    if (what == "heave") return ship->motion.at.z;
    if (what == "x") return ship->at.x;
    if (what == "z") return ship->at.y;
    if (what == "yaw") return glm::degrees(ship->yaw);
    if (what == "away") return ship->away;
    if (what == "lines") return double(ship->warps.size());
    if (what == "steepest" || what == "slackest") { // degrees below the fairlead, and metres that a line hangs through now
        double most = 0;
        for (const auto& warp : ship->warps) {
            const auto from = ship->world(warp.line.chock), to = eyeOf(warp);
            const float apart = glm::distance(from, to), d = ship->hull->rope;
            most = std::max(most, double(what == "steepest" ? glm::degrees(std::asin(std::abs(from.y - to.y) / apart))
                                                            : shiplines::sag(apart, shiplines::pull(apart, warp.line.length, d), d)));
        }
        return most;
    }
    return {};
}

// The steel above the water on both sides, as far along as her longest box and as high as what stands over the whole of it.
void Ships::walls(std::vector<hornfield::Wall>& out) const {
    for (const auto& ship : m_ships) {
        if (!ship.present || ship.hull->boxes.empty()) continue;
        const auto& boxes = ship.hull->boxes;
        const auto& side = *std::ranges::max_element(boxes, {}, [](const ShipPlan::Box& b) { return b.half.z * b.half.y; });
        float top = side.at.y + side.half.y;
        for (const auto& b : boxes)
            if (b.half.x > .8f * side.half.x && b.half.z > .5f * side.half.z) top = std::max(top, b.at.y + b.half.y);
        for (const float hand : {-1.f, 1.f}) {
            const auto at = ship.world({hand * side.half.x, 0, side.at.z}), across = glm::mat3(ship.pose) * glm::vec3(hand, 0, 0);
            out.push_back({.centre = {at.x, 0, at.z}, .normal = glm::normalize(glm::vec2(across.x, across.z)), .half = side.half.z, .low = 0, .high = top});
        }
    }
}
} // namespace demo::bay
