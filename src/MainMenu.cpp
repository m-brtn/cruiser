#include "MainMenu.h"

#include "sections/CruiserMenu.h"

#include <demo_menu_shaders.h>

#include <quench/app/Input.h>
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

// The journal's colours.
constexpr auto kInk = rgb(0x10191d), kNavy = rgb(0x071e28), kWhite = rgb(0xffffff), kMint = rgb(0x8af6d6);
constexpr auto kGray = rgb(0x556770), kPale = rgb(0xeff4f2), kSea = rgb(0x12bea0), kDepth = rgb(0x3a8b7d);
constexpr double kLeave = .45, kSettle = .35, kTurn = 1.65, kHud = .45;
constexpr float kLeastLoad = 1.6f; // seconds the numbers take at least
constexpr float kSquare = 80.f;    // design points
constexpr float kOver = .34f;      // seconds from one page to the other

// The shore of the journal's chart.svg, for shaders/menu.hlsl.
constexpr std::array<float, 56> kCoast{
    -359.1f, -358.6f, -360.8f, -354.7f, -341.f,  -331.2f, -331.3f, -333.2f, -326.3f, -312.4f, -303.3f, -303.9f,
    -305.5f, -297.8f, -283.9f, -275.5f, -276.6f, -283.1f, -288.f,  -290.9f, -290.1f, -279.7f, -268.2f, -264.4f,
    -263.f,  -257.3f, -249.3f, -246.9f, -249.f,  -246.9f, -240.1f, -243.4f, -250.8f, -258.1f, -258.8f, -261.6f,
    -269.3f, -281.2f, -283.8f, -295.9f, -313.5f, -324.9f, -327.1f, -330.1f, -342.9f, -360.5f, -371.1f, -372.9f,
    -376.5f, -390.f,  -407.4f, -417.3f, -418.8f, -423.f,  -437.1f, -454.3f};

struct PageUniforms {
    glm::vec4 screen, start, settings, pill, chart, radar, seen, turn;
    std::array<float, 56> coast;
};

float smooth(double t) {
    const float x = float(std::clamp(t, 0., 1.));
    return x * x * (3 - 2 * x);
}
Color faded(const Color& c, float alpha) { return {glm::vec3(c), c.a * alpha}; }

// A heading, its letters closer together than the font sets them. Returns its width.
float heading(Canvas& c, Point at, const ui::TextStyle& style, std::string_view text) {
    const float closer = -.03f * style.size;
    ImDrawList& list = *c.list();
    const int first = list.VtxBuffer.Size;
    const float width = c.text(at, style, text, {0.f, .5f}).x;
    int letter = 0, vertex = first;
    for (const char sign : text) {
        if (sign != ' ') // which has no shape
            for (int i = 0; i < 4 && vertex < list.VtxBuffer.Size; ++i)
                list.VtxBuffer[vertex++].pos.x += closer * float(letter);
        ++letter;
    }
    return width + closer * float(text.size() - 1);
}

// ---- icons, `s` high and wide around `at`
void arrowIcon(Canvas& c, Point at, float s, const Color& ink, float way = 1.f) {
    const float w = .11f * s;
    c.line(at - Point(.40f * s * way, 0), at + Point(.38f * s * way, 0), ink, w);
    c.polyline(
        std::array{at + Point(.08f * way, -.32f) * s, at + Point(.40f * way, 0) * s, at + Point(.08f * way, .32f) * s},
        ink, w, false);
}
void crossIcon(Canvas& c, Point at, float s, const Color& ink) {
    for (const float side : {-1.f, 1.f})
        c.line(at - Point(.3f, .3f * side) * s, at + Point(.3f, .3f * side) * s, ink, .11f * s);
}
void compassIcon(Canvas& c, Point at, float s, const Color& ink) {
    c.ring(at, .44f * s, ink, .09f * s);
    c.polyline(std::array{at + Point(.19f, -.19f) * s, at + Point(.08f, .08f) * s, at + Point(-.19f, .19f) * s,
                          at + Point(-.08f, -.08f) * s},
               ink, .09f * s, true);
}
void slidersIcon(Canvas& c, Point at, float s, const Color& ink) {
    constexpr std::array kKnobs{.16f, -.18f, .04f};
    for (int i = 0; i < 3; ++i) {
        const Point middle = at + Point(0, .31f * float(i - 1)) * s;
        const float knob = kKnobs[std::size_t(i)] * s, r = .11f * s, w = .09f * s;
        c.line(middle - Point(.44f * s, 0), middle + Point(knob - r, 0), ink, w);
        c.line(middle + Point(knob + r, 0), middle + Point(.44f * s, 0), ink, w);
        c.ring(middle + Point(knob, 0), r, ink, w);
    }
}
// The arrow of the charts, 33 high in their units, turned clockwise.
void vesselIcon(Canvas& c, Point at, float unit, float degrees, const Color& ink) {
    const float a = glm::radians(degrees), cosine = std::cos(a), sine = std::sin(a);
    std::array arrow{Point(0, -19), Point(12, 14), Point(0, 9), Point(-12, 14)};
    for (Point& p : arrow) p = at + unit * Point(cosine * p.x - sine * p.y, sine * p.x + cosine * p.y);
    c.polygon(arrow, ink);
}

