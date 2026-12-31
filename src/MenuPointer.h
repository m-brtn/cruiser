#pragma once

#include <quench/app/App.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_touch.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace demo {

// The frame's cursor can already be past the button when the menu runs.
// Keep real left-button transitions in order. Touch has its own finger events.
class MenuPointer {
    using App = quench::app::App;

public:
    struct Edge {
        glm::vec2 position;
        bool down;
    };

    void record(const App& app, const SDL_Event& event) {
        const bool cancel = event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_MINIMIZED;
        if (!cancel) {
            if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN && event.type != SDL_EVENT_MOUSE_BUTTON_UP) return;
            if (event.button.button != SDL_BUTTON_LEFT || event.button.which == SDL_TOUCH_MOUSEID) return;
        }
        if (frame != app.frame() || cancel) {
            frame = app.frame();
            changes.clear();
            lostFocus = cancel;
        }
        if (!cancel) changes.push_back({{event.button.x, event.button.y}, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN});
    }

    bool cancelled(const App& app) const { return frame == app.frame() && lostFocus; }
    std::span<const Edge> edges(const App& app) const {
        if (frame != app.frame()) return {};
        return changes;
    }
    std::optional<glm::vec2> press(const App& app) const {
        for (const auto& edge : edges(app))
            if (edge.down) return edge.position;
        return {};
    }

private:
    std::uint64_t frame = 0;
    bool lostFocus = false;
    std::vector<Edge> changes;
};

} // namespace demo
