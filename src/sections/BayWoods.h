#pragma once

#include "GreatBay.h"

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

// What grows on the island around the great bay. Saltwind decides where every plant stands
// (Library/greatbay_plants.cpp). Models of the catalogue stand near the eye, their pictures further away.
namespace demo::bay {

struct Flora {
    static constexpr const char* path = "strand/great-bay.plants";
    // The plants of the installed map that stand clear of all that is built. Null: this build leaves the island out.
    static std::shared_ptr<Flora> load(const Survey& survey);
    static std::shared_ptr<Flora> parse(std::span<const std::uint8_t> bytes, const char* name = path);
    std::vector<std::uint8_t> write() const; // as parse() reads it
    // Takes the plants off the summit stations and off the port. load() has done it.
    void clearSummits();
    void clear(const SiteGround& site);
    template <class Occupied> void clearWhere(const Occupied& occupied); // (point, reach)
    // Adds what the plans of the built places set there by hand, after the clearings.
    void add(const SiteGround& site);

    struct Model {
        std::string name;
        float centre = 0, half = 0; // of its picture: height over the foot and half its side
        float reach = 0, height = 0;
        float skirt = 0; // how far it leans with the slope under it: 1 a stone or a bush that lies on the ground
        bool rock() const { return name.starts_with("rock-"); }
        // Sea stacks stand with their waterline on the sea and not with their foot on the bed. They have no picture:
        // their models show at any distance.
        bool landmark() const { return name.starts_with("rock-stack"); }
        // A broadleaf tree or bush, whose crown is wide and flat in one place and narrow and tall in another.
        bool spreads() const {
            for (const char* kin : {"canopy-tree", "mahogany", "gumbo-limbo", "white-cedar", "sea-grape", "thorn-acacia", "tan-tan"})
                if (name.starts_with(kin)) return true;
            return false;
        }
        // A trunk with roots that run out over the ground. On a slope they follow it (BayStands.cpp).
        bool rooted() const {
            for (const char* kin : {"canopy-tree", "mahogany", "gumbo-limbo", "white-cedar", "kapok", "snag", "sea-grape-2", "thorn-acacia-1"})
                if (name.starts_with(kin)) return true;
            return false;
        }
        // How deep its foot stands in the ground (m).
        float sunk(float size) const { return rock() ? (name.starts_with("rock-boulder") ? .24f : .14f) * height * size : .04f; }
    };
    struct Record {
        std::uint16_t x, z;
        std::uint8_t model, size, yaw, shade;
    };
    struct Plant {
        glm::vec2 at;
        float size, yaw, shade; // yaw in radians, shade 0..1
        unsigned model;
        float wide, tall; // its size across and upward
        float foot = ground; // over the water at rest, of one that stands in a planter or on paving
        static constexpr float ground = -1e9f;
        bool raised() const { return foot > ground; }
        glm::vec3 scale() const { return {wide, tall, wide}; }
    };
    std::vector<Model> models;
    int squares = 0; // a side, of 64 m
    float west = 0, north = 0, side = 0, sizeUnit = 0;
    std::vector<std::uint32_t> first;
    std::vector<Record> records;

