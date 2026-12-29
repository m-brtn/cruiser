#include "BoatShow.h"
#include "ConditionsView.h"

#include "sections/BerthLights.h"
#include "sections/CruiserEnamel.h"
#include "sections/FleetLights.h"
#include "sections/Gloss.h"
#include "sections/PilotSurfaces.h"

#include <demo_emblem_shaders.h>
#include <demo_sand_shaders.h>
#include <quench/render/Renderer.h>
#include <quench/water/Water.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <format>
#include <unordered_map>
#include <vector>

namespace demo {
using namespace quench;
namespace {
using namespace quench::render;
using V = glm::vec3;
using M = glm::mat4;

// Saltwind's docs/squall-33/film/reel.py. Each pair is a straight dolly track
// in metres (starboard, aft of the bow, height over the waterline). Lens in mm.
struct Shot {
    float duration, lens;
    V eye, end, target, to;
};
constexpr Shot opening{4.5f, 35, {8.4, -6.7, 2.1}, {11, -4.4, 3.8}, {0, 4.7, .9}, {0, 5, .95}};
constexpr Shot squall[]{
    opening,
    {.9f, 42, {1.8, 11.85, -.74}, {1.5, 12.02, -.66}, {.16, 10, -.4}, {.16, 10, -.4}},
    {.9f, 45, {-.32, 12.55, 1.72}, {.05, 12.60, 1.72}, {0, 10, .92}, {0, 10, .92}},
    {.9f, 38, {3.25, 2.55, 1.18}, {3.2, 3.05, 1.18}, {1, 4.45, 1.18}, {1, 4.9, 1.18}},
    {.9f, 29, {.72, 2.62, 1.84}, {.46, 2.66, 1.84}, {0, .95, .46}, {0, .95, .46}},
    {1, 42, {1.95, -.55, 1.78}, {1.55, -.75, 1.78}, {0, 3.7, 1.52}, {0, 3.7, 1.52}},
    {3, 46, {1.9, -6.6, .12}, {.45, -6.6, .32}, {0, 1.5, .62}, {0, 1.5, .62}},
    {2.2f, 31, {5, .2, 1.16}, {5, 3, 1.28}, {.4, 1.8, .82}, {.4, 4.6, .94}},
    {2.2f, 22, {0, 8.5, 1.72}, {0, 6.6, 1.63}, {.05, 4.4, 1.16}, {.14, 4.4, 1.14}},
    {1.2f, 22, {-.12, 5.52, 1.57}, {.03, 5.46, 1.55}, {.36, 4.3, 1.11}, {.42, 4.3, 1.10}},
    {1.2f, 17, {-.22, 3.97, 1.62}, {.02, 3.97, 1.6}, {-.02, 5.5, .94}, {.02, 5.5, .94}},
    {2.2f, 18, {.04, 1.05, 1.14}, {0, 2.6, .84}, {0, 3.6, .44}, {0, 4.4, .42}},
    {2, 33, {4.1, 12.6, .1}, {1.6, 14, .5}, {.45, 9.5, .32}, {.12, 9.5, .36}},
    {2.6f, 36, {4.7, -4.7, .14}, {6, -3.7, .26}, {0, 4, .52}, {0, 4, .52}},
};
constexpr Shot jet[]{
    {3.6f, 42, {3.5, -4.4, 1.45}, {5.4, -2.8, 1.95}, {0, 2.6, .65}, {0, 2.65, .65}},
    {2.4f, 38, {2.7, .45, .5}, {2.9, 3.3, .7}, {.6, 2, .48}, {.6, 4.4, .59}},
    {3, 25, {-.26, 5.4, 1.95}, {.16, 4.3, 1.6}, {.27, 2.8, .86}, {.58, 2.72, .92}},
    {2.5f, 35, {1.55, 8.25, 1.02}, {-.55, 8.05, 1.34}, {0, 5.46, .11}, {0, 5.46, .06}},
    {4, 42, {-5.6, 8.5, 2.6}, {-7.8, 5.1, 2.1}, {0, 3, .65}, {0, 2.92, .68}},
};

// Exterior tracks in a ten-metre frame, scaled with the subject.
constexpr Shot exterior[]{
    opening,
    {3.5f, 37, {5.4, .2, .6}, {5.6, 4.7, 1.9}, {.6, 2.6, .93}, {.6, 7.3, 1.1}},
    {4.5f, 34, {-6.1, 17, 3.2}, {-10, 14.7, 4.2}, {0, 5.4, .9}, {0, 5.5, .9}},
    {4, 33, {-12, 4, 1.9}, {-11, .3, 1.5}, {0, 5, .85}, {0, 4.7, .85}},
};

// Home uses studio coordinates (x, height, z) in metres. Stay close to a
// detail throughout each pass, even on a wide display.
constexpr Shot glass[]{
    {5, 47, {2.35, .61, 4.24}, {.78, .26, 3.8}, {-.11, .28, .37}, {-.44, .17, .54}},
    {3.5f, 45, {-2.15, 3.8, .83}, {-1.35, 4.2, -.62}, {-.37, .1, .84}, {.81, .78, -.39}},
    {4, 46, {4.7, 2.12, 1.35}, {3.23, 1.82, 1.95}, {1.33, 1.18, -1.53}, {1.92, 1.21, -1.73}},
    {4.5f, 52, {3.15, .29, 3.47}, {1, .44, 3.6}, {1.8, .11, .83}, {1.15, .14, .76}},
};

struct Cue {
    int track;
    float time, fraction;
};
Cue play(std::span<const Shot> shots, float elapsed) {
    float duration = 0;
    for (const auto& shot : shots) duration += shot.duration;
    float t = std::fmod(elapsed, duration);
    int track = 0;
    while (t >= shots[track].duration) {
        t -= shots[track].duration;
        if (++track == int(shots.size())) track = 0;
    }
    return {track, t, t / shots[track].duration};
}

float ramp(float t, float a, float b) {
    float u = std::clamp((t - a) / (b - a), 0.f, 1.f);
    return u * u * u * (10.f + u * (6.f * u - 15.f));
}

// Three marks in the same pool. The boat stays at the origin, the sails
// and the empty patch beyond them face back down the studio.
constexpr V signMark(18, 0, -6), settingsMark(28, 0, -4);
const M turn = glm::scale(M(1), V(-1, 1, -1));

struct Camera {
    V eye;
    glm::quat rotation;
    float fov, glassLight, poolLight;

    M view() const { return glm::translate(glm::mat4_cast(glm::conjugate(rotation)), -eye); }

    static Camera at(M view, float lens, float glass = 0, float pool = 0) {
        const M world = glm::inverse(view);
        return {V(world[3]), glm::normalize(glm::quat_cast(world)), lens, glass, pool};
    }

