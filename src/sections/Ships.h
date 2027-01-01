#pragma once

// The large ships of Great Bay: those at anchor off the yard and those at the berths of the port. A ship is a vessel. She has a place, a
// heading, a speed and a state, and her pose of this frame is worked out from these once. Whatever belongs to her asks for that pose: her
// models, her lenses and their glare, the few real lights, the solids, the walls that throw a horn back, the radar, the chart and her
// lines. So a ship that lies fast today sails as soon as somebody gives her a speed (set ship_speed in a scenario).
//
// What she consists of comes from ships.txt (ShipPlan.h). Each part picks one of four levels by its size on the screen, and from afar one
// model can stand for the whole ship. What has not moved by a visible amount is not written again.
#include "HornField.h"
#include "ShipMotion.h"
#include "ShipPlan.h"
#include "Site.h"

#include <quench/render/SceneAssets.h>

#include <glm/glm.hpp>

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace demo::bay {

class Ships {
public:
    using State = shiplamps::State;
    using Sea = std::function<float(glm::vec2)>; // height of the sea over its mean level, the one that the boats have

    // Off the approach to the yard, north of it. The chart of the menu keeps clear of them before a ship is loaded.
    struct Anchorage {
        std::string_view ship;
        glm::vec2 at;
        float yaw;   // radians, the bow to -Z at zero
        float swing; // metres from her middle to her ends
    };
    static constexpr std::array roadstead{Anchorage{"ro-ro-channel", {-1850, -2946}, glm::radians(-150.f), 34.5f},
                                          Anchorage{"bay-sunreach", {-1818, -2840}, glm::radians(-164.f), 12.6f}};

    struct View {
        glm::vec3 eye, target;
        float level;      // the water at rest
        float pixelScale; // pixels of a metre at a metre
        bool night;
        float dt;         // 0 while the game waits
        bool cut = false; // the eye has jumped
        int lampSlots = 35;
        bool mapped = false; // a place on shore uses the shadow maps of the lamps
    };

    // One part of her at one place, with everything that changes its level together with it.
    struct Member {
        struct Cut {
            std::string model;
            quench::render::ModelInstanceId shown{}, next{};
        };
        std::vector<Cut> cuts;
        glm::mat4 local{1};
        glm::vec3 middle{0}, half{0}; // of its box, in the frame of the ship
        std::array<float, 3> levels{};
        int joint = -1, number = 0, lod = -1, loading = -1;
        std::uint8_t when = 7;
    };
    struct Ship {
        const ShipPlan::Ship* row = nullptr;
        const ShipPlan::Hull* hull = nullptr;
        State state = State::Port;
        bool present = true;
        std::string berth; // or none
        glm::vec2 at{0};
        float yaw = 0, speed = 0, turning = 0; // ahead in m/s, rad/s to port
        ShipMotion motion;
        glm::mat4 pose{1};
        float away = 1e9f;       // metres from the eye to the box around her
        std::uint32_t burning = 0; // circuits (ShipLamps.h)
        bool afar = false;       // one model stands for her

        const std::string& id() const { return row->id; }
        const std::string& name() const { return row->name; }
        glm::vec2 ahead() const { return {-std::sin(yaw), -std::cos(yaw)}; }
        glm::vec3 world(glm::vec3 p) const { return glm::vec3(pose * glm::vec4(p, 1)); }
        int lod() const { return members.empty() ? -1 : members.front().lod; }

        std::vector<Member> members;
        Member whole; // the far model
        std::vector<float> turned;     // of her joints
        std::vector<glm::mat4> joints; // in her frame
        struct Card {
            quench::render::InstanceId instance{};
            int joint;
            std::uint32_t circuits;
        };
        std::vector<Card> cards;
        std::vector<std::int8_t> slots; // of the real lights, for each lamp
        glm::mat4 drawn{0};             // the pose that her models have
        float owed = 0;
        bool afloat = false, shining = false, lit = false;
        std::uint32_t body = ~0u; // in the physics world
    };

    quench::Result<void> load(quench::render::Scene& scene, quench::render::SceneAssets& assets, quench::render::SurfaceId surface);
    // True if the model belongs to a ship.
    bool finish(std::string_view path, quench::render::MaterialDesc& material) const;

    std::span<Ship> all() { return m_ships; }
    std::span<const Ship> all() const { return m_ships; }
    Ship* find(std::string_view id);
    const Ship* find(std::string_view id) const { return const_cast<Ships*>(this)->find(id); }
    // Ships that somebody can see or meet.
    template <class F> void each(F&& f) const {
        for (const auto& s : m_ships)
            if (s.present) f(s);
    }

    void show(quench::render::SceneAssets& assets, Ship& ship, bool present);
    // Another state at the same place: what she shows then, where her cranes and ramps rest, which lamps burn.
    void enter(quench::render::SceneAssets& assets, Ship& ship, State state);

    void update(quench::render::SceneAssets& assets, const View& view, const Sea& sea);
    // The lamps that light something near the eye. After update(), with the slots that nearer places have left.
    void light(quench::render::Scene& scene, const View& view);
    bool settled() const { return waiting == 0; }

    // ---- contact
    void follow(quench::PhysicsWorld& world, glm::vec2 boat, float dt); // solids for the boat that is near
    void leave(quench::PhysicsWorld& world);                            // takes them out again
    void fenders(quench::PhysicsWorld& world, const JPH::BodyID& boat, Site::Hull hull, float mass);
    bool hits(glm::vec3 point) const; // heights over the water at rest
    // How much of the way from `from` to `to` is free of ships, 0..1.
    float free(glm::vec3 from, glm::vec3 to) const;
    void walls(std::vector<hornfield::Wall>& out) const; // both sides of each ship

    // For the scenarios. ships_<what>, ship_<id>_<what>, and the traffic_<what> of the two off the yard.
    std::optional<double> value(std::string_view name) const;
    // What the last frame did.
    int waiting = 0, written = 0, lamps = 0;
    float closest = 1.f; // least clearance within the last metre since taking the helm

private:
    struct Light {
        quench::render::LightId id{};
        quench::render::LightDesc desc{.intensity = 0.f};
        bool used = false;
    };
    struct Family { // what sisters share beside the plan
        std::vector<Ship::Card> cards;
        std::vector<quench::render::MeshId> meshes;
        quench::assets::AssetRef<quench::render::TextureAsset> field;
    };
    ShipPlan m_plan;
    std::vector<Family> m_families; // by hull
    std::map<std::string, std::size_t, std::less<>> m_hullOf; // by model
    std::vector<Ship> m_ships;
    std::vector<Light> m_lights;
    quench::render::SurfaceId m_surface{};
    quench::render::MaterialId m_glow{};
    int m_startsLeft = 0;
    float m_level = 0;
    std::vector<float> m_weights;

    quench::Result<void> glare(quench::render::Scene& scene, std::size_t hull);
    void move(Ship& ship, const View& view, const Sea& sea);
    bool pick(quench::render::SceneAssets& assets, const Ship& ship, Member& member, float distance, bool visible);
    void drop(quench::render::SceneAssets& assets, Member& member);
    bool turn(Ship& ship, float dt);
    void stream(quench::render::SceneAssets& assets, Ship& ship, const View& view, bool switched, bool turned);
    std::vector<Site::Block> blocks(const Ship& ship) const;
};
} // namespace demo::bay
