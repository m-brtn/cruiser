#pragma once

#include <array>
#include <glm/glm.hpp>
#include <memory>
#include <vector>

namespace quench {
class JobSystem;
}
namespace demo {
// Metres, +Z forward and +X to the driver's left. The model origin is on the
// road directly under the midpoint of the two axles at design ride height.
class Fastback {
public:
    static constexpr float axle = 1.36f, tire = .355f;
    struct Box {
        glm::vec3 centre, half;
    };
    struct Road {
        std::vector<Box> blocks;
        std::vector<std::array<glm::vec3, 3>> surfaces;
    };
    struct Controls {
        float pedal = 0, steer = 0;
        bool handbrake = false;
    };
    struct State {
        glm::mat4 pose{1};
        std::array<glm::mat4, 4> wheels{};
        std::array<float, 4> travel{};
        float speed = 0, forward = 0, rpm = 0, steer = 0, slip = 0;
        int gear = 0, contacts = 0;
        bool braking = false;
    };
    Fastback(quench::JobSystem* jobs, const Road& road, glm::vec3 spawn);
    ~Fastback();
    void update(float seconds, Controls controls);
    const State& read() const { return state; }

private:
    struct Simulation;
    std::unique_ptr<Simulation> sim;
    State state;
    double remainder = 0;
};
} // namespace demo
