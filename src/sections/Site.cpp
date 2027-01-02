#include "Site.h"

#include <quench/physics/PhysicsWorld.h>
#include <quench/render/MeshBuilder.h>
#include <quench/render/Renderer.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

float Site::Zone::distance(glm::vec3 eye, float level) const {
    if (half == glm::vec2(0)) return glm::distance(eye, glm::vec3(at.x, level, at.y));
    const glm::vec2 d(eye.x - at.x, eye.z - at.y);
    const float c = std::cos(yaw), s = std::sin(yaw);
    const auto out = glm::max(glm::abs(glm::vec2(c * d.x - s * d.y, s * d.x + c * d.y)) - half, glm::vec2(0));
    return glm::length(glm::vec3(out, eye.y - level));
}

Site::Block& Site::solid(glm::vec3 at, glm::vec3 size, float angle, float pitch) {
    return blocks.emplace_back(Block{frame.world(at), .5f * glm::vec3(size.z, size.y, size.x), glm::radians(pitch),
                                     frame.yaw(angle - 90.f)});
}

bool Site::stream(SceneAssets& assets, Part& part, const glm::mat4& pose, float distance, int* startsLeft) {
    // Hold the old cut until the next is usable, then release its reference.
    constexpr std::array ranges{27.f, 95.f, 310.f};
    int want = std::max(0, part.lod);
    const float range = distance / part.detail;
    while (want < 3 && range > ranges[want]) ++want;
    while (want > 0 && range < .85f * ranges[want - 1]) --want;
    if (distance > part.reach * (part.lod < 0 ? .90f : 1.f)) want = -1;
    if (part.loading >= 0 && part.loading != want) {
        assets.removeModel(part.next);
        part.loading = -1;
    }
    if (want < 0) {
        if (part.lod >= 0) assets.removeModel(part.model);
        part.lod = -1;
        return false;
    }
    bool change = false;
    if (want != part.lod) {
        if (part.loading < 0) {
            if (startsLeft) {
                if (*startsLeft == 0) {
                    ++waiting;
                    return false;
                }
                --*startsLeft;
            }
            auto source = assets.loadModel(std::format("{}/{}-lod{}.qmodel", part.folder.empty() ? folder : part.folder, part.name, want));
            part.next = assets.addModel(source, pose, false);
            // The small cuts still have a silhouette. Let the renderer test
            // each mesh against the light and its apparent size. Only the
            // camera-facing glints have no physical surface at any distance.
            if (part.optics) assets.setCastsShadows(part.next, false);
            if (part.bed) assets.setWaterBed(part.next, true);
            part.loading = want;
        }
        if (assets.model(part.next).ready()) {
            if (part.lod >= 0) assets.removeModel(part.model);
            part.model = part.next;
            part.lod = want;
            part.loading = -1;
            assets.setVisible(part.model, true);
            change = true;
        } else
            ++waiting;
    }
    return change;
}

void Site::launch(Part& part) {
    const auto found = std::ranges::find(boats, part.at, &Boat::at);
    part.afloat = int(found - boats.begin());
    if (found != boats.end()) return;
    // Draught, weight and stability of the open pirogue in Saltwind's pack of the coasters, 8.6 m long.
    const ShipPlan::Hull hull{.id = part.name, .kind = "boat", .length = 2.f * part.half.z, .beam = 2.f * part.half.x, .draught = .36f,
                              .top = 2.f * part.half.y, .mass = 1.76f, .gm = .57f};
    boats.push_back({.at = part.at, .yaw = part.yaw, .motion = ShipMotion::of(hull)});
}

