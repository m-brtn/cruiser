#include "MainMenu.h"

#include "Wordmark.h"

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
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <string_view>
#include <vector>

namespace demo {

using namespace quench;
using app::App;
using ui::Canvas;
using ui::Rect;
using ui::rgb;
using Point = glm::vec2;

namespace {

constexpr auto kPaper = rgb(0xfefefe), kInk = rgb(0x10191d), kMint = rgb(0x79fae1);
constexpr double kLeave = .40, kSettle = .35, kTurn = 1.65, kHud = .45;
constexpr float kLeastLoad = 1.6f;             // seconds the numbers take at least
constexpr float kSquare = 80.f, kRound = 12.f; // design points

struct PageUniforms {
    glm::vec4 screen, card[14], kind[14], field, row, look, turn;
};

float smooth(double t) {
    const float x = float(std::clamp(t, 0., 1.));
    return x * x * (3 - 2 * x);
}

// The outlines of a line of the wordmark, clockwise around letters and counterclockwise around the holes in them.
std::vector<std::vector<Point>> outlines(std::string_view path) {
    std::vector<std::vector<Point>> all;
    char command = 0;
    const char* at = path.data();
    // Points closer than this are one: the legs of an A cross by .03 where they meet, which its smooth edge does not
    // take.
    const auto add = [&](Point p) {
        std::vector<Point>& outline = all.back();
        if (!outline.empty() && glm::distance(outline.back(), p) < .05f)
            outline.back() = (outline.back() + p) * .5f;
        else
            outline.push_back(p);
    };
    const auto point = [&] {
        char* end = nullptr;
        Point p;
        p.x = std::strtof(at, &end);
        p.y = std::strtof(end + 1, &end); // over the comma
        at = end;
        return p;
    };
    while (at < path.data() + path.size()) {
        if (*at == ' ') {
            ++at;
            continue;
        }
        if (*at >= 'A' && *at <= 'Z') command = *at++;
        if (command == 'M') all.emplace_back();
        if (command == 'Z') {
            if (glm::distance(all.back().front(), all.back().back()) < .05f) all.back().pop_back();
        } else if (command == 'Q') {
            const Point a = all.back().back(), b = point();
            while (*at == ' ') ++at;
            const Point d = point();
            for (int i = 1; i <= 6; ++i) {
                const float t = float(i) / 6.f;
                add(glm::mix(glm::mix(a, b, t), glm::mix(b, d, t), t));
            }
        } else {
            add(point());
        }
    }
    return all;
}

// The emblem beside CRUISER over SALTBAY, 164 x 30 in `box`. `seen`: out of the paper into the ink; it stands on paper.
void wordmark(Canvas& c, const Rect& box, float seen) {
    static const std::array lines{outlines(kCruiser), outlines(kSaltbay)};
    const float s = box.size().y / 30.f;
    const auto ink = glm::mix(kPaper, kInk, seen);
    const auto at = [&](float x, float y) { return box.min + Point(x, y) * 1.2f * s; };
    c.polygon(std::array{at(0, 25), at(21, 0), at(32, 0), at(11, 25)}, ink);
    c.polygon(std::array{at(17, 25), at(34, 5), at(42, 25), at(32, 25), at(30, 18), at(24, 25)}, ink);
    std::vector<Point> placed;
    for (std::size_t line = 0; line < lines.size(); ++line) {
        for (const std::vector<Point>& outline : lines[line]) {
            float area = 0;
            placed.clear();
            for (std::size_t i = 0; i < outline.size(); ++i) {
                const Point a = outline[i], b = outline[(i + 1) % outline.size()];
                area += a.x * b.y - b.x * a.y;
                placed.push_back(box.min + a * s);
            }
            if (area < 0) std::ranges::reverse(placed);
            c.polygon(placed, area < 0 ? kPaper : ink);
            if (line == 0) c.polyline(placed, ink, .42f * s, true);
        }
    }
}

// While the work in slices compiles a pipeline, a worker does it and frames go on. Engines without the hook compile in
// place: the loading screen then stands still on a cold start.
template <class Device>
void compileOnWorkers(Device& device, JobSystem* jobs, float* progress = nullptr) {
    if constexpr (requires { device.setCompileRunner({}); }) {
        if (!jobs || jobs->workerCount() == 0) return device.setCompileRunner({});
        device.setCompileRunner([jobs, progress](const std::function<void()>& compile) {
            const Job job = jobs->run("pipeline", compile, JobPriority::High);
            while (!job.done()) Slices::compiling();
            if (progress && *progress < .5f) *progress += .03f * (.5f - *progress);
        });
    }
}

} // namespace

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
    return m_state == State::Page ? 0.f : m_state == State::Leave ? smooth(m_since / kLeave) : 1.f;
}
float MainMenu::staying() const {
    return m_state < State::Settle ? 1.f : m_state == State::Settle ? 1 - smooth(m_since / (.85 * kSettle)) : 0.f;
}