    Camera approach(const Camera& from, float travel, float stern) const {
        const float u = ramp(travel, 0, 1);
        const float arch = 4 * u * (1 - u);
        // Ease out over open water. Dip the lens between subjects so the
        // ripples stay in view while the camera turns towards the next mark.
        const float distance = glm::distance(eye, from.eye);
        const float lift = std::min(distance * .09f, 1.65f);
        // Clear the tower and the stern before turning across the pool from
        // a cockpit or an aft view. The extra travel dies out at the sails.
        const float aft = stern * (1 - u);
        const V position = glm::mix(from.eye, eye, u) + arch * V(0, lift, aft - 1.35f * lift);
        const auto aim = glm::slerp(from.rotation, rotation, u);
        const auto tilt = glm::angleAxis(-arch * std::min(.21f, distance * .019f), V(1, 0, 0));
        return {position, aim * tilt, glm::mix(from.fov, fov, u),
                glm::mix(from.glassLight, glassLight, u), glm::mix(from.poolLight, poolLight, u)};
    }

    // Cull only if the entire sheet and its reflection have crossed a
    // common edge. Include the transparent margin and a little wave travel.
    bool seesSign(const M& pose, float aspect) const {
        const M camera = view();
        const float y = std::tan(.5f * fov), x = y * aspect;
        int outside = 31;
        for (float side : {-4.32f, 4.32f})
            for (float end : {-2.79f, 2.79f})
                for (float reflection : {-1.f, 1.f}) {
                    auto corner = pose * glm::vec4(side, end, 0, 1);
                    corner.y *= reflection;
                    const V p(camera * corner);
                    outside &= (p.x < p.z * x - .2f ? 1 : 0) | (p.x > -p.z * x + .2f ? 2 : 0) |
                               (p.y < p.z * y - .2f ? 4 : 0) | (p.y > -p.z * y + .2f ? 8 : 0) |
                               (p.z > .2f ? 16 : 0);
                }
        return outside == 0;
    }
};

void finish(std::string_view path, MaterialDesc& material, SurfaceId lens) {
    if (path.starts_with("menu/")) {
        if (material.name == "Floor") material.baseColor *= glm::vec4(.38f, .38f, .38f, 1);
        material.roughness = material.name == "Floor" ? .72f : .8f;
        return;
    }
    const bool sport = path.starts_with("vessels/sport-cruiser-");
    if (sport && material.name == "Cruiser / Light") material.emissive = V(3.6f, 2.85f, 2.04f);
    if (material.name == "Cruiser / Lens" && path.starts_with("vessels/") &&
        !path.starts_with("vessels/squall-33-lever")) {
        if (path.starts_with("vessels/sport-cruiser-wash-")) {
            material.emissive = V(1.8f, 9.4f, 11.f);
        } else if (path.starts_with("vessels/sport-cruiser-light-")) {
            material.surface = lens;
            material.params[1] = {boatlamps::lensCode, 13.6f, 0, 3.f};
        } else if (!sport) {
            const float inset = path.starts_with("vessels/bowrider") ? .63f
                                : path.starts_with("vessels/squall") ? .91f
                                : path.starts_with("vessels/pilot")  ? 1.298f
                                                                     : .065f;
            material.surface = lens;
            material.params[1] = {boatlamps::lensCode, boatlamps::lensGlow, inset, 0};
        }
        return;
    }
    gloss::finish(material);
    material.waterLight = false;
    if (path.starts_with("vessels/squall-33-") && material.name == "Cruiser / Screen") {
        if (path.find("-hatch") != path.npos) material.baseColor.a = .90f;
        if (path.find("-door") != path.npos) material.baseColor.a = .60f;
    }
}
} // namespace

struct BoatShow::Studio {
    std::optional<render::Renderer> renderer;
    std::optional<ConditionsView> weather;
    render::RenderSettings studioSettings;
    render::Scene scene;
    assets::AssetManager manager;
    render::SceneAssets models;
    std::unordered_map<std::string_view, assets::AssetRef<render::TextureAsset>> sheets;
    FleetBoat boat;
    struct Part {
        ModelInstanceId id;
        M rest;
    };
    std::vector<Part> parts;
    FleetLights fixtures;
    render::SurfaceId marine{}, signGlass{};
    ModelInstanceId sign{};
    water::WaterDesc pool;
    water::Waves waves;
    water::Surface surface;

    // Studio approximation of an anchored craft. Fit the long waves under the waterplane.
    // The short ripples change the reflections without shaking the model or camera.
    M afloat(float k, V mark = V(0)) {
        float height = 0, across = 0, along = 0;
        for (int j = -2; j <= 2; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const float h = surface.height({mark.x + i * k, mark.z + j * 2.f * k});
                height += h;
                across += i * h;
                along += j * h;
            }
        }
        // Least squares on the symmetric grid. Allow a little less roll than the water slope.
        const float roll = .68f * std::atan(across / (10 * k));
        const float pitch = -std::atan(along / (60 * k));
        const M origin = glm::translate(M(1), mark + V(0, height / 15, 0));
        return glm::rotate(glm::rotate(origin, pitch, V(1, 0, 0)), roll, V(0, 0, 1));
    }

    void waterline(const M& hull, V eye) {
        pool.dryHull = {};
        switch (showBoats[index].model) {
        case ShowModel::Sport: pool.dryHull = cockpit::sport.fit(hull); break;
        case ShowModel::Bowrider: pool.dryHull = cockpit::launch.fit(hull); break;
        case ShowModel::Angler: pool.dryHull = cockpit::angler.fit(hull); break;
        case ShowModel::Pilot:
            pool.dryHull = cockpit::pilotHull(hull, [&](V p) { return pool.level + surface.height({p.x, p.z}); });
            break;
        case ShowModel::Count: break;
        case ShowModel::Jet: pool.dryHull = cockpit::jet.fit(hull); break;
        case ShowModel::Squall: {
            const V localEye(glm::inverse(hull) * glm::vec4(eye, 1));
            pool.dryHull = (cockpit::inSquall(localEye) ? cockpit::squallCabin : cockpit::squall).fit(hull);
            break;
        }
        case ShowModel::Cay: break;
        }
    }