// Dashes of 5 and gaps of 4 along `route`, `gone` units on their way to its end.
void dashes(Canvas& c, std::span<const Point> route, float gone, Point origin, float u, float wide, const Color& ink) {
    constexpr float kDash = 5.f, kPeriod = 9.f;
    float walked = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const float length = glm::distance(route[i - 1], route[i]);
        const Point way = (route[i] - route[i - 1]) / length;
        for (float from = std::floor((walked - gone) / kPeriod) * kPeriod + gone; from < walked + length;
             from += kPeriod) {
            const float a = std::max(from - walked, 0.f), b = std::min(from + kDash - walked, length);
            if (a >= b) continue;
            c.line(origin + (route[i - 1] + way * a) * u, origin + (route[i - 1] + way * b) * u, ink, wide);
        }
        walked += length;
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
    : m_game([&] {
          m_isles = flags.section == "isles";
          return std::move(flags);
      }()),
      m_always(always) {}

Result<void> MainMenu::init(App& app) {
    // An automated run has nobody to press Start.
    const bool automated = app.deterministic() || std::ranges::any_of(app.arguments(), [](const std::string& a) {
                               return a.starts_with("--quit-after");
                           });
    if (automated && !m_always) {
        if (Result<void> made = m_game.init(app); !made) return made;
        m_made = true;
        m_state = State::Game;
        m_since = kHud;
        return {};
    }
    if (app.window()) SDL_SetWindowTitle(app.window(), QUENCH_GAME_NAME);
    m_font = ui::addFont("cruiser", {"fonts/Manrope-Bold.ttf"});
    m_canQuit = !app.mobile();
    m_graphics = std::make_shared<CruiserMenu>();
    m_graphics->isles = m_graphics->woods = m_isles; // the great bay has the trees whose distance can be chosen
    m_graphics->init(app);
    m_game.graphics(m_graphics);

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
    m_pipeline = std::move(*pipeline);
    m_format = format;
    return {};
}

float MainMenu::leaving() const {
    return m_state == State::Page ? 0.f : m_state == State::Leave ? float(m_since / kLeave) : 1.f;
}
float MainMenu::home() const { return smooth(1 - 2 * m_over) * smooth(1 - 2 * leaving()); }
float MainMenu::settings() const { return smooth(2 * m_over - 1) * smooth(1 - 2 * leaving()); }
float MainMenu::loading() const {
    const float out = m_state < State::Settle    ? 1.f
                      : m_state == State::Settle ? 1 - smooth(m_since / (.85 * kSettle))
                                                 : 0.f;
    return smooth(2 * leaving() - 1) * out;
}
float MainMenu::entered(int i) const {
    return ui::easeOutCubic(float(std::clamp((m_time - .06 - .08 * i) / .55, 0., 1.)));
}
Rect MainMenu::card(int i) const {
    const Rect& r = m_cards[std::size_t(i)];
    const float up = m_held == i && !m_settings ? 0.f : m_size.lift * m_lit[std::size_t(i)];
    return Rect::at(r.min + Point(0, 5.f * m_size.lift * (1 - entered(i)) - up), r.size());
}

void MainMenu::go(State state) {
    m_state = state;
    m_since = 0;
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
    m_size = {.pad = size(20, 3.08f, 56),
              .gap = size(12, 1.42f, 26),
              .round = size(21, 1.86f, 32),
              .inset = size(20, 2.4f, 42),
              .title = size(34, 3.3f, 60),
              .text = size(15, 1.15f, 20),
              .small = size(12, .92f, 16),
              .lift = size(4, .32f, 6)};
    const Rect page{{float(safe.x) + m_size.pad, float(safe.y) + m_size.pad},
                    {float(safe.x + safe.width) - m_size.pad, float(safe.y + safe.height) - m_size.pad}};
    const float gap = m_size.gap, strip = m_canQuit ? size(60, 6.4f, 124) : -gap;
    if (tall) {
        const float whole = page.size().y - strip - gap, start = std::round(.6f * (whole - gap));
        m_cards[Start] = Rect::at(page.min, {page.size().x, start});
        m_cards[Settings] = Rect::at({page.min.x, page.min.y + start + gap}, {page.size().x, whole - start - gap});
    } else {
        const float start = std::round((page.size().x - gap) * 7.f / 12.f);
        m_cards[Start] = Rect::at(page.min, {start, page.size().y});
        m_cards[Settings] = {{page.min.x + start + gap, page.min.y}, {page.max.x, page.max.y - strip - gap}};
    }
    m_cards[Quit] = m_canQuit ? Rect{{m_cards[Settings].min.x, m_cards[Settings].max.y + gap}, page.max} : Rect{};

    // The chart hangs in the top right corner of its card and is lower on a high one. The radar stands at the right.
    const Rect &start = m_cards[Start], &settings = m_cards[Settings];
    m_chartUnit = std::max(start.size().x / 489.f, .76f * start.size().y / 292.f);
    m_chart = {start.max.x, start.min.y + .5f * std::max(0.f, start.size().y - 292.f * m_chartUnit)};
    m_radarUnit = 1.08f * std::max(settings.size().x / 489.f, .7f * settings.size().y / 292.f);
    m_radar = {settings.max.x - 60.f * m_radarUnit, settings.min.y + .55f * settings.size().y};

    m_pill = Rect::around(.5f * m_window, {size(268, 22, 440), size(52, 4.6f, 88)});

    // The options: a grid of three columns, or lines on a phone held upright.
    const float head = size(44, 3.9f, 72);
    m_back = Rect::at(page.min, {std::max(m_back.size().x, head), head});
    const int count = m_graphics->optionCount(), columns = m_window.x < 600 ? 1 : tall ? 2 : 3;
    const int lines = (count + columns - 1) / columns;
    const float top = page.min.y + head + gap, between = columns == 1 ? 8.f : gap;
    const Point cell((page.size().x - between * float(columns - 1)) / float(columns),
                     std::min((page.max.y - top - between * float(lines - 1)) / float(lines), 12.f * m_size.text));
    m_rows = cell.y < 5.6f * m_size.text;
    for (int i = 0; i < count; ++i)
        m_options[std::size_t(i)].card = Rect::at(
            {page.min.x + float(i % columns) * (cell.x + between), top + float(i / columns) * (cell.y + between)},
            cell);
}

int MainMenu::items() const { return m_settings ? m_graphics->optionCount() + 1 : m_canQuit ? Cards : Quit; }
Rect MainMenu::item(int i) const {
    if (!m_settings) return m_cards[std::size_t(i)];
    return i == m_graphics->optionCount() ? m_back : m_options[std::size_t(i)].card;
}

int MainMenu::beside(int from, glm::ivec2 way) const {
    const Rect here = item(from);
    const Point to(way);
    int best = -1;
    float least = 1e9f;
    for (int i = 0; i < items(); ++i) {
        const Rect r = item(i);
        const float ahead = glm::dot(way.x + way.y > 0 ? r.min - here.max : here.min - r.max, glm::abs(to));
        if (i == from || ahead < -1.f) continue;
        const Point off = glm::abs(r.center() - here.center()) * (1.f - glm::abs(to));
        if (const float far = ahead + 2.f * (off.x + off.y); far < least) {
            least = far;
            best = i;
        }
    }
    // Up and down go through all cards also where none lies above or below.
    if (best < 0 && way.y != 0 && !m_settings) best = std::clamp(from + way.y, 0, items() - 1);
    return best;
}

void MainMenu::show(bool settings) {
    m_settings = settings;
    m_hover = m_held = -1;
}

// `part`: what was pressed on an option's card (-1: the card itself). `way`: the keys go on or back.
void MainMenu::act(App& app, int i, int part, int way) {
    if (!m_settings) {
        if (i == Quit) return app.quit(0);
        // The window may have grown since the menu opened, and a new player's render scale follows it.
        if (!m_changed) m_graphics->init(app);
        if (i == Settings) return show(true);
        go(State::Leave);
        return;
    }
    if (i == m_graphics->optionCount()) return show(false);
    const Option& option = m_options[std::size_t(i)];
    if (m_graphics->optionOff(i) || (way == 0 && part < 0)) return;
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
    int& focus = m_settings ? m_option : m_focus;
    const auto under = [&](Point p) {
        for (int i = 0; i < items(); ++i)
            if (item(i).contains(p)) return i;
        return -1;
    };
    const auto partUnder = [&](Point p) {
        if (!m_settings || m_held < 0 || m_held >= m_graphics->optionCount()) return -1;
        const Option& option = m_options[std::size_t(m_held)];
        for (int i = 0; i < option.count; ++i)
            if (option.parts[std::size_t(i)].contains(p)) return i;
        return -1;
    };
    const auto press = [&](Point p) {
        m_keys = false;
        m_held = under(p);
        m_part = partUnder(p);
        if (m_held >= 0) focus = m_held;
    };
    const auto lift = [&](Point p) {
        const int held = m_held, part = partUnder(p);
        m_held = -1;
        if (held < 0 || under(p) != held || part != m_part) return false;
        act(app, held, part, 0);
        return true;
    };
    if (!in.mouseFromTouch()) {
        const Point p = in.mousePosition();
        if (glm::length(in.mouseDelta()) > 0.f) {
            m_keys = false;
            m_hover = under(p);
            if (m_hover >= 0) focus = m_hover;
        }
        if (in.mousePressed(app::MouseButton::Left)) press(p);
        if (in.mouseReleased(app::MouseButton::Left) && lift(p)) return;
    }
    if (!in.fingers().empty()) {
        const app::Finger& f = in.fingers().front();
        m_hover = -1;
        if (f.pressed) press(f.position);
        if (f.released && lift(f.position)) return;
    }
    using Pad = app::GamepadButton;
    const auto pressed = [&](std::initializer_list<int> keys, Pad button) {
        return std::ranges::any_of(keys, [&](int key) { return in.keyPressed(key); }) || in.gamepadPressed(button);
    };
    const auto move = [&](int to) {
        m_keys = true;
        m_hover = -1;
        if (to >= 0) focus = to;
    };
    if (pressed({SDL_SCANCODE_RIGHT}, Pad::DpadRight)) move(beside(focus, {1, 0}));
    if (pressed({SDL_SCANCODE_LEFT}, Pad::DpadLeft)) move(beside(focus, {-1, 0}));
    if (pressed({SDL_SCANCODE_DOWN}, Pad::DpadDown)) move(beside(focus, {0, 1}));
    if (pressed({SDL_SCANCODE_UP}, Pad::DpadUp)) move(beside(focus, {0, -1}));
    const bool shift = in.keyDown(SDL_SCANCODE_LSHIFT) || in.keyDown(SDL_SCANCODE_RSHIFT);
    if (in.keyPressed(SDL_SCANCODE_TAB)) move((focus + items() + (shift ? -1 : 1)) % items());
    if (m_settings ? pressed({SDL_SCANCODE_ESCAPE}, Pad::East) : m_canQuit && in.keyPressed(SDL_SCANCODE_ESCAPE))
        return m_settings ? show(false) : app.quit(0);
    const bool back = in.gamepadPressed(Pad::West);
    if (back || pressed({SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_SPACE}, Pad::South)) {
        m_keys = true;
        act(app, focus, -1, back || shift ? -1 : 1);
    }
}

void MainMenu::renderBehind(App& app, gpu::CommandBuffer& commands) {
    if (!m_behind || m_behind.desc().width != m_pixels.x || m_behind.desc().height != m_pixels.y ||
        m_behind.desc().format != app.swapchainFormat()) {
        auto made = app.device().createTexture({.format = app.swapchainFormat(),
                                                .usage = gpu::TextureUsage::Sampled | gpu::TextureUsage::ColorTarget,
                                                .width = m_pixels.x,
                                                .height = m_pixels.y,
                                                .name = "game behind the squares"});
        if (!made) {
            log::error("cruiser", "loading screen: {}", made.error());
            return;
        }
        m_behind = std::move(*made);
    }
    app::Frame frame{commands, m_behind, app.swapchainFormat(), m_pixels.x, m_pixels.y, app.output()};
    m_game.render(app, frame);
}

void MainMenu::load(App& app) {
    const auto begun = std::chrono::steady_clock::now();
    const auto spent = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count(); };
    m_target = .08f;
    if (Result<void> made = m_game.init(app); !made) {
        m_error = made.error();
        return;
    }
    m_made = true;
    m_target = .55f;
    m_game.cover(true);
    const double from = m_since; // stands still while the window is minimized
    log::info("cruiser", "loading: the game is made after {:.2f} s", spent());
    // The first frames ask for models, textures and pipelines. Nobody sees them.
    double most = 1;
    int still = 0;
    while (still < 6 && m_since - from < 60 && m_hidden < 6000) {
        Slices::breathe(true);
        for (int tick = 0; tick < 2; ++tick) m_game.fixedStep(app, 1. / 120.);
        m_game.update(app, 1. / 60.);
        Slices::breathe();
        gpu::CommandBuffer commands = app.device().acquireCommandBuffer();
        if (!commands) break;
        renderBehind(app, commands);
        (void)commands.submit();
        const double left = m_game.scenarioValue("assets_loading").value_or(0);
        const bool land = m_game.scenarioValue("bay_ready").value_or(1) != 0;
        most = std::max(most, left);
        ++m_hidden;
        const float frames = std::min(float(m_hidden) / 24.f, 1.f), files = float(1. - left / most);
        m_target = std::max(m_target, .55f + .43f * (.5f * frames + .35f * files * frames + .15f * float(land)));
        still = m_hidden >= 24 && left == 0 && land ? still + 1 : 0;
    }
    m_target = 1.f;
    log::info("cruiser", "loading: ready after {:.2f} s, {} hidden frames, longest slice {:.0f} ms", spent(), m_hidden,
              m_longest * 1000);
}

