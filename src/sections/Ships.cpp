#include "Ships.h"

#include "Demo.h"
#include "Gloss.h"
#include "LampGlares.h"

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
enum : int { LensKind = 1, PaneKind = 2, PictureKind = 3, SaloonKind = 4, CardKind = 9 };

constexpr float kFar = 6.25f;       // lengths of the ship, from there on her far model stands for her: some nine degrees
constexpr float kVisible = .15f;    // pixels that a ship may be off her true place before her models follow
constexpr int kStarts = 64;         // parts that begin to load in one frame
constexpr std::size_t kLights = 40; // real lights of all ships together
constexpr int kLeast = 10;          // of them, whatever the lamps on shore take
constexpr float kTurning = 3.f, kSliding = .2f; // of cranes and ramps, degrees and metres in a second (estimates)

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
        if (hull.room) m_families[h].field = assets.loadTexture(hull.room->field + ".ktx2");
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
                for (const auto place : part.places) {
                    const auto local = glm::rotate(glm::translate(glm::mat4(1), glm::vec3(place)), place.w, glm::vec3(0, 1, 0));
                    const auto middle = glm::vec3(local * glm::vec4(.5f * (part.low + part.high), 1)), size = .5f * (part.high - part.low);
                    const glm::vec3 half = glm::abs(glm::vec3(local[0])) * size.x + glm::abs(glm::vec3(local[1])) * size.y + glm::abs(glm::vec3(local[2])) * size.z;
                    // The paint of a sister belongs to the hull that it lies on.
                    const auto twin = std::ranges::find_if(ship.members, [&](const Member& m) {
                        return m.joint == part.joint && m.when == part.when && m.levels == part.levels && m.middle == middle && m.half == half && m.local == local;
                    });
                    if (twin != ship.members.end() && parts == &row.parts) {
                        twin->cuts.push_back({.model = part.model});
                        continue;
                    }
                    ship.members.push_back({.cuts = {{.model = part.model}}, .local = local, .middle = middle, .half = half, .levels = part.levels,
                                            .joint = part.joint, .number = number++, .when = part.when});
                }
        if (!row.far.empty()) {
            m_hullOf[row.far] = row.hull;
            const float length = ship.hull->length;
            ship.whole = {.cuts = {{.model = row.far}}, .middle = .5f * (row.low + row.high), .half = .5f * (row.high - row.low),
                          .levels = {12.f * length, 25.f * length, 50.f * length}};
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
            glm::vec3 glow, way = lamp.aim;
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
            const float code = float(lamp.circuit), arc = std::round(2.f * lamp.arc);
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

bool Ships::finish(std::string_view path, MaterialDesc& m) const {
    if (!path.starts_with("ships/")) return false;
    path.remove_prefix(6);
    const auto found = m_hullOf.find(path.substr(0, path.rfind("-lod")));
    const std::string_view name = m.name;
    if (name == "Ships / Lens") {
        m.surface = m_surface;
        m.params[0].x = LensKind;
        return true;
    }
    gloss::finish(m);
    if (name.ends_with("Window")) { // dark glass, no room behind it
        m.surface = m_surface;
        m.params[0] = {PaneKind, Circuit::Cabin, 0, 0};
        m.waterLight = false;
        return true;
    }
    if (m.textures[3]) {
        m.surface = m_surface;
        m.params[0] = {PictureKind, Circuit::Cabin, 1, 0};
        m.waterLight = false;
    }
    // Saltwind's bay-glass texture uses alpha 0.4 for clear laminate and 1 for the ceramic border.
    if (name.ends_with("Glazing")) m.paneOpacity = .4f;
    if (name.ends_with("Seat shell")) m.waterLight = false;
    if (found == m_hullOf.end() || !m_plan.hulls[found->second].room) return true;
    // Only opaque surfaces receive the light of the saloon. The glazing keeps its own reflection and transmission, also of the view out on
    // the far side.
    const auto& room = *m_plan.hulls[found->second].room;
    const bool enamel = name.ends_with("/ Enamel") && !room.twin; // the ceiling of a catamaran
    if (enamel || name.ends_with("Dry cabin") || name.ends_with("Painted plate") || name.ends_with("Nonslip deck") || name.ends_with("Working decks")) {
        m.surface = m_surface;
        m.waterLight = false;
        m.textures[3] = m_families[found->second].field->texture();
        m.params[0] = {SaloonKind, enamel, 0, 0};
        m.params[1] = glm::vec4(room.low, room.twin);
        m.params[2] = glm::vec4(room.high, 0);
    }
    return true;
}

void Ships::drop(SceneAssets& assets, Member& member) {
    for (auto& cut : member.cuts) {
        if (member.loading >= 0) assets.removeModel(cut.next);
        if (member.lod >= 0) assets.removeModel(cut.shown);
        cut.next = cut.shown = {};
    }
    member.lod = member.loading = -1;
}

void Ships::show(SceneAssets& assets, Ship& ship, bool present) {
    if (ship.present == present) return;
    ship.present = present;
    ship.afloat = false;
    if (present) return;
    for (auto& member : ship.members) drop(assets, member);
    drop(assets, ship.whole);
    ship.afar = ship.lit = false;
    ship.burning = 0;
    ship.away = 1e9f;
    ship.drawn = glm::mat4(0);
    for (const auto& card : ship.cards) assets.scene().setVisible(card.instance, false);
    for (auto& slot : ship.slots)
        if (slot >= 0) {
            auto& light = m_lights[std::size_t(std::exchange(slot, std::int8_t(-1)))];
            light.used = false;
            light.desc.intensity = 0;
            assets.scene().setLight(light.id, light.desc);
        }
}

void Ships::enter(SceneAssets& assets, Ship& ship, State state) {
    if (ship.state == state) return;
    ship.state = state;
    for (auto& member : ship.members)
        if (!(member.when & shiplamps::bit(state))) drop(assets, member);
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
        ship.motion.step(std::exchange(ship.owed, 0.f));
    }
    ship.pose = ship.motion.pose(ship.at, ship.yaw, view.level);
    ship.away = beyond(inFrame(ship.pose, view.eye), {0, .5f * (hull.top - hull.draught), 0}, .5f * glm::vec3(hull.beam, hull.top + hull.draught, hull.length));
}