    ModelInstanceId add(std::string_view path, M rest) {
        auto id = models.addModel(models.loadModel(path), rest);
        parts.push_back({id, rest});
        return id;
    }
    // Neutral poses, with the same catalogue origins as the fittings in Free cruise.
    void assemble(ShowModel model) {
        const auto group = [&](V origin, std::initializer_list<const char*> names) {
            for (const char* name : names)
                add(std::format("vessels/{}-lod0.qmodel", name), glm::translate(M(1), origin));
        };
        switch (model) {
        case ShowModel::Count: break;
        case ShowModel::Jet: boat.load(models, FleetBoat::Jet); break;
        case ShowModel::Squall: boat.load(models, FleetBoat::Squall); break;
        case ShowModel::Cay:
            add("aircraft/Cay172Flight.qmodel", glm::rotate(M(1), glm::pi<float>(), V(0, 1, 0)));
            break;
        case ShowModel::Sport:
            fixtures.add(scene, berth::sportMast(), boatlamps::Mast);
            fixtures.add(scene, berth::sportRoof(), boatlamps::Cabin);
            for (float side : {-1.f, 1.f}) {
                fixtures.add(scene, berth::sportSteps(side), boatlamps::Cabin);
                fixtures.add(scene, berth::sportCockpit(side), boatlamps::Cabin);
                fixtures.add(scene, berth::sportWash(side), boatlamps::Underwater);
            }
            group(-cockpit::sportOrigin, {"sport-cruiser",
                                          "sport-cruiser-aft",
                                          "sport-cruiser-array",
                                          "sport-cruiser-glazing",
                                          "sport-cruiser-guard",
                                          "sport-cruiser-levers",
                                          "sport-cruiser-light",
                                          "sport-cruiser-port-aft",
                                          "sport-cruiser-port-fore",
                                          "sport-cruiser-port-leg",
                                          "sport-cruiser-port-lens",
                                          "sport-cruiser-port-pane",
                                          "sport-cruiser-port-screen",
                                          "sport-cruiser-rig",
                                          "sport-cruiser-roof-cars",
                                          "sport-cruiser-roof-frame",
                                          "sport-cruiser-roof-pane",
                                          "sport-cruiser-seating",
                                          "sport-cruiser-shell",
                                          "sport-cruiser-shield",
                                          "sport-cruiser-station",
                                          "sport-cruiser-stbd-aft",
                                          "sport-cruiser-stbd-fore",
                                          "sport-cruiser-stbd-leg",
                                          "sport-cruiser-stbd-lens",
                                          "sport-cruiser-stbd-pane",
                                          "sport-cruiser-stbd-screen",
                                          "sport-cruiser-sundeck",
                                          "sport-cruiser-wash",
                                          "sport-cruiser-wheel"});
            break;
        case ShowModel::Bowrider:
            fixtures.add(scene, berth::bowStaff(), boatlamps::White);
            for (float side : {-1.f, 1.f}) fixtures.add(scene, berth::bowWash(side), boatlamps::Underwater);
            group(Bowrider::hullOrigin, {"bowrider-hull", "bowrider-wheel", "bowrider-gate", "bowrider-lanyard"});
            group(Bowrider::driveOrigin,
                  {"bowrider-mount", "bowrider-tilt", "bowrider-drive", "bowrider-prop", "bowrider-harness"});
            break;
        case ShowModel::Angler: {
            fixtures.fitLights(scene, FleetBoat::Angler);
            fixtures.add(scene, berth::deckLamp(HarbourBoat::Angler), boatlamps::Cabin);
            add("vessels/sport-cruiser-wash-lod0.qmodel", berth::anglerMount());
            group(FleetBoat::anglerBody, {"angler", "angler-hull", "angler-station", "angler-compass", "angler-remote",
                                          "angler-selector", "angler-wheel", "angler-wiper-arm", "angler-wiper-link",
                                          "angler-wiper-blade"});
            const M body = glm::translate(M(1), FleetBoat::anglerBody);
            models.setJointPalette(add("vessels/angler-deck-lod0.qmodel", body), 0,
                                   Whips(Whips::angler).pose(cockpit::anglerOrigin), true);
            models.setJointPalette(add("vessels/angler-harness-lod0.qmodel", body), 0, FleetBoat::riggingPose(0, 0),
                                   true);
            models.setJointPalette(add("vessels/angler-tilt-lod0.qmodel", body), 0, FleetBoat::gearPose(0), true);
            for (float x : FleetBoat::outboards) {
                const auto swivel = FleetBoat::outboardPose(x, 0);
                add(x == 0 ? "vessels/angler-centre-lod0.qmodel" : "vessels/angler-drive-lod0.qmodel",
                    glm::translate(swivel, FleetBoat::anglerOrigin(x)));
                add("vessels/angler-prop-lod0.qmodel", FleetBoat::anglerRotor(swivel, x, 0));
            }
            break;
        }
        case ShowModel::Pilot:
            fixtures.fitLights(scene, FleetBoat::Pilot);
            fixtures.add(scene, berth::deckLamp(HarbourBoat::Pilot), boatlamps::Cabin);
            group({0, -1.30f, 0},
                  {"pilot-boat", "pilot-boat-compass", "pilot-boat-deck", "pilot-boat-prop", "pilot-boat-remote",
                   "pilot-boat-rudder", "pilot-boat-selector", "pilot-boat-upper-compass", "pilot-boat-upper-remote",
                   "pilot-boat-upper-selector", "pilot-boat-upper-wheel", "pilot-boat-wheel", "pilot-boat-panels",
                   "pilot-boat-prop-stbd", "pilot-boat-rudder-stbd"});
            for (auto part : pilotWipers) group({0, -1.30f, 0}, {part});
            for (auto part : pilotClosures) group({0, -1.30f, 0}, {part});
            for (auto centre : {HarbourBoat::pilotStation, HarbourBoat::pilotBridge}) {
                add("vessels/pilot-boat-radio-cord-lod0.qmodel",
                    glm::translate(M(1), V(0, -1.30f, 0) + centre - HarbourBoat::pilotStation));
                const auto source = HarbourBoat::pilotStation + HarbourBoat::gauge(0);
                for (int k : {0, 1}) {
                    const auto rest = glm::rotate(glm::translate(M(1), centre + HarbourBoat::gauge(k)),
                                                  HarbourBoat::tachAngle(0.f), V(0, 0, 1));
                    add("vessels/pilot-boat-pointer-lod0.qmodel", glm::translate(rest, V(0, -1.30f, 0) - source));
                }
            }
            for (auto pane : pilotPanes) group({0, -1.30f, 0}, {pane});
            break;
        }
        if (boat) fixtures.fitLights(scene, boat.type);
        boat.switchLamps(model != ShowModel::Cay, false);
        if (model == ShowModel::Sport) boat.lamps = boatlamps::cruiserWhite(boat.lamps);
    }
    std::array<render::LightId, 12> lights{};
    std::array<render::LightId, 14> strips{};
    std::optional<Camera> camera;
    Camera departure{};
    int index = -1, shot = -1, destination = chart;
    struct Framing {
        float distance = 0, pitch = 0;
    } framing, previous;
    V focus{};
    float fit = 1;
    int lastBoat = empty;
    float travel = 1, duration = 1, stern = 0;
    bool signInView = false;
    float elapsed = 0, waterTime = 0, blend = 0;
    int choice = 0;
    bool complete = false, error = false, signVisible = false;

