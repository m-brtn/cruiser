#include "Stage.h"

#include "Demo.h"
#include "sections/BayWater.h"
#include "sections/LightStation.h"
#include "sections/RoadAggregate.h"
#include "sections/SeaLight.h"
#include "sections/StrandKey.h"

#include <demo_bay_shaders.h>
#include <demo_baygrass_shaders.h>
#include <demo_bayshade_shaders.h>
#include <demo_baywood_shaders.h>
#include <demo_canopy_shaders.h>
#include <demo_plants_shaders.h>
#include <demo_sand_shaders.h>
#include <demo_yard_shaders.h>
#include <demo_port_shaders.h>
#include <demo_vehicle_shaders.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace editor {
using namespace quench;
using namespace quench::render;
namespace bay = demo::bay;
namespace departure = demo::departure;

glm::mat4 Eye::view() const { return glm::lookAt(at, at + ahead(), glm::vec3(0, 1, 0)); }

Stage::Stage(app::App& app) : m_app(app) {}
Stage::~Stage() {
    // The modules take their instances out of the scene, and assets go before their owner.
    m_sward.reset();
    m_woods.reset();
    m_stands.reset();
    m_bay.reset();
    m_maps.clear();
    m_assets.reset();
}

Result<void> Stage::init() {
    auto renderer = Renderer::create(m_app.device());
    if (!renderer) return Error{std::format("renderer: {}", renderer.error())};
    m_renderer.emplace(std::move(*renderer));
    m_scene.emplace(m_app.device());

    std::string missing;
    const auto surface = [&](const SurfaceDesc& desc) {
        const auto id = m_renderer->addSurface(desc);
        if (id) return *id;
        if (missing.empty()) missing = std::format("{}: {}", desc.name, id.error());
        return SurfaceId{};
    };
    const auto describe = [](const auto& pack, const char* name) {
        return SurfaceDesc{.vertexShader = pack.find("surface_vs"),
                           .fragmentShader = pack.find("surface_fs"),
                           .basicFragmentShader = pack.find("surface_basic_fs"),
                           .localShadowFragmentShader = pack.find("surface_local_shadows_fs"),
                           .shadowVertexShader = pack.find("surface_shadow_vs"),
                           .shadowFragmentShader = pack.find("surface_shadow_fs"),
                           .gbufferShader = pack.find("surface_gbuffer_fs"),
                           .name = name};
    };
    namespace sh = quench::shaders;
    m_ground = surface(describe(sh::demo_bay, "great bay"));
    m_woodsSurface = surface(describe(sh::demo_baywood, "far woods"));
    m_woodShade = surface(describe(sh::demo_bayshade, "shadows of the far woods"));
    m_dunePlants = surface(describe(sh::demo_plants, "plants"));
    m_canopy = surface(describe(sh::demo_canopy, "island canopy"));
    m_hillGrass = surface(describe(sh::demo_baygrass, "hill grass"));
    auto yard = describe(sh::demo_yard, "Saltwind flags and lines");
    m_yardRig = surface(yard);
    yard.shadowVertexShader = nullptr;
    yard.name = "Saltwind yard";
    m_yardSurface = surface(yard);
    m_portSurface = surface(describe(sh::demo_port, "Port of Great Bay"));
    m_tower = surface(describe(sh::demo_sand, "light tower"));
    if (!missing.empty()) return Error{missing};

    Scene& s = *m_scene;
    if (auto r = m_yard.load(s); !r) return r;
    if (auto r = m_docks.load(s, m_portSurface, surface(describe(sh::demo_vehicle, "vehicles"))); !r) return r;
    const auto aggregate = demo::roadMix(s);
    if (!aggregate) return Error{aggregate.error()};
    SceneAssetsSettings settings;
    settings.configureMaterial = [this, stones = *aggregate](std::string_view path, MaterialDesc& material) {
        if (std::string_view(material.name).starts_with("Summit / ")) return bay::Summits::finish(material, m_yardSurface);
        if (m_docks.finish(path, material, m_portSurface, m_yardRig)) return;
        if (!path.starts_with("yard/")) return;
        const bool moving = path.starts_with("yard/yard-flag-lod") || path.starts_with("yard/yard-line-lod");
        m_yard.finish(material, moving ? m_yardRig : m_yardSurface, stones);
    };
    m_assets.emplace(s, m_app.assets(), settings);
    const auto map = [&](const char* path) {
        m_maps.push_back(m_assets->loadTexture(path));
        return m_maps.back()->texture();
    };
    m_patterns = map("strand/great-bay-ground.ktx2");
    m_pictures = map("strand/great-bay-plants.ktx2");
    m_relief = map("strand/great-bay-relief.ktx2");
    if (auto r = loadDunes(); !r) return r;
    m_sun = s.addLight({.type = LightType::Directional});
    m_weather.setTime(900.);
    light({});
    m_summits.load(*m_assets, level());
    return raiseLighthouse();
}