void Site::rock(Boat& boat, const View& view) {
    constexpr float kSeen = 260.f; // from there on some centimetres are less than a pixel
    const glm::vec2 place(boat.at.x, boat.at.z);
    const bool near = view.sea && glm::distance(view.eye, boat.at) < kSeen;
    if (near) {
        const glm::vec2 ahead(std::sin(boat.yaw), std::cos(boat.yaw)), starboard(-ahead.y, ahead.x);
        boat.motion.feel([&](float x, float y) { return view.sea(place + x * ahead + y * starboard); });
        boat.near ? boat.motion.step(view.dt, true) : boat.motion.settle();
    }
    boat.near = near;
    const auto pose = boat.motion.pose(place, boat.yaw + glm::pi<float>(), view.level) * glm::scale(glm::mat4(1), glm::vec3(-1, 1, -1)); // half a turn
    boat.stirred = boat.motion.moved(boat.pose, pose, 1.f) > .002f;
    if (boat.stirred) boat.pose = pose;
}

Result<void> Site::mark(Scene& scene, const SitePlan::Flash& flash, glm::vec3 colour, SurfaceId surface) {
    const int number = int(marks.size());
    const auto at = frame.world(flash.at);
    MeshData card;
    for (const glm::vec2 corner : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)})
        card.vertices.push_back({glm::vec3(.125f * corner, 0), {0, 1, 0}, corner, {flash.strength * colour, 1}});
    card.indices = {0, 1, 2, 0, 2, 3};
    // The card grows with the distance. Two empty triangles tell the culling how far.
    for (const float far : {-40.f, 40.f}) {
        const auto base = std::uint32_t(card.vertices.size());
        card.vertices.push_back({glm::vec3(far), {0, 1, 0}, {0, 0}, glm::vec4(0)});
        card.indices.insert(card.indices.end(), {base, base, base});
    }
    const auto mesh = scene.addMesh(card.desc());
    if (!mesh) return Error{mesh.error()};
    const auto material = scene.addMaterial({.surface = surface, .roughness = 1, .blend = BlendMode::AlphaBlend, .shadows = ShadowMode::None,
                                             .params = {glm::vec4(9, 1, 0, 0), glm::vec4(frame.c, frame.s, frame.origin)}, .name = "flashing mark"});
    marks.push_back({at, flash, scene.addInstance({.mesh = *mesh, .material = material, .visible = false, .castsShadows = false, .rayTraced = false})});
    for (auto& lamp : lamps)
        if (glm::distance(lamp.desc.position, at) < .5f) lamp.mark = number;
    for (auto& part : parts) {
        if (part.flag || part.optics) continue;
        const float c = std::cos(part.yaw), s = std::sin(part.yaw);
        const auto d = at - part.at;
        const auto inside = glm::abs(glm::vec3(c * d.x - s * d.z, d.y - part.half.y, s * d.x + c * d.z)) - part.half;
        if (std::max({inside.x, inside.y, inside.z}) > .4f) continue;
        auto& held = part.marks;
        if (held[0] < 0)
            held[0] = number;
        else if (held[1] < 0) {
            held[1] = number;
            if (along(marks[std::size_t(number)]) < along(marks[std::size_t(held[0])])) std::swap(held[0], held[1]);
        } else
            return Error{std::format("{} has more than two flashing lenses", part.name)};
    }
    return {};
}

void Site::flash(SceneAssets& assets, const View& view) {
    for (auto& mark : marks) {
        const auto to = frame.local({view.eye.x - mark.at.x + frame.origin.x, view.eye.z - mark.at.z + frame.origin.y});
        const float glow = view.night ? mark.light.rhythm.at(view.seconds) * mark.light.seen(to) : 0.f;
        auto& scene = assets.scene();
        if (glow != mark.glow) {
            scene.setVisible(mark.card, glow > 0);
            scene.setInstanceColor(mark.card, glm::vec4(1), {glow, view.level, 1, 2});
        }
        mark.glow = glow;
        if (glow > 0) scene.setTransform(mark.card, glm::translate(glm::mat4(1), mark.at + glm::vec3(0, view.level, 0)));
    }
}

