#include "MainMenu.h"
#include "ConditionsView.h"

#include "sections/CruiserMenu.h"

#include <demo_menu_shaders.h>

#include <quench/app/Input.h>
#include <quench/assets/Texture.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Jobs.h>
#include <quench/core/Log.h>
#include <quench/gpu/CommandBuffer.h>
#include <quench/gpu/Device.h>

#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace demo {

using namespace quench;
using app::App;
using ui::Canvas;
using ui::Color;
using ui::Rect;
using ui::rgb;
using Point = glm::vec2;

namespace {

constexpr auto kWhite = rgb(0xffffff), kGray = rgb(0xbbbbbb);
constexpr double kLeave = .45, kSettle = .35, kTurn = 1.65, kHud = .45;
constexpr float kLeastLoad = 1.6f; // seconds the numbers take at least
constexpr float kSquare = 80.f;    // design points
constexpr float kOver = .34f;      // seconds from one page to the other
constexpr float kCrossing = .46f;  // seconds to settle into the next studio view

struct PageUniforms {
    glm::vec4 screen, pill, seen, chart, turn, samples, calibration;
};

#if CRUISER_ISLES_ONLY
constexpr int sceneCount = 2;
#else
constexpr int sceneCount = 3;
#endif
constexpr float cardRadius = 12.f;

enum class Cue { Move, Select, Pop };
audio::SoundHandle cue(App& app, Cue sound, float volume = .5f) {
    constexpr const char* clips[]{"sounds/menu-buttons/Select-Positive-03-Low.wav",
                                  "sounds/menu-buttons/Select-Positive-03.wav",
                                  "sounds/menu-buttons/Close-14-Pop-01.wav"};
    return app.audio().play(clips[int(sound)], {.volume = volume});
}

float smooth(double t) {
    const float x = float(std::clamp(t, 0., 1.));
    return x * x * (3 - 2 * x);
}
Color faded(const Color& c, float alpha) { return {glm::vec3(c), c.a * alpha}; }

Color buttonTint(float lit) { return glm::mix(rgb(0x686868, .24f), rgb(0x888888, .32f), smooth(lit)); }

// Centre the capital H on every button so descenders and shadows never shift the baseline.
Point buttonText(Canvas& c, Point at, const ui::TextStyle& style, std::string_view label, float align = 0.f) {
    auto* baked = ui::font(style.font)->GetFontBaked(style.size);
    const auto* cap = baked->FindGlyph('H');
    const float top = at.y - .5f * (cap->Y0 + cap->Y1) * style.size / baked->Size;
    const float pixels = std::max(1.f, ImGui::GetIO().DisplayFramebufferScale.y);
    // Canvas rounds to whole points. Restore the remaining display pixels before the press transform.
    at.y = std::round(top);
    const float shift = std::round(top * pixels) / pixels - at.y;
    auto& vertices = c.list()->VtxBuffer;
    const int first = vertices.Size;
    const Point size = c.text(at, style, label, {align, 0});
    if (shift != 0)
        for (int i = first; i < vertices.Size; ++i) vertices[i].pos.y += shift;
    return size;
}

// ---- icons, `s` high and wide around `at`
void arrowIcon(Canvas& c, Point at, float s, const Color& ink, float way = 1.f) {
    const float w = .11f * s;
    c.line(at - Point(.40f * s * way, 0), at + Point(.38f * s * way, 0), ink, w);
    c.polyline(
        std::array{at + Point(.08f * way, -.32f) * s, at + Point(.40f * way, 0) * s, at + Point(.08f * way, .32f) * s},
        ink, w, false);
}

// Draw the departure symbols in the same 24-point square at every display scale.
void conditionIcon(Canvas& c, int preset, Point centre, float side, Color ink) {
    const float unit = side / 24.f, stroke = 1.8f * unit;
    const auto pt = [&](float x, float y) { return centre + unit * Point(x - 12, y - 12); };
    const auto line = [&](Point a, Point b) { c.line(a, b, ink, stroke); };
    const auto arc = [&](float x, float y, float radius, float start, float stop) {
        std::array<Point, 29> points;
        for (int i = 0; i < int(points.size()); ++i) {
            const float a = glm::radians(glm::mix(start, stop, i / 28.f));
            points[i] = pt(x, y) + radius * unit * Point(std::cos(a), std::sin(a));
        }
        c.polyline(points, ink, stroke, false);
    };
    switch (preset) {
    case DepartureWeather::Day:
        c.ring(centre, 5 * unit, ink, stroke);
        for (int i = 0; i < 8; ++i) {
            const float a = glm::radians(i * 45.f);
            const Point ray = unit * Point(std::cos(a), std::sin(a));
            line(centre + 7.7f * ray, centre + 11.f * ray);
        }
        break;
    case DepartureWeather::Dawn:
    case DepartureWeather::Sunset: {
        const float y = preset == DepartureWeather::Dawn ? 2 : 9;
        line(pt(12, 2), pt(12, 9));
        c.polyline(std::array{pt(8.5f, 5.5f), pt(12, y), pt(15.5f, 5.5f)}, ink, stroke, false);
        arc(12, 17, 5, 180, 360);
        line(pt(1, 17), pt(23, 17));
        line(pt(5, 21), pt(19, 21));
        line(pt(2, 10), pt(4.5f, 12.5f));
        line(pt(22, 10), pt(19.5f, 12.5f));
        break;
    }
    case DepartureWeather::Night:
        arc(12, 12, 9.5f, 12, 258);
        arc(18, 6, 8.8f, 66, 204);
        line(pt(18, 1.5f), pt(18, 8.5f));
        line(pt(14.5f, 5), pt(21.5f, 5));
        break;
    case DepartureWeather::Storm:
        arc(11, 9, 6.5f, 187, 348);
        arc(6, 12, 4.5f, 90, 254);
        arc(18, 12, 4.5f, -98, 90);
        line(pt(5.8f, 16.5f), pt(8, 16.5f));
        line(pt(16, 16.5f), pt(18.2f, 16.5f));
        c.polygon(std::array{pt(13, 10), pt(9, 17), pt(12, 17), pt(10.5f, 23.5f),
                             pt(16, 14), pt(13, 14), pt(15, 10)}, ink);
        break;
    }
}

// While the work in slices compiles a pipeline, a worker does it and frames go on. `compiled` hears how long it took.
void compileOnWorkers(gpu::Device& device, JobSystem* jobs, std::function<void(double)> compiled = {}) {
    if (!jobs || jobs->workerCount() == 0) return device.setCompileRunner({});
    device.setCompileRunner([jobs, compiled = std::move(compiled)](const std::function<void()>& compile) {
        const auto begun = std::chrono::steady_clock::now();
        const Job job = jobs->run("pipeline", compile, JobPriority::High);
        while (!job.done()) Slices::compiling();
        if (compiled) compiled(std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count());
    });
}

} // namespace

MainMenu::MainMenu(DemoFlags flags, bool always)
    : m_isles(flags.section != "water"), m_flags(std::move(flags)), m_always(always) {
    m_scene = m_isles ? 0 : 2;
    m_boat = 2; // The default departure is the Jet 190.
    for (int i = 0; i < int(std::size(showBoats)); ++i)
        if (m_flags.cruise == showBoats[i].route) m_boat = i;
}

Result<void> MainMenu::init(App& app) {
    // An automated run has nobody to press Start.
    const bool automated = app.deterministic() || std::ranges::any_of(app.arguments(), [](const std::string& a) {
                               return a.starts_with("--quit-after");
                           });
    if (automated && !m_always) {
        m_game.emplace(std::move(m_flags));
        if (Result<void> made = m_game->init(app); !made) return made;
        m_made = true;
        m_state = State::Game;
        m_since = kHud;
        return {};
    }
    if (app.window()) SDL_SetWindowTitle(app.window(), QUENCH_GAME_NAME);
    m_font = ui::addFont("cruiser", {"fonts/Manrope-Bold.ttf"});
    m_canQuit = !app.mobile();
    m_hdr.init(app);
    m_graphics = std::make_shared<CruiserMenu>();
    m_graphics->isles = m_graphics->woods = m_isles; // the great bay has the trees whose distance can be chosen
    m_graphics->init(app);
    app.audio().playMusic("sounds/still-current/Still-Current-Extended-Loop.wav", {.crossfade = .45f, .volume = .26f});

    gpu::Device& device = app.device();
    if (Result<void> made = makePage(device, app.swapchainFormat()); !made) return made;
    auto sampler =
        device.createSampler({.addressU = gpu::AddressMode::ClampToEdge, .addressV = gpu::AddressMode::ClampToEdge});
    if (!sampler) return Error{sampler.error()};
    m_sampler = std::move(*sampler);
    auto blank =
        device.createTexture({.format = gpu::TextureFormat::Rgba8Unorm, .width = 1, .height = 1, .name = "blank"});
    if (!blank) return Error{blank.error()};
    m_blank = std::move(*blank);
    const auto loadAtlas = [&](const char* path, gpu::Texture& atlas) -> Result<void> {
        auto file = fs::readAsset(path);
        if (!file) return Error{file.error()};
        auto prepared = assets::prepareTexture(*file, {});
        if (!prepared) return Error{prepared.error()};
        const auto& image = prepared->image;
        auto created = device.createTexture(
            {.width = image.width, .height = image.height, .mipLevels = image.mipLevels, .name = path});
        if (!created) return Error{created.error()};
        atlas = std::move(*created);
        for (unsigned i = 0; i < image.mipLevels; ++i)
            if (auto result = device.upload({.texture = atlas, .mipLevel = i}, std::as_bytes(image.level(i))); !result)
                return result;
        return {};
    };
    if (auto result = loadAtlas("menu/makers.ktx2", m_makers); !result) return result;
    if (!app.mobile()) {
        if (auto result = loadAtlas("menu/swatches.ktx2", m_swatches); !result) return result;
    }
    m_chart.prepare(app, sceneCount);
    m_show = std::make_unique<BoatShow>(app);
    // Keep input live while the studio pipelines compile on a cold launch.
    compileOnWorkers(app.device(), &app.jobs());
    m_slices.start([this, &app] {
        if (auto result = m_show->init(app); !result) {
            log::error("cruiser", "studio: {}", result.error());
            m_show.reset();
        }
    });
    layout(app);
    return {};
}

// The game's settings may turn HDR on while it loads, and the window may move to another display.
Result<void> MainMenu::makePage(gpu::Device& device, gpu::TextureFormat format) {
    const gpu::ColorTargetDesc target{.format = format};
    auto pipeline = device.createPipeline({.vertexShader = shaders::demo_menu.find("fullscreen_vs"),
                                           .fragmentShader = shaders::demo_menu.find("menu_fs"),
                                           .colorTargets = {&target, 1},
                                           .name = "main menu"});
    if (!pipeline) return Error{pipeline.error()};
    const gpu::ColorTargetDesc blend{.format = format, .blend = gpu::BlendState::alpha()};
    auto dissolve = device.createPipeline({.vertexShader = shaders::demo_menu.find("fullscreen_vs"),
                                           .fragmentShader = shaders::demo_menu.find("dissolve_fs"),
                                           .colorTargets = {&blend, 1},
                                           .name = "menu backdrop transition"});
    if (!dissolve) return Error{dissolve.error()};
    m_dissolve = std::move(*dissolve);
    m_pipeline = std::move(*pipeline);
    m_format = format;
    return {};
}

float MainMenu::leaving() const {
    return m_state == State::Page ? 0.f : m_state == State::Leave ? float(m_since / kLeave) : 1.f;
}
float MainMenu::home() const { return smooth(1 - 2 * m_over) * smooth(1 - 2 * leaving()); }
float MainMenu::settings() const { return smooth(2 * m_over - 1) * smooth(1 - 2 * leaving()); }
float MainMenu::pillScale() const {
    if (m_state < State::Settle) return 1.f;
    if (m_state > State::Settle) return 0.f;
    // Hold 100%, spring outward, then snap shut with a short black beat before the turn.
    const float t = float(std::clamp((m_since - .105) / .195, 0., 1.));
    return 1.f - t * t * (2.5f * t - 1.5f);
}
float MainMenu::loading() const { return smooth(2 * leaving() - 1) * smooth(pillScale() * 1.7f); }
void MainMenu::go(State state) {
    m_state = state;
    m_since = 0;
}