// Her cranes, ramps and scanners. True if one of them has moved.
bool Ships::turn(Ship& ship, float dt) {
    const auto& joints = ship.hull->joints;
    if (joints.empty()) return false;
    const bool first = ship.joints.empty(), near = ship.away < 600.f;
    bool change = first;
    if (first) ship.joints.resize(joints.size(), glm::mat4(1)), ship.turned.resize(joints.size());
    for (std::size_t k = 0; k < joints.size(); ++k) {
        const auto& j = joints[k];
        const float rest = j.rest[std::size_t(ship.state)], was = ship.turned[k];
        if (j.spin != 0 && ship.state != State::Port)
            ship.turned[k] = near ? std::remainder(was + 6.f * j.spin * dt, 360.f) : was;
        else if (first || !near)
            ship.turned[k] = rest;
        else
            ship.turned[k] += glm::clamp(rest - was, -(j.slides ? kSliding : kTurning) * dt, (j.slides ? kSliding : kTurning) * dt);
        change |= ship.turned[k] != was;
    }
    if (!change) return false;
    for (std::size_t k = 0; k < joints.size(); ++k) { // a parent comes before its children
        const auto& j = joints[k];
        auto own = glm::translate(glm::mat4(1), j.slides ? ship.turned[k] * j.axis : j.pivot);
        if (!j.slides) own = glm::translate(glm::rotate(own, glm::radians(ship.turned[k]), j.axis), -j.pivot);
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
        assets.setInstanceColor(cut.shown, glm::vec4(1), {0, m.number, 0, float(ship.burning)});
        assets.setVisible(cut.shown, visible);
    }
    m.lod = want;
    m.loading = -1;
    return true;
}

