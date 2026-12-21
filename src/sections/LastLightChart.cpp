#include "LastLightChart.h"

#include <SDL3/SDL_scancode.h>
#include <imgui.h>
#include <quench/app/Input.h>

#include <format>

namespace demo::rescue {
namespace {
using namespace quench::ui;
using App = quench::app::App;
constexpr auto ink = rgb(0x051720), paper = rgb(0xfaf8ed), mist = rgb(0xbad0d3), amber = rgb(0xffbb64),
               mint = rgb(0x77f6d2), red = rgb(0xff7656);

struct Layout {
    float u;
    Rect card, back, map, play, seek;
    bool portrait;
    explicit Layout(const App& app) {
        const auto a = app.safeArea();
        u = std::min({(a.height - 8.f) / 405.f, (a.width - 8.f) / 354.f, 1.65f});
        const V frame = glm::min(V(a.width, a.height) - 16.f * u, V(960, 728) * u);
        portrait = frame.x < 520.f * u;
        card = Rect::around(V(a.x, a.y) + V(a.width, a.height) * .5f, frame);
        auto p = [&](float x, float y) { return card.min + V(x, y) * u; };
        back = Rect::at(V(card.max.x - 86 * u, p(0, 6).y), V(76, 38) * u);
        map = {p(12, 50), card.max - V(12, 118) * u};
        play = Rect::at(V(p(12, 0).x, card.max.y - 62 * u), V(46, 46) * u);
        seek = {play.min + V(62, 0) * u, V(card.max.x - 22 * u, play.max.y)};
    }
};
std::string stamp(float seconds) {
    const int whole = int(std::round(seconds));
    return std::format("{:02}:{:02}", whole / 60, whole % 60);
}
} // namespace

void VoyageChart::show() {
    if (track.points.empty() || track.points.back().time <= 0.f) return;
    opened = playing = true;
    dragging = false;
    finger.reset();
    cursor = 0;
    size = V(0);
}
void VoyageChart::toggle() {
    if (cursor >= track.points.back().time) cursor = 0;
    playing = !playing;
}
std::optional<V> VoyageChart::button(const App& app, std::string_view name) const {
    Layout l(app);
    if (name == "log_back") return l.back.center();
    if (name == "log_play") return l.play.center();
    if (name == "log_seek") return l.seek.center();
    return {};
}
void VoyageChart::update(const App& app, float dt) {
    const Layout l(app);
    const auto& input = app.input();
    using enum quench::app::GamepadButton;
    const float end = track.points.back().time;
    if (input.keyPressed(SDL_SCANCODE_ESCAPE) || input.keyPressed(SDL_SCANCODE_M) || input.gamepadPressed(East)) {
        opened = playing = false;
        return;
    }
    if (input.keyPressed(SDL_SCANCODE_SPACE) || input.gamepadPressed(South)) toggle();
    auto seek = [&](float t) {
        cursor = std::clamp(t, 0.f, end);
        playing = false;
    };
    if (input.keyPressed(SDL_SCANCODE_LEFT) || input.keyPressed(SDL_SCANCODE_A) || input.gamepadPressed(DpadLeft))
        seek(cursor - 5);
    if (input.keyPressed(SDL_SCANCODE_RIGHT) || input.keyPressed(SDL_SCANCODE_D) || input.gamepadPressed(DpadRight))
        seek(cursor + 5);
    auto tap = [&](V p) {
        if (l.back.contains(p))
            opened = playing = false;
        else if (l.play.contains(p))
            toggle();
        else if (Rect::around(l.seek.center(), l.seek.size() + V(20, 8) * l.u).contains(p))
            return true;
        return false;
    };
    auto scrub = [&](V p) { seek((p.x - l.seek.min.x) / l.seek.size().x * end); };
    using quench::app::MouseButton;
    if (!input.mouseFromTouch() && input.mousePressed(MouseButton::Left)) dragging = tap(input.mousePosition());
    if (dragging) {
        scrub(input.mousePosition());
        dragging = input.mouseDown(MouseButton::Left);
    }
    for (const auto& f : input.fingers()) {
        if (!finger && f.pressed && tap(f.position)) finger = f.id;
        if (finger == f.id) {
            scrub(f.position);
            if (f.released) finger.reset();
        }
    }
    if (playing) {
        cursor = std::min(end, cursor + dt * std::clamp(end / 16.f, 1.f, 12.f));
        if (cursor >= end) playing = false;
    }
}

// Sample the bay once per chart extent. Interpolate depth *before* evaluating
// the shallow-water contours. The finished chart costs one UI quad per frame.
void VoyageChart::survey(quench::gpu::Device& device, V extent, float waterline, float (*floor)(V)) {
    size = extent;
    V lo = track.points.front().position, hi = lo;
    for (const auto& fix : track.points) {
        lo = glm::min(lo, fix.position);
        hi = glm::max(hi, fix.position);
    }
    const V fit = size / (glm::max(hi - lo, V(110.f)) * 1.28f);
    scale = std::min(fit.x, fit.y);
    origin = (hi + lo - size / scale) * .5f;
    const float step = std::max(size.x, size.y) / 176.f;
    const int cols = int(std::ceil(size.x / step)), rows = int(std::ceil(size.y / step));
    constexpr int samples = 5;
    const int width = cols * samples, height = rows * samples;
    std::vector<std::uint8_t> pixels(width * height * 4);
    // Keep adjacent rows only. A strip is the same width in world units on
    // both axes even on portrait displays.
    std::vector<float> prev(cols + 1), next(cols + 1);
    auto row = [&](auto& data, int y) {
        for (int x = 0; x <= cols; ++x) data[x] = waterline - floor(origin + V(x, y) * size / V(cols, rows) / scale);
    };
    constexpr std::array colors{glm::u8vec4(7, 34, 47, 255),   glm::u8vec4(9, 43, 57, 255),
                                glm::u8vec4(11, 56, 71, 255),  glm::u8vec4(13, 70, 83, 255),
                                glm::u8vec4(27, 96, 101, 255), glm::u8vec4(137, 126, 82, 255),
                                glm::u8vec4(54, 73, 62, 255)};
    row(prev, 0);
    for (int y = 0; y < height; ++y) {
        if (y % samples == 0) row(next, y / samples + 1);
        const float u = (float(y % samples) + .5f) / samples;
        float a = glm::mix(prev[0], next[0], u);
        for (int x = 0; x < cols; ++x) {
            const float b = glm::mix(prev[x + 1], next[x + 1], u);
            for (int j = 0; j < samples; ++j) {
                const float d = glm::mix(a, b, (j + .5f) / samples);
                const auto color = colors[d > 12      ? 0
                                          : d > 7     ? 1
                                          : d > 4     ? 2
                                          : d > 2     ? 3
                                          : d > 0     ? 4
                                          : d > -.68f ? 5
                                                      : 6];
                const int offset = 4 * (y * width + x * samples + j);
                for (int k = 0; k < 4; ++k) pixels[offset + k] = color[k];
            }
            a = b;
        }
        if (y % samples == samples - 1) prev.swap(next);
    }
    chart = {};
    auto map = device.createTexture(
        {.width = std::uint32_t(width), .height = std::uint32_t(height), .name = "Last Light soundings"});
    if (map && device.upload({.texture = *map}, std::as_bytes(std::span(pixels)))) chart = std::move(*map);
}

void VoyageChart::draw(App& app, FontId font, const Mission& job, std::span<const V> piers, float waterline,
                       float (*floor)(V)) {
    const Layout l(app);
    const float u = l.u;
    const auto rect = l.map;
    if (size != rect.size()) survey(app.device(), rect.size(), waterline, floor);
    auto c = Canvas::screen(app);
    const auto& points = track.points;
    const auto now = track.read(cursor);
    const float duration = points.back().time;
    auto label = [&](V at, float h, Color color, std::string_view text, float align = 0.f) {
        c.text(at, {.font = font, .size = h * u, .color = color}, text, {align, .5f});
    };
    const V title = l.card.min + V(18, 25) * u;
    c.rect(l.card, ink, 10 * u);
    if (!l.portrait) label(title, 13, mint, "VOYAGE LOG");
    label(title + V(l.portrait ? 0 : 121, 0) * u, 18, paper, job.call().name);
    c.rect(l.back, rgb(0x19333e), 6 * u);
    label(l.back.center(), 14, paper, "Back", .5f);
    if (chart)
        c.image(quench::app::imguiTexture(chart), rect);
    else
        c.rect(rect, rgb(0x07222f));
    const float step = scale * 100 < 52 * u ? 200.f : scale * 100 > 145 * u ? 50.f : 100.f;
    auto plot = [&](V world) { return rect.min + (world - origin) * scale; };
    for (int axis = 0; axis < 2; ++axis) {
        for (float m = step * std::ceil(origin[axis] / step); m < origin[axis] + size[axis] / scale; m += step) {
            V a = rect.min, b = rect.max;
            a[axis] = b[axis] = rect.min[axis] + (m - origin[axis]) * scale;
            c.line(a, b, rgb(0xa6e0e0, .1f), u);
        }
    }
    for (const V p : piers) {
        if (rect.contains(plot(p))) c.rect(Rect::around(plot(p), V(4) * u), mist);
    }
    V north = rect.max - V(24, 0) * u;
    north.y = rect.min.y + 22 * u;
    label(north, 13, paper, "N", .5f);
    c.polygon(std::array{north + V(0, 9) * u, north + V(5, 24) * u, north + V(-5, 24) * u}, paper);
    V bar = rect.min + V(14 * u, size.y - 13 * u);
    c.line(bar, bar + V(scale * step, 0), mist, 2 * u);
    label(bar - V(0, 12) * u, 12, mist, std::format("{:.0f} m", step));
    auto x = [&](float sec) { return l.seek.min.x + sec / duration * l.seek.size().x; };
    float base = l.seek.max.y - 3 * u;
    auto graph = [&](const Track::Fix& fix) {
        return V(x(fix.time), base - 38.f * u * fix.knots / std::max(track.peak, 1.f));
    };
    c.line(V(l.seek.min.x, base), V(l.seek.max.x, base), mist, u);
    for (std::size_t i = 1; i < points.size(); ++i) {
        const auto& a = points[i - 1];
        const auto& b = points[i];
        const bool loss = b.care < a.care;
        const Color color = loss ? red : a.phase == Phase::Return ? mint : amber;
        auto faint = color;
        faint.a = .37f;
        const V p = plot(a.position), q = plot(b.position);
        c.line(p, q, b.time <= cursor ? color : faint, (loss ? 4.f : 2.5f) * u);
        if (loss) c.circle(q, 2.4f * u, red);
        V h = graph(a), k = graph(b);
        auto fill = color;
        fill.a = b.time <= cursor ? .4f : .11f;
        // Adjacent subpixel columns share edges. Feathering each separately
        // adds vertical pinstripes to a continuous speed trace.
        if (h.y < base || k.y < base) {
            auto* list = c.list();
            const auto flags = list->Flags;
            list->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            list->AddQuadFilled({h.x, h.y}, {k.x, k.y}, {k.x, base}, {h.x, base},
                                ImGui::ColorConvertFloat4ToU32({fill.x, fill.y, fill.z, fill.w}));
            list->Flags = flags;
        }
        c.line(h, k, loss || b.time <= cursor ? color : faint, 1.8f * u);
    }
    const V home = plot(job.station);
    c.circle(home, 8 * u, ink);
    c.rect(Rect::around(home, V(9) * u), mint, 1.5f * u);
    if (track.contact >= 0) {
        const float t = track.pickup >= 0 ? track.pickup : track.contact;
        const V spot = plot(job.call().firstFix + job.call().drift * t);
        if (rect.contains(spot)) {
            c.circle(spot, 7 * u, ink);
            c.ring(spot, 5 * u, amber, 2 * u);
        }
        for (const auto tick : {track.contact, track.pickup}) {
            if (tick >= 0) c.line(V(x(tick), l.seek.min.y), V(x(tick), base), tick == track.contact ? amber : mint, u);
        }
    }
    const V at = plot(now.position);
    const V v = forward(now.heading) * u, r = right(v);
    c.circle(at, 13 * u, ink);
    c.polygon(std::array{at + v * 10.f, at - v * 8.f + r * 7.f, at - v * 5.f, at - v * 8.f - r * 7.f}, paper);
    const bool inbound = track.pickup >= 0 && cursor >= track.pickup;
    const auto status = now.phase == Phase::Safe       ? "Ashore"
                        : now.phase == Phase::Lost     ? "Call ended"
                        : inbound                      ? "Return"
                        : now.phase == Phase::Transfer ? "Transfer"
                        : now.phase == Phase::Approach ? "Approach"
                        : job.patrol()                 ? "Air search"
                                                       : "Search";
    const auto tag = rect.min + V(61, 24) * u;
    c.rect(Rect::around(tag, V(98, 30) * u), ink, 4 * u);
    label(tag, 14, inbound ? mint : amber, status, .5f);

    const float y = rect.max.y + 25 * u;
    auto metric = [&](float part, std::string_view key, std::string_view value, Color color = paper) {
        const auto p = V(rect.min.x + rect.size().x * part, y);
        label(p - V(0, 9) * u, 11, mist, key, .5f);
        label(p + V(0, 9) * u, 15, color, value, .5f);
    };
    metric(l.portrait ? .125f : .15f, "TIME",
           l.portrait ? stamp(cursor) : std::format("{} / {}", stamp(cursor), stamp(duration)));
    metric(l.portrait ? .375f : .376f, "SPEED", std::format("{:.1f} kn", now.knots));
    if (!l.portrait) metric(.548f, "PEAK", std::format("{:.1f} kn", track.peak));
    metric(l.portrait ? .625f : .719f, "HEEL",
           std::format("{:.1f}° {}", std::abs(now.heel),
                       std::abs(now.heel) < .05f ? ""
                       : now.heel > 0            ? "R"
                                                 : "L"));
    metric(l.portrait ? .875f : .908f, "CARE", std::format("{:.0f}%", now.care), now.care < 99.5f ? red : mint);

    c.rect(l.play, mint, 6 * u);
    const auto p = l.play.center();
    if (playing) {
        for (float dir : {-1.f, 1.f}) c.rect(Rect::around(p + V(dir * 4, 0) * u, V(4, 16) * u), ink);
    } else
        c.polygon(std::array{p + V(9, 0) * u, p + V(-5, 9) * u, p + V(-5, -9) * u}, ink);
    c.line({x(cursor), l.seek.min.y}, {x(cursor), base}, paper, 2 * u);
    c.circle(graph(now), 4 * u, paper);
}
} // namespace demo::rescue