// Each pixel of the sea asks every lamp that the whole bay sees in it. So only the brightest have their streak, of those whose image
// under the water lies ahead of the eye. They come and go within half a second.
void Site::mirror(const View& view) {
    constexpr std::size_t most = 8;
    const auto forward = glm::normalize(view.target - view.eye);
    const auto strength = [&](const Lamp& lamp) {
        const auto& p = lamp.desc.position;
        const glm::vec3 to(p.x - view.eye.x, view.level - p.y - view.eye.y, p.z - view.eye.z);
        const float away = glm::length(to);
        return lamp.desc.highlightRange > 1000.f && glm::dot(to, forward) > .5f * away ? lamp.fill / (away * away) : 0.f;
    };
    m_weights.clear();
    for (const auto& lamp : lamps)
        if (const float w = strength(lamp); w > 0.f) m_weights.push_back(w);
    float least = 0.f;
    if (m_weights.size() > most) {
        std::nth_element(m_weights.begin(), m_weights.begin() + most, m_weights.end(), std::greater{});
        least = m_weights[most];
    }
    const float step = view.dt > 0.f ? 2.f * view.dt : 1.f;
    streaks = 0;
    for (auto& lamp : lamps) {
        const float w = strength(lamp), want = w <= least ? 0.f : least > 0.f ? glm::smoothstep(least, 1.4f * least, w) : 1.f;
        lamp.streak += std::clamp(want - lamp.streak, -step, step);
        streaks += lamp.streak > 0.f;
    }
}

