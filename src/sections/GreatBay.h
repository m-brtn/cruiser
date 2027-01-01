#pragma once

#include <quench/SimulationLod.h>
#include <quench/core/Jobs.h>
#include <quench/render/MeshStream.h>
#include <quench/render/Scene.h>

#include <glm/glm.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// The wooded island around the great bay. Saltwind grows it (Library/greatbay.cpp): rivers
// cut the relief, the sea drowned its valleys, the plants follow height, slope, wind and moisture. The game reads the
// survey and draws the ground from it, in tiles as fine as the view needs.
namespace demo::bay {
using quench::render::InstanceId;
using quench::render::MaterialId;
using quench::render::MeshStream;
using quench::render::TextureId;

// Heights over the mean water and the ground's cover. World xz in metres, x east and z south.
class SiteGround;
struct Survey {
    static constexpr const char* path = "strand/great-bay.survey";
    // The map as the game shows it, with the ground of the port (SiteGround.h). Null if the survey is unavailable.
    static std::shared_ptr<const Survey> load();
    static std::shared_ptr<Survey> parse(std::span<const std::uint8_t> bytes, const char* name = path);
    std::vector<std::uint8_t> write() const; // as parse() reads it

    int size = 0, half = 0; // cells a side of the heights and of the cover, which has cells twice as long
    float west = 0, north = 0, cell = 0, unit = 0;
    std::vector<std::int16_t> heights;
    std::vector<glm::u8vec4> plants; // trees, shrubs, rock, sand
    std::vector<glm::u8vec4> nature; // green grass, height of the canopy, seagrass and reef, open sky
    // Sown by hand in the map editor over what grows by rule: daisies, dune meadow, ground kept bare, and a spare one.
    // Empty in a survey straight from the generator.
    std::vector<glm::u8vec4> sown;
    // What has been built into these heights since they were read. Null: the map as its file has it.
    std::shared_ptr<const SiteGround> built;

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
    glm::vec4 sownAt(glm::vec2 p) const { return sown.empty() ? glm::vec4(0) : cover(sown, p); }
    static constexpr float tallest = 25.5f; // metres of canopy at 1
};

// What jobs in the background read. In the game it never changes. The map editor puts a new version in its place, and
// whatever is built after that comes from the new one.
template <class T> class Latest {
public:
    explicit Latest(std::shared_ptr<const T> first) : m_value(std::move(first)) {}
    std::shared_ptr<const T> get() const {
        const std::lock_guard lock(m_mutex);
        return m_value;
    }
    void set(std::shared_ptr<const T> next) {
        const std::lock_guard lock(m_mutex);
        m_value.swap(next);
    }

private:
    mutable std::mutex m_mutex;
    std::shared_ptr<const T> m_value;
};

// Part of the map, in world xz.
struct Area {
    glm::vec2 low{1e9f}, high{-1e9f};
    bool empty() const { return low.x > high.x || low.y > high.y; }
    void add(glm::vec2 p, float r = 0) {
        low = glm::min(low, p - r);
        high = glm::max(high, p + r);
    }
    void add(const Area& a) {
        low = glm::min(low, a.low);
        high = glm::max(high, a.high);
    }
    Area grown(float r) const { return empty() ? *this : Area{low - r, high + r}; }
    bool meets(glm::vec2 a, glm::vec2 b) const { return a.x <= high.x && a.y <= high.y && b.x >= low.x && b.y >= low.y; }
    bool holds(glm::vec2 p) const { return meets(p, p); }
};

// A streamed mesh that can be built again while the old one still shows (map editor). It keeps two places in the
// stream and swaps them.
struct Renewed {
    MeshStream::Id shown = 0, next = 0;
    std::uint32_t wanted = 0, built = 0, asked = 0; // versions of the map
    // True when another mesh is shown from now on and its instances have to be replaced.
    template <class Add> bool renew(MeshStream& stream, float priority, std::uint32_t version, Add&& add) {
        // A tile that was out of sight for some strokes is built from a map newer than the one it asked for.
        if (built >= wanted || stream.meshes(shown).empty()) return false;
        if (!next) next = add();
        const bool ready = !stream.meshes(next).empty();
        if (!asked) {
            if (ready) return false; // the one before last is still on its way out
            asked = version;         // a job that starts from now on reads this version or a later one
        }
        if (!ready) {
            stream.request(next, priority);
            return false;
        }
        std::swap(shown, next);
        built = std::exchange(asked, 0u);
        return true;
    }
};

struct View {
    glm::vec3 eye{0};
    float pixelScale = 900; // pixels of a metre at a metre
    glm::vec3 towardSun{0, 1, 0};
    float level = 0; // the water at rest
    float models = 1;               // the reach of the models of plants over their usual one, 0 pictures only
    quench::SimulationView sight{}; // what the frame shows. Everything counts as seen by default
    bool night = false;             // the lamps on the shore burn
};
struct Lamplight; // PortNight.h

class GreatBay {
public:
    GreatBay(quench::render::Scene& scene, quench::JobSystem& jobs, std::shared_ptr<const Survey> survey);
    ~GreatBay();
    GreatBay(const GreatBay&) = delete;
    GreatBay& operator=(const GreatBay&) = delete;