    // A few legacy modules receive their full-resolution sheets at runtime.
    // Keep references for the lifetime of the model cache. Paths here are string literals.
    render::TextureId sheet(std::string_view path) {
        auto& ref = sheets[path];
        if (!ref) ref = models.loadTexture(path);
        return ref->texture();
    }

    void dress(std::string_view path, render::MaterialDesc& material) {
        if (path == "yard/yard-flag-lod0.qmodel") {
            material = {.surface = signGlass,
                        .alphaCutoff = .5f,
                        .shadows = ShadowMode::None,
                        .textures = {sheet("menu/emblem.ktx2")},
                        .name = "Studio / Twin sails"};
            return;
        }
        finish(path, material, marine);
        const auto name = material.name;
        if (path.starts_with("vessels/sport-cruiser-")) {
            if (name == "Cruiser / Enamel" || name == "Locker / Lid") {
                material =
                    sportEnamel(marine, sheet("materials/cruiser_enamel_a.ktx2"), sheet("materials/registrations.ktx2"),
                                sheet("materials/marine/marine_coat_a.ktx2"), 871,
                                path.starts_with("vessels/sport-cruiser-glazing-"));
                material.waterLight = false;
            } else if (name == "Cruiser / Teak") {
                material.textures[0] = sheet("materials/marine/marine_timber_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_timber_n.ktx2");
                material.roughness = .38f;
            } else if (name == "Cruiser / Vinyl") {
                material.textures[0] = sheet("materials/marine/marine_vinyl_a.ktx2");
                material.textures[1] = sheet("materials/cruiser_vinyl_mr.ktx2");
                material.textures[2] = sheet("materials/marine/marine_vinyl_n.ktx2");
            } else if (name == "Cruiser / Stainless") {
                material.textures[1] = sheet("materials/cruiser_stainless_mr.ktx2");
            }
        } else if (path.starts_with("vessels/pilot-boat-") || path.starts_with("vessels/angler-")) {
            if (name == "Helm / Graphics") {
                material.textures[0] = sheet("materials/marine/marine_bridge.ktx2");
                material.textures[2] = sheet("materials/marine/marine_bridge_n.ktx2");
            } else if (name == "Helm / Wheelhouse") {
                material.textures[0] = sheet("materials/marine/marine_wheelhouse.ktx2");
            } else if (name == "Pilot / Cabin vinyl" || name == "Pilot / Bridge vinyl") {
                material.textures[0] = sheet("materials/marine/marine_vinyl_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_vinyl_n.ktx2");
                material.roughness = .48f;
            } else if (name == "Pilot / Cabin upholstery" || name == "Pilot / Bridge upholstery") {
                material.textures[0] = sheet("materials/marine/marine_squall_trim_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_squall_trim_n.ktx2");
                material.roughness = .53f;
            } else if (name == "Cruiser / Glazing" && path.starts_with("vessels/pilot-boat-")) {
                using enum gloss::PilotGlass;
                material = gloss::pilotPane(path.starts_with("vessels/pilot-boat-deflector-") ? Deflector :
                                            path.starts_with("vessels/pilot-boat-fore-hatch-") ? Hatch : Wheelhouse);
            } else if (name == "Pilot / Fascia") {
                material.textures[0] = sheet("materials/marine/marine_pilot_tach.ktx2");
            } else if (name == "Pilot / Radio") {
                material.textures[0] = sheet("materials/marine/marine_pilot_chart.ktx2");
            } else if (name == "Pilot / Screen") {
                material.baseColor = {.008f, .014f, .018f, 1.f};
                material.roughness = .24f;
            } else if (name == "Pilot / Dial glass") {
                material.blend = BlendMode::AlphaBlend;
                material.baseColor.a = .07f;
                material.roughness = .095f;
            } else if (const auto* kit = pilotfinish::find(name)) {
                kit->bind(material, [this](auto tile, auto j) { return sheet(pilotfinish::charts[tile][j]); });
            } else if (name == "Cruiser / Cordage" || name == "Pilot / Cabin belts" || name == "Pilot / Bridge belts") {
                material.roughness = name == "Cruiser / Cordage" ? .66f : .64f;
                material.textures[0] = sheet("materials/marine/marine_braid_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_braid_n.ktx2");
            } else if (name == "Pilot / Fender" || name == "Pilot / Cabin rubber") {
                material.roughness = .64f;
                material.textures[2] = sheet("materials/marine/marine_vinyl_n.ktx2");
            } else if (name == "Pilot / Belting") {
                material.roughness = .656f;
                material.textures[0] = sheet("materials/marine/marine_pilot_belting_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_pilot_belting_n.ktx2");
            } else if (name == "Pilot / Boarding deck") {
                material.textures[0] = sheet("materials/marine/marine_pilot_boarding_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_pilot_boarding_n.ktx2");
                material.roughness = .66f;
            } else if (name == "Pilot / Cabin sole") {
                material.textures[0] = sheet("materials/marine/marine_pilot_sole_a.ktx2");
                material.textures[2] = sheet("materials/marine/marine_pilot_sole_n.ktx2");
                material.roughness = .445f;
            } else if (name == "Pilot / Console") {
                material.textures[2] = sheet("materials/marine/marine_grip_n.ktx2");
                material.roughness = .52f;
            } else if ((name == "Cruiser / Stainless" || name == "Pilot / Cabin stainless") &&
                       path.starts_with("vessels/pilot-boat-")) {
                pilotfinish::polished(material, sheet("materials/cruiser_stainless_mr.ktx2"));
            } else if (path.starts_with("vessels/pilot-boat-")) {
                if (name == "Cruiser / Teak") {
                    material.textures[0] = sheet("materials/marine/marine_timber_a.ktx2");
                    material.textures[2] = sheet("materials/marine/marine_timber_n.ktx2");
                    material.roughness = .49f;
                } else if (name == "Pilot / Lining") {
                    material.roughness = .36f;
                } else if (name == "Cruiser / Enamel") {
                    material.textures[0] = sheet("materials/marine/marine_coat_a.ktx2");
                }
            }
        }
        const auto paint = livery::finish(path, name);
        if (paint != ShowModel::Count) {
            material.params[0].x = -livery::code(paint);
            const auto& variants = livery::finishes[int(paint)];
            material.textures[3] = sheet(variants[1].sheet);
            if (livery::count(paint) >= 3 && variants[2].sheet != variants[1].sheet)
                material.textures[1] = sheet(variants[2].sheet);
            if (paint == ShowModel::Squall) material.params[0].z = name == livery::squallPrint ? 1.f : 0.f;
            if (paint == ShowModel::Pilot) material.params[0].z = livery::pilotUpper(name) ? 1.f : 0.f;
            if (paint == ShowModel::Angler || name == "Cruiser / Work paint") {
                material.textures[1] = sheet("materials/registrations.ktx2");
                material.params[0].y = paint == ShowModel::Angler ? 875.f : 867.f;
            }
            if (paint != ShowModel::Sport) {
                material.surface = marine;
                material.params[1].x = -13.f;
            }
        }
    }

