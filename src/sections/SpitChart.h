#pragma once

#include <quench/app/App.h>
#include <quench/core/Jobs.h>
#include <quench/render/MeshBuilder.h>
#include <quench/ui/Canvas.h>

#include <memory>
#include <optional>

namespace demo {
struct OrbitCamera;

// A north-up sounding sheet. The sea floor and the habitat masks come from
// the very same cooked triangles as the scene. The grid stays in world metres.
class SpitChart {
public:
    bool open = false;
    void prepare(quench::JobSystem& jobs, quench::render::MeshData&& bed);
    std::optional<glm::vec2> update(quench::app::App& app, bool interactive);
    void draw(quench::app::App& app, quench::ui::FontId font, const OrbitCamera& camera) const;
    bool ready() const { return bool(texture); }
    std::optional<float> sounding(glm::vec2 world) const;

private:
    struct Survey;
    std::shared_ptr<Survey> data;
    quench::Job job;
    quench::gpu::Texture texture;
    glm::vec2 centre{}, origin{}, press{};
    float zoom = 1.f;
    bool held = false, moved = false;
};
} // namespace demo