    float squareSide() const { return side / float(squares); }
    std::span<const Record> square(int x, int z) const {
        if (x < 0 || z < 0 || x >= squares || z >= squares) return {};
        const auto k = std::size_t(z) * std::size_t(squares) + std::size_t(x);
        return std::span(records).subspan(first[k], first[k + 1] - first[k]);
    }
    // Sea stacks and the stones that carry roosting gulls keep their
    // geometry in the distance. Neither needs a picture in the far woods.
    bool modelOnly(const Record& r) const { return models[r.model].landmark() || std::ranges::binary_search(kept, number(r)); }
    std::uint32_t number(const Record& r) const { return std::uint32_t(&r - records.data()); } // of one of `records`
    std::vector<std::uint32_t> kept; // stones with a perch (BayHabitat.h), in order
    std::vector<std::pair<std::uint32_t, float>> feet; // of those that do not stand on the ground of the survey, by number
    float foot(const Record& r) const {
        if (feet.empty()) return Plant::ground;
        const auto found = std::ranges::lower_bound(feet, number(r), {}, &std::pair<std::uint32_t, float>::first);
        return found != feet.end() && found->first == number(r) ? found->second : Plant::ground;
    }
    // What is too small to be seen from afar.
    bool small(const Record& r) const {
        const auto& m = models[r.model];
        return std::max(m.height, .8f * m.reach) * sizeUnit * float(r.size) < 3.3f;
    }
    // The width of a crown over that of its model. What it gains across it loses in height (baywood.hlsl has the same
    // rule): a wood of equal domes looks like a heap of peas from the air.
    static constexpr float narrowest = .88f, widest = 1.38f;
    float broad(const Record& r) const {
        if (!models[r.model].spreads()) return 1;
        std::uint32_t h = r.x * 73856093u ^ r.z * 19349663u;
        h = (h ^ h >> 13) * 0x5bd1e995u;
        return glm::mix(narrowest, widest, float((h ^ h >> 15) & 0xffffu) / 65535.f);
    }
    static float rise(float broad) { return 1.5f - .5f * broad; }
    Plant plant(const Record& r) const {
        const float size = sizeUnit * float(r.size), across = broad(r);
        return {{west + side * (float(r.x) + .5f) / 65536.f, north + side * (float(r.z) + .5f) / 65536.f},
                size, float(r.yaw) * (6.2831853f / 256.f), float(r.shade) / 255.f, r.model, size * across, size * rise(across), foot(r)};
    }
};

// The ground's normal under something that reaches so far (m).
inline glm::vec3 lie(const Survey& survey, glm::vec2 at, float reach) {
    const float e = glm::clamp(.8f * reach, 1.5f, 6.f);
    return glm::normalize(glm::vec3(survey.height(at - glm::vec2(e, 0)) - survey.height(at + glm::vec2(e, 0)), 2 * e,
                                    survey.height(at - glm::vec2(0, e)) - survey.height(at + glm::vec2(0, e))));
}

// How something sits on the ground: the normal it leans with, and how much deeper it stands (m). A stone leans no
// further than 29 degrees. On a steeper face it stands in the slope with its uphill side instead of being drawn out.
struct Seat {
    glm::vec3 normal;
    float deeper = 0;
};
inline Seat seat(const Survey& survey, glm::vec2 at, float reach, bool stone) {
    Seat s{lie(survey, at, reach)};
    constexpr float most = .55f;
    const float steep = glm::length(glm::vec2(s.normal.x, s.normal.z)) / std::max(.2f, s.normal.y);
    if (!stone || steep <= most) return s;
    s.deeper = .5f * reach * std::min(steep - most, 1.f);
    s.normal = glm::normalize(glm::vec3(s.normal.x * most / steep, s.normal.y, s.normal.z * most / steep));
    return s;
}

// Where a plant or a stone stands: its foot over the water at rest, and the slope that what lies on the ground shears
// with. A stem stays upright.
struct Stance {
    glm::vec3 foot;
    glm::vec2 slope{0};
    glm::mat4 pose(const Flora::Plant& plant) const {
        glm::mat4 lie(1);
        lie[0][1] = slope.x;
        lie[2][1] = slope.y;
        return glm::scale(glm::rotate(glm::translate(glm::mat4(1), foot) * lie, plant.yaw, glm::vec3(0, 1, 0)), plant.scale());
    }
};
inline Stance standing(const Survey& survey, const Flora::Model& model, const Flora::Plant& plant) {
    if (model.landmark()) return {{plant.at.x, 0, plant.at.y}};
    if (plant.raised()) return {{plant.at.x, plant.foot - model.sunk(plant.size), plant.at.y}};
    const auto [normal, deeper] = seat(survey, plant.at, model.reach * plant.size, model.rock());
    return {{plant.at.x, survey.ground(plant.at) - model.sunk(plant.size) - deeper, plant.at.y},
            -model.skirt / std::max(.35f, normal.y) * glm::vec2(normal.x, normal.z)};
}

// Some crowns are darker than others (baywood.hlsl has the same numbers).
inline float brightness(const Flora::Record& r) { return glm::mix(.66f, 1.27f, glm::fract(float(r.yaw) * .6180339f)); }
// A number of its own for each plant, 0..1, spread evenly and without regard to its hue and brightness (baywood.hlsl
// has the same numbers).
inline float lot(const Flora::Record& r) { return float((75u * r.yaw + 57u * r.shade) & 255u) / 255.f; }
// Cool to warm greens, and past .84 the bronze of a dry season (baywood.hlsl has the same numbers).
inline glm::vec3 crownTint(float shade) {
    return glm::mix(glm::mix(glm::vec3(.79f, .96f, 1.00f), glm::vec3(1.12f, 1.03f, .64f), glm::min(1.f, shade / .82f)),
                    glm::vec3(1.38f, 1.00f, .60f), glm::smoothstep(.84f, .92f, shade));
}

// Stones take the hue of the rock in the ground (bayRock): theirs is redder and turns lilac under a blue sky
// (baywood.hlsl has the same numbers).
constexpr glm::vec3 stoneTint{.89f, 1.04f, .97f};

// The unit of the distances at which a plant's model changes, by its size (m).
inline float modelRange(float half) { return glm::clamp(20.f * half, 28.f, 118.f); }
// Models end between these two, in modelRange(). Each plant has a place of its own there: were it the same for all, a
// line would run through the wood where the pictures begin. reach: View::models. baywood.hlsl has the same numbers.
inline float nearestEnd(float reach) { return std::max(std::min(reach, 1.f), .75f * reach); }
inline float farthestEnd(float reach) { return nearestEnd(reach) + .5f * reach; }
// Past four times the usual reach only trees go on. Bushes are a few pixels there, and most of the plants.
inline float reachOf(float range, float reach) {
    return glm::mix(std::min(reach, 4.f), reach, glm::smoothstep(60.f, 118.f, range));
}
inline float modelEnd(float half, float lot, float reach) {
    const float range = modelRange(half), own = reachOf(range, reach);
    return range * (nearestEnd(own) + .5f * own * lot);
}
// The share of the pixels that the model takes. Over the last fifth of its way the picture comes in.
inline float modelShare(float end, float distance) {
    return 1.f - glm::smoothstep(end - std::max(12.f, .2f * end), end, distance);
}

class Woods {
public:
    struct Maps {
        TextureId colour, facing, growth, patterns;
    };
    Woods(quench::render::Scene& scene, quench::JobSystem& jobs, std::shared_ptr<const Survey> survey,
          std::shared_ptr<const Flora> flora);
    ~Woods();
    Woods(const Woods&) = delete;
    Woods& operator=(const Woods&) = delete;

