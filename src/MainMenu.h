#pragma once

#include "DemoGame.h"
#include "Slices.h"

#include <quench/app/App.h>
#include <quench/gpu/Resources.h>
#include <quench/ui/Canvas.h>

#include <array>
#include <optional>
#include <string>

namespace demo {

// The first thing a player sees: a white page with the game's name, Start and Quit, and a field of cards, some with
// thin lines that move slowly. After Start its row fills up while the game is made in slices behind the page. Then the
// page turns over in squares and shows the game. Scripted runs and captures go straight to the game, unless --menu asks
// for the page.
class MainMenu final : public quench::app::Game {
public:
    MainMenu(DemoFlags flags, bool always) : m_game(std::move(flags)), m_always(always) {}

    quench::Result<void> init(quench::app::App& app) override;
    void fixedStep(quench::app::App& app, double dt) override;
    void update(quench::app::App& app, double frameDt) override;
    void ui(quench::app::App& app) override;
    void render(quench::app::App& app, quench::app::Frame& frame) override;
    void shutdown(quench::app::App& app) override;
    std::optional<double> scenarioValue(std::string_view name) const override;
    std::optional<glm::vec2> scenarioPoint(std::string_view name) const override;
    quench::app::ScenarioExec scenarioCommand(quench::app::App& app,
                                              const quench::app::ScenarioCommand& command) override;
    std::string perfDetails(quench::app::App& app) override;

private:
    enum Button { Start, Quit, Count };
    // Quit leaves, the game loads, the progress goes, the squares turn, the game plays.
    enum class State { Page, Leave, Load, Settle, Turn, Game };

    quench::Result<void> makePage(quench::gpu::Device& device, quench::gpu::TextureFormat format);
    void go(State state);
    void layout(const quench::app::App& app);
    void choose(quench::app::App& app);
    void load(quench::app::App& app); // the work in slices
    void renderBehind(quench::app::App& app, quench::gpu::CommandBuffer& commands);
    float entered(double delay) const; // 0 to 1 while the page opens
    quench::ui::Rect row(int i) const; // where Start and Quit are now
    float leaving() const;             // 0 to 1 after Start: its row turns into the progress, Quit goes
    float staying() const;             // 1 to 0 once the game is loaded: the name, the cards and the progress go
    int buttons() const { return m_canQuit ? Count : Quit; }
    bool live() const { return m_state >= State::Settle; } // the game runs

    DemoGame m_game;
    bool m_always = false;
    bool m_canQuit = true; // a phone's app is left with the system's gesture
    bool m_made = false;   // the game's init has returned
    State m_state = State::Page;
    double m_time = 0;  // since the page opened
    double m_since = 0; // since the state began
    std::string m_error;

    float m_target = 0, m_shown = 0; // progress, 0..1
    double m_longest = 0;            // the longest slice, seconds
    int m_hidden = 0;                // frames of the game nobody saw
    quench::gpu::GraphicsPipeline m_pipeline;
    quench::gpu::TextureFormat m_format{};
    quench::gpu::Sampler m_sampler;
    quench::gpu::Texture m_blank, m_behind; // the game's picture while the squares turn
    glm::uvec2 m_pixels{0};

    quench::ui::FontId m_font = 0;
    float m_unit = 1.f, m_rowUnit = 1.f; // window points per design point, of the page and of Start and Quit
    float m_waveUnit = 1.f;              // and of the squares, which grow with the window
    glm::vec2 m_window{0};
    bool m_tall = false;
    quench::ui::Rect m_logo;
    float m_pace = 0; // of the numbers, a second
    std::array<quench::ui::Rect, Count> m_buttons{};
    std::array<quench::ui::Rect, 14> m_cards{};
    quench::ui::Rect m_field; // of the cards
    std::array<float, Count> m_lit{};
    int m_focus = Start;
    int m_held = -1; // the button a press began on
    Slices m_slices; // last: it may still use the rest when it stops
};

} // namespace demo