float MainMenu::entered(double delay) const {
    return ui::easeOutCubic(float(std::clamp((m_time - delay) / .55, 0., 1.)));
}
Rect MainMenu::row(int i) const {
    const Rect& r = m_buttons[std::size_t(i)];
    return Rect::at(r.min + Point(0, 22.f * m_rowUnit * (1 - entered(.34 + .07 * i))), r.size());
}

void MainMenu::go(State state) {
    m_state = state;
    m_since = 0;
}

void MainMenu::layout(const App& app) {
    m_window = {float(app.windowWidth()), float(app.windowHeight())};
    const app::WindowRect safe = app.safeArea();
    m_tall = m_window.y > m_window.x;
    m_waveUnit = std::max(.5f, std::min(m_window.y / (m_tall ? 780.f : 720.f), m_window.x / (m_tall ? 390.f : 1080.f)));
    // Text and gaps keep about one size in points: a larger window has room for more, not for larger letters. Only past
    // 1440 points, on a large screen without scaling, do they grow with it.
    const float large = .72f * std::min(m_window.x, m_window.y) / 1440.f;
    const float usual = m_tall ? .78f * std::min(m_waveUnit, 1.f)
                               : std::clamp(.72f * std::min(m_window.y / 1080.f, m_window.x / 1620.f), .60f, .72f);
    m_unit = std::max(usual, large);
    const float u = m_unit, margin = (m_tall ? 22.f : 48.f) * u, gap = 6.f * u;
    const Rect page{{float(safe.x) + margin, float(safe.y) + margin},
                    {float(safe.x + safe.width) - margin, float(safe.y + safe.height) - margin}};
    // The name at the top, what can be chosen at the bottom. The cards have a field of their own: on the right, or
    // between the two on a phone held upright. A finger needs rows of 44 points.
    m_rowUnit = app.mobile() || m_tall ? std::max(u, 46.f / 58.f) : u;
    m_logo = Rect::at(page.min + Point(0, m_tall ? 10.f : 0.f) * u, Point(164, 30) * (m_tall ? 1.3f : 1.5f) * u);
    const Point size(m_tall ? std::min(page.size().x, 560.f * m_rowUnit) : 246.f * m_rowUnit, 58.f * m_rowUnit);
    const float across = float(buttons());
    for (int i = 0; i < Count; ++i)
        m_buttons[std::size_t(i)] =
            Rect::at({page.min.x, page.max.y - (across - float(i)) * (size.y + gap) + gap}, size);
    m_field = page;
    if (m_tall) {
        m_field.min.y = m_logo.max.y + 44.f * u;
        m_field.max.y = m_buttons[Start].min.y - 44.f * u;
    } else {
        m_field.min.x = page.min.x + size.x + 84.f * u;
    }
    // Test cards on a grid of six columns. A phone held upright has three and shows the first of them.
    static constexpr std::array<glm::ivec4, 14> kWide{{{0, 0, 3, 2},
                                                       {3, 0, 2, 1},
                                                       {5, 0, 1, 1},
                                                       {3, 1, 1, 1},
                                                       {4, 1, 2, 1},
                                                       {0, 2, 1, 1},
                                                       {1, 2, 1, 1},
                                                       {2, 2, 2, 1},
                                                       {4, 2, 1, 1},
                                                       {5, 2, 1, 1},
                                                       {0, 3, 2, 1},
                                                       {2, 3, 1, 1},
                                                       {3, 3, 1, 1},
                                                       {4, 3, 2, 1}}}; // place, size
    static constexpr std::array<glm::ivec4, 14> kTall{{{0, 0, 3, 2},
                                                       {0, 2, 2, 1},
                                                       {2, 2, 1, 1},
                                                       {0, 3, 1, 1},
                                                       {1, 3, 2, 1},
                                                       {0, 4, 1, 1},
                                                       {1, 4, 1, 1},
                                                       {2, 4, 1, 1}}};
    const Point between(14.f * u), cells = m_tall ? Point(3, 5) : Point(6, 4);
    const Point step = (m_field.size() + between) / cells;
    for (std::size_t i = 0; i < m_cards.size(); ++i) {
        const glm::ivec4 cell = (m_tall ? kTall : kWide)[i];
        m_cards[i] = cell.z == 0
                         ? Rect{}
                         : Rect::at(m_field.min + Point(cell.x, cell.y) * step, Point(cell.z, cell.w) * step - between);
    }
}