// The tower of the game (WaterSection::raiseLight) without its beam.
Result<void> Stage::raiseLighthouse() {
    const demo::LightStation station;
    struct Part {
        const MeshData* mesh;
        float code; // of lightStation() in sand.hlsl
        const char* name;
    };
    for (const auto& [mesh, code, name] : {Part{&station.wall, 3, "light tower"}, Part{&station.fittings, 4, "gallery"}, Part{&station.glass, 5, "lantern panes"},
                                           Part{&station.lens, 6, "Fresnel optic"}}) {
        const auto id = m_scene->addMesh(mesh->desc(name));
        if (!id) return Error{id.error()};
        const bool clear = code == 5;
        const auto material = m_scene->addMaterial({.surface = m_tower,
                                                    .blend = clear ? BlendMode::AlphaBlend : BlendMode::Opaque,
                                                    .shadows = clear ? ShadowMode::None : ShadowMode::Auto,
                                                    .params = {glm::vec4(0), glm::vec4(code, 0, 0, 0)},
                                                    .name = name});
        m_lighthouse.push_back(m_scene->addInstance({.mesh = *id, .material = material, .castsShadows = !clear}));
    }
    return {};
}

void Stage::seatLighthouse(const Survey& survey) {
    const auto& site = *std::ranges::find(IslandMap::keeps(), std::string_view("Lighthouse"), [](const auto& k) { return std::string_view(k.name); });
    const glm::vec3 foot(site.at.x, level() + survey.height(site.at) + .12f, site.at.y);
    for (const auto id : m_lighthouse) {
        m_scene->setTransform(id, demo::placed(foot));
        // The lens takes the way of its beam in place of the foot. It only glows here, at night.
        m_scene->setInstanceColor(id, glm::vec4(1), id == m_lighthouse.back() ? glm::vec4(0, 1, 0, m_night) : glm::vec4(foot, 0));
    }
}

// The dune meadow and the daisies, as WaterSection::loadStrandPlants sets them up.
Result<void> Stage::loadDunes() {
    for (std::size_t kind = 0; kind < 2; ++kind)
        for (int lod = 0; lod < 4; ++lod) {
            const std::string key = kind ? "strand-daisies" : "strand-grass";
            auto model = demo::strategy::strandModel(key, lod);
            if (!model) return Error{model.error()};
            if (model->meshes.size() != 1) return Error{"Expected one mesh for " + key};
            const auto& mesh = model->meshes.front();
            const auto& mat = model->materials[mesh.material];
            std::vector<Vertex> vertices;
            vertices.reserve(mesh.vertices.size());
            for (const auto& v : mesh.vertices) vertices.push_back({v.position, v.normal, v.uv, v.color, v.tangent});
            const auto& range = mesh.lods.front();
            const auto id = m_scene->addMesh({vertices, std::span(mesh.indices).subspan(range.firstIndex, range.indexCount), key});
            if (!id) return Error{id.error()};
            const bool cutout = lod >= 2;
            TextureId texture{};
            if (cutout) {
                m_maps.push_back(m_assets->loadTexture(mat.baseColorTexture));
                texture = m_maps.back()->texture();
            }
            const auto finish = m_scene->addMaterial({
                .surface = m_dunePlants, .baseColor = mat.baseColor, .roughness = mat.roughness,
                .alphaCutoff = cutout ? mat.alphaCutoff : 0.f, .doubleSided = true, .textures = {texture},
                .params = {glm::vec4(.25f, 0, 0, 0), {}, {}, glm::vec4(0, cutout ? 2.f : 1.f, 0, 0)}, .name = key});
            m_dunes[kind][std::size_t(lod)] = {*id, finish};
        }
    return {};
}