// The lamps that light something near the eye. The lenses and their distant glare do not need them.
void Site::light(SceneAssets& assets, const View& view, const Sight& sight) {
    const auto eye = view.eye;
    const auto away = glm::distance(eye, glm::vec3(hub.x, view.level, hub.y));
    // Pool radius and the distance over which it is worth shading that
    // pool are separate from visibility of the source on the horizon.
    const bool wasShading = pools > 0;
    pools = workLights = 0;
    shadowPools = streaks = 0;
    floodlights = 0.f;
    if (!wasShading && away >= (view.night ? poolReach : shopReach)) return;
    // The 35 slots keep 29 of Quench's 64 local ones free for the boats, channel
    // and beacon. A wide night view can also take in the transom
    // lights of both resident Anglers and one visitor. A small lamp
    // above a sign can matter more than a powerful one on the apron
    // behind the camera. Use the catalog viewing distance and keep
    // any pool reaching across the eye.
    // A continuous threshold avoids a jump when two lamps exchange rank.
    // Neither the lens nor its distant glare uses a slot.
    const int budget = std::max(view.lampSlots, 0), wideBudget = std::max(budget - 3 * 2, 0);
    const auto forward = glm::normalize(view.target - eye);
    const auto waterEye = eye - glm::vec3(0, view.level, 0);
    if (view.night) mirror(view);
    m_weights.clear();
    for (auto& lamp : lamps) {
        const auto delta = lamp.desc.position - waterEye;
        const auto distance = glm::length(delta);
        lamp.target = (view.night || lamp.shop) && here(lamp.call) ? 1.f - glm::smoothstep(.50f * lamp.cutoff, lamp.cutoff, distance) : 0.f;
        if (lamp.dims) lamp.target *= view.dusk > .001f ? view.dusk : 0.f;
        if (lamp.desc.highlightRange > 1000.f && lamp.desc.range < 2.f && lamp.streak == 0.f) lamp.target = 0.f; // nothing but an image
        if (sight && lamp.shop && lamp.target > 0.f) lamp.target *= sight(lamp, waterEye);
        if (lamp.target == 0.f) continue;
        const auto ahead = glm::dot(delta, forward) + lamp.desc.range;
        const auto inView = glm::smoothstep(0.f, std::max(1.f, .50f * distance), ahead);
        const auto size = lamp.cutoff / std::max(1.f, distance);
        // Prefer a broad pool over a small one of similar apparent
        // size. Compress the power ratio so this cannot drown a sign.
        // Give the opposite face of a shed less weight as we pass it.
        const auto face =
            lamp.face == glm::vec2(0)
                ? 1.f
                : glm::smoothstep(-1.35f, .25f, -glm::dot(glm::vec2(delta.x, delta.z), lamp.face) / lamp.desc.range);
        lamp.weight =
            lamp.target * glm::mix(.02f, 1.f, inView) * glm::mix(.02f, 1.f, face) * lamp.fill * size * size;
        m_weights.push_back(lamp.weight);
    }
    const auto cutoff = [&](std::size_t count) {
        if (m_weights.size() <= count) return 0.f;
        std::nth_element(m_weights.begin(), m_weights.begin() + count, m_weights.end(), std::greater{});
        return m_weights[count];
    };
    // Across a 68 degree view the 106 m between the piers fits at
    // about 80 m. Ease the work lights back in on the near half
    // of the approach. These distances are visual estimates.
    const float wide = view.night ? glm::smoothstep(40.f, 80.f, away) : 0.f;
    float threshold = cutoff(budget);
    if (wide > 0) threshold = glm::mix(threshold, cutoff(wideBudget), wide);
    // Rank the lights on the *receivers*. A lamp just behind the eye can be
    // lighting the truck in front of it. Sorting by distance to the bulb
    // alone tends to spend the last map on a wall or a nearby sign.
    std::array<Lamp*, kMaxRayLocalShadows> selected{};
    const int slots = std::clamp(view.depthSlots, 0, int(selected.size()));
    for (auto& lamp : lamps) {
        if (threshold > 0) lamp.target *= glm::smoothstep(threshold, 1.4f * threshold, lamp.weight);
        if (lamp.shop)
            workLights += lamp.target > 0;
        else
            floodlights = std::max(lamp.target, floodlights);
        if (!lamp.desc.castsShadows || lamp.target <= 0.f || !slots) continue;
        const auto v = lamp.desc.position - waterEye;
        const float distance = glm::length(v);
        const float range = lamp.desc.range;
        // The dispenser's short cone can still show in the water astern.
        // Keep it eligible for a depth map while its highlight is in range.
        // The pool of a high mast is as wide as the mast is tall, and its lamp is far from everyone who stands in it.
        const float reach = lamp.key       ? (lamp.shop ? 57.f : std::max(range * 4.f, lamp.desc.highlightRange))
                            : range > 40.f ? 1.25f * range
                                           : std::min(28.f, range + 8.f);
        if (distance > reach * (lamp.shadow ? 1.12f : 1.f)) continue;
        const auto centre = v + lamp.desc.direction * (.44f * range);
        const float front = glm::smoothstep(-.44f * range, .14f * range, glm::dot(centre, forward));
        const float nearby = 1.f + glm::dot(centre, centre) / (.21f * range * range);
        lamp.rank = lamp.target * lamp.fill * (.08f + .92f * front) / nearby;
        if (lamp.key) lamp.rank *= 2.4f;
        if (lamp.shadow) lamp.rank *= 1.22f; // Hold a layer through small changes of view.
        auto* next = &lamp;
        for (int i = 0; i < slots && next; ++i)
            if (!selected[i] || next->rank > selected[i]->rank) std::swap(selected[i], next);
    }
    for (auto& lamp : lamps) {
        const float gain = lamp.target * (lamp.mark < 0 ? 1.f : marks[std::size_t(lamp.mark)].glow);
        const bool shadow = std::find(selected.begin(), selected.end(), &lamp) != selected.end();
        shadowPools += shadow;
        if (lamp.target > 0) ++pools;
        // A lamp that the whole bay sees in the water keeps its streak as it keeps its glare. The start and the power are estimates.
        const float lift = lamp.desc.highlightRange < 1000.f ? 1.f
                                                             : std::pow(std::max(1.f, glm::distance(waterEye, lamp.desc.position) / 500.f), 1.5f);
        const float image = lamp.desc.highlightRange < 1000.f ? 1.f : lift * gain * lamp.streak;
        if (gain == lamp.gain && image == lamp.lift && shadow == lamp.shadow) continue;
        lamp.gain = gain;
        lamp.lift = image;
        lamp.shadow = shadow;
        auto desc = lamp.desc;
        if (lamp.desc.highlightRange > 1000.f) desc.highlightRadiance *= image;
        if (image == 0.f) desc.highlightRange = 0.f;
        desc.castsShadows = shadow;
        desc.position.y += view.level;
        desc.intensity *= gain;
        assets.scene().setLight(lamp.id, desc);
    }
}

