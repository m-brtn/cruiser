#pragma once

#include <quench/SimulationLod.h>
#include <quench/core/Jobs.h>
#include <quench/render/MeshStream.h>
#include <quench/render/Scene.h>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// The wooded island around the great bay, north of the archipelago. Saltwind grows it (Library/greatbay.cpp): rivers
// cut the relief, the sea drowned its valleys, the plants follow height, slope, wind and moisture. The game reads the
// survey and draws the ground from it, in tiles as fine as the view needs.
namespace demo::bay {
using quench::render::InstanceId;
using quench::render::MaterialId;
using quench::render::MeshStream;
using quench::render::TextureId;

// Heights over the mean water and the ground's cover. World xz in metres, x east and z south.
struct Survey {
    static constexpr const char* path = "strand/great-bay.survey";
    static std::shared_ptr<const Survey> load(); // null: this build leaves the island out

    int size = 0, half = 0; // cells a side of the heights and of the cover, which has cells twice as long
    float west = 0, north = 0, cell = 0, unit = 0;
    std::vector<std::int16_t> heights;
    std::vector<glm::u8vec4> plants; // trees, shrubs, rock, sand
    std::vector<glm::u8vec4> nature; // green grass, height of the canopy, seagrass and reef, open sky

    float side() const { return float(size) * cell; }
    float sample(int x, int z) const {
        return unit * float(heights[std::size_t(glm::clamp(z, 0, size - 1)) * std::size_t(size) +
                                    std::size_t(glm::clamp(x, 0, size - 1))]);
    }
    // Smooth through the samples. Points outside take the edge.
    float height(glm::vec2 p) const;
    // With the lumps of the ground that the survey's cells are too long for.
    float ground(glm::vec2 p) const;
    glm::vec4 cover(const std::vector<glm::u8vec4>& map, glm::vec2 p) const; // 0..1
    glm::vec4 plantsAt(glm::vec2 p) const { return cover(plants, p); }
    glm::vec4 natureAt(glm::vec2 p) const { return cover(nature, p); }
    static constexpr float tallest = 25.5f; // metres of canopy at 1
};

struct View {
    glm::vec3 eye{0};
    float pixelScale = 900; // pixels of a metre at a metre
    glm::vec3 towardSun{0, 1, 0};
    float level = 0; // the water at rest
    float models = 1;               // the reach of the models of plants over their usual one, 0 pictures only
    quench::SimulationView sight{}; // what the frame shows. Everything counts as seen by default
};

class GreatBay {
public:
    GreatBay(quench::render::Scene& scene, quench::JobSystem& jobs, std::shared_ptr<const Survey> survey);
    ~GreatBay();
    GreatBay(const GreatBay&) = delete;
    GreatBay& operator=(const GreatBay&) = delete;

    quench::Result<void> init(quench::render::SurfaceId ground, TextureId patterns, const View& view);
    void update(const View& view);

    const Survey& survey() const { return *m_survey; }
    bool settled() const { return m_waiting == 0 && !m_shadeJob; }
    TextureId growth() const { return m_growth; } // trees, shrubs, canopy, the share of the sun past the mountains
    int tiles() const { return int(m_live.size()); }

private:
    // Tiles of 64 x 64 cells. The survey's square holds five by five of the largest.
    static constexpr int levels = 6, roots = 5, cells = 64;
    static constexpr float rootSide = 2048;
    struct Tile {
        MeshStream::Id mesh = 0;
        InstanceId instance{};
        std::uint32_t frame = 0; // last drawn
        float low = 0, high = 0; // metres
        float error = 0;         // how far this level leaves the ground, metres
    };
    struct Place {
        int level, x, z;
    };
    static int across(int level) { return roots << level; }
    static float sideOf(int level) { return rootSide / float(1 << level); }
    Tile& tile(Place at) { return m_tiles[std::size_t(at.level)][std::size_t(at.z * across(at.level) + at.x)]; }
    void measure();
    bool visit(Place at, const View& view, float need);
    void show(Place at, const View& view);
    void shade(const View& view);

    quench::render::Scene& m_scene;
    quench::JobSystem& m_jobs;
    std::shared_ptr<const Survey> m_survey;
    std::array<std::vector<Tile>, levels> m_tiles;
    std::optional<MeshStream> m_stream;
    MaterialId m_ground{};
    TextureId m_shape{}, m_soil{}, m_growth{};
    std::vector<Place> m_drawn, m_live;
    std::uint32_t m_frame = 0;
    int m_waiting = 0;
    // The mountains' shadow over the island, by the sun's direction.
    struct Shade {
        std::vector<glm::u8vec4> growth;
    };
    std::shared_ptr<Shade> m_shadeResult;
    std::optional<quench::Job> m_shadeJob;
    glm::vec3 m_shadeSun{0};
};

} // namespace demo::bay
