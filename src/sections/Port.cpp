#include "Port.h"
#include "BaySurf.h"

#include <quench/core/Log.h>
#include <quench/render/Renderer.h>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>

namespace demo::bay {
using namespace quench;
using namespace quench::render;

namespace {
// The far model of a zone takes over beyond these distances from the edge of the zone, in metres: back to the parts, start
// to load them, over to the far model.
constexpr float kShow = 430.f, kPrepare = 480.f, kHide = 505.f;
constexpr float kFarReach = 19500.f, kFarDetail = 30.f;

// The lamps of a port, linear. Sodium stands at some 2,100 K, the red ones warn aircraft and mark the ends of the quay.
// Cool and warm white, marina blue, sodium, signal red and green, as in Saltwind's port_plan.py.
constexpr std::array<glm::vec3, 6> kTones{
    {{.69f, .86f, 1.f}, {1.f, .62f, .32f}, {.051f, .445f, 1.f}, {1.f, .47f, .13f}, {1.f, .06f, .02f}, {.02f, 1.f, .30f}}};

// A lamp of the light field as a light of the scene. The small ones burn while the eye is near, and the field of the finishes
// gives way to them. The masts light what floats and are mirrored in the water, for the field lights everything else.
Site::Lamp lampOf(Scene& scene, const Frame& frame, const PortNight::Lamp& l) {
    const bool spot = l.beam != glm::vec3(0), mast = l.seen > 0;
    const auto colour = PortNight::colour(l.warm);
    const float power = PortNight::gain * l.candela;
    return {.id = scene.addLight({.intensity = 0.f}),
            .desc = {.type = spot ? LightType::Spot : LightType::Point,
                     .color = colour,
                     .intensity = power,
                     .position = frame.world(l.at),
                     .direction = spot ? glm::normalize(frame.turn(l.beam)) : glm::vec3(0, -1, 0),
                     .range = l.range,
                     .innerAngle = spot ? l.inner : .56f,
                     .outerAngle = spot ? l.outer : 1.28f,
                     .castsShadows = spot && !mast,
                     .sourceRadius = l.radius,
                     .highlightRange = l.seen,
                     .highlightRadiance = mast ? PortNight::gain * l.shine / (glm::pi<float>() * l.radius * l.radius) * colour : 8.f * colour},
            .cutoff = l.cutoff,
            .fill = mast ? 1e-9f * l.shine : std::sqrt(std::sqrt(power)), // the brightest masts take what slots the small ones leave
            .dims = true};
}
// Tonnes that a fitting for lines holds: the number at the end of its name, as in port-bollard-100. 0 for everything else.
float strength(std::string_view name) {
    const auto has = [&](std::string_view word) { return name.find(word) != name.npos; };
    if (!has("bollard") && !has("cleat") && !has("hook")) return 0;
    int tonnes = 0;
    const auto last = name.substr(name.rfind('-') + 1);
    if (std::from_chars(last.data(), last.data() + last.size(), tonnes).ec == std::errc{}) return float(tonnes);
    return has("hook") ? 100.f : has("cleat") ? 3.f : 25.f;
}

// Where the eye of a line lies on each of them, measured on the models: its middle and how far the iron reaches from there. The double
// hook has one place on each arm.
struct Neck {
    std::string_view model;
    glm::vec3 at;
    float radius;
};
constexpr std::array necks{Neck{"port-bollard-30", {0, .33f, -.01f}, .115f},     Neck{"port-bollard-100", {0, .21f, -.02f}, .165f},
                           Neck{"port-bollard-150", {0, .25f, 0}, .315f},        Neck{"port-bollard-old", {0, .25f, -.015f}, .185f},
                           Neck{"port-cannon-bollard", {0, .33f, 0}, .145f},     Neck{"port-boat-cleat", {0, .10f, 0}, .10f},
                           Neck{"port-liner-hook", {-.34f, .42f, 1.17f}, .055f}, Neck{"port-liner-hook", {.305f, .41f, 1.17f}, .055f}};
} // namespace

Result<void> Port::load(Scene& scene, const SitePlan& plan, SurfaceId surface, SurfaceId vehicle) {
    m_vehicle = vehicle;
    m_site.folder = plan.folder;
    m_cordage.folder = "yard"; // the same ropes as at the yard
    m_site.frame = plan.frame;
    const auto& frame = m_site.frame;
    m_relief = {plan.relief.begin(), plan.relief.end()};
    m_night = PortNight::load(plan.folder);
    if (m_night) {
        auto texture = scene.addTexture(m_night->texture());
        if (!texture) return Error{texture.error()};
        m_field = *texture;
    }
    for (const auto& z : plan.zones) {
        auto& zone = m_site.zones.emplace_back(
            Site::Zone{.name = z.name, .at = frame.world(z.at), .half = z.half, .yaw = frame.yaw(z.angle)});
        zone.show = kShow, zone.prepare = kPrepare, zone.hide = kHide;
        if (!z.far.empty())
            zone.far = {.name = z.far, .at = {zone.at.x, 0, zone.at.y}, .yaw = zone.yaw, .half = {z.half.x, 10, z.half.y},
                        .detail = kFarDetail, .reach = kFarReach};
    }
    Footings footings;
    for (const auto& p : plan.parts) {
        const auto zone = std::ranges::find(plan.zones, p.zone, &SitePlan::Zone::name) - plan.zones.begin();
        auto& part = m_site.parts.emplace_back(Site::Part{.name = p.model, .at = frame.world(p.at), .yaw = frame.yaw(p.angle),
                                                          .half = .5f * p.size, .detail = p.detail, .reach = p.reach});
        part.pitch = glm::radians(p.pitch);
        part.zone = int(zone);
        part.tint = glm::vec4(p.tint, 1);
        if (p.borrowed()) {
            part.folder = "yard"; // with the finishes of the yard, whose shader takes custom.w for a flag, a rope or a room
        } else {
            part.note.x = p.detail; // for the panes that close with the distance (port.hlsl)
            part.note.z = glm::fract(float(m_site.parts.size()) * .618034f) * .98f + .01f; // what sets one box or post apart from the next (PortSteel.hlsli)
        }
        if (m_night) part.note.y = m_night->around(p.at, .5f * p.size, p.angle); // for rays
        part.optics = p.model.ends_with("-glow");
        part.flag = p.model.ends_with("-flag");
        part.bed = footings.standsInSea(plan, p);
        if (part.optics) part.reach = std::max(part.reach, 120000.f); // each glare fades at the horizon by itself
        if (part.flag) part.phase = .341f * part.at.z;
        part.call = p.call;
        if (p.at.y == 0 && p.model.find("fishing-boat") != std::string::npos) m_site.launch(part);
        if (const float holds = strength(p.model); holds > 0 && p.call == SitePlan::kAlways) {
            const Post post{part.at + glm::vec3(0, .55f * p.size.y, 0), part.at.y, holds, part.at + glm::vec3(0, .55f * p.size.y, 0),
                            .3f * std::min(p.size.x, p.size.z)};
            bool known = false;
            for (const auto& neck : necks) {
                if (neck.model != p.model) continue;
                const float c = std::cos(part.yaw), s = std::sin(part.yaw);
                m_posts.push_back(post);
                m_posts.back().neck = part.at + glm::vec3(c * neck.at.x + s * neck.at.z, neck.at.y, c * neck.at.z - s * neck.at.x);
                m_posts.back().radius = neck.radius;
                known = true;
            }
            if (!known) m_posts.push_back(post);
        }
    }
    m_shipBerths = plan.shipBerths;
    m_site.calls.assign(m_shipBerths.size(), 0);
    for (const auto& b : plan.bodies) {
        const auto block = m_site.solid(b.at, b.size, b.angle, b.pitch);
        if (b.call != SitePlan::kAlways) {
            m_site.goods.push_back({b.call, block});
            m_site.blocks.pop_back();
        }
        m_top = std::max(m_top, block.at.y + glm::length(glm::vec2(block.half.x, block.half.y)));
        m_area.add({block.at.x, block.at.z}, glm::length(glm::vec2(block.half.x, block.half.z)));
    }
    m_site.permanent = m_site.blocks.size();
    m_site.wharves = plan.wharves();
    for (const auto& w : m_site.wharves) m_area.add(w.at, glm::length(w.half));
    for (const auto& w : plan.walls) {
        const auto a = frame.world(w.from), b = frame.world(w.to), run = b - a;
        m_site.walls.push_back({.centre = {.5f * (a.x + b.x), 0, .5f * (a.y + b.y)},
                                .normal = glm::normalize(glm::vec2(-run.y, run.x)),
                                .half = .5f * glm::length(run),
                                .low = 0,
                                .high = w.height,
                                .share = w.share});
    }
    glm::vec2 low(1e9f), high(-1e9f);
    for (const auto& l : plan.lamps) {
        if (m_night) continue; // the field has its light and says itself which lamps burn near the eye
        const auto at = frame.world(l.at);
        low = glm::min(low, glm::vec2(at.x, at.z)), high = glm::max(high, glm::vec2(at.x, at.z));
        const bool spot = l.beam != glm::vec3(0);
        const auto colour = kTones[std::size_t(l.tone)];
        const bool flood = l.range > 45.f;
        m_site.lamps.push_back({.id = scene.addLight({.intensity = 0.f}),
                                .desc = {.type = spot ? LightType::Spot : LightType::Point,
                                         .color = colour,
                                         .intensity = l.power,
                                         .position = at,
                                         .direction = spot ? glm::normalize(frame.turn(l.beam)) : glm::vec3(0, -1, 0),
                                         .range = l.range,
                                         .innerAngle = spot ? l.inner : .56f,
                                         .outerAngle = spot ? l.outer : 1.28f,
                                         .castsShadows = l.shadow,
                                         .sourceRadius = flood ? .30f : .11f,
                                         .highlightRadiance = 8.f * colour},
                                .cutoff = l.cutoff,
                                .fill = std::sqrt(std::sqrt(l.power))});
        m_site.lamps.back().call = l.call;
    }
    if (m_night)
        for (const auto& l : m_night->lamps) {
            const auto& lamp = m_site.lamps.emplace_back(lampOf(scene, frame, l));
            const glm::vec2 at(lamp.desc.position.x, lamp.desc.position.z);
            low = glm::min(low, at), high = glm::max(high, at);
        }
    for (const auto& f : plan.flashes)
        if (auto r = m_site.mark(scene, f, kTones[std::size_t(f.tone)], surface); !r) log::error("demo", "{}: {}", SitePlan::path(plan.folder), r.error());
    m_site.hub = m_site.lamps.empty() ? frame.origin : .5f * (low + high);
    for (const auto& lamp : m_site.lamps)
        m_site.poolReach = std::max(m_site.poolReach, glm::distance(m_site.hub, {lamp.desc.position.x, lamp.desc.position.z}) +
                                                          lamp.desc.position.y + lamp.cutoff);
    for (const auto& b : plan.berths) {
        if (b.kind != "boat") continue;
        const float a = glm::radians(b.bearing);
        const glm::vec2 along(std::sin(a), -std::cos(a));
        m_berths.push_back({frame.world(b.at), along, {-along.y, along.x}, .5f * b.length, b.bearing});
    }
    if (m_night) m_night->forget();
    return {};
}

Result<void> Docks::load(Scene& scene, SurfaceId surface, SurfaceId vehicle) {
    for (const auto& plan : SitePlan::load())
        if (auto r = m_places.emplace_back().load(scene, plan, surface, vehicle); !r) return r;
    return {};
}

bool Docks::finish(std::string_view path, MaterialDesc& material, SurfaceId surface, SurfaceId moving) const {
    for (const auto& d : m_places)
        if (path.starts_with(d.folder() + "/")) return d.finish(material, surface, moving), true;
    return false;
}

float Docks::top(glm::vec2 p) const {
    float top = 0;
    for (const auto& d : m_places)
        if (d.near(p, 80.f)) top = std::max(top, d.top());
    return top;
}

void Port::finish(MaterialDesc& m, SurfaceId surface, SurfaceId moving) const {
    std::string_view name = m.name;
    if (!name.starts_with("Port / ")) return;
    name.remove_prefix(7);
    if (name == "Bunting") {
        m.surface = moving; // the cloth of the yard's flags, which folds in the wind (yard.hlsl)
        return;
    }
    m.surface = surface;
    const bool distant = name.ends_with(" distant"); // one mean colour in place of the scans
    if (distant) name.remove_suffix(8);
    // The pinned cooker carries the image, but omits glTF's normalTexture.scale.
    const auto normal = m_relief.find(m.name);
    m.params[0].y = normal == m_relief.end() ? 1.f : normal->second;
    m.params[1] = {m_site.frame.c, m_site.frame.s, m_site.frame.origin.x, m_site.frame.origin.y};
    struct Kind {
        std::string_view name;
        float kind;
        bool ground = false; // puddles stand on it
        bool sea = false;    // stands over the water, which throws its net of light at it
        float closes = 0;    // a pane that one looks through: where it has grown opaque, over the detail of its part (m)
    };
    constexpr std::array kinds{
        // Vehicles have a shader of their own (VehicleFinish.hlsli).
        Kind{"Car lacquer", 20},    Kind{"Car paint", 33},         Kind{"Vehicle glass", 21, false, false, 95},
        Kind{"Lamp cover", 22},     Kind{"Vehicle reflector", 23}, Kind{"Car reflector", 23},
        Kind{"Vehicle chrome", 24}, Kind{"Car bright", 24},        Kind{"Vehicle prism", 25},
        Kind{"Vehicle lens", 25},   Kind{"Vehicle rubber", 26},    Kind{"Vehicle tyre", 26},
        Kind{"Vehicle plastic", 27}, Kind{"Vehicle print", 27},    Kind{"Car border", 27},
        Kind{"Vehicle zinc", 28},   Kind{"Vehicle iron", 28},      Kind{"Vehicle alloy", 28},
        Kind{"Vehicle lacquer", 28}, Kind{"Vehicle cloth", 29},    Kind{"Vehicle pane", 30},
        Kind{"Vehicle enamel", 31}, Kind{"Vehicle ceramic", 32},
        Kind{"Cab enamel", 33},     Kind{"Chassis enamel", 31},    Kind{"Cab glass", 21, false, false, 95},
        Kind{"Cab pane", 30},       Kind{"Clear lens", 22},        Kind{"Coloured lens", 25},
        Kind{"Plated", 24},         Kind{"Bright trim", 24},       Kind{"Mirror glass", 24},
        Kind{"Greased steel", 28},  Kind{"Truck alloy", 28},   Kind{"Moulded black", 27},     Kind{"Seat cloth", 29},
        Kind{"Cabin cloth", 29},
        Kind{"Broomed concrete", 1, true}, Kind{"Asphalt", 2, true},
        Kind{"Patched asphalt", 3, true},  Kind{"Coral gravel", 4, true},
        Kind{"Slab paving", 5, true},      Kind{"Lamp lens", 7},
        Kind{"Window", 8},                 Kind{"Glare", 9},
        Kind{"Quay concrete", 10, false, true}, Kind{"Old quay concrete", 10, false, true},
        Kind{"Line paint", 11, true},      Kind{"Walkway concrete", 1, true},
        Kind{"Mobile scuff", 6},
        Kind{"Fender facing", 0, false, true},
        Kind{"Timber", 0, false, true},         Kind{"Quay timber", 0, false, true},
        Kind{"Jetty timber", 0, false, true},   Kind{"Rubbing timber", 0, false, true},
        Kind{"Pier boards", 0, false, true},    Kind{"End grain", 0, false, true},
        Kind{"Landing masonry", 0, false, true}, Kind{"Landing rock", 0, false, true},
        Kind{"Quarry stone", 0, false, true},   Kind{"Quarry rubble", 0, false, true},
        Kind{"Quarry mound", 0, false, true},   Kind{"Quarry bank", 0, false, true},
        Kind{"Armour stone", 0, false, true},   Kind{"Harbour stone", 0, false, true},
        Kind{"Harbour core", 0, false, true},   Kind{"Landing flags", 0, false, true},
        Kind{"Landing topping", 0, true, true},
        // Closed panes stand in for these from the third level on, so they close on the way there. The glass of the
        // front stays open as far as its rooms are drawn.
        Kind{"Clear pane", 13, false, false, 95},
        Kind{"Front glass", 13},                  Kind{"Front glass, tinted", 13},
        // These are closed from the start and keep their colour: dark for a room, pale for the reflector of a headlamp.
        Kind{"Closed pane", 14},
        Kind{"Front pane", 14},
        // Sheet steel and what it is painted with (PortSteel.hlsli).
        Kind{"Boxes sheet", 15},  Kind{"Boxes ribbed", 15}, Kind{"Print boxes", 15}, Kind{"Boxes far", 15},
        Kind{"Machine paint", 16}, Kind{"Dipped steel", 17}, Kind{"Cladding", 18},
        Kind{"Sheds green folds", 18}, Kind{"Sheds green sheet", 18}, Kind{"Sheds new folds", 18}, Kind{"Sheds oxide folds", 18}, Kind{"Sheds oxide sheet", 18}, Kind{"Sheds painted wall", 18},
    };
    const auto kind = std::ranges::find(kinds, name, &Kind::name);
    const auto glass = [](float k) { return k == 13 || k == 14 || k == 21 || k == 22 || k == 30; };
    // The lamps at night. Where the waves throw their light at a finish its last texture is taken, and the lamps go where
    // others have a map of roughness. Those of old timber are nearly flat, and their mean stands in for them.
    const bool sea = kind != kinds.end() && kind->sea && !distant, shines = kind != kinds.end() && ((kind->kind >= 7 && kind->kind <= 9) || glass(kind->kind));
    if (const std::size_t slot = sea ? 1 : 3; m_night && !shines && (sea || !m.textures[slot]) && m.emissive == glm::vec3(0)) {
        if (sea && m.textures[slot]) m.roughness *= name == "End grain" ? .72f : .51f, m.metallic = 0.f;
        m.textures[slot] = m_field;
        m.params[0].z = sea ? -PortNight::gain : PortNight::gain;
        m.params[0].w = m_night->reach;
        m.params[2] = m_night->corner();
    }
    if (kind == kinds.end()) return;
    m.params[0].x = kind->kind;
    m.puddles = kind->ground ? 1.f : 0.f;
    m.waterLight = sea;
    if (name == "Cladding" && distant) m.params[0].x = 12.f;
    if (kind->kind >= 20) m.surface = m_vehicle;
    // What a ray or a probe sees of the lacquer. The shader sets its own (VehicleFinish.hlsli).
    if (kind->kind == 20 || kind->kind == 33) m.clearCoat = 1.f, m.clearCoatRoughness = .04f, m.clearCoatReflectance = .045f;
    if (glass(kind->kind)) {
        // The sheet darkens what lies behind it and mirrors the sky. Only the dirt on it takes the light like paint.
        if (kind->kind != 14 && kind->kind != 30) {
            m.blend = BlendMode::AlphaBlend;
            m.paneOpacity = glm::clamp(m.baseColor.a, .08f, .9f);
        }
        // A car is glazed clear: the law asks for 70 to 75 % of the light (UN Regulation 43).
        if (kind->kind == 21) m.baseColor.a = m.paneOpacity = .28f;
        if (kind->kind == 22) m.baseColor.a = m.paneOpacity = .08f;
        m.clearCoat = 1.f;
        m.clearCoatRoughness = .04f;
        m.clearCoatReflectance = .055f;
        m.params[2].y = kind->closes;
    }
    if (name == "Glare") m.blend = BlendMode::AlphaBlend;
    // Rubber and oil lie on the concrete as a film. Cut out of their map they were torn black scraps.
    if (kind->kind == 6) m.blend = BlendMode::AlphaBlend, m.onSurface = true, m.shadows = ShadowMode::None;
    // The emitter stands in its lens. A shadow of the glass would cover the whole beam.
    if (name == "Glare" || name == "Lamp lens") m.shadows = ShadowMode::None;
}

void Port::update(SceneAssets& assets, const Site::View& view) {
    m_site.flash(assets, view);
    m_site.light(assets, view);
    m_site.draw(assets, view);
}

float Port::sounding(glm::vec2 p, float bed, float level) const {
    if (!near(p, 0.f)) return bed;
    for (const auto& w : m_site.wharves)
        if (w.covers(p)) bed = std::max(bed, level + w.deck);
    return bed;
}

bool Port::berthAt(glm::vec2 p) const {
    return std::ranges::any_of(m_berths, [&](const Face& f) {
        const float off = glm::dot(p - f.middle, f.out);
        return off > -1.f && off < 6.f && std::abs(glm::dot(p - f.middle, f.along)) < f.half + 4.f;
    });
}

// The rule of the yard for a berth of any bearing: parallel to within 14 degrees, abreast of the face over her whole length
// and within 1.85 m of where the fenders will hold her.
std::optional<Port::Place> Port::alongside(glm::vec2 at, float yaw, glm::vec2 half) const {
    const glm::vec2 ahead(-std::sin(yaw), -std::cos(yaw));
    for (const auto& face : m_berths) {
        const float way = glm::dot(ahead, face.along);
        if (std::abs(way) < .97f) continue;
        const auto d = at - face.middle;
        const float along = glm::dot(d, face.along), off = glm::dot(d, face.out), standOff = half.x + .26f;
        if (std::abs(along) > face.half - half.y || std::abs(off - standOff) > 1.85f) continue;
        Place place{face.middle + along * face.along + standOff * face.out, -face.bearing};
        if (way < 0) place.yaw += 180.f;
        place.yaw = std::remainder(place.yaw, 360.f);
        const Plate boat{place.at, half, glm::radians(place.yaw)};
        const bool blocked = std::ranges::any_of(m_site.blocks, [&](const Site::Block& b) {
            return b.pitch == 0 && b.at.y - b.half.y < 2.f && meet(boat, {{b.at.x, b.at.z}, {b.half.x, b.half.z}, b.yaw}, .1f);
        });
        if (!blocked) return place;
    }
    return {};
}

void Port::tie(Site::Hull hull, const glm::mat4& pose, const Place& berth, float level) {
    const float yaw = glm::radians(berth.yaw);
    const glm::vec2 ahead(-std::sin(yaw), -std::cos(yaw)), right(-ahead.y, ahead.x);
    // The side that lies against a face.
    const auto face = std::ranges::min_element(m_berths, {}, [&](const Face& f) {
        return std::abs(glm::dot(berth.at - f.middle, f.out)) + std::max(0.f, std::abs(glm::dot(berth.at - f.middle, f.along)) - f.half);
    });
    if (face == m_berths.end()) return;
    const float hand = glm::dot(right, face->out) < 0 ? 1.f : -1.f; // starboard alongside
    std::array<const Post*, 2> taken{};
    const auto warp = [&](glm::vec3 cleat, float lead, int slot) {
        cleat.x *= hand;
        const auto start = glm::vec3(pose * glm::vec4(cleat, 1));
        const glm::vec2 fairlead = berth.at + cleat.x * right - cleat.z * ahead;
        const Post* best = nullptr;
        float least = 7.f; // metres beside the ideal place, a longer line would lie across the pier
        for (const auto& post : m_posts) {
            const glm::vec2 p(post.top.x, post.top.z);
            const float inland = glm::dot(face->middle - p, face->out);
            if (inland < -.3f || inland > 2.5f) continue;
            const float s = glm::dot(p - fairlead, ahead);
            const float cost = std::abs(s - lead) + (s * lead < 0 ? 3.f : 0.f) + (&post == taken[0] || &post == taken[1] ? 2.f : 0.f);
            if (cost < least) best = &post, least = cost;
        }
        if (!best) return;
        if (slot < 2) taken[std::size_t(slot)] = best;
        const auto end = best->top + glm::vec3(0, level, 0);
        // A line of the yard, four metres long in the catalog: keep its radius and stretch it to the post.
        const auto stretch = [&](glm::vec3 from, glm::vec3 to) {
            const auto run = to - from, side = glm::normalize(glm::vec3(run.z, 0, -run.x));
            m_warps.push_back({glm::vec4(side, 0), glm::vec4(0, 1, 0, 0), glm::vec4(.25f * run, 0), glm::vec4(from, 1)});
        };
        // On a deck far above her it bends over the edge instead of passing through the concrete.
        const auto out = [&](glm::vec3 p) { return glm::dot(glm::vec2(p.x, p.z) - face->middle, face->out) - .03f; };
        const float from = out(start), to = out(end);
        auto edge = glm::mix(start, end, from > 0 && to < 0 ? from / (from - to) : 1.f);
        const float deck = best->deck + level + .035f;
        if (to < 0 && edge.y < deck) {
            edge.y = deck;
            stretch(start, edge);
            stretch(edge, end);
        } else {
            stretch(start, end);
        }
    };
    const auto h = Site::hardware(hull);
    warp(h.bow, 3.5f, 0);
    warp(h.quarter, -3.5f, 1);
    warp(h.spring, -4.7f, 2);
}

void Port::rig(SceneAssets& assets, const Rope& rope, glm::vec3 eye) {
    auto& ropes = m_cordage.parts;
    while (ropes.size() < m_warps.size()) ropes.push_back({.name = rope.model, .at = {}, .yaw = 0, .half = {}, .detail = .25f, .reach = 120.f});
    lines = 0;
    for (std::size_t i = 0; i < ropes.size(); ++i) {
        if (i >= m_warps.size()) {
            m_cordage.stream(assets, ropes[i], glm::mat4(1), 1e6f);
            continue;
        }
        const auto pose = glm::translate(m_warps[i], rope.pivot);
        const bool change = m_cordage.stream(assets, ropes[i], pose, glm::distance(eye, glm::vec3(m_warps[i][3])));
        if (ropes[i].lod < 0) continue;
        assets.setTransform(ropes[i].model, pose, change);
        ++lines;
    }
    m_warps.clear();
}
} // namespace demo::bay