void Site::draw(SceneAssets& assets, const View& view) {
    const auto eye = view.eye;
    const float level = view.level;
    const bool night = view.night;
    visible = staged = waiting = 0;
    glints = false;
    // At sea, one catalog batch stands for the parts of a zone. Start loading
    // behind it before the switch. Keep the same thresholds for a
    // visible change, even if the boat turns back halfway through.
    auto& remote = m_remote;
    remote.assign(zones.size(), false);
    for (std::size_t k = 0; k < zones.size(); ++k) {
        auto& zone = zones[k];
        zone.waiting = zone.staged = 0;
        auto& far = zone.far;
        if (far.name.empty()) {
            zone.local = true;
            continue;
        }
        const float away = zone.distance(eye, level);
        remote[k] = away > (zone.grouped() ? zone.show : zone.hide);
        bool loaded = false;
        if (remote[k]) {
            const auto at = far.at + glm::vec3(0, level, 0);
            const auto pose = glm::rotate(glm::translate(glm::mat4(1), at), far.yaw, glm::vec3(0, 1, 0));
            const int before = waiting;
            loaded = stream(assets, far, pose, away);
            zone.waiting = waiting - before;
            if (zone.grouped())
                zone.local = away <= (zone.local ? zone.hide : zone.prepare);
            else if (away > far.reach)
                zone.local = false;
        } else {
            if (far.loading >= 0) {
                assets.removeModel(far.next);
                far.loading = -1;
            }
            zone.local = true;
        }
        if (zone.grouped() && (loaded || lit != night))
            assets.setInstanceColor(far.model, glm::vec4(1), {night ? 1.f : 0.f, 0, 0, 0});
    }
    // Pace new requests only while the scene still wants the distant
    // view. A fast flyby can need the rest before the queue has drained.
    int startsLeft = 2;
    for (auto& boat : boats) rock(boat, view);
    for (auto& part : parts) {
        const bool fixed = !part.flag && !part.optics && part.call == SitePlan::kAlways;
        if (!here(part.call)) {
            if (part.lod >= 0 || part.loading >= 0) stream(assets, part, glm::mat4(1), 1e6f);
            continue;
        }
        auto& zone = zones[std::size_t(part.zone)];
        const bool preparing = zone.grouped() && remote[std::size_t(part.zone)];
        if (fixed && !zone.local) {
            if (part.lod >= 0 || part.loading >= 0) stream(assets, part, glm::mat4(1), 1e6f);
            continue;
        }
        auto at = part.at + glm::vec3(0, level, 0);
        float angle = part.yaw;
        glm::vec4 custom(night ? 1.f : 0.f, part.note);
        if (part.optics) {
            custom = {1, level, 0, 2};
        } else if (part.flag) {
            const auto air = view.fresher * view.weather.windAt(at);
            breeze = {air.x, air.z};
            const float speed = glm::length(breeze);
            // In a calm the collars keep their last bearing. When the wind
            // shifts, let the centre of the bunting swing at the local wind
            // speed. The effective radius of the folds is an estimate.
            if (speed > .015f) {
                const float aim = std::atan2(-breeze.y, breeze.x);
                const float turn = std::remainder(aim - angle, glm::two_pi<float>());
                const float arm = glm::mix(.3f, 1.68f, glm::smoothstep(.55f, 4.65f, speed));
                const float sweep = speed * view.dt / arm;
                angle = part.lod < 0 || std::abs(turn) <= sweep ? aim : angle + std::copysign(sweep, turn);
                part.yaw = angle;
            }
            fly = {std::cos(angle), -std::sin(angle)};
            at += glm::vec3(fly.x, 0, fly.y) * (1.8f + .106f); // outer edge of the two collars
            custom = {custom.x, speed, part.phase, 1};
        }
        const bool marked = part.marks[0] >= 0;
        if (marked && night) {
            // How dark each flashing lens is, and the X of the plan that parts them, out of the way of the other uses of w.
            const auto dark = [&](int k) { return k < 0 ? 0.f : 1.f - marks[std::size_t(k)].glow; };
            const auto [a, b] = part.marks;
            custom = {1, dark(a), dark(b), -20000.f - (b < 0 ? 5000.f : .5f * (along(marks[std::size_t(a)]) + along(marks[std::size_t(b)])))};
        }
        auto pose = glm::rotate(glm::translate(glm::mat4(1), at), angle, glm::vec3(0, 1, 0));
        if (part.pitch != 0.f) pose = glm::rotate(pose, part.pitch, glm::vec3(1, 0, 0));
        const auto* boat = part.afloat < 0 ? nullptr : &boats[std::size_t(part.afloat)];
        if (boat) pose = boat->pose;
        // Measure clearance to the nearest point of the oriented bounds.
        // A sphere around an 84 m pier put the entire fairway in the finest cut.
        const auto local = glm::transpose(glm::mat3(pose)) * (eye - at) - glm::vec3(0, part.half.y, 0);
        const float distance = glm::length(glm::max(glm::abs(local) - part.half, glm::vec3(0)));
        const int before = waiting;
        const bool change = stream(assets, part, pose, part.optics && !night ? 1e6f : distance,
                                   preparing && fixed && part.lod < 0 ? &startsLeft : nullptr);
        zone.waiting += waiting - before;
        if (part.lod < 0) continue;
        if (fixed && zone.grouped()) {
            if (change) assets.setVisible(part.model, false);
            ++zone.staged;
        } else
            ++visible;
        if (part.optics) glints = true;
        if (part.flag || (boat && (change || boat->stirred))) assets.setTransform(part.model, pose, change);
        if (change || part.flag || marked || lit != night) assets.setInstanceColor(part.model, part.tint, custom);
    }
    for (std::size_t k = 0; k < zones.size(); ++k) {
        auto& zone = zones[k];
        if (zone.grouped() && !remote[k] && !zone.waiting) {
            stream(assets, zone.far, glm::mat4(1), 1e6f);
            for (const auto& p : parts)
                if (p.zone == int(k) && p.lod >= 0 && !p.flag && !p.optics && p.call == SitePlan::kAlways) assets.setVisible(p.model, true);
            visible += zone.staged;
            zone.staged = 0;
        }
        staged += zone.staged;
        if (zone.grouped()) ++visible;
    }
    lit = night;
}