void MainMenu::layoutPhone(Rect safe) {
    const bool portrait = m_window.y > m_window.x;
    const float h = safe.size().y;
    const float gap = h < 620 ? 6.f : 9.f;
    const float height = h < 620 ? 44.f : 50.f;
    // Both rows of a picker follow the safe edges, even on a wide phone.
    float width = safe.size().x;
    if (m_page == Page::Home) width = std::min(width, 300.f);
    if (m_page == Page::Conditions)
        width = std::min(width, portrait ? 420.f : std::clamp(width * .58f, 334.f, 540.f));
    const float x = m_page == Page::Conditions ? safe.min.x : safe.center().x - .5f * width;
    if (m_page == Page::Home) {
        // Frame the point of interest above the first pair of controls.
        const float spare = h - 4 * height - 2 * gap;
        const float room = (portrait ? .62f : .82f) * spare;
        const float select = safe.min.y + room;
        m_sails = {safe.center().x, safe.min.y + .60f * room};
        m_sails /= m_window;
        m_cards[SelectBoat] = Rect::at({x, select}, {width, height});
        m_cards[SelectScene] = Rect::at({x, select + height + gap}, {width, height});
        m_cards[Start] = Rect::at({x, safe.max.y - 2 * height - gap}, {width, height});
        m_cards[Settings] = Rect::at({x, safe.max.y - height}, {width, height});
        return;
    }
    m_cards[kBackRow] = Rect::at(safe.min, Point(height));
    m_titleSize = portrait ? std::min(.09f * width, 34.f) : std::clamp(.07f * h, 22.f, 30.f);
    if (m_page == Page::Conditions) {
        m_title = {x, m_cards[kBackRow].max.y + (portrait ? 22.f : 12.f)};
        layoutConditions({m_title + Point(0, m_titleSize + gap), {x + width, safe.max.y}});
        return;
    }
    m_cards[kCustomizeRow] = Rect::at({safe.max.x - 112, safe.min.y}, {112, height});
    float row = safe.max.y - height;
    if (m_page == Page::Scenes) {
        // Keep scene names between the arrows, including on the narrowest phones.
        m_titleSize = portrait ? std::min(27.f, (width - 2 * height - 16) * .15f) : 22.f;
        m_title = {safe.center().x, row + .5f * (height - m_titleSize) - 10};
    } else {
        // Compute both camera frames on both pages. A tap can reverse the same
        // orbit at any point, and the phone can rotate while it is in flight.
        const float top = m_cards[kBackRow].max.y;
        m_title = {safe.min.x, top + (portrait ? 22.f : 12.f)};
        m_titleSize = portrait ? std::min(40.f, .105f * width) : std::clamp(.05f * width, 25.f, 32.f);
        const int n = livery::count(showBoats[m_boat].model);
        const float side = std::min(56.f, (width - gap * (n - 1)) / n);
        const Point paint(safe.min.x, safe.max.y - side - 34);
        if (portrait) {
            m_specs = Rect::at({x, safe.max.y - 54}, {width, 54});
            row = m_specs.min.y - gap - height;
        } else {
            m_specs = Rect::at({x + height + gap, row}, {width - 2 * (height + gap), height});
        }
        m_browseView = {portrait ? m_title.y + 2.5f * m_titleSize : top, row};
        m_paintView = {m_browseView.x, paint.y};
        m_paintHeading = Rect::around(paint + Point(60, 28), {340, 196});
        if (m_page == Page::Customize) {
            for (int i = 0; i < n; ++i)
                m_arrows[i] = Rect::at({paint.x + i * (side + gap), safe.max.y - side}, Point(side));
            return;
        }
    }
    m_arrows[0] = Rect::at({safe.min.x, row}, Point(height));
    m_arrows[1] = Rect::at({safe.max.x - height, row}, Point(height));
}

void MainMenu::layout(const App& app) {
    m_window = {float(app.windowWidth()), float(app.windowHeight())};
    const app::WindowRect safe = app.safeArea();
    const bool tall = m_window.y > m_window.x;
    m_waveUnit = std::max(.5f, std::min(m_window.y / (tall ? 780.f : 720.f), m_window.x / (tall ? 390.f : 1080.f)));
    // As in the journal's styles: at least so many points, a share of the window's width, at most so many. Only on a
    // large screen without scaling the last ones grow with it.
    const float large = std::max(1.f, std::min(m_window.x / 2200.f, m_window.y / 1240.f));
    const float percent = std::min(m_window.x, m_window.y * 16.f / 9.f) / 100.f;
    const auto size = [&](float least, float share, float most) {
        return std::clamp(share * percent, least, most * large);
    };
    m_size = {.gap = size(12, 1.42f, 26), .round = size(21, 1.86f, 32), .text = size(15, 1.15f, 20)};
    const float gap = m_size.gap;
    const float w = float(safe.width), h = float(safe.height);
    const Point corner(safe.x, safe.y);
    const float u = m_unit = std::min(
        {w / (tall ? 360.f : 760.f), h / (tall ? 640.f : 420.f), std::max(.85f, std::min(w / 1280.f, h / 720.f))});
    const float inset = tall ? 20 * u : std::min(h / 17, 36 * u);
    const float width = (tall ? 158 : 184) * u;
    const float height = std::max(40 * u, app.mobile() ? 44.f : 0.f);
    const float x = tall ? inset : std::min(w * .028f, 36 * u);
    const float rowGap = 10 * u;
    const float stride = height + rowGap;
    const int last = m_canQuit ? Quit : Settings;
    for (int i = 0; i <= last; ++i) {
        float y = i < Settings ? inset + stride * i : h - inset - height - stride * (last - i);
        if (i > Start && i < Settings) y += rowGap;
        m_cards[i] = Rect::at(corner + Point(x, y), Point(width, height));
    }
    // One heading scale for the entire menu. Only placement changes between pages.
    const float stage = tall ? x : x + width + 48 * u;
    m_titleSize = tall ? std::min(.096f * w, 46 * u) : std::clamp(.065f * (w - stage - x), 36 * u, 62 * u);
    m_single = app.mobile();
    if (m_single) {
        // The system safe area already excludes the notch and the home indicator.
        const Point pad = m_page == Page::Home ? Point(x, inset) : tall ? Point(12) : Point(8, 10);
        layoutPhone({corner + pad, corner + Point(w, h) - pad});
    } else if (m_page == Page::Home) {
        const float left = m_cards[SelectBoat].max.x + gap;
        m_sails = {.5f * (left + corner.x + w) / m_window.x, .48f};
    } else {
        m_cards[kBackRow] = Rect::at(corner + Point(x, inset), {width, height});
        if (canCustomize()) m_cards[kCustomizeRow] = Rect::at(corner + Point(x, inset + stride + rowGap), {width, height});
        m_title = corner + Point(stage, inset);
        if (tall) m_title.y = m_cards[canCustomize() ? kCustomizeRow : kBackRow].max.y + 16 * u;
        const float side = 46 * u;
        for (int i = 0; i < 2; ++i)
            m_arrows[i] = Rect::at(corner + Point(w - x - side - (i == 0 ? 118 * u : 0), inset), Point(side));
        const float bottom = corner.y + h - inset;
        if (m_page == Page::Conditions) {
            const float edge = std::min(corner.x + w - x, m_title.x + 41 * m_size.text);
            layoutConditions({m_title + Point(0, m_titleSize + gap), {edge, bottom}});
        } else if (m_page == Page::Customize) {
            const bool largeTiles = !app.mobile() && w >= 1100 && h >= 650 && !tall;
            const float tile = largeTiles ? 116 * u : std::max(height, 48 * u);
            for (int i = 0; i < livery::count(showBoats[m_boat].model); ++i)
                m_arrows[i] = Rect::at({m_title.x + i * (tile + 12 * u), bottom - tile}, Point(tile));
        }
        const Point end(corner.x + w - x, bottom);
        m_specs = {end - Point(224, 102) * u, end};
    }

    m_pill = Rect::around(.5f * m_window, {size(268, 22, 440), size(52, 4.6f, 88)});

    const int count = optionCount();
    const float between = tall || m_single ? 6 * u : gap;
    if (m_single) {
        const float side = m_cards[firstItem()].size().y;
        m_tabs[Back] = Rect::at(corner + Point(x, inset), Point(side));
        const float tab = (w - 2 * x - (Back - 1) * between) / float(Back);
        for (int i = 0; i < Back; ++i)
            m_tabs[i] = Rect::at(corner + Point(x + i * (tab + between), h - inset - side), {tab, side});
        if (m_page == Page::Home) m_titleSize = .56f * side;
        m_heading = {m_tabs[Back].max.x + 14, m_tabs[Back].center().y - .5f * m_titleSize};
        m_list = {{m_tabs[Back].min.x, m_tabs[Back].max.y + 2 * between},
                  {m_tabs[Hdr].max.x, m_tabs[Graphics].min.y - 2 * between}};
    } else {
        const float tabWidth = tall ? 114 * u : width;
        m_tabs[Back] = Rect::at(corner + Point(x, inset), {tabWidth, height});
        for (int i = 0; i < Back; ++i)
            m_tabs[i] = Rect::at(corner + Point(x, inset + rowGap + stride * (i + 1)), {tabWidth, height});
        m_heading = {tall ? m_tabs[0].max.x + 14 * u : corner.x + stage, corner.y + inset};
        m_list = {m_heading + Point(0, std::max(height, m_titleSize) + gap), corner + Point(w - x, h - inset)};
    }
    if (m_section == Hdr) {
        m_hdrMode = app.hdrMode();
        m_scroll = m_scrollMax = 0;
        m_rows = m_list.size().x >= 390;
        const float room = m_list.size().y - 2 * between;
        const float row = std::min(room * .25f, (m_rows ? 4.7f : 6.4f) * m_size.text);
        const float preview = std::min(room - 2 * row, 18.f * m_size.text);
        m_options[Output].card = Rect::at(m_list.min, {m_list.size().x, row});
        m_samples = Rect::at(m_list.min + Point(0, row + between), {m_list.size().x, preview});
        m_options[Highlights].card = Rect::at({m_list.min.x, m_samples.max.y + between}, {m_list.size().x, row});
        return;
    }
    const int columns = m_single ? 1 : tall ? (w < 640 ? 1 : 2) : m_section == Graphics ? 3 : 2;
    const int lines = (count + columns - 1) / columns;
    const float available = (m_list.size().y - between * (lines - 1)) / lines;
    const Point cell((m_list.size().x - between * (columns - 1)) / columns,
                     m_single ? std::clamp(available, 49.f, 68.f) : std::min(available, 8.f * m_size.text));
    m_rows = m_single || (cell.y < 5.6f * m_size.text && cell.x > 294);
    m_scrollMax = m_single ? std::max(0.f, lines * (cell.y + between) - between - m_list.size().y) : 0.f;
    m_scroll = std::clamp(m_scroll, 0.f, m_scrollMax);
    if (m_single && m_settings && m_keys && m_option < count) {
        const float y = m_option * (cell.y + between);
        m_scroll = std::clamp(m_scroll, y - std::max(0.f, m_list.size().y - cell.y), y);
    }
    for (int i = 0; i < count; ++i)
        m_options[std::size_t(i)].card = Rect::at(
            m_list.min + Point((i % columns) * (cell.x + between), (i / columns) * (cell.y + between) - m_scroll),
            cell);
}

bool MainMenu::showingStudio() const {
    if (m_page == Page::Scenes || leaving() >= .5f || !m_show) return false;
    return m_show->canRender() || (m_behind && m_show->displayedBoat() >= 0 && !m_show->failed());
}
glm::vec2 MainMenu::studioView() const {
    if (!m_single || !m_show || (m_page != Page::Boats && m_page != Page::Customize)) return {0, 1};
    return glm::mix(m_browseView, m_paintView, m_show->overview()) / m_window.y;
}
bool MainMenu::showingChart() const { return m_page == Page::Scenes && leaving() < .5f && m_chart.ready(m_preview); }

