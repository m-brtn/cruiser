#pragma once

#include "BoatShow.h"
#include "DemoGame.h"
#include "MenuChart.h"
#include "MenuGlass.h"
#include "MenuMotion.h"
#include "Slices.h"
#include "sections/DepartureWeather.h"

#include <quench/app/App.h>
#include <quench/audio/AudioSystem.h>
#include <quench/gpu/Resources.h>
#include <quench/ui/Canvas.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace demo {

// Select a craft in the live studio and a departure point before building the level.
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
    enum Card { Start, SelectBoat, SelectScene, Settings, Quit, Cards };
    enum Section { Graphics, Controls, Hdr, Back, Sections };
    enum HdrItem { Output, Highlights, HdrCount };
    enum Control { MapPan, MapZoom, InvertWheel, HoverAudio, ControlCount };
    enum class Page { Home, Boats, Scenes, Customize, Conditions };
    enum WeatherItem { TimeRow = DepartureWeather::Count, SkyRow, SeaRow, WeatherItems };
    // The page goes, the game loads behind the pill, the pill goes, the squares turn, the game plays.
    enum class State { Page, Leave, Load, Settle, Turn, Game };
    static constexpr int kOptions = 12, kParts = 6;
    // A card of the settings page and what can be pressed on it: a part for each value, or one back and one on.
    struct Option {
        quench::ui::Rect card;
        std::array<quench::ui::Rect, kParts> parts{};
        std::array<float, kParts> hover{};
        int count = 0;
        bool steps = false;
        float from = 0, to = 0; // the highlight under the chosen value, on its way from the last one
        float lit = 0;
    };
    // Sizes in window points. They follow the window as the journal's do.
    struct Sizes {
        float gap = 0, round = 0, text = 0;
    };

    quench::Result<void> makePage(quench::gpu::Device& device, quench::gpu::TextureFormat format);
    void go(State state);
    void layout(const quench::app::App& app);
    void layoutPhone(quench::ui::Rect safe);
    glm::vec2 studioView() const;
    void choose(quench::app::App& app);
    void act(quench::app::App& app, int item, int part, int way);
    void show(bool settings);
    void load(quench::app::App& app); // the work in slices
    void warmFrame(quench::app::App& app);
    bool prepareBehind(quench::app::App& app, glm::uvec2 size);
    void blendBackdrop(quench::app::Frame& frame, bool waiting);
    void renderPage(quench::app::Frame& frame);
    void renderBehind(quench::app::App& app, quench::gpu::CommandBuffer& commands);

    int optionCount() const;
    int navItems() const;
    static constexpr int kCustomizeRow = SelectScene;
    static constexpr int kBackRow = SelectBoat;
    // Keep the home indices stable. Pickers have no Start row, including for hit testing and Tab.
    int firstItem() const { return m_page == Page::Home ? Start : kBackRow; }
    int pageItems() const;                                 // still drawn while the graphics page fades in
    int items() const;                                     // cards on the page in front, on the settings page also Back
    quench::ui::Rect item(int i) const;                    // where they can be pressed
    int beside(int from, glm::ivec2 way) const;            // the next one in a direction, -1: none
    float leaving() const;                                 // 0 to 1 after Start
    float home() const;                                    // how much of the first page shows, 0..1
    float settings() const;                                // and of the settings page
    float pillScale() const;                               // centre scale during the loading transition
    float loading() const;                                 // and of the pill
    bool live() const { return m_state >= State::Settle; } // the game runs

    quench::ui::TextStyle type(float size, const quench::ui::Color& color) const;
    void drawTitle(quench::ui::Canvas& canvas, glm::vec2 top, std::string_view text) const;
    void drawBack(quench::ui::Canvas& canvas, const quench::ui::Rect& button) const;
    void drawMenu(quench::ui::Canvas& canvas);
    void layoutConditions(quench::ui::Rect area);
    void drawConditions(quench::ui::Canvas& canvas);
    void swatchFrame(quench::ui::Canvas& canvas, quench::ui::Rect tile, float radius, bool chosen, float lit) const;
    void scrub(float x);
    void drawOptions(quench::ui::Canvas& canvas, const quench::app::App& app);
    void drawHdr(quench::ui::Canvas& canvas, const quench::app::App& app);
    void drawOption(quench::ui::Canvas& canvas, int i);
    void drawChoice(quench::ui::Canvas& canvas, Option& option, std::string_view label, std::string_view current,
                    std::span<const std::string_view> values, int selected, const char* off, float slider = -1.f);
    void drawPill(quench::ui::Canvas& canvas) const;

    bool m_isles = true;
    DemoFlags m_flags;
    std::optional<DemoGame> m_game;
    std::unique_ptr<BoatShow> m_show;
    MenuChart m_chart;
    bool showingStudio() const;
    bool poolBackdrop() const { return m_page == Page::Home || m_page == Page::Conditions; }
    bool showingChart() const;
    bool onMap() const { return m_page == Page::Scenes || m_page == Page::Conditions; }
    bool canCustomize() const { return m_page == Page::Boats || m_page == Page::Scenes; }
    Page m_page = Page::Home;
    int m_boat = 0, m_scene = 0, m_preview = 0;
    float m_unit = 1, m_titleSize = 0;
    static constexpr int kCells = std::max(livery::capacity, int(WeatherItems));
    MenuSpring m_press[Cards], m_arrowPress[kCells];
    std::array<float, Cards> m_cardLit{1};
    quench::audio::SoundHandle m_mouseCue{};
    float m_mouseCooldown = 0;
    glm::vec2 m_title{};
    glm::vec2 m_browseView{}, m_paintView{}; // vertical bounds in window points
    quench::ui::Rect m_paintHeading{};
    quench::ui::Rect m_specs{};
    float m_arrowLit[kCells]{};
    MenuGlass m_glass;
    std::shared_ptr<class CruiserMenu> m_graphics; // the game's own graphics options
    bool m_always = false;
    bool m_canQuit = true; // a phone's app is left with the system's gesture
    bool m_made = false;   // the game's init has returned
    State m_state = State::Page;
    double m_since = 0; // since the state began
    std::string m_error;

    float m_target = 0, m_shown = 0; // progress, 0..1
    double m_compiling = 0;          // seconds the pipelines took: long on a first start, nothing after it
    double m_longest = 0;            // the longest slice, seconds
    int m_hidden = 0;                // frames of the game nobody saw
    std::chrono::steady_clock::time_point m_loadBegan;
    double m_warmSince = 0, m_mostPending = 1;
    int m_readyFrames = 0;
    quench::gpu::GraphicsPipeline m_pipeline, m_dissolve;
    quench::gpu::TextureFormat m_format{};
    quench::gpu::Sampler m_sampler;
    quench::gpu::Texture m_blank, m_makers, m_swatches, m_behind;
    quench::gpu::Texture m_previous;
    float m_crossing = 1;
    float m_drift = 1; // Chart direction, or zero for a stationary change of weather.
    glm::uvec2 m_pixels{0};

    quench::ui::FontId m_font = 0;
    Sizes m_size;
    float m_waveUnit = 1.f; // of the squares, which grow with the window
    glm::vec2 m_window{0};
    glm::vec2 m_sails{}; // focal point of the studio pass in fractions of the window
    bool m_rows = false; // an option's name and values in one line
    std::array<quench::ui::Rect, Cards> m_cards{};
    std::array<quench::ui::Rect, kCells> m_arrows{};
    std::array<Option, WeatherItems - TimeRow> m_weatherRows{};
    quench::ui::Rect m_track; // the time of day or the HDR highlights
    bool m_scrubbing = false;
    quench::ui::Rect m_pill;
    Section m_section = Graphics;
    HdrSettings m_hdr;
    quench::app::HdrMode m_hdrMode{};
    quench::ui::Rect m_samples;
    std::array<quench::ui::Rect, Sections> m_tabs{};
    std::array<float, Sections> m_tabLit{};
    glm::vec2 m_heading{};
    bool m_single = false;
    quench::ui::Rect m_list{};
    float m_scroll = 0, m_scrollMax = 0;
    float m_dragY = 0, m_dragScroll = 0;
    bool m_dragList = false;
    std::array<int, ControlCount> m_controls{1, 1, 0, 1};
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