// Starboard horn centres in the same frame as the four fleet exports. Port
// mirrors the starboard castings. The rubber edges include the bathing step.
Site::Hardware Site::hardware(Hull hull) {
    switch (hull) {
    case Hull::Sport:
        return {{2.09f, 7.73f}, {.772f, 1.68f, -5.70f}, {1.908f, 1.24f, 3.74f}, {1.986f, 1.31f, .55f}};
    case Hull::Angler:
        return {{1.391f, 5.22f}, {.634f, 1.49f, -3.312f}, {1.202f, 1.02f, 3.139f}, {1.231f, 1.11f, -.053f}};
    case Hull::Jet:
        return {{1.20f, 2.90f}, {.727f, .862f, -2.388f}, {1.041f, .645f, 1.73f}, {1.056f, .901f, -1.147f}};
    case Hull::Bowrider:
        return {{1.30f, 4.08f}, {.693f, .953f, -2.516f}, {1.049f, .768f, 2.079f}, {1.111f, 1.024f, .932f}};
    }
}

std::vector<perch::Fixture> Site::fixtures() const {
    std::vector<perch::Fixture> out;
    for (const auto& part : parts) {
        // A bird finds no home on what drives away or rocks.
        if (part.flag || part.optics || part.afloat >= 0 || part.call != SitePlan::kAlways) continue;
        auto pose = glm::rotate(glm::translate(glm::mat4(1), part.at), part.yaw, glm::vec3(0, 1, 0));
        if (part.pitch != 0.f) pose = glm::rotate(pose, part.pitch, glm::vec3(1, 0, 0));
        out.push_back({part.name, pose});
    }
    return out;
}