void MainMenu::fixedStep(App& app, double dt) {
    if (live()) m_game.fixedStep(app, dt);
}

void MainMenu::update(App& app, double frameDt) {
    // A frame that waited for something is not a jump of the animation.
    const float dt = float(std::min(frameDt, .05));
    m_since += dt;
    if (m_state == State::Game) return m_game.update(app, frameDt);

    m_time += dt;
    layout(app);
    const auto towards = [&](float& v, float to, float rate) { v += (to - v) * (1 - std::exp(-rate * dt)); };
    for (int i = 0; i < Cards; ++i) towards(m_lit[std::size_t(i)], !m_settings && m_hover == i ? 1.f : 0.f, 14);
    const int count = m_graphics->optionCount();
    for (int i = 0; i < count; ++i) towards(m_options[std::size_t(i)].lit, m_settings && m_hover == i ? 1.f : 0.f, 14);
    towards(m_backLit, m_settings && m_hover == count ? 1.f : 0.f, 14);
    m_over = std::clamp(m_over + (m_settings ? dt : -dt) / kOver, 0.f, 1.f);

    switch (m_state) {
    case State::Page: choose(app); break;
    case State::Leave:
        if (m_since < kLeave) break;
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
        }
        // The numbers never jump: they slow down before what is not loaded yet and gather speed again.
        const float full = 1.f / kLeastLoad;
        towards(m_pace, m_target >= 1.f ? full : std::min(full, 3.f * (m_target - m_shown) + .02f), 4);
        m_shown = std::min(m_target, m_shown + m_pace * dt);
        if (!m_slices.running() && m_shown >= 1.f && m_since > kLeastLoad + .25) go(State::Settle);
        break;
    }
    case State::Settle:
        m_game.update(app, dt);
        if (m_since < kSettle) break;
        m_game.cover(false);
        go(State::Turn);
        break;
    case State::Turn:
        m_game.update(app, dt);
        app.audio().setBusVolume({}, smooth(m_since / kTurn));
        if (m_since >= kTurn) {
            app.audio().setBusVolume({}, 1.f);
            go(State::Game);
        }
        break;
    case State::Game: break;
    }
}