    quench::Result<void> init(quench::render::SurfaceId pictures, quench::render::SurfaceId shade, const Maps& maps);
    // tracedShadows: rays shade the ground, and only models stand in what they meet. shadowRange: of the maps (m).
    void update(const View& view, bool tracedShadows, float shadowRange);

    // Map editor: the ground or the plants have changed inside this area.
    void refresh(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, const Area& area);

    const Survey& survey() const { return *m_survey; }
    const Flora& flora() const { return *m_flora; }
    bool settled() const { return m_waiting == 0; }
    int drawn() const { return m_plants; } // pictures in cells in range

private:
    // Cells of four by four squares, with their trees and their shrubs apart.
    static constexpr int cells = 40;
    static constexpr float cellSide = 256;
    static constexpr float treeRange = 5400, shrubRange = 2100, shadeRange = 1700;
    struct Cell {
        Renewed mesh;
        InstanceId pictures{}, shade{};
        float low = 0, high = 0;
        int plants = 0;
    };
    void measure(int x, int z); // the plants and heights of both layers of a cell

    quench::render::Scene& m_scene;
    std::shared_ptr<const Survey> m_survey;
    std::shared_ptr<const Flora> m_flora;
    std::shared_ptr<Latest<Survey>> m_latestSurvey; // the same ones, for jobs
    std::shared_ptr<Latest<Flora>> m_latestFlora;
    std::uint32_t m_version = 0;
    std::array<std::vector<Cell>, 2> m_cells; // trees, shrubs
    std::optional<MeshStream> m_stream;
    MaterialId m_pictures{}, m_shade{};
    glm::vec4 m_reach{}; // InstanceDesc::custom of both kinds
    int m_waiting = 0, m_plants = 0;
};

} // namespace demo::bay