    explicit Studio(app::App& app)
        : scene(app.device()), manager(app.jobs()),
          models(scene, manager, {.configureMaterial = [this](std::string_view path, MaterialDesc& material) {
                     dress(path, material);
                 }}) {}

    // Quench draws its rectangular emitters. Keep the six overhead boxes and use spots
    // for the side strips in view. Brightness is an estimate in the real-time renderer.
    void setLight(render::LightId& id, render::LightDesc desc) {
        if (id)
            scene.setLight(id, desc);
        else
            id = scene.addLight(desc);
    }
    void light(int n, render::LightDesc desc) { setLight(lights[n], desc); }
    Camera poolCamera(float aspect, glm::vec2 sails);
    Camera boatCamera(float aspect, glm::vec2 preview, M& hull);
    void lightPool(const Camera& view, float aspect);
    void illuminate(int i, float t, float u, float aspect) {
        const bool rib = boat.type == FleetBoat::Squall;
        const float k = showBoats[index].scale;
        const bool rising = rib && i == 5;
        const float hall = !rib || i < 0 ? 1.f : i < 5 ? .16f : i == 12 ? 1.f - ramp(t, 1.45f, 2.52f) : 1.f;
        const auto power = [&](float start, float stop) {
            return glm::mix(rising ? std::pow(ramp(t, start, stop), 2.2f) : hall, 1.f, ramp(blend, 0, 1));
        };
        // Lift the softboxes clear of the expanded field of view on wide shots.
        // Preserve the irradiance on deck as their distance changes.
        const bool exteriorView = !boat || (rib ? i < 0 || i == 5 || i == 12 : i == 0 || i == 4);
        const float lift =
            (exteriorView ? 1.65f : 1.f + .65f * ramp(blend, 0, 1)) * std::clamp(1.78f / aspect, 1.f, 3.6f);
        for (int j = 0; j < 6; ++j) {
            const float delay = .15f * (5 - j);
            light(j, {.type = LightType::Rect,
                      .color = {1, .985, .96},
                      .intensity = 8.5f * lift * std::min(lift, 1.8f) * power(.15f + delay, 1.55f + delay),
                      .position = k * V(0, 6.2f * lift, -6.f + 2.1f * j),
                      .range = 10 * k * lift,
                      .castsShadows = false,
                      .size = k * glm::vec2(3.2f, 2.1f)});
        }
        auto spot = [&](int n, V from, V to, V tint, float strength, float radius) {
            light(n, {.type = LightType::Spot,
                      .color = tint,
                      .intensity = 2.3f * strength * k * k,
                      .position = k * from,
                      .direction = glm::normalize(to - from),
                      .range = k * (n >= 10 ? 5.f : 14.f),
                      .innerAngle = .45f,
                      .outerAngle = 1.12f,
                      .castsShadows = n < 10,
                      .sourceRadius = radius * k});
        };
        const float flank = 46 * power(.6f, 2.4f) * (rib && i == 11 ? 1.6f : 1.f);
        spot(6, {-6.8, 2.6, -1.5}, {0, .5, -.5}, {.86, .93, 1}, flank, .6f);
        spot(7, {6.8, 2.9, 1}, {0, .5, .5}, {1, .96, .90}, flank, .6f);
        spot(8, {0, 3.4, 9.6}, {0, .6, 4}, {.9, .95, 1}, power(0, 1.3f) * (rib && i == 11 ? 86.f : 30.f), .7f);
        spot(9, {0, 3, -10.8}, {0, .6, -4.5}, {1, .97, .93}, 46 * power(.8f, 2.5f), .7f);
        if (rib && i >= 0 && i < 5) {
            // Moving strip of light in the five detail shots.
            constexpr V from[]{{2.4, .8, 7}, {-1, 2.9, 5.7}, {3.5, 1.8, -.2}, {-1.6, 2.3, -4}, {-2.2, 3.1, -3.6}};
            constexpr V end[]{{-1, .6, 7}, {1.2, 2.9, 5.7}, {3.5, 1.8, 3.4}, {1.4, 2.3, -4.3}, {1.8, 3.1, -3.6}};
            const auto p = squall[i + 1].target;
            spot(10, glm::mix(from[i], end[i], u), {p.x, p.z, p.y - 5.2f}, {.92, .96, 1},
                 13.f * (1 - ramp(blend, 0, 1)), .15f);
        } else {
            spot(10, {0, 1.92, .4}, {0, 0, 0}, {1, .96, .9}, rib && i >= 7 && i <= 10 ? 1.1f : 0.f, .4f);
        }
        spot(11, {0, 1.02, -1.9}, {0, 0, -1.8}, {1, .93, .84}, rib && i == 10 ? .75f : 0.f, .35f);
    }
};