void Ships::stream(SceneAssets& assets, Ship& ship, const View& view, bool switched, bool turned) {
    auto& scene = assets.scene();
    const bool moved = ship.motion.moved(ship.drawn, ship.pose, ship.hull->top) * view.pixelScale > kVisible * std::max(ship.away, 1.f);
    if (moved) ship.drawn = ship.pose;
    const float zoom = 900.f / view.pixelScale;
    const auto eye = inFrame(ship.pose, view.eye);
    const auto place = [&](const Member& m) {
        if (m.lod < 0) return;
        const auto pose = ship.pose * (m.joint < 0 ? m.local : ship.joints[std::size_t(m.joint)] * m.local);
        for (const auto& cut : m.cuts) assets.setTransform(cut.shown, pose, view.cut);
        ++written;
    };
    const auto colour = [&](const Member& m) {
        if (m.lod < 0) return;
        for (const auto& cut : m.cuts) assets.setInstanceColor(cut.shown, glm::vec4(1), {0, m.number, 0, float(ship.burning)});
    };

    const bool distant = !ship.row->far.empty() && ship.away * zoom > kFar * ship.hull->length * (ship.afar ? .86f : 1.f);
    const int before = waiting;
    if (distant || ship.afar) pick(assets, ship, ship.whole, ship.away * zoom, ship.afar);
    if (distant && !ship.afar && ship.whole.lod >= 0) {
        for (const auto& cut : ship.whole.cuts) assets.setVisible(cut.shown, true);
        for (auto& m : ship.members) drop(assets, m);
        ship.afar = true;
    }
    if (!distant) {
        const int parts = waiting;
        for (auto& m : ship.members) {
            if (!(m.when & shiplamps::bit(ship.state))) continue;
            pick(assets, ship, m, zoom * beyond(eye, m.middle, m.half), !ship.afar);
            if (moved || (turned && m.joint >= 0)) place(m);
            if (switched) colour(m);
        }
        if (ship.afar && waiting == parts) { // all of her has arrived behind the far model
            for (const auto& m : ship.members)
                if (m.lod >= 0)
                    for (const auto& cut : m.cuts) assets.setVisible(cut.shown, true);
            drop(assets, ship.whole);
            ship.afar = false;
        }
        if (!ship.afar && ship.whole.loading >= 0) drop(assets, ship.whole), waiting = std::max(before, waiting);
    }
    if (ship.whole.lod >= 0 && moved) place(ship.whole);
    if (ship.whole.lod >= 0 && switched) colour(ship.whole);

    // Her lamps show as soon as there is a hull to carry them.
    const bool lit = ship.afar || ship.lod() >= 0;
    for (const auto& card : ship.cards) {
        const bool on = lit && (ship.burning & card.circuits) != 0;
        if (switched || lit != ship.lit) {
            scene.setVisible(card.instance, on);
            scene.setInstanceColor(card.instance, glm::vec4(1), {0, view.level, 1, float(ship.burning)});
        }
        if (on && (moved || switched || lit != ship.lit || (turned && card.joint >= 0)))
            scene.setTransform(card.instance, card.joint < 0 ? ship.pose : ship.pose * ship.joints[std::size_t(card.joint)], view.cut);
    }
    ship.lit = lit;
}

