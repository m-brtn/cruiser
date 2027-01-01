#pragma once

#include "BayWoods.h"

#include <functional>
#include <span>
#include <string>
#include <unordered_map>

// The low plants around the eye on the island of the great bay: patches of the catalogue's hill grass on open ground,
// ferns, bird's nests and wild pineapples with seedlings under the trees, dune meadow and beach daisies behind the
// beaches. Past the reach of the grass and the meadow the ground's own pattern carries on in the same colours
// (bay.hlsl).
namespace demo::bay {

class Yard;
class Sward {
public:
    struct Level {
        quench::render::MeshId mesh{};
        MaterialId material{};
    };
    using Levels = std::array<Level, 4>; // the catalogue's four, the finest first

    Sward(quench::render::Scene& scene, std::shared_ptr<const Survey> survey, const Flora& flora);
    ~Sward();
    Sward(const Sward&) = delete;
    Sward& operator=(const Sward&) = delete;

    // Reads "vegetation/highland.qmodel". growth: the survey's map of the plants, with the light of lamps at night. dunes: the
    // dune meadow and the daisies of the level's beaches.
    quench::Result<void> init(quench::render::SurfaceId grass, quench::render::TextureId growth, const std::array<Levels, 2>& dunes, const Yard& yard);
    void update(const View& view);
    // Map editor: the ground, its cover or the plants have changed inside this area.
    void refresh(std::shared_ptr<const Survey> survey, const Flora& flora, const Area& area);
    int standing() const { return m_standing; }
    bool settled() const { return m_settled; }

private:
    struct Kind {
        Levels levels;
        std::array<float, 4> limits{}; // metres
        glm::vec3 mean{1};             // of its blades
        float height = 0;
        bool dune = false, shade = false; // the dune meadow, the floor of the woods
    };
    // A patch in a square of the grid around the eye. The grid wraps: a square that leaves on one side comes back on
    // the other.
    struct Patch {
        glm::ivec2 square{1 << 30};
        glm::vec3 foot{};
        glm::vec2 slope{};
        glm::vec3 tint{1};
        float size = 1, yaw = 0, jitter = 1;
        int kind = -1, level = 4;
        InstanceId id{};
    };
    struct Layer {
        float spacing = 1, reach = 1;
        int across = 0;
        std::vector<Patch> patches;
    };
    void rootPalms(const Flora& flora, int x, int z); // of a square of the list of plants
    void seed(Patch& patch, glm::ivec2 square, const Layer& layer, bool dune) const;
    void show(Patch& patch, int level, const View& view);
    void clear();
    void updatePatch(Patch& patch, const View& view, bool jump);
    float atPalm(glm::vec2 at) const; // the share of the sand that runners and seedlings cover around a coconut's foot

    quench::render::Scene& m_scene;
    std::shared_ptr<const Survey> m_survey;
    std::vector<Kind> m_kinds; // three hill grasses, three patches for the woods, dune meadow, daisies
    std::array<Layer, 2> m_layers;
    std::vector<Patch> m_verge;
    bool m_vergeVisible = false;
    std::unordered_map<std::uint64_t, std::vector<glm::vec2>> m_palms; // the feet of the coconuts by squares of 4 m
    glm::vec3 m_eye{1e9f};
    int m_row = 0, m_standing = 0;
    bool m_settled = false;
};

} // namespace demo::bay
