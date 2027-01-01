#pragma once

#include "IslandMap.h"

#include "sections/BayGrass.h"
#include "sections/BayShelter.h"
#include "sections/BayStands.h"
#include "sections/BaySummits.h"
#include "sections/BayWoods.h"
#include "sections/DepartureSea.h"
#include "sections/GreatBay.h"
#include "sections/Port.h"
#include "sections/SaltwindYard.h"

#include <quench/app/App.h>
#include <quench/render/Renderer.h>
#include <quench/render/SceneAssets.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

// The great bay as the game draws it, around a map that changes: ground, sea, woods, plants, grass, the yard and the
// summit stations. The game's own modules draw all of it.
namespace editor {

struct Eye {
    glm::vec3 at{0, 200, 0};
    float yaw = 0, pitch = -.4f; // radians, yaw 0 looks north and grows to the east
    float fovY = .87f;
    glm::vec3 ahead() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
    glm::mat4 view() const;
};

class Stage {
public:
    explicit Stage(quench::app::App& app);
    ~Stage();
    quench::Result<void> init();
    // Another map in place of this one.
    quench::Result<void> show(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Eye& eye);
    // The map has changed inside this area. done: the end of a stroke.
    void refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area, bool done);
    void update(const Eye& eye, float dt);
    void render(quench::app::Frame& frame, const Eye& eye);

    float level() const { return m_water.level; }
    bool settled() const;
    int renewing() const { return m_bay ? m_bay->renewing() : 0; }
    int models() const { return m_stands ? m_stands->standing() : 0; }
    // The significant height of the sea there, in metres, with the lee of the map.
    float wavesAt(glm::vec2 p) const { return m_waves.heightFrom(0, m_lee.field().at(p)); }

    // What the user can switch in the View menu.
    float hour = 10.5f;
    bool sea = true, plants = true, clouds = true, fine = true;
    int sky = 0, waves = 0; // of departure::kSkies and kSeas

private:
    quench::render::SurfaceId solid(const auto& pack, const char* name, bool localShadows = true);
    demo::bay::View viewOf(const Eye& eye) const;
    void light(const Eye& eye);
    void quality();
    quench::Result<void> raiseLighthouse();
    void seatLighthouse(const Survey& survey);
    quench::Result<void> loadDunes();

    quench::app::App& m_app;
    std::optional<quench::render::Renderer> m_renderer;
    std::optional<quench::render::Scene> m_scene;
    std::optional<quench::render::SceneAssets> m_assets;
    quench::render::SurfaceId m_ground{}, m_woodsSurface{}, m_woodShade{}, m_dunePlants{}, m_canopy{}, m_hillGrass{}, m_yardSurface{}, m_yardRig{}, m_portSurface{}, m_tower{};
    std::vector<quench::assets::AssetRef<quench::render::TextureAsset>> m_maps;
    quench::render::TextureId m_patterns{}, m_pictures{}, m_relief{};
    std::array<demo::bay::Sward::Levels, 2> m_dunes;
    demo::bay::Yard m_yard;
    demo::bay::Docks m_docks;
    demo::bay::Summits m_summits;
    std::vector<quench::render::InstanceId> m_lighthouse;
    std::optional<demo::bay::GreatBay> m_bay;
    std::optional<demo::bay::Stands> m_stands;
    std::optional<demo::bay::Woods> m_woods;
    std::optional<demo::bay::Sward> m_sward;
    quench::render::LightId m_sun{};
    quench::weather::Weather m_weather{{.seed = 7, .coverage = .09f}};
    quench::water::WaterDesc m_water;
    quench::water::Waves m_waves; // of m_water, for the lee
    demo::bay::BayShelter m_lee;
    float m_elevation = 40, m_azimuth = 120;
    bool m_night = false, m_cut = true, m_flying = false;
    float m_drawnHour = -1;
    int m_drawnSky = -1, m_drawnWaves = -1;
    double m_time = 0;
    std::uint32_t m_height = 1080, m_width = 1920;
    Eye m_last;
};

} // namespace editor