int MainMenu::optionCount() const {
    if (m_section == Hdr) return HdrCount;
    return m_section == Graphics ? m_graphics->optionCount() : ControlCount;
}
int MainMenu::items() const { return m_settings ? optionCount() + Sections : pageItems(); }

int MainMenu::pageItems() const {
    if (m_page == Page::Conditions) return navItems() + WeatherItems - int(m_graphics->weather.stormy());
    if (m_page == Page::Customize) return navItems() + livery::count(showBoats[m_boat].model);
    return navItems() + (m_page == Page::Home ? 0 : 2);
}

int MainMenu::navItems() const {
    if (canCustomize()) return kCustomizeRow + 1;
    if (m_page != Page::Home) return kBackRow + 1;
    return m_canQuit ? Cards : Quit;
}
Rect MainMenu::item(int i) const {
    if (!m_settings) return i < navItems() ? m_cards[i] : m_arrows[i - navItems()];
    return i >= optionCount() ? m_tabs[i - optionCount()] : m_options[std::size_t(i)].card;
}

int MainMenu::beside(int from, glm::ivec2 way) const {
    if (m_page == Page::Conditions && way.y) {
        const int chosen = navItems() + m_graphics->weather.preset;
        if (from == kBackRow) return way.y > 0 ? chosen : kBackRow;
        if (from < navItems() + TimeRow) return way.y < 0 ? kBackRow : navItems() + TimeRow;
        if (from == navItems() + TimeRow && way.y < 0) return chosen;
        return std::min(from + way.y, items() - 1);
    }
    if (m_page == Page::Customize && way.y > 0) return navItems() + m_graphics->paint[showBoats[m_boat].model];
    if (m_page != Page::Home && way.y) return canCustomize() && way.y > 0 ? kCustomizeRow : kBackRow;
    if (m_settings && m_single) {
        const int count = optionCount();
        if (from == count + Back) return way.y > 0 ? 0 : from;
        if (from >= count) return way.y < 0 ? count - 1 : std::clamp(from + way.x, count + Graphics, count + Back - 1);
        if (from == 0 && way.y < 0) return count + Back;
        if (from == count - 1 && way.y > 0) return count + m_section;
        return from + way.y;
    }
    const Rect here = item(from);
    if (m_settings && way.x < 0 && here.min.x == m_heading.x) return optionCount() + m_section;
    if (m_settings && way.x > 0 && from >= optionCount()) return 0;
    const Point to(way);
    int best = -1;
    float least = 1e9f;
    for (int i = firstItem(); i < items(); ++i) {
        const Rect r = item(i);
        const float ahead = glm::dot(way.x + way.y > 0 ? r.min - here.max : here.min - r.max, glm::abs(to));
        if (i == from || ahead < -1.f) continue;
        const Point off = glm::abs(r.center() - here.center()) * (1.f - glm::abs(to));
        if (const float far = ahead + 2.f * (off.x + off.y); far < least) {
            least = far;
            best = i;
        }
    }
    // Only the desktop cards follow enum order. On a phone, Up stops at Select Boat.
    if (best < 0 && way.y != 0 && !m_settings && !m_single) best = std::clamp(from + way.y, 0, items() - 1);
    return best;
}

void MainMenu::show(bool settings) {
    m_settings = settings;
    m_scrubbing = false;
    m_dragList = false;
    if (settings) {
        m_option = 0;
        m_scroll = 0;
    }
    m_hover = m_held = -1;
}

// `part`: what was pressed on an option's card (-1: the card itself). `way`: the keys go on or back.
void MainMenu::act(App& app, int i, int part, int way) {
    if (i < firstItem() || i >= items()) return;
    if (m_page == Page::Conditions && i >= navItems() + TimeRow && !way && part < 0) return;
    if (m_settings && i < optionCount()) {
        if (way == 0 && part < 0) return;
        if (m_section == Graphics && m_graphics->optionOff(i)) return;
    }
    // Choose the sound on the page receiving the press, before navigating away.
    cue(app, !m_settings && m_page == Page::Home ? Cue::Select : Cue::Pop);
    if (!m_settings) {
        m_held = -1;
        if (m_page != Page::Home && i >= navItems()) {
            const int cell = i - navItems();
            if (m_page != Page::Conditions || cell < TimeRow) m_arrowPress[cell].tap();
            if (m_page == Page::Conditions) {
                auto& weather = m_graphics->weather;
                const int step = way ? way : part == 0 ? -1 : 1;
                if (cell == TimeRow) weather.setMinute(weather.minute + 15 * step);
                else if (cell == SkyRow) weather.stepSky(step);
                else if (cell == SeaRow) weather.stepSea(step);
                else weather.choose(cell);
                return;
            }
            if (m_page == Page::Customize) {
                m_graphics->paint[showBoats[m_boat].model] = i - navItems();
                return;
            }
            const bool boats = m_page == Page::Boats;
            const int n = boats ? int(std::size(showBoats)) : sceneCount;
            int& current = boats ? m_boat : m_preview;
            current = (current + n + (i == navItems() ? -1 : 1)) % n;
            return;
        }
        m_hover = -1;
        if (m_page == Page::Scenes && i == kCustomizeRow) {
            m_page = Page::Conditions;
            m_focus = navItems() + m_graphics->weather.preset;
            return;
        }
        if (m_page == Page::Conditions && i == kBackRow) {
            m_page = Page::Scenes;
            m_focus = kCustomizeRow;
            return;
        }
        if ((m_page == Page::Boats && i == kCustomizeRow) || (m_page == Page::Customize && i == kBackRow)) {
            m_page = m_page == Page::Boats ? Page::Customize : Page::Boats;
            m_focus = m_page == Page::Customize ? kBackRow : kCustomizeRow;
            return;
        }
        if (m_page != Page::Home) {
            if (m_page == Page::Scenes) {
                m_graphics->departure = m_chart.departure(m_preview);
                m_scene = m_preview;
                m_isles = m_scene != 2;
                m_graphics->isles = m_isles;
                m_graphics->woods = m_scene == 0;
            }
            m_focus = m_page == Page::Scenes ? SelectScene : SelectBoat;
            m_page = Page::Home;
            return;
        }
        if (i == Quit) return app.quit(0);
        if (i == Settings) {
            if (!m_changed) m_graphics->init(app);
            return show(true);
        }
        if (i == SelectBoat) {
            m_page = Page::Boats;
            m_focus = kBackRow;
            return;
        }
        if (i == SelectScene) {
            m_chart.edit(m_scene, m_graphics->departure);
            m_page = Page::Scenes;
            m_preview = m_scene;
            m_focus = kBackRow;
            return;
        }
        // A direct click can skip several rows. Confirm Start before the menu fades.
        m_focus = Start;
        m_cardLit.fill(0);
        m_cardLit[Start] = 1;
        m_press[Start].tap();
        if (!m_changed) m_graphics->init(app);
        m_graphics->menuFleet = true;
        if (!m_graphics->departure) m_graphics->departure = MenuChart::starts[m_scene];
        m_graphics->archipelagoStart = m_scene == 1;
        m_flags.section = m_isles ? "isles" : "water";
        m_flags.helm = m_flags.noSettings = true;
        m_flags.cruise = !m_isles && m_boat == 0 ? "" : showBoats[m_boat].route;
        app.audio().stopMusic(.35f);
        go(State::Leave);
        return;
    }
    if (i >= optionCount()) {
        const auto section = Section(i - optionCount());
        if (m_scrubbing) {
            m_hdr.save(app);
            m_scrubbing = false;
        }
        if (section == Back) return show(false);
        if (section != m_section) {
            m_section = section;
            m_scroll = 0;
            m_options = {};
            layout(app);
        }
        m_hover = m_held = -1;
        m_option = m_keys ? 0 : optionCount() + section;
        return;
    }
    const Option& option = m_options[std::size_t(i)];
    if (m_section == Hdr) {
        const int delta = way ? way : part == 0 ? -1 : 1;
        if (i == Output) {
            const int next = way || option.steps ? (int(app.hdrMode()) + 3 + delta) % 3 : part;
            m_hdr.setMode(app, app::HdrMode(next));
            m_hdrMode = app.hdrMode();
        } else {
            m_hdr.highlights = std::clamp(m_hdr.highlights + 5 * delta, 0, 100);
            m_hdr.save(app);
        }
        return;
    }
    if (m_section == Controls) {
        const int count = i == InvertWheel ? 2 : 3;
        const int delta = way != 0 ? way : part == 0 ? -1 : 1;
        int& choice = m_controls[i];
        choice = way || option.steps ? (choice + count + delta) % count : part;
        constexpr float rates[]{.6f, 1.f, 1.6f};
        m_chart.panRate = rates[m_controls[MapPan]];
        m_chart.zoomRate = rates[m_controls[MapZoom]];
        m_chart.reverseWheel = m_controls[InvertWheel] != 0;
        return;
    }
    if (way != 0)
        m_graphics->step(app, i, way);
    else if (option.steps)
        m_graphics->step(app, i, part == 0 ? -1 : 1);
    else
        m_graphics->choose(app, i, m_graphics->choices(i).values[std::size_t(part)]);
    m_changed = true;
}