bay::View Stage::viewOf(const Eye& eye) const {
    const float aspect = float(m_width) / float(std::max(1u, m_height));
    return {.eye = eye.at,
            .pixelScale = .5f * float(m_height) / std::tan(.5f * eye.fovY),
            .towardSun = departure::skyDirection(m_night ? std::max(m_elevation, 8.f) : m_elevation, m_azimuth),
            .level = level(),
            .models = plants ? fine ? 2.f : 1.f : 0.f,
            .sight = SimulationView(eye.view(), eye.fovY, aspect, .18f)};
}

Result<void> Stage::show(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Eye& eye) {
    m_sward.reset();
    m_woods.reset();
    m_stands.reset();
    m_bay.reset();
    Scene& s = *m_scene;
    m_lee.survey(survey, level(), m_app.jobs());
    m_bay.emplace(s, m_app.jobs(), survey);
    if (auto r = m_bay->init(m_ground, m_patterns, viewOf(eye)); !r) return r;
    m_stands.emplace(s, survey, flora);
    if (auto r = m_stands->init(m_canopy, m_bay->growth(), [&](const std::string& path) {
            m_maps.push_back(m_assets->loadTexture(path));
            return m_maps.back()->texture();
        }); !r) return r;
    (void)m_stands->takeSolids();
    m_woods.emplace(s, m_app.jobs(), survey, flora);
    if (auto r = m_woods->init(m_woodsSurface, m_woodShade, {m_pictures, m_relief, m_bay->growth(), m_patterns}); !r) return r;
    seatLighthouse(*survey);
    m_sward.emplace(s, survey, *flora);
    if (auto r = m_sward->init(m_hillGrass, m_bay->growth(), m_dunes, m_yard); !r) return r;
    // The textures start to follow the map, so that the first stroke does not have to wait for them.
    m_bay->refresh(survey, {}, true);
    m_cut = true;
    return {};
}

void Stage::refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area, bool done) {
    if (!m_bay) return;
    if (done) m_lee.survey(survey, level(), m_app.jobs());
    m_bay->refresh(survey, area, done);
    m_woods->refresh(survey, flora, area);
    m_stands->refresh(survey, flora, area);
    m_sward->refresh(survey, *flora, area);
    seatLighthouse(*survey);
}

bool Stage::settled() const {
    return m_bay && m_bay->settled() && m_bay->renewing() == 0 && m_woods->settled() && m_sward->settled() && m_yard.settled() && m_docks.settled();
}

void Stage::quality() {
    auto q = m_renderer->settings();
    const auto& preset = departure::kSkies[std::size_t(sky)];
    // The same number of drawn pixels in a small window and on a large screen, so that the brush never drags.
    const float budget = fine ? 1.9e6f : 1.0e6f;
    q.renderScale = std::clamp(std::sqrt(budget / std::max(1.f, float(m_width) * float(m_height))), .4f, .77f);
    q.upscaling = Upscaling::Temporal;
    q.textureAnisotropy = 8;
    q.textureUpscaleBias = true;
    q.shadowMapSize = fine ? 2048 : 1024;
    q.shadowDistance = fine ? 320.f : 160.f;
    q.ambientOcclusion = AmbientOcclusion::ScreenSpace;
    q.water = sea ? fine ? Water::High : Water::Low : Water::Off;
    q.waterReflections = fine;
    q.sky = true;
    q.clouds = clouds ? Clouds::Relief : Clouds::Off;
    q.marineClouds = preset.id == "trades" || preset.id == "mist";
    q.stormSky = departure::stormy(preset);
    q.skyCubeFacesPerFrame = 1;
    q.rain = Rain::Off;
    q.eyeAdaptation = .3f;
    m_renderer->setSettings(q);
}