BoatShow::BoatShow(app::App& app) : m(std::make_unique<Studio>(app)) {}
BoatShow::~BoatShow() = default;
Result<void> BoatShow::init(app::App& app) {
    render::RenderSettings settings;
    settings.sky = false;
    settings.water = render::Water::Medium;
    settings.waterWakes = settings.waterCaustics = false;
    settings.waterReflections = true;
    settings.shadowCascades = 0;
    settings.localLightShadows = app.mobile() ? 1 : 4;
    settings.localShadowMapSize = app.mobile() ? 256 : 512;
    settings.localShadowMapsOnly = true;
    settings.ambientOcclusion = render::AmbientOcclusion::ScreenSpace;
    settings.reflections = render::Reflections::ScreenSpace;
    settings.bloomStrength = .015f;
    auto made = render::Renderer::create(app.device(), settings);
    if (!made) return Error{made.error()};
    m->renderer.emplace(std::move(*made));
    m->scene.setEnvironment({.skyZenith = V(.03f),
                             .skyHorizon = V(.02f),
                             .skyGround = V(.01f),
                             .atmosphere = 0,
                             .sunDisc = V(0),
                             .skyAmbient = {.09, .108, .13},
                             .groundAmbient = V(.095f)});
    const auto& pack = shaders::demo_sand;
    auto marine = m->renderer->addSurface({.vertexShader = pack.find("surface_vs"),
                                           .fragmentShader = pack.find("surface_fs"),
                                           .basicFragmentShader = pack.find("surface_basic_fs"),
                                           .localShadowFragmentShader = pack.find("surface_local_shadows_fs"),
                                           .gbufferShader = pack.find("surface_gbuffer_fs"),
                                           .name = "studio lamps and enamel"});
    if (!marine) return Error{marine.error()};
    m->marine = *marine;
    const auto& emblem = shaders::demo_emblem;
    auto sign = m->renderer->addSurface({.vertexShader = emblem.find("surface_vs"),
                                        .fragmentShader = emblem.find("surface_fs"),
                                        .basicFragmentShader = emblem.find("surface_basic_fs"),
                                        .localShadowFragmentShader = emblem.find("surface_local_shadows_fs"),
                                        .gbufferShader = emblem.find("surface_gbuffer_fs"),
                                        .name = "studio glass"});
    if (!sign) return Error{sign.error()};
    m->signGlass = *sign;
    auto& pool = m->pool;
    pool.sea.windSpeed = 1.65f;
    pool.sea.windDirection = {.86f, .51f};
    pool.sea.fetch = 1200;
    pool.sea.swellHeight = .065f;
    pool.sea.swellPeriod = 3.8f;
    pool.sea.swellDirection = {-.65f, .76f};
    pool.sea.choppiness = .4f;
    pool.sea.amplitude = .72f;
    pool.look.absorption = V(.095f);
    pool.look.scattering = V(.012f);
    pool.look.foam = pool.look.whitecaps = 0;
    m->scene.setWater(pool);
    m->waves = water::Waves(pool.sea, {.cascades = 2, .resolution = 64});
    // Allow room for the long tracks and keep the open rim out of tall phone views.
    // Scale around the supplied floor so the water depth stays the same.
    const float height = app.mobile() ? 3.6f : 1.f;
    const M floor = glm::translate(M(1), V(6, 1.42f * (height - 1), 0));
    m->models.addModel(m->models.loadModel("menu/cyclorama.qmodel"), glm::scale(floor, V(2.4f, height, 1.7f)));
    m->sign = m->models.addModel(m->models.loadModel("yard/yard-flag-lod0.qmodel"), M(1), false);
    m->models.setInstanceColor(m->sign, glm::vec4(1), {signMark.x, signMark.z, 0, 0});
    return {};
}

bool BoatShow::ready() const { return m->complete && m->index == m->destination; }
int BoatShow::displayedBoat() const { return m->complete ? m->index : m->lastBoat; }
float BoatShow::distance() const { return m->framing.distance; }
float BoatShow::pitch() const { return m->framing.pitch; }
glm::vec3 BoatShow::focus() const { return m->focus; }
bool BoatShow::canRender() const { return m->complete || (m->camera && m->travel < 1 && !m->error); }
float BoatShow::travel() const { return std::min(m->travel, m->fit); }
float BoatShow::cameraX() const { return m->camera ? m->camera->eye.x : 0; }
bool BoatShow::emblemInView() const { return m->signInView; }
bool BoatShow::showingEmblem() const { return m->signVisible; }
int BoatShow::emblemShot() const { return m->destination == emblem ? m->shot : -1; }
bool BoatShow::failed() const { return m->error; }
float BoatShow::time() const { return m->elapsed; }
unsigned BoatShow::litCircuits() const { return m->fixtures.litCircuits(m->boat.lamps); }
float BoatShow::overview() const { return ramp(m->blend, 0, 1); }

void BoatShow::update(int destination, float dt, bool customize, int paint) {
    m->choice = paint;
    if (destination != m->destination) {
        const int from = m->destination;
        // Arrows replace the model immediately. A second press picks up
        // the pitch and distance of the last frame actually drawn.
        m->previous = m->framing;
        m->fit = from >= 0 && destination >= 0 && m->lastBoat >= 0 ? 0.f : 1.f;
        if (destination < 0) m->lastBoat = empty;
        // A reversal starts at the actual lens position, even during an orbit.
        const bool trip = m->camera && from != chart && destination != chart && (from < 0 || destination < 0);
        m->stern = 0;
        if (trip) {
            m->departure = *m->camera;
            if (from >= 0 && m->departure.eye.z > 0) m->stern = 5.f + .52f * m->departure.eye.z;
        }
        m->travel = trip ? 0.f : 1.f;
        m->duration = from >= 0 || destination >= 0 ? 1.45f : 1.16f;
        m->destination = destination;
        if (destination < 0 && m->index < 0) m->elapsed = 0;
        if (!trip) m->shot = -1;
    }
    // Leave the outgoing boat, her lights and the dry hull in place for
    // the whole return. The incoming boat loads while the pool keeps moving.
    const int index = destination >= 0 ? destination : m->travel < 1 ? m->index : empty;
    if (index != m->index) {
        m->fixtures.unload(m->scene);
        if (m->boat) m->boat.unload(m->models);
        for (const auto& part : m->parts) m->models.removeModel(part.id);
        m->parts.clear();
        m->index = index;
        if (index >= 0) {
            m->assemble(showBoats[index].model);
        } else {
            m->pool.dryHull = {};
            for (auto& id : m->lights) {
                if (id) m->scene.removeLight(id);
                id = {};
            }
        }
        m->shot = -1;
        m->elapsed = m->blend = 0;
        m->complete = m->error = false;
    }
    m->manager.update();
    m->models.update();
    if (!m->complete && m->manager.idle()) {
        m->error = m->manager.stats().failed != 0;
        m->complete = !m->error;
    }
    m->waterTime += dt;
    if (!m->complete) return;
    if (m->travel < 1) {
        m->travel = std::min(1.f, m->travel + dt / m->duration);
        return;
    }
    // Hold the current cut during a reversible camera move. Water keeps running.
    m->blend = std::clamp(m->blend + (customize ? dt : -dt) / .78f, 0.f, 1.f);
    if (m->fit < 1)
        m->fit = std::min(1.f, m->fit + dt / .42f);
    else if (m->blend == 0)
        m->elapsed += dt;
}

Camera BoatShow::Studio::poolCamera(float aspect, glm::vec2 sails) {
    if (destination != emblem) {
        const V eye(.35f * std::sin(.13f * waterTime) - 1.4f, .49f, -4.5f);
        return Camera::at(glm::lookAt(settingsMark + eye, settingsMark + V(.35f, -.32f, 0), V(0, 1, 0)), .48f, 0, 1);
    }
    const auto cue = play(glass, travel < 1 || index >= 0 ? 0.f : elapsed);
    shot = cue.track;
    const Shot& s = glass[cue.track];
    const V eye = glm::mix(s.eye, s.end, cue.fraction);
    const V target = glm::mix(s.target, s.to, cue.fraction);
    const float span = 18.f / (s.lens * std::max(aspect, .92f));
    const float dx = (2 * sails.x - 1) * aspect * span;
    const float dy = (1 - 2 * sails.y) * span;
    M view = glm::rotate(M(1), -std::atan(dx), V(0, 1, 0));
    view = glm::rotate(view, std::atan(dy / std::sqrt(1 + dx * dx)), V(1, 0, 0));
    view *= glm::lookAt(eye, target, V(0, 1, 0));
    return Camera::at(glm::translate(view * turn, -signMark), 2 * std::atan(span), 1);
}