void MainMenu::choose(App& app) {
    const app::Input& in = app.input();
    if (m_page == Page::Scenes && (m_chart.layersOpen() || in.fingers().size() > 1)) {
        m_hover = m_held = -1;
        return;
    }
    int& focus = m_settings ? m_option : m_focus;
    const auto select = [&](int to) {
        if (to < 0 || to == focus) return;
        focus = to;
        if (m_keys || m_controls[HoverAudio] == 2) {
            cue(app, Cue::Move);
        } else if (m_controls[HoverAudio] && m_mouseCooldown <= 0) {
            m_mouseCue = cue(app, Cue::Move, .09f);
            m_mouseCooldown = .085f;
        }
    };
    const auto under = [&](Point p) {
        for (int i = firstItem(); i < items(); ++i) {
            if (m_settings && m_single && i < optionCount() && !m_list.contains(p)) continue;
            const Rect r = item(i);
            if (!r.contains(p)) continue;
            if (m_settings || i >= navItems()) return i;
            const float radius = m_single ? cardRadius : cardRadius * m_unit;
            const Point inner = .5f * r.size() - Point(radius);
            if (glm::length(glm::max(glm::abs(p - r.center()) - inner, Point(0))) <= radius) return i;
        }
        return -1;
    };
    const auto partUnder = [&](Point p) {
        const int row = m_held - navItems() - TimeRow;
        const bool weather = m_page == Page::Conditions && row >= 0;
        if (!weather && (!m_settings || m_held < 0 || m_held >= optionCount())) return -1;
        const Option& option = weather ? m_weatherRows[row] : m_options[m_held];
        for (int i = 0; i < option.count; ++i)
            if (option.parts[std::size_t(i)].contains(p)) return i;
        return -1;
    };
    const auto press = [&](Point p) {
        m_keys = false;
        m_held = under(p);
        m_part = partUnder(p);
        if (m_held >= 0) focus = m_held;
        const bool time = m_page == Page::Conditions && m_held == navItems() + TimeRow;
        const bool highlights = m_settings && m_section == Hdr && m_held == Highlights;
        // The knob extends past both ends of the track. Keep the arrows' own hit areas.
        m_scrubbing = (time || highlights) && m_part < 0 && m_track.size().x > 0 &&
                      m_track.grown(.45f * m_size.text).contains(p);
        if (m_scrubbing) {
            scrub(p.x);
            cue(app, Cue::Pop);
        }
    };
    const auto lift = [&](Point p) {
        const int held = m_held, part = partUnder(p);
        m_held = -1;
        if (m_scrubbing) {
            m_scrubbing = false;
            scrub(p.x);
            if (m_settings) m_hdr.save(app);
            return true;
        }
        if (held < 0 || under(p) != held || part != m_part) return false;
        act(app, held, part, 0);
        return true;
    };
    if (m_settings && m_scrollMax > 0 && in.wheel().y != 0 && m_list.contains(in.mousePosition())) {
        m_keys = false;
        m_hover = m_held = -1;
        m_scroll = std::clamp(m_scroll - 44 * in.wheel().y, 0.f, m_scrollMax);
        layout(app);
        return;
    }
    if (!in.mouseFromTouch()) {
        const Point p = in.mousePosition();
        if (m_scrubbing && in.mouseDown(app::MouseButton::Left)) scrub(p.x);
        if (!m_scrubbing && glm::length(in.mouseDelta()) > 0.f && !(m_page == Page::Scenes && m_chart.panning())) {
            m_keys = false;
            m_hover = under(p);
            select(m_hover);
        }
        if (in.mousePressed(app::MouseButton::Left)) press(p);
        if (in.mouseReleased(app::MouseButton::Left) && lift(p)) return;
    }
    if (!in.fingers().empty()) {
        const app::Finger& f = in.fingers().front();
        m_hover = -1;
        if (f.pressed) {
            press(f.position);
            m_dragList = m_settings && m_scrollMax > 0 && m_list.contains(f.position);
            m_dragY = f.position.y;
            m_dragScroll = m_scroll;
        }
        if (m_scrubbing) scrub(f.position.x);
        if (m_dragList && (m_held < 0 || std::abs(f.position.y - m_dragY) > 6)) {
            m_held = -1;
            m_scroll = std::clamp(m_dragScroll + m_dragY - f.position.y, 0.f, m_scrollMax);
            layout(app);
        }
        if (f.released) m_dragList = false;
        if (f.released && lift(f.position)) return;
    }
    using Pad = app::GamepadButton;
    const auto pressed = [&](std::initializer_list<int> keys, Pad button) {
        return std::ranges::any_of(keys, [&](int key) { return in.keyPressed(key); }) || in.gamepadPressed(button);
    };
    const auto move = [&](int to) {
        m_keys = true;
        m_hover = -1;
        select(to);
    };
    if (!m_settings && m_page == Page::Home && in.keyPressed(SDL_SCANCODE_F2)) return act(app, Settings, -1, 0);
    if (m_page != Page::Home) {
        const bool left = pressed({SDL_SCANCODE_LEFT}, Pad::DpadLeft);
        if (left || pressed({SDL_SCANCODE_RIGHT}, Pad::DpadRight)) {
            if (m_page == Page::Conditions) {
                m_keys = true;
                m_hover = -1;
                const int step = left ? -1 : 1;
                if (focus < navItems() + TimeRow) {
                    const int index = focus < navItems() ? m_graphics->weather.preset : focus - navItems();
                    focus = navItems() + (index + step + TimeRow) % TimeRow;
                }
                return act(app, focus, -1, step);
            }
            int target = left ? 0 : 1;
            if (m_page == Page::Customize) {
                const auto model = showBoats[m_boat].model;
                const int n = livery::count(model);
                target = (m_graphics->paint[model] + n + (left ? -1 : 1)) % n;
                m_keys = true;
                m_hover = -1;
                focus = navItems() + target;
            }
            return act(app, navItems() + target, -1, 0);
        }
    }
    if (m_settings && m_section == Hdr && focus == Highlights) {
        const bool left = pressed({SDL_SCANCODE_LEFT}, Pad::DpadLeft);
        if (left || pressed({SDL_SCANCODE_RIGHT}, Pad::DpadRight)) {
            m_keys = true;
            m_hover = -1;
            return act(app, focus, -1, left ? -1 : 1);
        }
    }
    if (pressed({SDL_SCANCODE_RIGHT}, Pad::DpadRight)) move(beside(focus, {1, 0}));
    if (pressed({SDL_SCANCODE_LEFT}, Pad::DpadLeft)) move(beside(focus, {-1, 0}));
    if (pressed({SDL_SCANCODE_DOWN}, Pad::DpadDown)) move(beside(focus, {0, 1}));
    if (pressed({SDL_SCANCODE_UP}, Pad::DpadUp)) move(beside(focus, {0, -1}));
    const bool shift = in.keyDown(SDL_SCANCODE_LSHIFT) || in.keyDown(SDL_SCANCODE_RSHIFT);
    if (in.keyPressed(SDL_SCANCODE_TAB)) {
        const int n = items() - firstItem();
        move(firstItem() + (focus - firstItem() + n + (shift ? -1 : 1)) % n);
    }
    if (pressed({SDL_SCANCODE_ESCAPE}, Pad::East)) {
        if (m_settings) return act(app, optionCount() + Back, -1, 0);
        if (m_page != Page::Home) return act(app, kBackRow, -1, 0);
        if (m_canQuit && in.keyPressed(SDL_SCANCODE_ESCAPE)) return app.quit(0);
    }
    if (m_page == Page::Scenes) {
        if (in.gamepadPressed(Pad::West)) return; // The chart opens its layers panel.
        if (in.gamepadPressed(Pad::South) && !(m_keys && focus == kCustomizeRow)) return;
    }
    const bool back = in.gamepadPressed(Pad::West);
    if (back || pressed({SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_SPACE}, Pad::South)) {
        m_keys = true;
        act(app, focus, -1, back || shift ? -1 : 1);
    }
}

bool MainMenu::prepareBehind(App& app, glm::uvec2 size) {
    if (!m_behind || m_behind.desc().width != size.x || m_behind.desc().height != size.y ||
        m_behind.desc().format != app.swapchainFormat()) {
        auto made = app.device().createTexture({.format = app.swapchainFormat(),
                                                .usage = gpu::TextureUsage::Sampled | gpu::TextureUsage::ColorTarget,
                                                .width = size.x,
                                                .height = size.y,
                                                .name = "menu backdrop"});
        if (!made) {
            log::error("cruiser", "menu backdrop: {}", made.error());
            return false;
        }
        m_behind = std::move(*made);
    }
    return true;
}

void MainMenu::renderBehind(App& app, gpu::CommandBuffer& commands) {
    if (!prepareBehind(app, m_pixels)) return;
    app::Frame frame{commands, m_behind, app.swapchainFormat(), m_pixels.x, m_pixels.y, app.output()};
    m_game->render(app, frame);
}

void MainMenu::load(App& app) {
    m_loadBegan = std::chrono::steady_clock::now();
    m_target = .08f;
    m_game.emplace(std::move(m_flags));
    m_game->graphics(m_graphics, m_hdr);
    if (Result<void> made = m_game->init(app); !made) {
        m_error = made.error();
        return;
    }
    m_made = true;
    m_target = .55f;
    m_game->cover(true);
    m_warmSince = m_since; // stands still while the window is minimized
    const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_loadBegan).count();
    log::info("cruiser", "loading: the game is made after {:.2f} s", spent);
    // Without stack switching, the update loop must present a frame between submissions.
    if (app.mobile()) return;
    while (m_target < 1.f) {
        Slices::breathe(true);
        warmFrame(app);
    }
}

void MainMenu::warmFrame(App& app) {
    // The first frames ask for models, textures and pipelines. Nobody sees them.
    for (int tick = 0; tick < 2; ++tick) m_game->fixedStep(app, 1. / 120.);
    m_game->update(app, 1. / 60.);
    Slices::breathe();
    if (gpu::CommandBuffer commands = app.device().acquireCommandBuffer()) {
        renderBehind(app, commands);
        (void)commands.submit();
        const double left = m_game->scenarioValue("assets_loading").value_or(0);
        const bool land = m_scene != 0 || m_game->scenarioValue("bay_ready").value_or(1) != 0;
        m_mostPending = std::max(m_mostPending, left);
        ++m_hidden;
        const float frames = std::min(float(m_hidden) / 24.f, 1.f), files = float(1. - left / m_mostPending);
        m_target = std::max(m_target, .55f + .43f * (.5f * frames + .35f * files * frames + .15f * float(land)));
        m_readyFrames = m_hidden >= 24 && left == 0 && land ? m_readyFrames + 1 : 0;
        if (m_readyFrames < 6 && m_since - m_warmSince < 60 && m_hidden < 6000) return;
    }
    m_target = 1.f;
    const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_loadBegan).count();
    log::info("cruiser", "loading: ready after {:.2f} s, {} hidden frames, longest slice {:.0f} ms", spent, m_hidden,
              m_longest * 1000);
}

void MainMenu::fixedStep(App& app, double dt) {
    if (live()) m_game->fixedStep(app, dt);
}