void MainMenu::choose(App& app) {
    const app::Input& in = app.input();
    const auto under = [&](Point p) {
        for (int i = 0; i < buttons(); ++i)
            if (m_buttons[std::size_t(i)].contains(p)) return i;
        return -1;
    };
    int chosen = -1;
    const auto press = [&](Point p) { m_held = under(p); };
    const auto lift = [&](Point p) {
        if (m_held >= 0 && under(p) == m_held) chosen = m_held;
        m_held = -1;
    };
    if (!in.mouseFromTouch()) {
        const Point p = in.mousePosition();
        if (glm::length(in.mouseDelta()) > 0.f && under(p) >= 0) m_focus = under(p);
        if (in.mousePressed(app::MouseButton::Left)) press(p);
        if (in.mouseReleased(app::MouseButton::Left)) lift(p);
    }
    if (!in.fingers().empty()) {
        const app::Finger& f = in.fingers().front();
        if (f.pressed) press(f.position);
        if (f.released) lift(f.position);
    }
    using Pad = app::GamepadButton;
    const auto pressed = [&](std::initializer_list<int> keys, Pad a, Pad b) {
        return std::ranges::any_of(keys, [&](int key) { return in.keyPressed(key); }) || in.gamepadPressed(a) ||
               in.gamepadPressed(b);
    };
    const int step =
        int(pressed({SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN, SDL_SCANCODE_TAB}, Pad::DpadRight, Pad::DpadDown)) -
        int(pressed({SDL_SCANCODE_LEFT, SDL_SCANCODE_UP}, Pad::DpadLeft, Pad::DpadUp));
    m_focus = std::clamp(m_focus + step, 0, buttons() - 1);
    if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER) ||
        in.keyPressed(SDL_SCANCODE_SPACE) || in.gamepadPressed(Pad::South))
        chosen = m_focus;
    if (m_canQuit && in.keyPressed(SDL_SCANCODE_ESCAPE)) chosen = Quit;
    if (chosen == Start) {
        m_focus = Start;
        go(State::Leave);
    }
    if (chosen == Quit) app.quit(0);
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
    for (std::size_t i = 0; i < Count; ++i) towards(m_lit[i], int(i) == m_focus ? 1.f : 0.f, 14);

    switch (m_state) {
    case State::Page: choose(app); break;
    case State::Leave:
        if (m_since < kLeave) break;
        go(State::Load);
        app.audio().setBusVolume({}, 0.f);
        compileOnWorkers(app.device(), &app.jobs(), &m_target);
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
    const float u = m_unit;
    // Start's row becomes the progress where it is and the other one goes. Loaded, what is left goes too.
    const float leave = leaving(), stay = staying();
    if (const float in = entered(.10), seen = in * stay; seen > 0)
        wordmark(c, Rect::at(m_logo.min - Point(20.f * u * (1 - in), 0), m_logo.size()), seen);

    const float m = m_rowUnit;
    for (int i = 0; i < buttons(); ++i) {
        const float alpha = entered(.34 + .07 * i) * (i == Start ? stay : 1 - leave);
        if (alpha <= 0) continue;
        const Rect r = row(i);
        const auto scope = c.transform(r.center(), 0, m_held == i ? .97f : 1.f, alpha);
        // The one that Enter takes lies on mint.
        if (m_state == State::Page || i == Quit)
            c.rect(r, glm::vec4(glm::vec3(kMint), m_lit[std::size_t(i)]), kRound * m);

        const float left = r.min.x + 22.f * m, y = r.center().y;
        const ui::TextStyle text{.font = m_font, .size = 23.f * m, .color = kInk};
        if (const float words = 1 - smooth(leave * 2); words > 0) {
            const auto fade = c.transform(r.center(), 0, 1.f, words);
            if (i == Start) {
                c.polygon(std::array{Point(left, y - 9.f * m), Point(left + 15.5f * m, y), Point(left, y + 9.f * m)},
                          kInk);
            } else {
                for (const float side : {-1.f, 1.f})
                    c.line(Point(left + 1.f * m, y - 6.5f * m * side), Point(left + 14.f * m, y + 6.5f * m * side),
                           kInk, 2.4f * m);
            }
            c.text({left + 32.f * m, y}, text, i == Quit ? "Quit" : "Start", {0.f, .5f});
        }
        if (const float words = smooth(leave * 2 - 1); i == Start && words > 0) {
            const auto fade = c.transform(r.center(), 0, 1.f, words);
            c.text({left, y}, text, "Loading", {0.f, .5f});
            c.text({r.max.x - 20.f * m, y}, text, std::format("{}%", int(m_shown * 100.f + .001f)), {1.f, .5f});
        }
    }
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
    PageUniforms p{};
    p.screen = {float(m_pixels.x), float(m_pixels.y), m_unit * scale.y, float(m_time)};
    static constexpr std::array<float, 14> kKinds{1, 2, 3, 0, 1} /* the rest plain */;
    for (std::size_t i = 0; i < m_cards.size(); ++i) {
        p.card[i] = m_cards[i].size().x > 0 ? placed(m_cards[i]) : glm::vec4(-1e4, -1e4, 0, 0);
        p.kind[i].x = kKinds[i];
    }
    // They come up after the name and go with it.
    p.field = {m_field.center() * scale, 22.f * m_unit * scale.y, smooth((m_time - .20) / .60) * staying()};
    p.row = placed(row(Start));
    p.look = {kRound * m_rowUnit * scale.y, m_state == State::Page ? 0.f : entered(.34) * staying() * m_lit[Start],
              m_shown, leaving()};
    // Whole squares from the middle, a whole number of pixels each.
    p.turn = {std::max(8.f, std::round(kSquare * m_waveUnit * scale.y)), m_state == State::Turn ? float(m_since) : 0.f,
              0, frame.output.hdr() ? frame.output.paperWhite : 0.f};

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
    if (name == "menu_focus") return m_focus;
    if (name == "loading_progress") return m_shown;
    if (name == "pause_menu" && m_made) return m_game.scenarioValue(name); // also while the page hides it
    return m_state == State::Game ? m_game.scenarioValue(name) : std::nullopt;
}

std::optional<glm::vec2> MainMenu::scenarioPoint(std::string_view name) const {
    if (m_state == State::Game) return m_game.scenarioPoint(name);
    if (name == "start") return m_buttons[Start].center();
    if (name == "quit" && m_canQuit) return m_buttons[Quit].center();
    return std::nullopt;
}

app::ScenarioExec MainMenu::scenarioCommand(App& app, const app::ScenarioCommand& command) {
    return m_state == State::Game ? m_game.scenarioCommand(app, command) : app::ScenarioExec::Unknown;
}

std::string MainMenu::perfDetails(App& app) { return m_state == State::Game ? m_game.perfDetails(app) : std::string{}; }

} // namespace demo