void BoatShow::Studio::lightPool(const Camera& view, float aspect) {
    // Studio estimates. The 42 by 25 mark has a three-unit margin on each side.
    constexpr float unit = .18f, tilt = 1.12f;
    const V centre(0, 12.5f * unit * std::cos(tilt) - .48f, 0);
    const M pose = glm::rotate(glm::translate(afloat(1.f, signMark) * turn, centre), -tilt, V(1, 0, 0));
    signInView = view.seesSign(pose, aspect);
    const bool visible = destination == emblem || (signVisible && signInView);
    if (visible != signVisible) models.setVisible(sign, visible);
    if (visible) {
        const M foot = glm::translate(pose, V(0, -15.5f * unit, 0));
        models.setTransform(sign, glm::scale(foot, V(48 * unit / 3.6f, 31 * unit / 2.1f, 1)), !signVisible);
    }
    signVisible = visible;

    const float crossing = 4 * view.glassLight * std::max(0.f, 1 - view.poolLight - view.glassLight);
    const auto strip = [&](int n, V from, float power, float radius) {
        const bool settings = n >= 8;
        const V mark = settings ? settingsMark : signMark;
        const V aim(0, 0, n == 3 || n == 11 ? 3.5f : 1.f);
        setLight(strips[n], {.type = LightType::Spot,
                            .color = V(1),
                            .intensity = power * (settings ? view.poolLight : view.glassLight),
                            .position = mark + V(turn * glm::vec4(from, 0)),
                            .direction = glm::normalize(V(turn * glm::vec4(aim - from, 0))),
                            .range = 24.f,
                            .innerAngle = .38f,
                            .outerAngle = 1.15f,
                            .castsShadows = false,
                            .sourceRadius = radius});
    };
    const float span = std::min(aspect, 2.f);
    if (view.glassLight > 0) {
        strip(0, {2.6f * span, 2.65f, -7.5f}, 1.8f, .95f);
        strip(1, {-.9f * span, 1.5f, -10.5f}, .6f, 1.1f);
        strip(2, {-3.05f * span, .75f, -9.5f}, .4f, 1.15f);
        strip(3, {-.88f * span, 1.25f, .9f}, .1f, .62f);
        strip(4, {2.4f, 3.2f, 4.5f}, .8f, 1.25f);
        strip(5, {-3.1f, 1.6f, 1.4f}, .55f, .75f);
        strip(6, {-.62f, .81f, -1.32f}, .24f, .83f);
        strip(7, {1.28f, .5f, -1.04f}, .16f, .69f);
    }
    if (view.poolLight > 0) {
        strip(8, {-3.4f + 2.4f * span, 1.45f, -8.f}, aspect < 1 ? 6.f : 14.f, 1.25f);
        strip(9, {-3.7f - 2.6f * span, 1.3f, -9.f}, aspect < 1 ? 3.f : 6.f, 1.35f);
        strip(10, {-5.6f - 2.2f * span, .85f, -12.f}, 4.f, 1.15f);
        strip(11, {-1.f, 1.2f, .7f}, .4f, .92f);
    }
    // Keep a trail of broken reflections across the dark water between marks.
    if (crossing > 0) {
        for (int j = 0; j < 2; ++j) {
            const V at = j ? V(12.8f, 2.6f, .4f) : V(9, 1.7f, 2.4f);
            setLight(strips[12 + j], {.type = LightType::Spot,
                                      .color = V(1),
                                      .intensity = crossing * (j ? 9.f : 29.f),
                                      .position = at,
                                      .direction = glm::normalize(V(0, -at.y, -6)),
                                      .range = 20.f,
                                      .innerAngle = .4f,
                                      .outerAngle = 1.1f,
                                      .castsShadows = false,
                                      .sourceRadius = .9f});
        }
    }
    for (int n = 0; n < int(strips.size()); ++n) {
        if (strips[n] && (n >= 12 ? crossing : n >= 8 ? view.poolLight : view.glassLight) == 0) {
            scene.removeLight(strips[n]);
            strips[n] = {};
        }
    }
}