void MainMenu::update(App& app, double frameDt) {
    // A frame that waited for something is not a jump of the animation.
    const float dt = float(std::min(frameDt, .05));
    m_since += dt;
    if (m_state == State::Game) return m_game->update(app, frameDt);

    // Keep only the attack of the pointer cue. Let a pending voice reach the mixer first.
    m_mouseCooldown -= dt;
    if (m_mouseCue.valid() && app.audio().state(m_mouseCue) != audio::SoundState::Pending) {
        app.audio().stop(m_mouseCue, .012f);
        m_mouseCue = {};
    }

    layout(app);
    const auto towards = [&](float& v, float to, float rate) { v += (to - v) * (1 - std::exp(-rate * dt)); };
    const int count = optionCount();
    const auto animateOption = [&](Option& option, int i, bool active, int focus) {
        towards(option.lit, active && focus == i ? 1.f : 0.f, 14);
        for (int n = 0; n < option.count; ++n) {
            const bool over =
                !m_keys && m_hover == i && option.parts[std::size_t(n)].contains(app.input().mousePosition());
            const bool pressed = m_held == i && m_part == n;
            towards(option.hover[std::size_t(n)], active && (over || pressed) ? 1.f : 0.f, 26);
        }
    };
    for (int i = 0; i < count; ++i) animateOption(m_options[i], i, m_settings, m_option);
    for (int i = TimeRow; i < WeatherItems; ++i)
        animateOption(m_weatherRows[i - TimeRow], navItems() + i, m_page == Page::Conditions, m_focus);
    for (int i = 0; i < Sections; ++i) towards(m_tabLit[i], m_settings && m_option == count + i ? 1.f : 0.f, 22);
    m_over = std::clamp(m_over + (m_settings ? dt : -dt) / kOver, 0.f, 1.f);
    // Wait for the first rendered frame of the destination. Never hold up input.
    if (m_previous && m_behind) {
        const float duration = m_drift == 0 ? .8f : kCrossing;
        m_crossing = std::min(1.f, m_crossing + dt / duration);
        if (m_crossing >= 1) m_previous = {};
    }

    switch (m_state) {
    case State::Page: {
        const auto page = m_page;
        const auto before = m_graphics->weather;
        choose(app);
        // A new wave spectrum or cloud type arrives in one frame. Hold the
        // last composite across that change, even on repeated taps. Leave the
        // clock free to scrub directly through a single view.
        const auto& after = m_graphics->weather;
        const bool weather = page == Page::Conditions && m_page == page &&
                             (before.preset != after.preset || before.sky != after.sky || before.sea != after.sea);
        const bool chart = page != m_page && (page == Page::Scenes || m_page == Page::Scenes);
        if ((chart || weather) && m_behind) {
            m_previous = std::exchange(m_behind, {});
            m_crossing = 0;
            const bool returning = (m_page == Page::Home && !m_settings) || page == Page::Conditions;
            m_drift = weather ? 0.f : returning ? -1.f : 1.f;
        }
        if (page != m_page) layout(app);
        if (m_page == Page::Scenes && page != Page::Conditions && m_state == State::Page) {
            m_chart.update(app, m_preview, m_boat, m_unit, m_cards[kCustomizeRow], m_cards[kBackRow],
                           {m_arrows[0].min, m_arrows[1].max}, dt);
            if (m_chart.clicked) cue(app, Cue::Pop);
        }
        // Keep input on the original rectangles. Only the artwork moves.
        if (page != m_page) {
            m_cardLit.fill(0);
            for (auto& spring : m_press) spring = {};
            if (m_focus < navItems()) {
                m_cardLit[m_focus] = 1;
                m_press[m_focus].tap();
            }
            m_scrubbing = false;
        }
        for (int j = 0; j < kCells; ++j) {
            const int i = navItems() + j;
            const bool lit = !(m_page == Page::Scenes && (m_chart.usingPad() || m_chart.layersOpen())) &&
                             (m_hover == i || m_held == i || (m_keys && m_focus == i));
            if (i < pageItems()) {
                towards(m_arrowLit[j], lit ? 1.f : 0.f, 24);
                m_arrowPress[j].press(m_held == i, dt);
            } else {
                m_arrowLit[j] = 0;
                m_arrowPress[j] = {};
            }
        }
        if (m_slices.running()) {
            if (m_slices.run(.006)) break;
            compileOnWorkers(app.device(), nullptr);
        }
        if (m_show) {
            const bool customize = m_page == Page::Customize;
            const int destination = m_page == Page::Scenes ? BoatShow::chart
                                    : m_page == Page::Boats || customize ? m_boat
                                    : m_page == Page::Home && !m_settings ? BoatShow::emblem
                                                                          : BoatShow::empty;
            m_show->update(destination, dt, customize, m_graphics->paint[showBoats[m_boat].model]);
            m_show->conditions(app, m_page == Page::Conditions ? &m_graphics->weather : nullptr, m_preview,
                               m_chart.departure(m_preview).value_or(MenuChart::starts[m_preview]), dt);
        }
        break;
    }
    case State::Leave:
        if (m_since < kLeave) break;
        m_slices.stop();
        m_show.reset();
        m_chart = MenuChart{};
        m_glass.clear();
        m_behind = {};
        m_previous = {};
        m_crossing = 1;
        m_makers = {};
        m_swatches = {};
        go(State::Load);
        app.audio().setBusVolume({}, 0.f);
        compileOnWorkers(app.device(), &app.jobs(), [this](double seconds) {
            m_compiling += seconds;
            if (m_target < .5f) m_target += .03f * (.5f - m_target);
        });
        m_slices.start([this, &app] { load(app); });
        break;
    case State::Load: {
        if (m_slices.running()) {
            const auto begun = std::chrono::steady_clock::now();
            const bool more = m_slices.run(.006);
            m_longest =
                std::max(m_longest, std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count());
            if (!more) {
                compileOnWorkers(app.device(), nullptr);
                if (!m_error.empty()) {
                    log::error("cruiser", "start: {}", m_error);
                    app.quit(1);
                    go(State::Page);
                    return;
                }
            }
        } else if (m_target < 1.f) {
            warmFrame(app);
        }
        // The numbers never jump: they slow down before what is not loaded yet and gather speed again.
        const float full = 1.f / kLeastLoad;
        towards(m_pace, m_target >= 1.f ? full : std::min(full, 3.f * (m_target - m_shown) + .02f), 4);
        m_shown = std::min(m_target, m_shown + m_pace * dt);
        if (!m_slices.running() && m_shown >= 1.f && m_since > kLeastLoad + .25) go(State::Settle);
        break;
    }
    case State::Settle:
        m_game->update(app, dt);
        if (m_since < kSettle) break;
        m_game->cover(false);
        go(State::Turn);
        break;
    case State::Turn:
        m_game->update(app, dt);
        app.audio().setBusVolume({}, smooth(m_since / kTurn));
        if (m_since >= kTurn) {
            app.audio().setBusVolume({}, 1.f);
            go(State::Game);
        }
        break;
    case State::Game: break;
    }
    if (m_state == State::Page || m_state == State::Leave) {
        for (int i = 0; i < Cards; ++i) {
            const bool focused = m_focus == i && i < navItems() && !(m_page == Page::Scenes && m_chart.layersOpen());
            towards(m_cardLit[i], focused ? 1.f : 0.f, 22);
            m_press[i].press(!m_settings && m_held == i && i < navItems(), dt);
        }
    }
}

