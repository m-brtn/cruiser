#pragma once

#include "BayBodies.h"

#include <quench/weather/TreeWind.h>
#include <quench/weather/Weather.h>

#include <functional>
#include <string>

// The plants of the great bay that stand near the eye: the catalogue's models at three levels of detail, moving in the
// wind. Past modelEnd() their pictures take over, for each plant at a distance of its own (BayWoods.h).
namespace demo::bay {

class Stands {
public:
    using Texture = std::function<TextureId(const std::string& path)>;
    Stands(quench::render::Scene& scene, std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora);
    ~Stands();
    Stands(const Stands&) = delete;
    Stands& operator=(const Stands&) = delete;

    // Reads "vegetation/highland*.qmodel". Leaves and bark share one surface (canopy.hlsl). growth: the survey's map
    // with the sun past the mountains.
    quench::Result<void> init(quench::render::SurfaceId plants, TextureId growth, const Texture& texture);
    // fresher: what a passing shower makes of the wind (BayShowers.h).
    void update(const View& view, const quench::weather::Weather& weather, float fresher, float dt);
    // Map editor: the ground or the plants have changed inside this area.
    void refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area);
    int standing() const { return m_standing; }
    // Once, after init().
    std::vector<Solid> takeSolids() { return std::move(m_solids); }

private:
    using InstanceId = quench::render::InstanceId;
    static constexpr int levels = 3; // catalogue levels 1, 2 and 3
    struct Part {
        quench::render::MeshId mesh{};
        MaterialId finer{}, coarser{}; // which side of a change between two levels it is on
    };
    // The foot is the lower end of a rooted stem, the core what rays meet in its place.
    enum Piece { Stem, Crown, Foot, Core, pieces };
    struct Kind {
        std::array<std::array<Part, pieces>, levels> parts;
        // Of a rooted trunk: its radius, how far its roots run and between which heights the slope leaves it. At size 1.
        float girth = 0, run = 0, low = 0, high = 0;
        quench::weather::TreeKind wind = quench::weather::TreeKind::Broadleaf;
        bool still = false; // a rock
    };
    struct Near {
        glm::vec3 middle{}; // of the crown, over the water's level
        glm::vec3 tint{};
        float open = 1;    // the share of the sky that the wood around leaves its stem
        glm::vec2 slope{}; // that it leans with
        glm::vec2 ground{}; // that its roots follow
        glm::vec3 scale{1};
        float half = 0, height = 0, yaw = 0, lot = 0;
        int square = -1; // of a landmark
        bool sea = false; // a stone that the sea reaches
        float fine = -1, medium = -1; // shares of level 1, and of levels 1 and 2 together
        quench::weather::TreeWind sway{};
        unsigned kind = 0;
        std::array<std::array<InstanceId, pieces>, levels> shown{};
        std::array<glm::vec4, levels> last{};
        std::array<float, levels> cover{};
    };
    struct Stand {
        int x = 0, z = 0;
        std::vector<Near> plants;
        // A ball around all of them, and the most of what they have.
        glm::vec3 middle{};
        float radius = 0, range = 0, height = 0;
        bool shows = false; // any model
    };
    void raise(int x, int z);
    void setLandmarks(int x, int z); // of a square
    void clear(Stand& stand);
    void clear(Near& plant);
    void show(Near& plant, int level, float cover, bool finer, glm::vec4 motion, const View& view);

    quench::render::Scene& m_scene;
    std::shared_ptr<const Survey> m_survey;
    std::shared_ptr<const Flora> m_flora;
    std::vector<Kind> m_kinds; // as Flora::models
    std::vector<Solid> m_solids;
    std::vector<Stand> m_stands;
    std::vector<Near> m_landmarks; // at any distance
    std::vector<bool> m_raised; // by square of the list
    float m_reach = 0; // modelRange() of the largest plant
    int m_standing = 0;
};

} // namespace demo::bay
