#pragma once

#include "DemoGame.h"
#include "Slices.h"

#include <quench/app/App.h>
#include <quench/gpu/Resources.h>
#include <quench/ui/Canvas.h>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace demo {

// The first thing a player sees: a white page with cards like those of the development journal. Start is one of them,
// Settings, which opens the graphics options on a second page, and Quit. After Start the page is empty but for a mint
// pill that fills while the game is made in slices behind it. Then the white turns over in squares and shows the game.
// Scripted runs and captures go straight to the game, unless --menu asks for the page.
class MainMenu final : public quench::app::Game {
public:
    MainMenu(DemoFlags flags, bool always);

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
    enum Card { Start, Settings, Quit, Cards };
    // The page goes, the game loads behind the pill, the pill goes, the squares turn, the game plays.
    enum class State { Page, Leave, Load, Settle, Turn, Game };
    static constexpr int kOptions = 12, kParts = 6;
    // A card of the settings page and what can be pressed on it: a part for each value, or one back and one on.
    struct Option {
        quench::ui::Rect card;
        std::array<quench::ui::Rect, kParts> parts{};
        int count = 0;
        bool steps = false;
        float from = 0, to = 0; // the dark part under the chosen value, on its way from the last one
        float lit = 0;
    };
    // Sizes in window points. They follow the window as the journal's do.
    struct Sizes {
        float pad = 0, gap = 0, round = 0, inset = 0, title = 0, text = 0, small = 0, lift = 0;
    };

    quench::Result<void> makePage(quench::gpu::Device& device, quench::gpu::TextureFormat format);
    void go(State state);
    void layout(const quench::app::App& app);
    void choose(quench::app::App& app);
    void act(quench::app::App& app, int item, int part, int way);
    void show(bool settings);
    void load(quench::app::App& app); // the work in slices
    void renderBehind(quench::app::App& app, quench::gpu::CommandBuffer& commands);

    int items() const;                                     // cards on the page in front, on the settings page also Back
    quench::ui::Rect item(int i) const;                    // where they can be pressed
    int beside(int from, glm::ivec2 way) const;            // the next one in a direction, -1: none
    quench::ui::Rect card(int i) const;                    // where a card of the first page is now
    float entered(int i) const;                            // 0 to 1 while the first page opens
    float leaving() const;                                 // 0 to 1 after Start
    float home() const;                                    // how much of the first page shows, 0..1
    float settings() const;                                // and of the settings page
    float loading() const;                                 // and of the pill
    bool live() const { return m_state >= State::Settle; } // the game runs

    quench::ui::TextStyle type(float size, const quench::ui::Color& color) const;
    void ring(quench::ui::Canvas& canvas, const quench::ui::Rect& r, float round) const;
    void drawStart(quench::ui::Canvas& canvas) const;
    void drawSettings(quench::ui::Canvas& canvas) const;
    void drawQuit(quench::ui::Canvas& canvas) const;
    void drawOptions(quench::ui::Canvas& canvas);
    void drawOption(quench::ui::Canvas& canvas, int i);
    void drawPill(quench::ui::Canvas& canvas) const;

    bool m_isles = false; // Start opens the great bay. Before m_game, which takes the flags that say so
    DemoGame m_game;
    std::shared_ptr<class CruiserMenu> m_graphics; // the game's own graphics options
    bool m_always = false;
    bool m_canQuit = true; // a phone's app is left with the system's gesture
    bool m_made = false;   // the game's init has returned
    State m_state = State::Page;
    double m_time = 0;  // since the page opened
    double m_since = 0; // since the state began
    std::string m_error;

    float m_target = 0, m_shown = 0; // progress, 0..1
    double m_compiling = 0;          // seconds the pipelines took: long on a first start, nothing after it
    double m_longest = 0;            // the longest slice, seconds
    int m_hidden = 0;                // frames of the game nobody saw
    quench::gpu::GraphicsPipeline m_pipeline;
    quench::gpu::TextureFormat m_format{};
    quench::gpu::Sampler m_sampler;
    quench::gpu::Texture m_blank, m_behind; // the game's picture while the squares turn
    glm::uvec2 m_pixels{0};

    quench::ui::FontId m_font = 0;
    Sizes m_size;
    float m_waveUnit = 1.f; // of the squares, which grow with the window
    glm::vec2 m_window{0};
    bool m_rows = false; // an option's name and values in one line
    std::array<quench::ui::Rect, Cards> m_cards{};
    std::array<float, Cards> m_lit{};
    glm::vec2 m_chart{0}, m_radar{0};           // the chart's top right corner and the radar's middle
    float m_chartUnit = 1.f, m_radarUnit = 1.f; // window points per unit of their drawings
    quench::ui::Rect m_pill, m_back;
    float m_backLit = 0;
    std::array<Option, kOptions> m_options{};

    bool m_settings = false; // which page is in front
    float m_over = 0;        // 0: the first page, 1: the settings page
    bool m_changed = false;  // an option was chosen on it
    bool m_keys = false;     // the last to choose were keys or buttons, so the focus shows
    int m_focus = Start, m_option = 0;
    int m_hover = -1;             // under the mouse
    int m_held = -1, m_part = -1; // what a press began on
    float m_pace = 0;             // of the numbers, a second
    Slices m_slices;              // last: it may still use the rest when it stops
};

} // namespace demo