std::vector<perch::Bulk> Site::bulks() const {
    std::vector<perch::Bulk> out;
    for (const auto& b : std::span(blocks).first(permanent))
        if (b.pitch == 0) out.push_back({b.at, b.half, b.yaw});
    return out;
}

// Visiting boats already have a Jolt body while another boat is at the
// helm. Include that same box in the rail contacts and aircraft checks.
bool meet(const Plate& a, const Plate& b, float slack) {
    const auto axes = [](const Plate& p) {
        const float c = std::cos(p.yaw), s = std::sin(p.yaw);
        return std::array<glm::vec2, 2>{{{c, -s}, {s, c}}};
    };
    const auto mine = axes(a), theirs = axes(b);
    const auto apart = [&](glm::vec2 n) {
        const auto width = [&](const Plate& p, const std::array<glm::vec2, 2>& e) {
            return p.half.x * std::abs(glm::dot(e[0], n)) + p.half.y * std::abs(glm::dot(e[1], n));
        };
        return std::abs(glm::dot(b.at - a.at, n)) > width(a, mine) + width(b, theirs) - slack;
    };
    return !apart(mine[0]) && !apart(mine[1]) && !apart(theirs[0]) && !apart(theirs[1]);
}

void Site::visitor(glm::vec2 at, float yaw, glm::vec2 half) {
    blocks.push_back({{at.x, 0, at.y}, {half.x, .68f, half.y}, 0, yaw});
}

