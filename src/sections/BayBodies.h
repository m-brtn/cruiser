#pragma once

#include "BayWoods.h"

#include <quench/physics/PhysicsWorld.h>

// What is solid among the plants of the great bay. Trunks, the roots of mangroves and stones by the water stop a boat.
// Crowns, trunks and stones stop an aircraft. Shrubs, grass and thin branches give way.
namespace demo::bay {

// One model at its own size, foot at y = 0. Measured from the meshes that Stands draws.
struct Solid {
    glm::vec2 stem{0}; // the middle of the trunk or of the roots, how far they reach around it
    float girth = 0;
    glm::vec3 crown{0};     // the middle of the leaves
    glm::vec2 spread{0};    // how far most of them reach: around, and up or down
    std::vector<glm::vec3> points; // a stone's surface
    std::vector<std::uint32_t> faces;
    static constexpr int cells = 28; // its height over a square, a side
    glm::vec2 low{0}, cell{1};
    std::vector<float> tops;

    void measureTree(std::span<const glm::vec3> wood, std::span<const glm::vec3> leaves, bool roots);
    void measureStone(std::vector<glm::vec3> surface, std::vector<std::uint32_t> triangles);
    float top(glm::vec2 p) const; // far below everything where there is none
};

class Bodies {
public:
    Bodies(std::shared_ptr<const Survey> survey, std::shared_ptr<const Flora> flora, std::vector<Solid> solids);

    // Keeps what is near a boat in its physics world. Bodies come and go one by one as it moves.
    void follow(quench::PhysicsWorld& world, glm::vec2 boat, float level);
    void clear(quench::PhysicsWorld& world);
    // The world is gone and took the bodies with it.
    void forget();
    int count() const { return int(m_bodies.size()); }
    std::span<const Solid> solids() const { return m_solids; } // as Flora::models

    // Whether an aircraft in this pose touches anything. Heights are over the water at rest. `ship` says whether a ship is at a point.
    bool strikes(const glm::mat4& aircraft, const class Yard& yard, const class Docks& docks, const std::function<bool(glm::vec3)>& ship) const;

private:
    std::shared_ptr<const Survey> m_survey;
    std::shared_ptr<const Flora> m_flora;
    std::vector<Solid> m_solids; // as Flora::models
    struct Body {
        std::uint32_t record; // of Flora::records
        JPH::BodyID id;
        glm::vec2 at;
        float reach;
    };
    void buildStacks();
    static void remove(quench::PhysicsWorld& world, JPH::BodyID id);
    std::vector<JPH::ShapeRefC> m_stacks; // of the models that are landmarks
    std::vector<Body> m_bodies;
    glm::vec2 m_around{1e9f};
};

} // namespace demo::bay
