#pragma once

#include "BayHabitat.h"
#include "GullCoast.h"

#include <quench/render/SceneAssets.h>

#include <functional>
#include <memory>
#include <optional>

namespace quench::app {
class App;
}
namespace quench::audio {
class AudioSystem;
}

namespace demo::bay {

class Yard;
struct Survey;
struct View;

// The fixed-step flock survives changes of camera. Models, skeletons and
// recordings are only needed while a group is within range of the eye.
class BayGulls {
public:
    explicit BayGulls(std::uint32_t key);
    // The homes that were found on this map (BayHabitat.h).
    void settle(std::vector<Colony> found);
    std::span<const Colony> homes() const { return colonies; }
    // Where a scenario can look at a bird of the nearest home: its place there, which way is open and how high.
    std::optional<gulls::Site> example(gulls::Place kind, glm::vec2& home) const;
    ~BayGulls();
    void step(float dt, const Survey& survey, glm::vec2 boat,
              const std::function<gulls::Conditions(glm::vec2)>& sample);
    void update(quench::app::App& app, quench::render::Scene& scene, quench::render::SceneAssets& models,
                quench::assets::AssetManager& assets, const View& view, const Survey& survey, const Yard& yard,
                float enclosure, bool paused, const std::function<float(glm::vec2)>& wave);
    void silence(quench::audio::AudioSystem& mix);
    std::optional<double> value(std::string_view name) const;

private:
    struct Live;
    std::unique_ptr<Live> live;
    struct Visit {
        std::size_t colony;
        gulls::Flock flock;
    };
    // Homes are far apart. More than three are never within reach of one eye.
    static constexpr int visits = 3;
    std::array<std::optional<Visit>, visits> flocks;
    const Visit* nearest() const;
    std::vector<Colony> colonies;
    std::vector<glm::vec2> places; // of the colonies
    glm::vec3 eye{0};
    gulls::Coast coast;
    float elapsed = 0;
    int notesPlayed = 0;
};

} // namespace demo::bay