void MainMenu::ui(App& app) {
    if (m_state == State::Game) {
        m_game->ui(app);
        m_behind = {};
        if (m_since < kHud) { // the instruments come in after the picture
            const float in = smooth(m_since / kHud);
            for (ImDrawVert& v : ImGui::GetForegroundDrawList()->VtxBuffer) {
                const auto alpha = ImU32(float(v.col >> IM_COL32_A_SHIFT) * in);
                v.col = (v.col & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT;
            }
        }
        return;
    }
    if (m_state != State::Page) { // the boat behind the page does not hear the keys
        ImGui::SetNextFrameWantCaptureKeyboard(m_state != State::Turn);
        ImGui::SetNextFrameWantCaptureMouse(m_state != State::Turn);
    }
    if (m_state == State::Turn) return;
    Canvas c = Canvas::screen(app);
    if (home() > 0 || settings() > 0) {
        // ImGui records texture IDs here. The GPU fills the images before it draws the UI.
        if (showingChart() || showingStudio() || m_previous) {
            if (auto result = m_glass.prepare(app.device(), m_window, m_unit); !result) {
                log::error("cruiser", "menu glass: {}", result.error());
                m_glass.clear();
            }
        } else {
            m_glass.clear();
            m_behind = {};
        }
    }
    if (const float seen = home(); seen > 0) {
        const auto fade = c.transform(.5f * m_window, 0, 1.f, seen);
        drawMenu(c);
    }
    if (const float seen = settings(); seen > 0) {
        const auto fade = c.transform(.5f * m_window, 0, 1.f, seen);
        drawOptions(c, app);
    }
    if (const float seen = loading(); seen > 0) {
        const auto fade = c.transform(m_pill.center(), 0, pillScale(), seen);
        drawPill(c);
    }
}

// `size`: of the letters, as in the journal's styles. ImGui's is the height of the font's line.
ui::TextStyle MainMenu::type(float size, const Color& color) const {
    return {.font = m_font,
            .size = 1.366f * size,
            .color = color,
            .shadow = {0, color.g > .6f && m_state == State::Page ? m_unit : 0.f},
            .shadowColor = rgb(0, .45f)};
}
void MainMenu::drawTitle(Canvas& c, Point top, std::string_view text) const {
    auto style = type(m_titleSize, kWhite);
    style.shadow = {0, 1.5f * m_unit};
    const bool centred = m_single && m_page == Page::Scenes;
    c.text(top + Point(0, .5f * m_titleSize), style, text, {centred ? .5f : 0.f, .5f});
}

void MainMenu::layoutConditions(Rect area) {
    const bool narrow = !m_single && area.size().x < 36 * m_size.text;
    const int rows = narrow || m_single ? 3 : 2;
    const float gap = m_single ? std::clamp((area.size().y - 4 * 44.f) / 3, 4.f, 8.f)
                               : std::min(m_size.gap, .72f * m_size.text);
    const float width = (area.size().x - gap * (TimeRow - 1)) / float(TimeRow);
    const float room = area.size().y - rows * gap;
    const float height = m_single ? std::clamp(room - rows * 44.f, 44.f, 68.f)
                                  : std::min(4.5f * m_size.text, room / (1 + rows));
    const float row = std::min(m_single ? 60.f : 3.5f * m_size.text, (room - height) / rows);
    area.min.y = area.max.y - height - rows * (gap + row);
    for (int i = 0; i < TimeRow; ++i)
        m_arrows[i] = Rect::at(area.min + Point(i * (width + gap), 0), {width, height});
    const float y = area.min.y + height + gap;
    const float half = rows == 3 ? area.size().x : .5f * (area.size().x - gap);
    m_arrows[TimeRow] = Rect::at({area.min.x, y}, {area.size().x, row});
    m_arrows[SkyRow] = Rect::at({area.min.x, y + row + gap}, {half, row});
    m_arrows[SeaRow] = Rect::at({area.max.x - half, y + (rows - 1) * (row + gap)}, {half, row});
    for (int i = TimeRow; i < WeatherItems; ++i) m_weatherRows[i - TimeRow].card = m_arrows[i];
}

void MainMenu::scrub(float x) {
    if (m_track.size().x <= 0) return;
    const float t = std::clamp((x - m_track.min.x) / m_track.size().x, 0.f, 1.f);
    if (m_settings)
        m_hdr.highlights = 5 * int(std::round(20 * t));
    else
        m_graphics->weather.setMinute(int(std::round(1439 * t)));
}

void MainMenu::swatchFrame(Canvas& c, Rect tile, float radius, bool chosen, float lit) const {
    const float edge = chosen ? 1.f : lit;
    const float stroke = std::max(1.f, (1.f + edge) * m_unit);
    const float inset = .5f * (stroke - 1.f);
    c.frame(tile.grown(-inset), faded(kWhite, chosen ? 1.f : .32f + .44f * lit), stroke, radius - inset);
}

void MainMenu::drawConditions(Canvas& c) {
    const auto& w = m_graphics->weather;
    const float u = m_unit;
    drawTitle(c, m_title, "Conditions");
    if (w.custom())
        c.text({m_arrows[TimeRow].max.x, m_title.y + .5f * m_titleSize}, type(m_size.text, kWhite), "Custom", {1, .5f});
    for (int i = 0; i < TimeRow; ++i) {
        const Rect r = m_arrows[i];
        const bool selected = i == w.preset && !w.custom();
        const float lit = smooth(m_arrowLit[i]);
        const float h = r.size().y;
        const float radius = std::min(.25f * h, m_single ? 12.f : cardRadius * u);
        const auto scale = c.transform(r.center(), 0, 1 - .06f * m_arrowPress[i].value, 1);
        const auto ink = selected ? rgb(0x101414) : kWhite;
        if (selected)
            c.rect(r, kWhite, radius);
        else
            m_glass.rect(c, r, buttonTint(lit), radius);
        const float text = std::min({m_size.text, .24f * r.size().x, .24f * h});
        const float side = std::min({.42f * h, .55f * r.size().x, m_single ? 27.f : 30 * u});
        conditionIcon(c, i, {r.center().x, r.min.y + .35f * h}, side, ink);
        buttonText(c, {r.center().x, r.min.y + .77f * h}, type(text, ink), DepartureWeather::presetNames[i], .5f);
    }
    drawChoice(c, m_weatherRows[0], "Time of day", std::format("{:02}:{:02}", w.minute / 60, w.minute % 60),
               {}, -1, nullptr, w.minute / 1439.f);
    drawChoice(c, m_weatherRows[1], "Weather", DepartureWeather::skyNames[w.sky], {}, -1, nullptr);
    drawChoice(c, m_weatherRows[2], "Sea state", DepartureWeather::seaNames[w.sea], {}, -1,
               w.stormy() ? "Storm" : nullptr);
}

void MainMenu::drawBack(Canvas& c, const Rect& button) const {
    const float s = m_single ? 4.f : 3.f * m_unit;
    const Point at = m_single ? button.center() : Point(button.min.x + 19 * m_unit, button.center().y);
    c.polyline(std::array{at + Point(s, -2 * s), at - Point(s, 0), at + Point(s, 2 * s)}, kWhite, .6f * s, false);
    if (!m_single) buttonText(c, {button.min.x + 32 * m_unit, at.y}, type(15 * m_unit, kWhite), "Back");
}

void MainMenu::drawMenu(Canvas& c) {
    const float u = m_unit;
    const bool customize = m_page == Page::Customize;
    const bool boats = m_page == Page::Boats || customize;
    if (showingChart()) {
        const auto reveal = c.transform(.5f * m_window, 0, 1.f, smooth(m_crossing));
        const char* action = m_keys && m_focus == kCustomizeRow ? "Customize" : "Pick a point";
        m_chart.draw(c, m_font, showBoats[m_boat].name, m_glass, action);
    }
    const int displayed = m_page == Page::Boats && m_show && m_show->displayedBoat() >= 0
                              ? m_show->displayedBoat() : m_boat;
    const auto& boat = showBoats[displayed];
    const bool plane = boat.model == ShowModel::Cay;
    constexpr const char* labels[]{"Start", "Select Boat", "Select Scene", "Settings", "Quit"};
    constexpr const char* scenes[]{"Great Bay", "Archipelago", "City"};
    for (int i = firstItem(); i < navItems(); ++i) {
        const Rect r = m_cards[i];
        const float push = 1.f - .065f * m_press[i].value;
        const bool start = i == Start;
        const bool accent = start || i == Quit;
        const float lit = start && m_single && !m_keys ? 1.f : smooth(m_cardLit[i]);
        const auto tint =
            accent
                ? glm::mix(buttonTint(0),
                           start ? rgb(0x8af6d6, .72f * MenuGlass::fill) : rgb(0xdf1766, .78f * MenuGlass::fill), lit)
                : buttonTint(m_cardLit[i]);
        m_glass.rect(c, Rect::around(r.center(), r.size() * push), tint, m_single ? cardRadius : cardRadius * u);
        const auto scale = c.transform(r.center(), 0, push, 1);
        if (i == kBackRow && m_page != Page::Home) {
            drawBack(c, r);
            continue;
        }
        const char* label = canCustomize() && i == kCustomizeRow ? "Customize" : labels[i];
        const auto text = type(m_single ? 16.f : 15 * u, start && lit > .42f ? rgb(0x090909) : kWhite);
        buttonText(c, m_single ? r.center() : Point(r.min.x + 16 * u, r.center().y), text, label, m_single ? .5f : 0.f);
    }

    if (m_page == Page::Home) return;
    if (m_page == Page::Conditions) return drawConditions(c);
    const auto caption = [&](float pt, float opacity = 1.f) {
        auto style = type(pt, faded(kWhite, opacity));
        style.shadow = {0, 1.5f * u};
        return style;
    };
    const Point mid = .5f * (m_arrows[0].center() + m_arrows[1].center());
    if (customize) {
        const auto& paint = livery::finishes[int(boat.model)];
        const int chosen = m_graphics->paint[boat.model];
        const bool largeTiles = m_swatches && m_arrows[0].size().x > 100 * u;
        const Point at(m_arrows[0].min.x, m_arrows[0].min.y - 13 * u);
        c.text(at, caption((largeTiles ? 24 : 20) * u), paint[chosen].name, {0, 1});
        for (int i = 0; i < livery::count(boat.model); ++i) {
            const Rect r = m_arrows[i];
            const float push = m_arrowPress[i].value, lit = m_arrowLit[i];
            // Keep the full hit area and align the visible paint with the bottom inset.
            const auto tile = Rect::around(r.center() + Point(m_single ? -4 * u : 0, 4 * u), r.size() - Point(8 * u));
            const auto scale = c.transform(tile.center(), 0, 1 - .09f * push, 1);
            const float radius = (largeTiles ? 14.5f : 9) * u;
            if (largeTiles) {
                // Saltwind packs the first two finishes in fleet order, then assigns spare cells.
                const int cell = i < 2 ? i * 8 + int(boat.model) : paint[i].extraSwatch;
                const Point size(.25f, .20f);
                const Point uv = Point(cell % 4, cell / 4) * size;
                c.image(app::imguiTexture(m_swatches), tile, kWhite, uv + Point(.001f), uv + size - Point(.001f));
            } else
                c.rect(tile, rgb(paint[i].color), radius);
            swatchFrame(c, tile, radius, chosen == i, lit);
        }
    } else {
        if (!m_single) {
            const int count = boats ? int(std::size(showBoats)) : sceneCount;
            const int current = boats ? displayed : m_preview;
            c.text(mid, caption(14 * u, .85f), std::format("{:02} / {:02}", current + 1, count), {.5f, .5f});
        }
        for (int i = 0; i < 2; ++i) {
            const auto r = m_arrows[i];
            const float push = m_arrowPress[i].value;
            const float lit = std::max(m_arrowLit[i], std::clamp(push, 0.f, 1.f));
            m_glass.rect(c, r, m_single ? buttonTint(lit) : faded(kWhite, .13f + .08f * push),
                         m_single ? cardRadius : 13 * u, m_single ? 1.f : lit);
            const float way = i == 0 ? -1.f : 1.f;
            const auto at = r.center();
            const float width = (21 - 3 * push) * (m_single ? 1.f : u);
            arrowIcon(c, at + Point(0, u), width, rgb(0, .45f), way);
            arrowIcon(c, at, width, kWhite, way);
        }
    }
    if (!boats) {
        drawTitle(c, m_title, scenes[m_preview]);
        const auto& weather = m_graphics->weather;
        const auto conditions = std::format("{:02}:{:02}   /   {}", weather.minute / 60, weather.minute % 60,
                                            DepartureWeather::skyNames[weather.sky]);
        if (m_single) {
            auto style = caption(14, .92f);
            const float room = m_arrows[1].min.x - m_arrows[0].max.x - 8;
            style.size *= std::min(1.f, room / c.measure(style, conditions).x);
            c.text({m_title.x, mid.y + 13}, style, conditions, {.5f, .5f});
        } else {
            c.text(m_title + Point(1, m_titleSize + 8 * u), caption(15 * u), conditions);
        }
        return;
    }
    const float mark = m_single ? .63f * m_titleSize : std::clamp(.5f * m_titleSize, 19 * u, 31 * u);
    const bool maker = boat.mark != ShowMark::None;
    if (maker) {
        const bool wide = boat.mark == ShowMark::Saltwind || boat.mark == ShowMark::Ternwick;
        const float width = mark * (wide ? 6.54f : 3.68f);
        const Point size(width, width * 320 / 1024);
        const Point at = m_title + Point(-width / 32, .5f * (mark - size.y));
        constexpr float rows = float(ShowMark::Count);
        const float row = float(boat.mark);
        c.image(app::imguiTexture(m_makers), Rect::at(at, size), kWhite, {0, row / rows}, {1, (row + 1) / rows});
    }
    const Point title = m_title + Point(0, maker ? mark + .12f * m_titleSize : 0);
    drawTitle(c, title, boat.name);
    const float kindSize = m_single ? (m_window.y > m_window.x ? 14.f : 17.f) : 16 * u;
    c.text(title + Point(0, 1.12f * m_titleSize + 15 * u), caption(kindSize, .83f), boat.kind, {0, .5f});
    if (customize) return;
    const char* keys[]{"Length", plane ? "Span" : "Beam", plane ? "Propulsion" : "Drive"};
    const char* values[]{boat.length, boat.beam, boat.drive};
    m_glass.rect(c, m_specs, rgb(0x181818, .23f), 9 * u);
    for (int i = 0; i < 3; i++) {
        if (m_single) {
            const float w = m_specs.size().x;
            const float x = m_specs.min.x + w * (i == 2 ? .74f : .13f + i * .26f);
            const auto fitted = [&](const char* text, float size, float y, Color color) {
                auto style = type(size, color);
                style.size *= std::min(1.f, (w * (i == 2 ? .48f : .26f) - 8) / c.measure(style, text).x);
                c.text({x, m_specs.min.y + y * m_specs.size().y}, style, text, {.5f, .5f});
            };
            fitted(keys[i], 12, .29f, faded(kWhite, .78f));
            fitted(values[i], 15, .69f, kWhite);
            continue;
        }
        const float y = m_specs.min.y + (24 + 27 * i) * u;
        c.text({m_specs.min.x + 16 * u, y}, type(13 * u, faded(kWhite, .72f)), keys[i], {0, .5f});
        c.text({m_specs.max.x - 16 * u, y}, type(15 * u, kWhite), values[i], {1, .5f});
    }
    if (!m_show || m_show->failed())
        c.text({m_title.x, .5f * m_window.y}, type(18 * u, kWhite), "Preview unavailable", {.5f, .5f});
}

void MainMenu::drawOptions(Canvas& c, const App& app) {
    const float u = m_unit;
    constexpr const char* names[]{"Graphics", "Controls", "HDR", "Back"};
    for (int i = 0; i < Sections; ++i) {
        const auto r = m_tabs[i];
        const auto tint = i == m_section ? glm::mix(rgb(0xbcbcbc, .34f), rgb(0xd0d0d0, .41f), smooth(m_tabLit[i]))
                                         : buttonTint(m_tabLit[i]);
        m_glass.rect(c, r, tint, cardRadius * u);
        if (i == Back)
            drawBack(c, r);
        else if (m_single)
            buttonText(c, r.center(), type(std::max(15.f, 15 * u), kWhite), names[i], .5f);
        else
            buttonText(c, {r.min.x + 16 * u, r.center().y}, type(15 * u, kWhite), names[i]);
    }
    drawTitle(c, m_heading, names[m_section]);
    if (m_section == Hdr) return drawHdr(c, app);
    const int count = optionCount();
    if (m_single) c.list()->PushClipRect({m_list.min.x, m_list.min.y}, {m_list.max.x, m_list.max.y}, true);
    for (int i = 0; i < count; ++i) drawOption(c, i);
    if (m_single) {
        c.list()->PopClipRect();
        if (m_scrollMax > .5f) {
            const float scale = m_list.size().y / (m_list.size().y + m_scrollMax);
            c.rect(Rect::at({m_list.max.x + 5, m_list.min.y + m_scroll * scale}, {3, m_list.size().y * scale}),
                   faded(kWhite, .45f), 1.5f);
        }
    }
}

void MainMenu::drawHdr(Canvas& c, const App& app) {
    constexpr std::string_view modes[]{"Off", "Auto", "On"};
    const int mode = int(m_hdrMode);
    drawChoice(c, m_options[Output], "HDR output", modes[mode], modes, mode, nullptr);
    drawChoice(c, m_options[Highlights], "Peak brightness", std::format("{}%", m_hdr.highlights), {}, -1,
               nullptr, m_hdr.highlights / 100.f);

    // The suns are drawn directly into the display target. The UI layer stops at paper white.
    const auto out = m_hdr.output(app.output());
    const bool active = out.hdr() && app.output().headroom > 1;
    const auto status = out.hdr() ? std::format("HDR {:.2f}× white", out.headroom) : "SDR";
    auto readout = type(m_size.text, kWhite);
    const float room = m_list.max.x - m_heading.x - 2.4f * m_titleSize;
    readout.size *= std::clamp(room / (c.measure(readout, status).x + 1.6f * m_size.text), .6f, 1.f);
    const Point extent = c.measure(readout, status) + Point(1.2f, .4f) * readout.size;
    const Point at(m_list.max.x - .5f * extent.x, m_heading.y + .5f * m_titleSize);
    c.rect(Rect::around(at, extent), rgb(0, .68f), .5f * extent.y);
    c.text(at, readout, status, {.5f, .5f});
    const float text = std::min(m_size.text, m_samples.size().y * .14f);
    const Point size = m_samples.size();
    const auto label = type(text, kWhite);
    c.text(m_samples.min + size * Point(.25f, .66f), label, "Paper white", {.5f, .5f});
    c.text(m_samples.min + size * Point(.75f, .66f), label, "Highlights", {.5f, .5f});
    const char* tip = active                           ? "Set the right sun to a comfortable brightness."
                      : !app.hdrSupported()            ? "HDR is unavailable on this device."
                      : m_hdrMode == app::HdrMode::Off ? "Choose Auto to use HDR on supported displays."
                                                       : "This display has no HDR range right now.";
    auto hint = type(.93f * text, kGray);
    hint.size *= std::min(1.f, (size.x - 2 * text) / c.measure(hint, tip).x);
    c.text(m_samples.min + size * Point(.5f, .87f), hint, tip, {.5f, .5f});
}

void MainMenu::drawOption(Canvas& c, int i) {
    const auto& graphics = *m_graphics;
    constexpr const char* controls[]{"Map pan speed", "Map zoom speed", "Reverse mouse wheel", "Hover sound"};
    constexpr const char* values[][3]{
        {"Slow", "Normal", "Fast"}, {"Slow", "Normal", "Fast"}, {"Off", "On"}, {"Off", "Quiet", "Full"}};
    const bool input = m_section == Controls;
    const auto choices = input ? CruiserMenu::Choices{{0, 1, 2}, i == InvertWheel ? 2 : 3} : graphics.choices(i);
    const int chosen = input ? m_controls[i] : graphics.chosen(i);
    const auto valueName = [&](int v) { return input ? values[i][v] : CruiserMenu::optionValue(i, v); };
    const char* label = input ? (m_single && i == InvertWheel ? "Invert wheel" : controls[i])
                              : CruiserMenu::optionName(i);
    std::array<std::string_view, kParts> names{};
    int selected = -1;
    for (int n = 0; n < choices.count; ++n) {
        const int v = choices.values[std::size_t(n)];
        names[n] = valueName(v);
        if (v == chosen) selected = n;
    }
    const char* off = input ? nullptr : graphics.optionOff(i);
    drawChoice(c, m_options[i], label, off ? off : valueName(chosen), {names.data(), std::size_t(choices.count)},
               selected, off);
}

void MainMenu::drawChoice(Canvas& c, Option& option, std::string_view label, std::string_view current,
                          std::span<const std::string_view> values, int selected, const char* off, float slider) {
    const bool rows = m_page == Page::Conditions ? option.card.size().y < (m_single ? 80.f : 5.6f * m_size.text) : m_rows;
    const bool hdr = m_page == Page::Home && m_section == Hdr;
    const Rect& r = option.card;
    const float round = std::min(.75f * m_size.round, .3f * r.size().y);
    const float text = std::min(m_size.text, rows ? .42f * r.size().y : .255f * r.size().y);
    m_glass.rect(c, r, buttonTint(option.lit), round);

    const float side = m_single && rows ? 14.f : rows ? .32f * r.size().y : std::min(1.1f * text, .16f * r.size().y);
    const float high = m_single ? std::min(42.f, (m_page == Page::Conditions && !rows ? .46f : .88f) * r.size().y)
                                : std::min(2.3f * text, rows ? .72f * r.size().y : .40f * r.size().y);
    const ui::TextStyle name = type(text, kWhite);
    const float top = r.min.y + std::min(side, .115f * r.size().y) + .6f * text;
    const Point nameAt = rows ? Point(r.min.x + side, r.center().y) : Point(r.min.x + side + .15f * text, top);
    const Point nameSize = buttonText(c, nameAt, name, label);
    Rect control{{r.min.x + side, r.max.y - side - high}, r.max - Point(side)};
    if (rows) {
        const float edge = .5f * (r.size().y - high);
        const float left = slider >= 0 ? r.min.x : r.max.x - edge - (hdr ? 18.f : 11.f) * text;
        control = Rect{{std::max(r.min.x + side + nameSize.x + .6f * text, left), r.min.y + edge}, r.max - Point(edge)};
    }
    const float curve = .5f * high, radius = .24f * high;
    if (off) {
        option.count = 0;
        c.rect(control, rgb(0, .2f), radius);
        buttonText(c, control.center(), type(.93f * text, faded(kGray, .8f)), off, .5f);
        return;
    }
    c.rect(control, rgb(0, .27f), radius);

    const float inset = .08f * high;
    const auto highlight = [&](std::size_t part) {
        if (option.hover[part] > .004f)
            c.rect(option.parts[part].grown(-inset), faded(kWhite, .21f * option.hover[part]), radius - inset);
    };

    // Show all values side by side where there is room.
    const int count = int(values.size());
    std::array<float, kParts> widths{};
    float all = 0;
    const ui::TextStyle value = type(.93f * text, kWhite);
    for (int n = 0; n < count; ++n)
        all += widths[std::size_t(n)] = c.measure(value, values[std::size_t(n)]).x;
    const float rest = control.size().x - all;
    option.steps = !count || (!hdr && (rows || r.size().y < 5.6f * m_size.text)) || rest < 1.1f * text * float(count);
    if (option.steps) {
        option.count = 2;
        const Point left(control.min.x + curve, control.center().y), right(control.max.x - curve, control.center().y);
        option.parts[0] = Rect::around(left, Point(high));
        option.parts[1] = Rect::around(right, Point(high));
        highlight(0);
        highlight(1);
        arrowIcon(c, left, .85f * text, kWhite, -1.f);
        arrowIcon(c, right, .85f * text, kWhite);
        if (slider >= 0) {
            const float edge = option.parts[1].min.x;
            const float start = option.parts[0].max.x + .55f * text;
            const float end = edge - 4.1f * text;
            const float y = control.center().y;
            m_track = {{start, control.min.y}, {std::max(start, end), control.max.y}};
            if (end > start + text) {
                const float thumb = glm::mix(start, end, slider);
                c.line({start, y}, {end, y}, faded(kWhite, .24f), .18f * text);
                c.line({start, y}, {thumb, y}, kWhite, .18f * text);
                c.circle({thumb, y}, (m_scrubbing ? .47f : .39f) * text, kWhite);
                buttonText(c, {edge - .24f * text, y}, value, current, 1.f);
                return;
            }
            m_track = {};
        }
        // A long value between arrows that stand close is written smaller.
        ui::TextStyle fitted = value;
        const float room = std::max(1.f, control.size().x - 2 * high);
        fitted.size *= std::min(1.f, room / c.measure(value, current).x);
        buttonText(c, control.center(), fitted, current, .5f);
        return;
    }
    option.count = count;
    float x = control.min.x;
    for (int n = 0; n < count; ++n) {
        const float wide = widths[std::size_t(n)] + rest / float(count);
        option.parts[std::size_t(n)] = Rect::at({x, control.min.y}, {wide, high});
        x += wide;
        if (n != selected) highlight(std::size_t(n));
    }
    if (selected < 0) { // the preset once an option below it differs from all three
        option.from = option.to = 0;
        buttonText(c, {r.max.x - side - .15f * text, top}, type(.93f * text, kGray), "Custom", 1.f);
    } else {
        const Rect& to = option.parts[std::size_t(selected)];
        const float from = to.min.x - control.min.x, until = to.max.x - control.min.x;
        const float part = option.to > 0 ? 1 - std::exp(-18.f * ImGui::GetIO().DeltaTime) : 1.f;
        option.from += (from - option.from) * part;
        option.to += (until - option.to) * part;
        m_glass.rect(c,
                     Rect{{control.min.x + option.from + inset, control.min.y + inset},
                          {control.min.x + option.to - inset, control.max.y - inset}},
                     faded(kWhite, MenuGlass::fill * (.74f + .22f * option.hover[std::size_t(selected)])),
                     radius - inset);
    }
    for (int n = 0; n < count; ++n) {
        const Rect& part = option.parts[std::size_t(n)];
        const float under = selected < 0 ? 0.f
                                         : std::clamp((std::min(part.max.x, control.min.x + option.to) -
                                                       std::max(part.min.x, control.min.x + option.from)) /
                                                          part.size().x,
                                                      0.f, 1.f);
        ui::TextStyle style = value;
        style.color = glm::mix(kWhite, rgb(0), smooth(1.6 * under - .3));
        buttonText(c, part.center(), style, values[std::size_t(n)], .5f);
    }
}

void MainMenu::drawPill(Canvas& c) const {
    const float side = .5f * m_pill.size().y, y = m_pill.center().y;
    const auto percent = std::format("{}%", int(m_shown * 100.f + .001f));
    // Clip in window space, after accounting for the spring on the text vertices.
    const float split = m_pill.center().x + (m_shown - .5f) * m_pill.size().x * pillScale();
    const auto label = [&](float left, float right, Color color) {
        c.list()->PushClipRect({left, 0}, {right, m_window.y}, true);
        const auto text = type(1.05f * m_size.text, color);
        c.text({m_pill.min.x + side, y}, text, m_compiling > 1 ? "Compiling shaders" : "Loading", {0.f, .5f});
        c.text({m_pill.max.x - side, y}, text, percent, {1.f, .5f});
        c.list()->PopClipRect();
    };
    label(0, split, rgb(0x000000));
    label(split, m_window.x, kWhite);
}

void MainMenu::blendBackdrop(app::Frame& frame, bool waiting) {
    auto pass = frame.commands.beginRenderPass(gpu::ColorTarget{
        .texture = frame.target, .load = waiting ? gpu::LoadOp::Clear : gpu::LoadOp::Load});
    if (!pass) return;
    pass.bindPipeline(m_dissolve);
    pass.bindSampler(ShaderStage::Fragment, 0, {m_previous, m_sampler});
    const Point blur = .013f * float(std::min(frame.width, frame.height)) / Point(frame.width, frame.height);
    const glm::vec4 motion(smooth(m_crossing), m_drift, blur);
    pass.pushUniforms(ShaderStage::Fragment, 0, motion);
    pass.draw(3);
}

void MainMenu::render(App& app, app::Frame& frame) {
    if (m_state == State::Game) {
        m_game->render(app, frame);
        return;
    }
    if (m_previous && (m_pixels != glm::uvec2(frame.width, frame.height) || frame.format != m_format ||
                       leaving() >= .5f)) {
        m_previous = {};
        m_crossing = 1;
    }
    m_pixels = {frame.width, frame.height};
    if (frame.format != m_format) {
        if (Result<void> made = makePage(app.device(), frame.format); !made) {
            log::error("cruiser", "main menu: {}", made.error());
            return;
        }
    }
    if (live()) renderBehind(app, frame.commands);
    const bool studio = showingStudio();
    if (studio && !m_show->canRender()) {
        // Keep the last sharp frame until the replacement mesh is ready.
        renderPage(frame);
        return;
    }
    // Keep UI, maps, craft and gameplay at full size.
    auto size = m_pixels;
    if (studio && poolBackdrop()) {
        const float scale = std::min(1.f, 1440.f / float(std::max(size.x, size.y)));
        size = glm::uvec2(glm::ceil(Point(size) * scale));
    }
    if ((studio || showingChart()) && prepareBehind(app, size)) {
        // Swapchain textures are not always sampleable. Keep a sharp source for both passes.
        app::Frame backdrop{frame.commands, m_behind, frame.format, size.x, size.y, m_hdr.output(frame.output)};
        if (studio)
            m_show->render(backdrop, studioView(), m_sails);
        else
            renderPage(backdrop);
        if (m_previous) blendBackdrop(backdrop, false);
        m_glass.filter(frame, m_behind, m_sampler);
        if (studio)
            renderPage(frame);
        else
            frame.commands.blit({.source = {.texture = m_behind},
                                 .destination = {.texture = frame.target},
                                 .filter = gpu::Filter::Nearest});
    } else if (m_previous) {
        // The next survey may still be loading.
        m_glass.filter(frame, m_previous, m_sampler);
        blendBackdrop(frame, true);
    } else
        renderPage(frame);
}

void MainMenu::renderPage(app::Frame& frame) {
    const Point scale = Point(m_pixels) / glm::max(m_window, Point(1));
    const auto placed = [&](const Rect& r) { return glm::vec4(r.center() * scale, r.size() * .5f * scale); };
    PageUniforms p{};
    p.screen = {float(m_pixels.x), float(m_pixels.y), 0, frame.output.hdr() ? frame.output.paperWhite : 0.f};
    p.pill = placed(m_pill);
    p.pill.z *= pillScale();
    p.pill.w *= pillScale();
    // Keep Settings readable while the studio loads, including on a slow first launch.
    p.seen = {0, 0, loading(), m_shown};
    if (m_section == Hdr && settings() > 0) {
        p.samples = placed(m_samples);
        p.calibration = {settings(), m_hdr.output(frame.output).headroom, cardRadius * m_unit * scale.y, 0};
    }
    // Whole squares from the middle, a whole number of pixels each.
    p.turn = {std::max(8.f, std::round(kSquare * m_waveUnit * scale.y)), m_state == State::Turn ? float(m_since) : 0.f,
              0, 0};

    const bool studio = showingStudio() && m_behind;
    if (studio && poolBackdrop()) {
        p.seen.y = -2;
        p.seen.x = smooth(1 - 2 * leaving());
        if (m_page == Page::Conditions) {
            p.seen.y = -3;
            p.chart = placed({m_arrows[0].min, m_arrows[SeaRow].max});
            p.pill = placed({m_title, {m_arrows[SeaRow].max.x, m_title.y + m_titleSize}});
        }
    } else if (studio) {
        // Feather the studio light near the lettering, even when a white roof crosses the frame.
        p.seen.y = -1;
        p.pill = placed(Rect::around(m_title + Point(2.1f, 1.f) * m_titleSize, Point(12, 7) * m_titleSize));
        if (m_single)
            p.chart = placed(m_paintHeading);
        else
            p.chart = placed(Rect::around(.5f * (m_arrows[0].center() + m_arrows[1].center()), Point(540, 334) * m_unit));
    } else if (showingChart()) {
        p.seen.x = home();
        p.chart = m_chart.bounds();
        // Distance of the chart caption from the nearest edge, top on desktop and bottom on phones.
        p.pill.x = m_single ? 1.f : 0.f;
        p.pill.y = (m_single ? m_window.y - m_title.y : m_title.y + m_titleSize + 8 * m_unit) * scale.y;
        p.seen.y = m_chart.chart ? 2.f : 1.f;
        p.turn.z = 1.f / float(m_chart.texture().desc().width);
        p.turn.w = m_chart.cell();
        p.screen.z = m_preview == 0 ? 1.f : 3.f;
    }
    gpu::RenderPass pass =
        frame.commands.beginRenderPass(gpu::ColorTarget{.texture = frame.target, .load = gpu::LoadOp::DontCare});
    if (!pass) return;
    pass.bindPipeline(m_pipeline);
    pass.bindSampler(ShaderStage::Fragment, 0,
                     {showingChart()                                   ? m_chart.texture()
                      : (studio || m_state == State::Turn) && m_behind ? m_behind
                                                                       : m_blank,
                      m_sampler});
    pass.pushUniforms(ShaderStage::Fragment, 0, p);
    pass.draw(3);
}

void MainMenu::shutdown(App& app) {
    if (m_settings && m_scrubbing) m_hdr.save(app);
    // Closed while loading: what is half made goes with its destructors.
    m_slices.stop();
    m_show.reset();
    compileOnWorkers(app.device(), nullptr);
    if (m_made) m_game->shutdown(app);
}

std::optional<double> MainMenu::scenarioValue(std::string_view name) const {
    if (name == "main_menu") return double(m_state != State::Game);
    if (name == "menu_state") return double(m_state);
    if (name == "map_picked") return onMap() && m_chart.departure(m_preview).has_value();
    if (name == "map_invalid") return m_chart.invalid();
    if (name == "map_light_label") return showingChart() && m_chart.lighthouseLabel();
    if (name == "map_buoy_label") return showingChart() && m_chart.buoyLabel();
    if (name == "map_layers_open") return showingChart() && m_chart.layersOpen();
    if (name == "map_places") return m_chart.enabled(MenuChart::Places);
    if (name == "map_buoys") return m_chart.enabled(MenuChart::Buoys);
    if (name == "map_depths") return m_chart.enabled(MenuChart::Depths);
    if (name == "map_custom") return m_graphics && m_graphics->departure.has_value();
    if (name == "menu_water") return showingStudio();
    if (m_show && m_show->conditions()) {
        if (name == "preview_wind") return m_show->conditions()->wind();
        if (name == "preview_elevation") return m_show->conditions()->elevation();
        if (name == "preview_precipitation") return m_show->conditions()->precipitation();
        if (name == "preview_rain") return m_show->conditions()->drops;
        if (name == "preview_snow") return m_show->conditions()->flakes;
    }
    if (name == "menu_emblem") return showingStudio() && m_show->showingEmblem();
    if (name == "menu_transition") return showingStudio() ? std::min(m_crossing, m_show->travel()) : m_crossing;
    if (name == "menu_dissolve") return bool(m_previous);
    if (name == "menu_camera_x") return showingStudio() ? m_show->cameraX() : 0;
    if (name == "menu_emblem_in_view") return showingStudio() && m_show->emblemInView();
    if (name == "menu_emblem_shot") return showingStudio() ? m_show->emblemShot() : -1;
    if (name == "map_scene") return onMap() ? m_preview : -1;
    if (m_graphics) {
        const auto& w = m_graphics->weather;
        if (name == "menu_preset") return w.custom() ? -1 : w.preset;
        if (name == "menu_minute") return w.minute;
        if (name == "menu_sky") return w.sky;
        if (name == "menu_sea") return w.sea;
    }
    if (name == "map_ready") return showingChart();
    if (name == "map_chart") return m_chart.chart;
    if (name == "map_centred") return showingChart() && m_chart.centreError() < .5f;
    if (name == "map_clear") return showingChart() && m_chart.validStart();
    if (name == "map_pad") return m_chart.usingPad();
    if (name == "map_zoom") return m_chart.magnification();
    if (name == "menu_page") return double(m_page);
    if (name == "menu_boat") return m_boat;
    if (name == "menu_scene") return m_scene;
    if (name == "show_ready") return (m_page == Page::Boats || m_page == Page::Customize) && showingStudio() && m_show->ready();
    if (name == "show_overview") return m_show ? m_show->overview() : 0;
    if (name == "show_frame_y") {
        const auto bounds = studioView();
        return .5 * (bounds.x + bounds.y);
    }
    if (name == "menu_alternate") return m_graphics->paint[showBoats[m_boat].model];
    if (name == "show_lamps") return m_show ? m_show->litCircuits() : 0;
    if (name == "show_boat") return m_show ? m_show->displayedBoat() : BoatShow::empty;
    if (name == "show_distance") return m_show ? m_show->distance() : 0;
    if (name == "show_pitch") return m_show ? m_show->pitch() : 0;
    if (name == "show_target_x") return m_show ? m_show->focus().x : 0;
    if (name == "show_target_y") return m_show ? m_show->focus().y : 0;
    if (name == "show_target_z") return m_show ? m_show->focus().z : 0;
    if (name == "show_time") return m_show ? m_show->time() : 0;
    if (name == "menu_highlight") return m_focus < navItems() ? m_cardLit[m_focus] : 0.f;
    if (name == "menu_press") return m_focus < navItems() ? m_press[m_focus].value : 0.f;
    if (name == "menu_focus") return m_settings ? m_option : m_focus;
    if (name == "menu_controls") return m_settings && m_section == Controls;
    if (name == "menu_hdr") return m_settings && m_section == Hdr;
    if (name == "menu_settings") return double(m_settings);
    if (name == "loading_progress") return m_shown;
    if (name == "loading_screen") return m_state == State::Game ? 0 : loading(); // how much of it stands there
    if (name.starts_with("option_") && m_graphics) { // the value chosen in a row, in the order of CruiserMenu
        const int row = name.size() == 8 ? name[7] - 'a' : -1;
        if (m_section == Hdr) {
            if (row == Output) return int(m_hdrMode);
            if (row == Highlights) return m_hdr.highlights;
            return std::nullopt;
        }
        return row >= 0 && row < optionCount()
                   ? std::optional<double>(m_section == Controls ? m_controls[row] : m_graphics->chosen(row))
                   : std::nullopt;
    }
    if (name == "pause_menu" && m_made) return m_game->scenarioValue(name); // also while the page hides it
    return m_state == State::Game ? m_game->scenarioValue(name) : std::nullopt;
}

std::optional<glm::vec2> MainMenu::scenarioPoint(std::string_view name) const {
    if (m_state == State::Game) return m_game->scenarioPoint(name);
    if (showingChart() && name == "map_water")
        return m_chart.location(m_preview == 0   ? Point(420, -3300)
                                : m_preview == 1 ? Point(85, 30)
                                                 : Point(-260, -370));
    if (showingChart() && m_preview == 0 && name == "map_light") return m_chart.lighthouse();
    if (showingChart() && name == "map_land") return m_chart.location({0, -4800});
    if (showingChart() && m_preview == 0 && name == "map_buoy") return m_chart.buoy(0);
    if (name == "map_layers") return m_chart.control(MenuChart::Layers);
    if (name == "layer_places") return m_chart.layerControl(MenuChart::Places);
    if (name == "layer_buoys") return m_chart.layerControl(MenuChart::Buoys);
    if (name == "layer_depths") return m_chart.layerControl(MenuChart::Depths);
    if (name == "map_view") return m_chart.control(MenuChart::View);
    if (name == "zoom_out") return m_chart.control(MenuChart::ZoomOut);
    if (name == "zoom_in") return m_chart.control(MenuChart::ZoomIn);
    const bool home = m_page == Page::Home && !m_settings;
    if (home && name == "start") return m_cards[Start].center();
    if (home && name == "boat") return m_cards[SelectBoat].center();
    if (name == "customize" && canCustomize()) return m_cards[kCustomizeRow].center();
    if (m_page == Page::Conditions) {
        constexpr std::string_view names[]{"day", "dawn", "sunset", "night", "storm"};
        for (int i = 0; i < TimeRow; ++i)
            if (name == names[i]) return m_arrows[i].center();
        if (name == "time_track") return m_track.center();
        if (name == "later") return m_weatherRows[0].parts[1].center();
        if (name == "next_sky") return m_weatherRows[1].parts[1].center();
        if (name == "next_sea" && !m_graphics->weather.stormy()) return m_weatherRows[2].parts[1].center();
    }
    if (name == "apex" && m_page == Page::Customize && showBoats[m_boat].model == ShowModel::Squall)
        return m_arrows[2].center();
    if (name == "mint" && m_page == Page::Customize && showBoats[m_boat].model == ShowModel::Squall)
        return m_arrows[3].center();
    if (name == "sakura" && m_page == Page::Customize && showBoats[m_boat].model == ShowModel::Jet)
        return m_arrows[2].center();
    if (m_page == Page::Customize && showBoats[m_boat].model == ShowModel::Pilot) {
        if (name == "marigold") return m_arrows[2].center();
        if (name == "breakwater") return m_arrows[3].center();
        if (name == "sea_green") return m_arrows[4].center();
    }
    if (name == "original" && m_page == Page::Customize) return m_arrows[0].center();
    if (name == "alternate" && m_page == Page::Customize) return m_arrows[1].center();
    if (name == "prev") return m_arrows[0].center();
    if (name == "next") return m_arrows[1].center();
    if (home && name == "scene") return m_cards[SelectScene].center();
    if (home && name == "settings") return m_cards[Settings].center();
    if (home && name == "quit" && m_canQuit) return m_cards[Quit].center();
    if (name == "graphics") return m_tabs[Graphics].center();
    if (name == "controls") return m_tabs[Controls].center();
    if (name == "hdr") return m_tabs[Hdr].center();
    if (m_settings && m_section == Hdr) {
        if (name == "hdr_min") return Point(m_track.min.x + 1, m_track.center().y);
        if (name == "hdr_mid") return m_track.center();
        if (name == "hdr_max") return Point(m_track.max.x - 1, m_track.center().y);
    }
    if (!home && name == "back") return m_settings ? m_tabs[Back].center() : m_cards[kBackRow].center();
    // The label between the two render scale arrows is inert.
    if (name == "scale_label" && m_settings && m_options[1].steps)
        return .5f * (m_options[1].parts[0].center() + m_options[1].parts[1].center());
    // option_b2: the third thing to press on the second option's card.
    if (name.starts_with("option_") && name.size() == 9) {
        const int row = name[7] - 'a', part = name[8] - '0';
        if (row >= 0 && row < optionCount() && part >= 0 && part < m_options[std::size_t(row)].count)
            return m_options[std::size_t(row)].parts[std::size_t(part)].center();
    }
    return std::nullopt;
}

app::ScenarioExec MainMenu::scenarioCommand(App& app, const app::ScenarioCommand& command) {
    return m_state == State::Game ? m_game->scenarioCommand(app, command) : app::ScenarioExec::Unknown;
}

std::string MainMenu::perfDetails(App& app) {
    return m_state == State::Game ? m_game->perfDetails(app) : std::string{};
}

} // namespace demo
