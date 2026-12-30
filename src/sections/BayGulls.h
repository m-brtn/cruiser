#pragma once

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
    gulls::Flock flock;
    gulls::Coast coast;
    bool nearYard = false;
    float elapsed = 0;
    int notesPlayed = 0;
};

} // namespace demo::bay