// The hydrostatic box ends before the stem and swim step. Resist contact
// at the projecting sheer as well, without changing buoyancy or inertia.
// Stations (half breadth, distance aft) measured on Saltwind's full cuts.
// Last points include the drives, measured down and straight ahead. Their
// contact envelopes are estimates when the helm or trim is off centre.
// This is an approximation of the compression of the pile fenders.
void Site::fend(PhysicsWorld& world, const JPH::BodyID& id, Hull hull, float mass, std::span<const Block> blocks, float& closest, glm::vec2 drift) {
    constexpr std::array<std::array<glm::vec2, 9>, 4> rails{{
        {{{0, -7.27f},
          {.79f, -5.98f},
          {1.37f, -4.68f},
          {1.78f, -3.39f},
          {2.08f, -.81f},
          {2.09f, .49f},
          {1.93f, 5.65f},
          {1.79f, 6.95f},
          {.87f, 7.73f}}},
        {{{0, -4.32f},
          {.81f, -3.5f},
          {1.11f, -2.69f},
          {1.35f, -1.07f},
          {1.39f, .56f},
          {1.33f, 3.81f},
          {1.21f, 4.62f},
          {.85f, 5.21f},
          {0, 5.22f}}},
        {{{0, -2.9f},
          {.92f, -2.37f},
          {1.08f, -1.85f},
          {1.18f, -.79f},
          {1.2f, .26f},
          {1.14f, 1.85f},
          {1.1f, 2.37f},
          {1.04f, 2.9f},
          {0, 2.90f}}},
        {{{0, -3.26f},
          {.92f, -2.66f},
          {1.15f, -2.07f},
          {1.28f, -.87f},
          {1.30f, .32f},
          {1.27f, 1.51f},
          {1.2f, 2.7f},
          {1.16f, 3.3f},
          {0, 4.08f}}},
    }};
    auto& bodies = world.bodies();
    const auto at = bodies.GetCenterOfMassPosition(id);
    const auto rotation = bodies.GetRotation(id);
    const auto half = hardware(hull).half;
    for (const auto& b : blocks) {
        // Check the sheer against the occupied lift, the quay and moored
        // vessels too. Leave the pitched slab to the solid hull contact.
        if (b.pitch != 0 || b.at.y - b.half.y > 2.f) continue;
        const float reach = half.y + 1.f;
        const float s = std::sin(b.yaw), c = std::cos(b.yaw);
        const glm::vec2 along{c, -s}, across{s, c}, extent{b.half.x, b.half.z};
        auto localPoint = [&](JPH::RVec3Arg p) {
            const glm::vec2 d{float(p.GetX()) - b.at.x, float(p.GetZ()) - b.at.z};
            return glm::vec2(glm::dot(d, along), glm::dot(d, across));
        };
        if (glm::any(glm::greaterThan(glm::abs(localPoint(at)), extent + reach))) continue;
        float compression = 0;
        JPH::Vec3 normal = JPH::Vec3::sZero();
        JPH::RVec3 contact = at;
        for (auto p : rails[int(hull)]) {
            for (float side : {-1.f, 1.f}) {
                const auto point = at + rotation * JPH::Vec3(p.x * side, 0, p.y);
                const auto q = localPoint(point);
                const auto out = glm::abs(q) - extent;
                const float gap = out.x > 0 && out.y > 0 ? glm::length(out) : std::max(out.x, out.y);
                closest = std::min(closest, gap);
                const float depth = .035f - gap;
                if (depth <= compression) continue;
                compression = depth;
                const auto n = out.x > out.y ? along * std::copysign(1.f, q.x) : across * std::copysign(1.f, q.y);
                normal = JPH::Vec3(n.x, 0, n.y);
                contact = point;
            }
        }
        if (compression <= 0.f) continue;
        const float rate = (bodies.GetPointVelocity(id, contact) - JPH::Vec3(drift.x, 0, drift.y)).Dot(normal);
        const float lever = (contact - at).Cross(normal).GetY();
        const float effective = mass / (1.f + 3.f * lever * lever / glm::dot(half, half));
        const float reaction = std::max(0.f, 1750.f * std::min(.4f, compression) - 57.f * rate);
        bodies.AddForce(id, normal * (effective * reaction), contact);
    }
}

void Site::build(PhysicsWorld& world, float level) const {
    // All solids persist in the world's broad phase while their meshes stream.
    for (const auto& b : std::span(blocks).first(permanent)) {
        const auto h = b.half;
        const JPH::BodyCreationSettings body(
            new JPH::BoxShape(JPH::Vec3(h.x, h.y, h.z)), JPH::RVec3(b.at.x, b.at.y + level, b.at.z),
            JPH::Quat::sRotation(JPH::Vec3::sAxisY(), b.yaw) * JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), -b.pitch),
            JPH::EMotionType::Static, PhysicsLayers::kStatic);
        world.bodies().CreateAndAddBody(body, JPH::EActivation::DontActivate);
    }
}

// Whether a point in the world lies inside something solid.
bool Site::struck(glm::vec3 point) const {
    const auto inside = [&](const Block& b) {
        auto d = point - b.at;
        if (b.yaw != 0) {
            const float s = std::sin(b.yaw), c = std::cos(b.yaw);
            d = {c * d.x - s * d.z, d.y, s * d.x + c * d.z};
        }
        if (std::abs(d.z) > b.half.z) return false;
        const float s = std::sin(b.pitch), c = std::cos(b.pitch);
        return std::abs(c * d.x - s * d.y) < b.half.x && std::abs(s * d.x + c * d.y) < b.half.y;
    };
    return std::ranges::any_of(blocks, inside) ||
           std::ranges::any_of(goods, [&](const auto& g) { return here(g.first) && inside(g.second); });
}
} // namespace demo::bay