    quench::Result<void> init(quench::render::SurfaceId ground, TextureId patterns, const View& view);
    void update(const View& view);
    // What the lamps of a port throw on the land and the plants around it. Each place adds its own.
    void lamplight(const Lamplight& land);
    // Map editor: the survey has changed inside this area. done: the end of a stroke, which also moves the mountains'
    // shadow.
    void refresh(std::shared_ptr<const Survey> survey, const Area& area, bool done);

    const Survey& survey() const { return *m_survey; }
    bool settled() const { return m_waiting == 0 && !m_shadeJob; }
    int renewing() const { return m_renewing; } // tiles on the screen that wait for a newer mesh
    TextureId growth() const { return m_growth; } // trees, shrubs, lamplight, the share of the sun past the mountains
    int tiles() const { return int(m_live.size()); }

private:
    // Tiles of 64 x 64 cells. The survey's square holds five by five of the largest.
    static constexpr int levels = 6, roots = 5, cells = 64;
    static constexpr float rootSide = 2048;
    struct Tile {
        Renewed mesh;
        std::shared_ptr<std::atomic<float>> skirt; // of the wall at its rim, for the job that builds it (m)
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
    Tile measured(int x, int z) const;                // of the finest level, from the survey's samples
    Tile measured(int level, int x, int z) const;     // of a coarser one, from the next finer level
    void measure();
    void place(Place at, const View& view);
    bool visit(Place at, const View& view, float need);
    void show(Place at, const View& view);
    void shade(const View& view);

    quench::render::Scene& m_scene;
    quench::JobSystem& m_jobs;
    std::shared_ptr<const Survey> m_survey;
    std::shared_ptr<Latest<Survey>> m_latest; // the same one, for jobs
    std::array<std::vector<Tile>, levels> m_tiles;
    std::optional<MeshStream> m_stream;
    MaterialId m_ground{};
    TextureId m_shape{}, m_soil{}, m_growth{};
    std::vector<Place> m_drawn, m_live;
    std::uint32_t m_frame = 0;
    int m_waiting = 0;
    // Map editor: the version of the survey and what the textures hold.
    std::uint32_t m_version = 0;
    int m_renewing = 0;
    std::vector<glm::u8vec4> m_shapes, m_soils, m_growths;
    // The mountains' shadow over the island, by the sun's direction.
    struct Shade {
        std::vector<glm::u8vec4> growth;
    };
    std::shared_ptr<Shade> m_shadeResult;
    std::optional<quench::Job> m_shadeJob;
    glm::vec3 m_shadeSun{0};
    bool m_shadeNight = false;
    std::vector<std::pair<std::uint32_t, std::uint8_t>> m_lamplight; // texels of the map of the plants
};

} // namespace demo::bay