void Ships::update(SceneAssets& assets, const View& view, const Sea& sea) {
    waiting = written = 0;
    m_startsLeft = kStarts;
    m_level = view.level;
    for (auto& ship : m_ships) {
        if (!ship.present) continue;
        move(ship, view, sea);
        const auto burning = shiplamps::burning(ship.state, view.night);
        const bool switched = burning != std::exchange(ship.burning, burning), turned = turn(ship, view.dt);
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
            float weight = 0, target = 0;
            const auto light = near && (ship.burning & shiplamps::bit(lamp.circuit)) ? thrown(lamp) : std::nullopt;
            if (light) {
                const auto delta = ship.world(lamp.joint < 0 ? lamp.at : glm::vec3(ship.joints[std::size_t(lamp.joint)] * glm::vec4(lamp.at, 1))) - view.eye;
                const float distance = glm::length(delta);
                target = 1.f - glm::smoothstep(.65f * light->reach, light->reach, distance);
                // As the lamps on shore are ranked (Site::light): broad pools before small ones, and little for what lies behind the eye.
                const float front = glm::smoothstep(0.f, std::max(1.f, .5f * distance), glm::dot(delta, forward) + light->range);
                const float size = light->reach / std::max(1.f, distance);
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
        if (!near) {
            const JPH::BodyID id(std::exchange(ship.body, ~0u));
            bodies.RemoveBody(id);
            bodies.DestroyBody(id);
            continue;
        }
        const auto q = glm::normalize(glm::quat_cast(glm::mat3(ship.pose)));
        const JPH::RVec3 at(ship.pose[3].x, ship.pose[3].y, ship.pose[3].z);
        const JPH::Quat turn(q.x, q.y, q.z, q.w);
        if (has) {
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

float Ships::free(glm::vec3 from, glm::vec3 to) const {
    float free = 1;
    const float length = glm::distance(from, to);
    for (const auto& ship : m_ships) {
        if (!ship.present || glm::distance(ship.at, {from.x, from.z}) > .5f * ship.hull->length + length + 10.f) continue;
        for (const auto& b : ship.hull->boxes) {
            if (!(b.when & shiplamps::bit(ship.state))) continue;
            const auto back = glm::inverse(glm::quat_cast(glm::rotate(glm::rotate(glm::mat4(1), b.yaw, glm::vec3(0, 1, 0)), b.pitch, glm::vec3(1, 0, 0))));
            const auto a = back * (inFrame(ship.pose, from) - b.at), run = back * (inFrame(ship.pose, to) - b.at) - a;
            float in = 0, out = 1;
            for (int k = 0; k < 3; ++k) {
                if (std::abs(run[k]) < 1e-5f) {
                    if (std::abs(a[k]) > b.half[k]) in = 2;
                    continue;
                }
                const float s = (-b.half[k] - a[k]) / run[k], t = (b.half[k] - a[k]) / run[k];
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
            if (s.burning & shiplamps::bit(circuit)) n += double(std::ranges::count(s.hull->lamps, circuit, &ShipPlan::Lamp::circuit));
        });
        return n;
    };
    if (name == "traffic_ferry_lod") return find("ro-ro-channel") ? find("ro-ro-channel")->lod() : -1;
    if (name == "traffic_cat_lod") return find("bay-sunreach") ? find("bay-sunreach")->lod() : -1;
    if (name == "traffic_fields") return double(std::ranges::count_if(m_families, [](const Family& f) { return f.field && f.field.ready(); }));
    if (name == "traffic_anchors") return burning(Circuit::AnchorWhite);
    if (name.starts_with("ships_")) {
        name.remove_prefix(6);
        if (name == "present") return double(std::ranges::count(m_ships, true, &Ship::present));
        if (name == "waiting") return waiting;
        if (name == "written") return written;
        if (name == "lights") return lamps;
        if (name == "clearance") return closest;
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
    if (what == "lod") return ship->afar ? 4 + ship->whole.lod : ship->lod();
    if (what == "parts") return double(std::ranges::count_if(ship->members, [](const Member& m) { return m.lod >= 0; }));
    if (what == "roll") return glm::degrees(ship->motion.at.x);
    if (what == "pitch") return glm::degrees(ship->motion.at.y);
    if (what == "heave") return ship->motion.at.z;
    if (what == "x") return ship->at.x;
    if (what == "z") return ship->at.y;
    if (what == "yaw") return glm::degrees(ship->yaw);
    if (what == "away") return ship->away;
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