void Stage::light(const Eye& eye) {
    const auto& preset = departure::kSkies[std::size_t(sky)];
    const auto sun = departure::sunAt(hour * 60.f);
    m_elevation = sun.elevation;
    m_azimuth = sun.azimuth;
    if (std::exchange(m_night, sun.night) != sun.night && !m_lighthouse.empty()) m_scene->setInstanceColor(m_lighthouse.back(), glm::vec4(1), glm::vec4(0, 1, 0, m_night));
    auto controls = departure::cruisingSea(waves);
    const departure::SeaLight air{.elevation = m_elevation, .azimuth = m_azimuth, .night = m_night, .minute = int(hour * 60.f),
                                  .look = controls.look, .clearLook = controls.look, .isles = true, .bay = true,
                                  .eyeHeight = eye.at.y - level(), .coastView = true};
    const auto toward = departure::skyDirection(m_night ? std::max(8.f, m_elevation) : m_elevation, m_azimuth);
    auto day = air.lightOf(preset, toward, 0);
    // A map is judged from far away: haze over a few kilometres would hide what the brush does there.
    day.environment.fogDensity *= .35f;
    m_scene->setEnvironment(day.environment);
    m_scene->setLight(m_sun, {.type = LightType::Directional, .color = day.sunColor, .direction = -toward});
    if (m_drawnHour != hour || m_drawnSky != sky || m_drawnWaves != waves) {
        departure::setWaves(m_water, controls);
        air.waterColour(m_water, controls.murk, preset);
        bay::waterPatches(m_water.look, controls.murk);
        auto weather = m_weather.settings();
        departure::setClouds(weather, preset);
        departure::marineWind(weather, m_water.sea);
        m_weather.setSettings(weather);
        m_waves = quench::water::Waves(m_water.sea, {.cascades = 2, .resolution = 64});
        m_drawnHour = hour;
        m_drawnSky = sky;
        m_drawnWaves = waves;
    }
    if (sea) m_scene->setWater(m_water);
    else m_scene->clearWater();
}

void Stage::update(const Eye& eye, float dt) {
    m_time += dt;
    // Loaded models take the place of their placeholders here and nowhere else.
    m_assets->update();
    m_weather.setWetnessFocus({eye.at.x, eye.at.z});
    m_weather.update(dt);
    m_scene->setWeather(m_weather);
    quality();
    light(eye);
    if (!m_bay) return;
    m_lee.update(m_waves, dt, m_app.jobs(), m_app.scripted());
    m_scene->setWaterShelter(m_lee.field());
    const auto view = viewOf(eye);
    m_bay->update(view);
    m_stands->update(view, m_weather, 1.f, dt);
    m_woods->update(view, false, m_renderer->settings().shadowDistance);
    m_sward->update(view);
    m_summits.update(*m_assets, view, m_night, m_time);
    demo::bay::Site::View places{eye.at, eye.at + 100.f * eye.ahead(), level(), m_night, m_weather, 1.f, dt, 0};
    places.seconds = m_time;
    m_yard.update(*m_assets, places);
    places.lampSlots -= m_yard.site().pools;
    for (auto& place : m_docks.all()) {
        place.update(*m_assets, places);
        places.lampSlots -= place.site().pools;
    }
}

void Stage::render(app::Frame& frame, const Eye& eye) {
    m_width = frame.width;
    m_height = frame.height;
    const bool jump = glm::distance(eye.at, m_last.at) > 400.f;
    m_last = eye;
    m_renderer->render(*m_scene, {.view = eye.view(), .fovY = eye.fovY, .nearPlane = .2f, .cut = m_cut || jump, .time = m_time},
                       frame.commands, frame.target, frame.output);
    m_cut = false;
}

} // namespace editor
