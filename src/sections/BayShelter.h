#pragma once

// The lee of the great bay (Quench, docs/water.md, "Shelter"): how high the sea stands behind the land and the islands,
// in the harbours and at the piers. This file tells the solver about the coast. The ground is the one that boats sound,
// with what the sites have shaped. What a grid of depths cannot hold, such as a mole or a pier on piles, comes from the
// `barrier` rows of the plans (SitePlan.h). The surface for the hulls and the renderer read the same field.
#include "GreatBay.h"
#include "SitePlan.h"

#include <quench/core/Jobs.h>
#include <quench/water/Shelter.h>

#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace demo::bay {

class BayShelter {
public:
    // How much open water lies around a place: the mean over all ways of the distance to the next land or mole, as a share
    // of kReach, beyond which nothing counts. About .05 in a harbour, .4 on a shore of the bay, 1 on the open sea.
    class Room {
    public:
        explicit Room(const quench::water::ShelterDesc& coast);
        float at(glm::vec2 p) const;

    private:
        static constexpr int kAcross = 256, kWays = 32;
        static constexpr float kReach = 2000.f; // m
        std::vector<float> m_share;
        glm::vec2 m_corner{0};
        float m_cell = 1;
    };
    // After so many metres over water with this much room the sea stands again behind an obstacle.
    static float openFetch(float room);

    // The whole island in cells of 20 m, and a finer square over each place with a plan. Places past the last map of the
    // field have the coarse one.
    static quench::water::ShelterDesc describe(const Survey& survey, float level, std::span<const SitePlan> places);
    // Whether the field of one sea may stand for the other. The solver compares them to the last digit and would begin anew
    // with every touch of a slider.
    static bool alike(const quench::water::SeaState& a, const quench::water::SeaState& b);

    // The coast may have changed: at the start, and in the map editor after a stroke. Reads it in the background. The field
    // of the old coast stays until the new one is solved, then goes over to it. A stroke that plants a wood changes nothing.
    void survey(std::shared_ptr<const Survey> survey, float level, quench::JobSystem& jobs);
    // Every frame, before anything asks the surface. atOnce: settles whatever it starts, so that a scripted picture does
    // not depend on the workers.
    void update(const quench::water::Waves& waves, double seconds, quench::JobSystem& jobs, bool atOnce = false);
    // Returns with the finished field of exactly this sea, for a loading screen. Calls `meanwhile` while it waits.
    void settle(const quench::water::Waves& waves, quench::JobSystem& jobs, const std::function<void()>& meanwhile = {});

    // For Surface::setShelter and Scene::setWaterShelter, every frame after update().
    const quench::water::ShelterField& field() const { return m_shelter.field(); }
    // A new field is on its way or coming in.
    bool changing() const { return m_coast || m_shelter.changing(); }
    double lastWork() const { return m_shelter.lastWork(); } // ms, every thread's together
    int seas() const { return m_seas; } // that it has followed since the start
    void setPaint(int paint) { m_shelter.setPaint(paint); }

private:
    void take();
    void follow(const quench::water::Waves& waves);

    quench::Job m_read; // writes m_coast
    std::shared_ptr<quench::water::ShelterDesc> m_coast; // not yet the solver's
    quench::water::Shelter m_shelter;
    quench::water::Waves m_waves; // of the sea that the solver works with
    int m_seas = 0;
};

} // namespace demo::bay
