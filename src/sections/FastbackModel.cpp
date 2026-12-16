#include "FastbackModel.h"
#include <glm/ext/matrix_transform.hpp>
namespace demo {
void FastbackModel::load(Assets& assets) {
    if (body) return;
    auto add = [&](const char* path) { return assets.addModel(assets.loadModel(path, 1.f), glm::mat4(1), false); };
    body = add("vehicles/GTBody.qmodel");
    brake = add("vehicles/GTBrake.qmodel");
    reverse = add("vehicles/GTReverse.qmodel");
    assets.setCastsShadows(brake, false);
    assets.setCastsShadows(reverse, false);
    for (auto& id : wheels) id = add("vehicles/GTWheel.qmodel");
    for (auto& id : calipers) id = add("vehicles/GTCaliper.qmodel");
}
void FastbackModel::unload(Assets& assets) {
    for (auto id : {body, brake, reverse}) assets.removeModel(id);
    for (auto id : wheels) assets.removeModel(id);
    for (auto id : calipers) assets.removeModel(id);
    *this = {};
}
bool FastbackModel::ready(const Assets& assets) const {
    for (auto id : {body, brake, reverse, wheels[0], calipers[0]})
        if (!assets.model(id).ready()) return false;
    return true;
}
void FastbackModel::place(Assets& assets, const Fastback::State& state, bool cut) {
    if (!ready(assets)) return;
    auto draw = [&](Id id, const glm::mat4& pose, bool visible = true) {
        assets.setTransform(id, pose, cut);
        assets.setVisible(id, visible);
    };
    draw(body, state.pose);
    draw(brake, state.pose, state.braking);
    draw(reverse, state.pose, state.gear < 0);
    for (int i = 0; i < 4; i++) {
        const auto& wheel = state.wheels[i];
        // The brake follows the upright through steering and travel, without wheel spin.
        glm::vec3 axis = wheel[0], forward = glm::normalize(glm::cross(axis, glm::vec3(state.pose[1])));
        glm::mat4 hub{wheel[0], glm::vec4(glm::cross(forward, axis), 0), glm::vec4(forward, 0), wheel[3]};
        const float side = i % 2 ? -1.f : 1.f;
        const glm::vec3 scale{side * (i < 2 ? .255f / .275f : 1.f), 1, side};
        draw(wheels[i], glm::scale(wheel, scale));
        draw(calipers[i], glm::scale(hub, scale));
    }
}
} // namespace demo