void MainMenu::ui(App& app) {
    if (m_state == State::Game) {
        m_game.ui(app);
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
    if (const float seen = home(); seen > 0) {
        for (int i = 0; i < Cards; ++i) {
            if (i == Quit && !m_canQuit) continue;
            const auto fade = c.transform(card(i).center(), 0, 1.f, seen * entered(i));
            if (i == Start)
                drawStart(c);
            else if (i == Settings)
                drawSettings(c);
            else
                drawQuit(c);
            if (m_keys && m_focus == i) ring(c, card(i), m_size.round);
        }
    }
    if (const float seen = settings(); seen > 0) {
        const auto fade = c.transform(.5f * m_window, 0, 1.f, seen);
        drawOptions(c);
    }
    if (const float seen = loading(); seen > 0) {
        const auto fade = c.transform(.5f * m_window, 0, 1.f, seen);
        drawPill(c);
    }
}

// `size`: of the letters, as in the journal's styles. ImGui's is the height of the font's line.
ui::TextStyle MainMenu::type(float size, const Color& color) const {
    return {.font = m_font, .size = 1.366f * size, .color = color};
}
// Around what the keys and buttons choose.
void MainMenu::ring(Canvas& c, const Rect& r, float round) const {
    const float off = std::min(.32f * m_size.gap, 6.f), wide = std::max(2.f, .4f * off);
    c.frame(r.grown(off + .5f * wide), kInk, wide, round + off);
}

void MainMenu::drawStart(Canvas& c) const {
    const Rect r = card(Start);
    const float k = m_chartUnit, u = std::clamp(m_size.small / 12.f, 1.f, k), lit = m_lit[Start];
    const Point left = r.min + Point(m_size.inset);

    // On the chart: depths and the route to the boat.
    const Point corner = m_chart + (r.min - m_cards[Start].min);
    const auto at = [&](float x, float y) { return corner + Point(x - 489.f, y) * k; };
    const Rect words{r.min, left + Point(3.f, 2.2f) * m_size.title};
    for (const auto& [x, y, depth] :
         {std::tuple{178.f, 133.f, "12.4"}, {244.f, 70.f, "8.3"}, {325.f, 113.f, "6.7"}, {431.f, 181.f, "3.2"}})
        if (const Point p = at(x, y); !words.contains(p) && r.grown(-m_size.inset).contains(p))
            c.text(p, type(.92f * m_size.small, kDepth), depth, {.5f, .5f});
    constexpr std::array kRoute{Point(228, 183), Point(289, 137), Point(329, 156), Point(383, 82)};
    const Point boat = at(kRoute.back().x, kRoute.back().y);
    c.circle(boat, 33.f * k, rgb(0x0ac3a1, .16f));
    c.ring(boat, 33.f * k, faded(kInk, .36f), u);
    dashes(c, kRoute, 4.f * float(m_time), at(0, 0), k, 1.7f * u, faded(kInk, .76f));
    for (std::size_t i = 0; i + 1 < kRoute.size(); ++i) {
        const Point p = at(kRoute[i].x, kRoute[i].y);
        c.circle(p, 4.6f * u, kMint);
        c.ring(p, 4.6f * u, kInk, 1.8f * u);
    }
    vesselIcon(c, boat, .95f * k, 37, kInk);

    const float icon = 1.5f * m_size.small;
    compassIcon(c, left + Point(.5f * icon), icon, kInk);
    c.text(left + Point(1.6f * icon, .5f * icon), type(m_size.small, kInk), m_isles ? "GREAT BAY" : "HOME LAGOON",
           {0.f, .5f});
    heading(c, left + Point(-.03f * m_size.title, icon + 1.05f * m_size.title), type(1.25f * m_size.title, kInk),
            "Start");

    // The dark pill of the chart's switch.
    const float high = 2.9f * m_size.text;
    const ui::TextStyle text = type(m_size.text, glm::mix(kWhite, kInk, lit));
    const float word = c.measure(text, "Play").x;
    const Rect button =
        Rect::at({left.x, r.max.y - m_size.inset - high}, {word + 2.55f * high * .5f + 1.9f * m_size.text, high});
    c.rect(button, glm::mix(kNavy, kWhite, lit), .5f * high);
    const float y = button.center().y;
    c.text({button.min.x + .5f * high, y}, text, "Play", {0.f, .5f});
    arrowIcon(c, {button.max.x - .5f * high - .4f * m_size.text, y}, m_size.text, glm::mix(kMint, kInk, lit));
}

void MainMenu::drawSettings(Canvas& c) const {
    const Rect r = card(Settings);
    const float k = m_radarUnit, lit = m_lit[Settings];
    const Point left = r.min + Point(m_size.inset), middle = m_radar + (r.min - m_cards[Settings].min);
    const auto at = [&](float x, float y) { return middle + Point(x, y) * k; };

    vesselIcon(c, at(0, 0), .55f * k, 0, kWhite);
    const Rect inside = r.grown(-10.f * k);
    if (inside.contains(at(-13, -76))) c.circle(at(-13, -76), 3.6f * k, kMint);
    if (inside.contains(at(39.5f, -56.5f))) c.circle(at(39.5f, -56.5f), 3.6f * k, rgb(0xff916e));
    const Point other = at(-20, -45);
    c.circle(other, 10.f * k, faded(kMint, .11f));
    c.line(other, at(0, -58), faded(kMint, .88f), 1.4f * k);
    vesselIcon(c, other, .42f * k, 57, kMint);
    for (const auto& [x, y, name] :
         {std::tuple{-91.7f, -101.f, "N"}, {101.8f, -91.f, "E"}, {91.7f, 102.f, "S"}, {-101.8f, 92.f, "W"}})
        if (const Point p = at(x, y); inside.contains(p))
            c.text(p, type(12.f * k, name[0] == 'N' ? kMint : faded(kWhite, .8f)), name, {.5f, .5f});

    const float icon = 1.5f * m_size.small;
    slidersIcon(c, left + Point(.5f * icon), icon, kMint);
    c.text(left + Point(1.6f * icon, .5f * icon), type(m_size.small, kWhite), "GRAPHICS", {0.f, .5f});
    heading(c, left + Point(-.03f * m_size.title, icon + .95f * m_size.title), type(m_size.title, kWhite), "Settings");

    // The mint pill of the vessel's card.
    const float high = 2.9f * m_size.text;
    const ui::TextStyle text = type(m_size.text, kInk);
    const Rect button = Rect::at({left.x, r.max.y - m_size.inset - high},
                                 {c.measure(text, "Adjust").x + 1.275f * high + 1.9f * m_size.text, high});
    c.rect(button, glm::mix(kMint, kWhite, lit), .5f * high);
    const float y = button.center().y;
    c.text({button.min.x + .5f * high, y}, text, "Adjust", {0.f, .5f});
    arrowIcon(c, {button.max.x - .5f * high - .4f * m_size.text, y}, m_size.text, kInk);
}

void MainMenu::drawQuit(Canvas& c) const {
    const Rect r = card(Quit);
    const float y = r.center().y, circle = std::min(.31f * r.size().y, 1.5f * m_size.text);
    c.rect(r, kPale, std::min(m_size.round, .5f * r.size().y));
    heading(c, {r.min.x + m_size.inset, y}, type(.62f * m_size.title, kInk), "Quit");
    // A round button like those beside the chart.
    const Point at(r.max.x - m_size.inset - circle, y);
    c.circle(at, circle, glm::mix(kWhite, kMint, m_lit[Quit]));
    crossIcon(c, at, .95f * circle, kInk);
}

void MainMenu::drawOptions(Canvas& c) {
    // The way back and the page's name in one, like the place on the chart.
    const float high = m_back.size().y, title = .5f * high, icon = .4f * high, y = m_back.center().y;
    const ui::TextStyle name = type(title, kInk);
    const float width = c.measure(name, "Settings").x - 7 * .03f * name.size;
    m_back.max.x = m_back.min.x + .4f * high + icon + .32f * high + width + .55f * high;
    const float round = .3f * high;
    c.rect(m_back, glm::mix(kPale, rgb(0xdcf6ec), m_backLit), round);
    arrowIcon(c, {m_back.min.x + .4f * high + .5f * icon, y}, icon, rgb(0x087260), -1.f);
    const float x = m_back.min.x + .4f * high + icon + .32f * high;
    heading(c, {x, y}, name, "Settings");
    c.circle({x + width + .14f * high, y - .24f * high}, .065f * high, kSea);
    const int count = m_graphics->optionCount();
    if (m_keys && m_option == count) ring(c, m_back, round);
    for (int i = 0; i < count; ++i) drawOption(c, i);
}

void MainMenu::drawOption(Canvas& c, int i) {
    Option& option = m_options[std::size_t(i)];
    const Rect& r = option.card;
    const float round = std::min(.75f * m_size.round, .3f * r.size().y), text = m_size.text;
    c.rect(r, glm::mix(kPale, rgb(0xe4f6ef), option.lit), round);
    if (m_keys && m_option == i) ring(c, r, round);

    const auto& graphics = *m_graphics;
    const auto choices = graphics.choices(i);
    const int chosen = graphics.chosen(i);
    const float side = m_rows ? .32f * r.size().y : std::min(1.1f * text, .16f * r.size().y);
    const float high = std::min(2.3f * text, m_rows ? .72f * r.size().y : .44f * r.size().y);
    const ui::TextStyle name = type(text, kInk);
    const Point nameSize = c.text(m_rows ? Point(r.min.x + side, r.center().y)
                                         : Point(r.min.x + side + .15f * text, r.min.y + side + .6f * text),
                                  name, CruiserMenu::optionName(i), {0.f, .5f});
    Rect control{{r.min.x + side, r.max.y - side - high}, r.max - Point(side)};
    if (m_rows) {
        const float edge = .5f * (r.size().y - high);
        control =
            Rect{{std::max(r.min.x + side + nameSize.x + .6f * text, r.max.x - edge - 11.f * text), r.min.y + edge},
                 r.max - Point(edge)};
    }
    const float curve = .5f * high;
    if (const char* off = graphics.optionOff(i)) {
        option.count = 0;
        c.rect(control, faded(kWhite, .5f), curve);
        c.text(control.center(), type(.93f * text, faded(kGray, .8f)), off, {.5f, .5f});
        return;
    }
    c.rect(control, kWhite, curve);

    // All values side by side with the dark part of the chart's switch under one of them, where there is room.
    std::array<float, kParts> widths{};
    float all = 0;
    const ui::TextStyle value = type(.93f * text, kInk);
    for (int n = 0; n < choices.count; ++n)
        all += widths[std::size_t(n)] = c.measure(value, CruiserMenu::optionValue(i, choices.values[std::size_t(n)])).x;
    const float rest = control.size().x - all;
    option.steps = m_rows || rest < 1.1f * text * float(choices.count);
    if (option.steps) {
        option.count = 2;
        option.parts[0] = Rect{control.min, {control.center().x, control.max.y}};
        option.parts[1] = Rect{{control.center().x, control.min.y}, control.max};
        const float y = control.center().y;
        arrowIcon(c, {control.min.x + curve, y}, .85f * text, rgb(0x087260), -1.f);
        arrowIcon(c, {control.max.x - curve, y}, .85f * text, rgb(0x087260));
        // A long value between arrows that stand close is written smaller.
        ui::TextStyle fitted = value;
        const float room = control.size().x - 2 * curve - 1.3f * text;
        fitted.size *= std::min(1.f, room / c.measure(value, CruiserMenu::optionValue(i, chosen)).x);
        c.text(control.center(), fitted, CruiserMenu::optionValue(i, chosen), {.5f, .5f});
        return;
    }
    option.count = choices.count;
    float x = control.min.x;
    int dark = -1;
    for (int n = 0; n < choices.count; ++n) {
        const float wide = widths[std::size_t(n)] + rest / float(choices.count);
        option.parts[std::size_t(n)] = Rect::at({x, control.min.y}, {wide, high});
        x += wide;
        if (choices.values[std::size_t(n)] == chosen) dark = n;
    }
    if (dark < 0) { // the preset once an option below it differs from all three
        option.from = option.to = 0;
        c.text({r.max.x - side - .15f * text, r.min.y + side + .6f * text}, type(.93f * text, kGray), "Custom",
               {1.f, .5f});
    } else {
        const Rect& to = option.parts[std::size_t(dark)];
        const float from = to.min.x - control.min.x, until = to.max.x - control.min.x;
        const float part = option.to > 0 ? 1 - std::exp(-18.f * ImGui::GetIO().DeltaTime) : 1.f;
        option.from += (from - option.from) * part;
        option.to += (until - option.to) * part;
        const float edge = .08f * high;
        c.rect(Rect{{control.min.x + option.from + edge, control.min.y + edge},
                    {control.min.x + option.to - edge, control.max.y - edge}},
               kNavy, curve - edge);
    }
    for (int n = 0; n < choices.count; ++n) {
        const Rect& part = option.parts[std::size_t(n)];
        // White where the dark part is by now.
        const float under = dark < 0 ? 0.f
                                     : std::clamp((std::min(part.max.x, control.min.x + option.to) -
                                                   std::max(part.min.x, control.min.x + option.from)) /
                                                      part.size().x,
                                                  0.f, 1.f);
        ui::TextStyle style = value;
        style.color = glm::mix(kInk, kWhite, smooth(1.6 * under - .3));
        c.text(part.center(), style, CruiserMenu::optionValue(i, choices.values[std::size_t(n)]), {.5f, .5f});
    }
}

void MainMenu::drawPill(Canvas& c) const {
    const float side = .5f * m_pill.size().y, y = m_pill.center().y;
    const ui::TextStyle text = type(1.05f * m_size.text, kInk);
    // Only a first start spends long on the shaders. It says so.
    c.text({m_pill.min.x + side, y}, text, m_compiling > 1 ? "Compiling shaders" : "Loading", {0.f, .5f});
    c.text({m_pill.max.x - side, y}, text, std::format("{}%", int(m_shown * 100.f + .001f)), {1.f, .5f});
}

void MainMenu::render(App& app, app::Frame& frame) {
    if (m_state == State::Game) {
        m_game.render(app, frame);
        return;
    }
    m_pixels = {frame.width, frame.height};
    if (frame.format != m_format) {
        if (Result<void> made = makePage(app.device(), frame.format); !made) {
            log::error("cruiser", "main menu: {}", made.error());
            return;
        }
    }
    if (live()) renderBehind(app, frame.commands);

    const Point scale = Point(m_pixels) / glm::max(m_window, Point(1));
    const auto placed = [&](const Rect& r) { return glm::vec4(r.center() * scale, r.size() * .5f * scale); };
    const Point chart = (m_chart + card(Start).min - m_cards[Start].min) * scale;
    const Point radar = (m_radar + card(Settings).min - m_cards[Settings].min) * scale;
    PageUniforms p{};
    p.coast = kCoast;
    p.screen = {float(m_pixels.x), float(m_pixels.y), float(m_time),
                frame.output.hdr() ? frame.output.paperWhite : 0.f};
    p.start = placed(card(Start));
    p.settings = placed(card(Settings));
    p.pill = placed(m_pill);
    p.chart = {chart, m_chartUnit * scale.y, std::max(1.f, m_size.small / 12.f) * scale.y};
    p.radar = {radar, m_radarUnit * scale.y, m_size.round * scale.y};
    p.seen = {home() * entered(Start), home() * entered(Settings), loading(), m_shown};
    // Whole squares from the middle, a whole number of pixels each.
    p.turn = {std::max(8.f, std::round(kSquare * m_waveUnit * scale.y)), m_state == State::Turn ? float(m_since) : 0.f,
              0, 0};

    gpu::RenderPass pass =
        frame.commands.beginRenderPass(gpu::ColorTarget{.texture = frame.target, .load = gpu::LoadOp::DontCare});
    if (!pass) return;
    pass.bindPipeline(m_pipeline);
    pass.bindSampler(ShaderStage::Fragment, 0, {m_state == State::Turn && m_behind ? m_behind : m_blank, m_sampler});
    pass.pushUniforms(ShaderStage::Fragment, 0, p);
    pass.draw(3);
}

void MainMenu::shutdown(App& app) {
    // Closed while loading: what is half made goes with its destructors.
    m_slices.stop();
    compileOnWorkers(app.device(), nullptr);
    if (m_made) m_game.shutdown(app);
}

std::optional<double> MainMenu::scenarioValue(std::string_view name) const {
    if (name == "main_menu") return double(m_state != State::Game);
    if (name == "menu_state") return double(m_state);
    if (name == "menu_focus") return m_settings ? m_option : m_focus;
    if (name == "menu_settings") return double(m_settings);
    if (name == "loading_progress") return m_shown;
    if (name == "loading_screen") return m_state == State::Game ? 0 : loading(); // how much of it stands there
    if (name.starts_with("option_") && m_graphics) { // the value chosen in a row, in the order of CruiserMenu
        const int row = name.size() == 8 ? name[7] - 'a' : -1;
        return row >= 0 && row < m_graphics->optionCount() ? std::optional<double>(m_graphics->chosen(row))
                                                           : std::nullopt;
    }
    if (name == "pause_menu" && m_made) return m_game.scenarioValue(name); // also while the page hides it
    return m_state == State::Game ? m_game.scenarioValue(name) : std::nullopt;
}

std::optional<glm::vec2> MainMenu::scenarioPoint(std::string_view name) const {
    if (m_state == State::Game) return m_game.scenarioPoint(name);
    if (name == "start") return m_cards[Start].center();
    if (name == "settings") return m_cards[Settings].center();
    if (name == "quit" && m_canQuit) return m_cards[Quit].center();
    if (name == "back") return m_back.center();
    // option_b2: the third thing to press on the second option's card.
    if (name.starts_with("option_") && name.size() == 9) {
        const int row = name[7] - 'a', part = name[8] - '0';
        if (row >= 0 && row < m_graphics->optionCount() && part >= 0 && part < m_options[std::size_t(row)].count)
            return m_options[std::size_t(row)].parts[std::size_t(part)].center();
    }
    return std::nullopt;
}

app::ScenarioExec MainMenu::scenarioCommand(App& app, const app::ScenarioCommand& command) {
    return m_state == State::Game ? m_game.scenarioCommand(app, command) : app::ScenarioExec::Unknown;
}

std::string MainMenu::perfDetails(App& app) { return m_state == State::Game ? m_game.perfDetails(app) : std::string{}; }

} // namespace demo