Camera BoatShow::Studio::boatCamera(float aspect, glm::vec2 preview, M& hull) {
    const bool rib = boat.type == FleetBoat::Squall;
    const auto shots = rib  ? std::span<const Shot>(squall)
                       : boat ? std::span<const Shot>(jet)
                              : std::span<const Shot>(exterior);
    const auto [track, t, u] = play(shots, elapsed);
    const Shot& s = shots[track];
    const bool cut = track != shot;
    shot = track;
    // Keep the detail cue numbers of the original Squall reel after its new exterior pass.
    const int i = rib ? track - 1 : track;
    illuminate(i, t, u, aspect);
    const M pose = afloat(showBoats[index].scale);
    auto custom = boatlamps::custom({}, boat.lamps, boatlamps::turn(pose));
    custom.w += choice * livery::studioFlag;
    for (const auto& part : parts) {
        models.setTransform(part.id, pose * part.rest, cut);
        models.setInstanceColor(part.id, glm::vec4(1), custom);
    }
    hull = glm::translate(pose, V(0, 0, rib ? Rib::aft : 0.f));
    const float spin = rib && (i == 0 || i == 11) ? t * (i == 0 ? 2.2f : 1.5f) : 0;
    if (boat) {
        boat.place(models, hull, 0, 0, cut,
                      {.surface = {},
                       .throttle = 0,
                       .speed = 0,
                       .capsized = false,
                       .lamps = true,
                       .revs = 0,
                       .screws = {-spin, spin}});
        if (boat.lod >= 0)
            for (auto id : boat.models[boat.lod])
                if (id) models.setInstanceColor(id, glm::vec4(1), custom);
    }
    if (rib && i == 10) {
        // Saltwind squall_doors.swing(.98), in world coordinates, for the cabin pass.
        const V axis(0, .894427f, .447213f), pin(-.3822f, .00313f, -2.836261f);
        const M open = glm::rotate(glm::translate(M(1), pin), 1.4709635f, axis);
        models.setTransform(boat.models[0][FleetBoat::Gear + int(Rib::Door)],
                               pose * glm::translate(open, -pin - Rib::packOrigin), cut);
    }
    const auto world = [&](V p) {
        if (boat) return V(p.x, p.z, p.y - (rib ? 5.2f : 2.9f));
        return showBoats[index].scale * V(p.x, p.z, p.y - 5.f);
    };
    V eye = world(glm::mix(s.eye, s.end, u)), target = world(glm::mix(s.target, s.to, u));
    if (rib && i == 11) {
        eye += 4.f * u * (1 - u) * V(.15f, 0, .2f);
        target += 4.f * u * (1 - u) * V(-.005f, 0, .05f);
    }
    const bool wide = !boat ? i != 1 : rib ? i < 0 || i == 5 || i == 12 : i == 0 || i == 4;
    const bool pilot = showBoats[index].model == ShowModel::Pilot;
    // Look past the name and keep the stern lights clear of the specifications.
    const bool astern = (!boat && i == 2) || (boat && !rib && i == 4);
    float margin = !wide ? 1.f : astern ? 1.28f : pilot ? 1.24f : 1.11f;
    if (track == 0 && (!boat || rib)) {
        const auto model = showBoats[index].model;
        margin = pilot ? 1.12f : model == ShowModel::Cay ? 1.01f : model == ShowModel::Bowrider ? .91f : .95f;
    }
    float fov = 2 * std::atan(18.f * margin / (s.lens * std::clamp(aspect, .54f, 16.f / 9.f)));
    const bool mobile = preview.y < 1.f;
    if (!mobile && wide && !astern) target.y += (aspect > 1.1f ? .043f : .025f) * glm::distance(eye, target);
    if (!mobile && aspect > 1.1f) {
        // Leave room for the maker and name at the upper left.
        const V right = glm::normalize(glm::cross(target - eye, V(0, 1, 0)));
        const float shift = astern ? -.045f : wide ? .22f : .10f;
        target -= right * (shift * glm::distance(eye, target) * std::tan(fov * .5f) * aspect);
    }
    // Keep the new opening shot's target, azimuth and lens fixed. Only
    // the elevation and range settle before its original reel starts.
    const V offset = eye - target;
    const float range = glm::length(offset);
    const float elevation = std::asin(std::clamp(offset.y / range, -1.f, 1.f));
    framing = {range, elevation};
    if (fit < 1) {
        const float t = ramp(fit, 0, 1);
        // A cockpit close-up or a much smaller hull can put the lens
        // inside the new boat. Keep the whole opening view in frame.
        framing.distance = glm::mix(std::clamp(previous.distance, .90f * range, 1.24f * range), range, t);
        framing.pitch = glm::mix(std::clamp(previous.pitch, elevation - .08f, elevation + .08f), elevation, t);
        const V bearing = glm::normalize(V(offset.x, 0, offset.z));
        eye = target + framing.distance * (std::cos(framing.pitch) * bearing + V(0, std::sin(framing.pitch), 0));
    }
    focus = target;
    lastBoat = index;
    M view = glm::lookAt(eye, target, V(0, 1, 0));
    if ((rib && i >= 7 && i <= 10) || (boat && !rib && i == 2)) view *= glm::inverse(pose);
    if (blend > 0) {
        // Orbit along the shorter arc so a move from astern never cuts across the hull.
        const float k = showBoats[index].scale, mix = ramp(blend, 0, 1);
        const bool plane = showBoats[index].model == ShowModel::Cay;
        const M from = glm::inverse(view);
        const V axis(from[2]);
        const float yaw = std::atan2(axis.x, -axis.z);
        const float angle = yaw + mix * std::remainder((plane ? .93f : 1.09f) - yaw, glm::two_pi<float>());
        const float pitch = glm::mix(std::asin(std::clamp(axis.y, -1.f, 1.f)), plane ? .21f : .25f, mix);
        const V direction(std::sin(angle) * std::cos(pitch), std::sin(pitch), -std::cos(angle) * std::cos(pitch));
        const float distance = glm::distance(eye, target);
        const float lens = 2 * std::atan(.52f / std::clamp(aspect, .54f, 1.78f));
        const bool tower = boat.type == FleetBoat::Jet;
        const float radius = k * (pilot ? 15.6f : plane ? 12.6f : tower ? 13.9f : 13.5f);
        const V centre = k * V(0, pilot ? 1.65f : plane || tower ? 1.36f : 1.05f, 0);
        target = glm::mix(V(from[3]) - distance * axis, centre, mix);
        eye = target + direction * glm::mix(distance, radius, mix);
        view = glm::lookAt(eye, target, V(0, 1, 0));
        fov = glm::mix(fov, lens, mix);
    }
    if (mobile) {
        // Centre the point of interest between the top bar and the lower controls.
        const float room = std::clamp(preview.y - preview.x, .4f, .85f);
        const float span = std::tan(.5f * fov) * (aspect > 1 ? 1.f / room : 1.f);
        fov = 2 * std::atan(span);
        view = glm::rotate(M(1), std::atan((1 - preview.x - preview.y) * span), V(1, 0, 0)) * view;
    }
    return Camera::at(view, fov);
}

void BoatShow::conditions(app::App& app, const DepartureWeather* weather, int location, glm::vec2 origin, float dt) {
    if (!m->renderer) return;
    if (weather) {
        if (!m->weather) {
            m->studioSettings = m->renderer->settings();
            m->weather.emplace(app.device(), origin);
        }
        m->weather->update(*weather, location, dt, *m->renderer);
    } else if (m->weather) {
        m->renderer->setSettings(m->studioSettings);
        m->weather.reset();
        m->camera.reset();
    }
}

const ConditionsView* BoatShow::conditions() const { return m->weather ? &*m->weather : nullptr; }

void BoatShow::render(app::Frame& frame, glm::vec2 preview, glm::vec2 sails) {
    if (m->weather) return m->weather->render(*m->renderer, frame);
    const float aspect = float(frame.width) / float(frame.height);
    m->surface.evaluate(m->waves, m->waterTime);
    M hull(1);
    const int last = m->shot;
    const bool boat = m->index >= 0 && m->complete;
    Camera target{};
    if (boat) target = m->boatCamera(aspect, preview, hull);
    if (m->destination < 0) target = m->poolCamera(aspect, sails);
    const bool cut = !m->camera || (m->travel >= 1 && last != m->shot);
    if (!m->complete)
        m->camera = m->departure;
    else if (m->travel < 1)
        m->camera = target.approach(m->departure, m->travel, m->stern);
    else
        m->camera = target;
    const auto& camera = *m->camera;
    m->lightPool(camera, aspect);
    if (boat) {
        m->waterline(hull, camera.eye);
        m->fixtures.update(m->scene, 0, hull, m->boat.lamps, camera.eye, 1.f);
    }
    m->scene.setWater(m->pool);
    m->renderer->render(m->scene, {.view = camera.view(), .fovY = camera.fov, .nearPlane = .01f,
                                  .cut = cut, .time = m->waterTime},
                        frame.commands, frame.target, frame.output);
}
} // namespace demo
