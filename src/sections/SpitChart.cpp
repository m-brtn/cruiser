#include "SpitChart.h"

#include "../Demo.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <ranges>

namespace demo {
namespace {
using namespace quench;
using namespace quench::ui;
using V = glm::vec2;
constexpr int width = 1920, height = 1440;
constexpr float density = 3.f; // samples per metre
constexpr V half(width * .5f / density, height * .5f / density);
constexpr V dimensions(width, height);

struct Frame {
    V size, centre;
    float scale;

    Frame(const app::App& app, V origin, float zoom)
        : size(std::max(1, app.windowWidth()), std::max(1, app.windowHeight())), centre(origin) {
        scale = std::max({std::min(size.x / 550.f, size.y / 265.f), size.x / (2 * half.x), size.y / (2 * half.y)}) * zoom;
        const V limit = glm::max(half - size / (2 * scale), V(0));
        centre = glm::clamp(origin, -limit, limit);
    }
    V plot(V world) const { return size * .5f + (world - centre) * scale; }
    V world(V point) const { return centre + (point - size * .5f) / scale; }
    V uv(V point) const { return (world(point) + half) / (2.f * half); }
};

struct Band { float height; glm::vec3 color; bool contour; };
// Use a narrow wet/sand transition so drying ridges remain legible at chart scale.
constexpr std::array bands{
    Band{-24, {7,25,48}, false}, Band{-10, {18,57,86}, true}, Band{-8, {17,72,99}, true},
    Band{-6, {16,87,112}, true}, Band{-5, {15,95,119}, true}, Band{-4, {15,112,131}, true},
    Band{-3, {16,130,142}, true}, Band{-2, {37,162,165}, true}, Band{-1.5f, {64,177,175}, true},
    Band{-1, {92,191,185}, true}, Band{-.5f, {145,214,199}, true}, Band{-.05f, {197,228,199}, false},
    Band{0, {247,229,191}, true}, Band{.27f, {237,214,174}, false}, Band{.54f, {151,169,100}, false},
    Band{1, {74,128,84}, true}, Band{2.2f, {18,70,53}, false}};

float cross(V a, V b) { return a.x * b.y - a.y * b.x; }
} // namespace

struct SpitChart::Survey {
    std::vector<std::int16_t> cm;
    std::vector<glm::u8vec4> pixels;

    void trace(const render::MeshData& bed) {
        // Store the interpolated elevation and cover once. Never resample a
        // height generator or move shorelines with the animated waves.
        std::vector<V> stations(width * height, V(-40, 0));
        const auto xy = [](const auto& v) { return (V(v.position.x, v.position.z) + half) * density - .5f; };
        const auto sample = [](const auto& v) { return V(v.position.y, v.uv.x); };
        for (std::size_t n = 0; n + 2 < bed.indices.size(); n += 3) {
            const auto& a = bed.vertices[bed.indices[n]];
            const auto& b = bed.vertices[bed.indices[n + 1]];
            const auto& c = bed.vertices[bed.indices[n + 2]];
            const V p = xy(a), q = xy(b), r = xy(c);
            const auto first = glm::ivec2(glm::ceil(glm::max(V(0), glm::min(p, glm::min(q, r)))));
            const auto last = glm::ivec2(glm::floor(glm::min(dimensions - 1.f, glm::max(p, glm::max(q, r)))));
            const float area = cross(q - p, r - p);
            if (std::abs(area) < 1e-6f) continue;
            const V sx = (q - p) / area, sy = (r - p) / area;
            for (int y = first.y; y <= last.y; ++y) {
                for (int x = first.x; x <= last.x; ++x) {
                    const V d = V(x, y) - p;
                    const float u = cross(d, sy), v = cross(sx, d);
                    if (u >= -1e-5f && v >= -1e-5f && u + v <= 1.00001f)
                        stations[y * width + x] = sample(a) * (1.f - u - v) + sample(b) * u + sample(c) * v;
                }
            }
        }
        pixels.resize(stations.size());
        cm.resize(stations.size());
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int k = y * width + x;
                const float h = stations[k].x;
                cm[k] = std::int16_t(std::round(h * 100.f));
                const auto* b = &bands[1];
                while (b < &bands.back() && h > b->height) ++b;
                const auto& a = *(b - 1);
                const float t = std::clamp((h - a.height) / (b->height - a.height), 0.f, 1.f);
                auto color = glm::mix(a.color, b->color, t);
                color *= 1.f - stations[k].y * (h < -.18f ? .55f : .48f);
                const float dx = stations[k + (x + 1 < width)].x - stations[k - (x > 0)].x;
                const float dy = stations[k + (y + 1 < height ? width : 0)].x - stations[k - (y ? width : 0)].x;
                const float dh = std::max(.0001f, .5f * std::hypot(dx, dy));
                const auto line = [&](const Band& band) {
                    if (!band.contour) return 0.f;
                    const bool coast = band.height == 0;
                    return (coast ? .38f : .18f) * (1.f - glm::smoothstep(.15f, coast ? 1.45f : 1.05f,
                                                                     std::abs(h - band.height) / dh));
                };
                color *= 1.f - std::max(line(a), line(*b));
                pixels[k] = glm::u8vec4(glm::round(color), 255);
            }
        }
    }
};

void SpitChart::prepare(JobSystem& jobs, render::MeshData&& bed) {
    data = std::make_shared<Survey>();
    auto mesh = std::make_shared<render::MeshData>(std::move(bed));
    job = jobs.run("Tern Spit soundings", [sheet = data, mesh] { sheet->trace(*mesh); }, JobPriority::Low);
}

std::optional<float> SpitChart::sounding(V world) const {
    if (!data || !job.done()) return {};
    const auto p = glm::ivec2(glm::floor((world + half) * density));
    if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) return {};
    return .01f * data->cm[p.y * width + p.x];
}

std::optional<V> SpitChart::update(app::App& app, bool interactive) {
    if (!open || !interactive) held = false;
    if (!open || !data) return {};
    if (!job.done() && !app.jobs().workerCount()) app.jobs().wait(job);
    if (!job.done()) return {};
    if (!texture) {
        auto& device = app.device();
        auto map = device.createTexture({.width = width, .height = height, .name = "Tern Spit soundings"});
        if (!map || !device.upload({.texture = *map}, std::as_bytes(std::span(data->pixels)))) {
            open = false;
            return {};
        }
        texture = std::move(*map);
        std::vector<glm::u8vec4>().swap(data->pixels);
    }
    if (!interactive) return {};
    const auto& in = app.input();
    const auto mouse = in.mousePosition();
    const Frame view(app, centre, zoom);
    if (in.wheel().y != 0) {
        zoom = std::clamp(zoom * std::exp(in.wheel().y * .16f), 1.f, 5.f);
        const Frame next(app, centre, zoom);
        centre = Frame(app, next.centre + view.world(mouse) - next.world(mouse), zoom).centre;
    }
    if (in.mousePressed(app::MouseButton::Left)) {
        held = true;
        moved = false;
        press = mouse;
        origin = view.centre;
    }
    if (held) {
        moved |= glm::length(mouse - press) > 4.f;
        if (moved) centre = Frame(app, origin - (mouse - press) / view.scale, zoom).centre;
        if (in.mouseReleased(app::MouseButton::Left)) {
            held = false;
            if (!moved) return view.world(mouse);
        }
    }
    return {};
}

void SpitChart::draw(app::App& app, FontId font, const OrbitCamera& camera) const {
    if (!texture) return;
    auto c = Canvas::screen(app);
    const auto safe = c.safe();
    const float u = c.unit();
    const Frame view(app, centre, zoom);
    const auto white = rgb(0xf4fffa), ink = rgb(0x082b3d);
    c.image(app::imguiTexture(texture), {V(0), view.size}, Color(1.f), view.uv(V(0)), view.uv(view.size));

    const auto label = [&](V at, std::string_view text, float h, float alpha = 1.f, float align = 0.f) {
        c.text(at, {.font = font, .size = h * u, .color = rgb(0xf2fff9, alpha),
                    .outline = u, .outlineColor = rgb(0x002438, .46f * alpha),
                    .shadow = {0, 1 * u}, .shadowColor = rgb(0x001d30, .32f * alpha)}, text, {align, .5f});
    };

    const float gap = view.scale / u;
    const int step = gap < 1.65f ? 50 : gap < 5.f ? 25 : gap < 11.f ? 10 : 5;
    for (int d = 0; d < 2; ++d) {
        const int start = int(std::ceil(view.world(V(0))[d] / step)) * step;
        for (int i = start; i < view.world(view.size)[d]; i += step) {
            V a(0), b = view.size;
            a[d] = b[d] = view.plot(V(float(i)))[d];
            c.line(a, b, rgb(0xdafff9, i % (step * 4) == 0 ? .25f : .155f), std::max(.7f, u * .75f));
            if (a[d] < safe.min[d] + 30 * u || a[d] > safe.max[d] - (d ? 60 : 27) * u) continue;
            const V at = d ? V(safe.min.x + 8 * u, a.y + 8 * u) : V(a.x + 4 * u, safe.min.y + 12 * u);
            label(at, std::to_string(i), 11.5f, .8f);
        }
    }

    // The reticle is the point being observed. Place an off-sheet eye at the
    // intersection of its line of sight with the chart margin.
    const V focus = view.plot({camera.target.x, camera.target.z});
    const auto eye = camera.eye();
    const V station = view.plot({eye.x, eye.z});
    const V forward(-std::sin(camera.yaw), -std::cos(camera.yaw));
    const V right(-forward.y, forward.x);
    const V low = safe.min + V(32, 46) * u, high = safe.max - V(32, 68) * u;
    const V centrePoint = glm::clamp(focus, low, high);
    const V delta = station - centrePoint;
    const V reach = glm::mix(centrePoint - low, high - centrePoint, glm::greaterThanEqual(delta, V(0)));
    const V t = glm::mix(reach / glm::max(V(.0001f), glm::abs(delta)), V(1), glm::lessThan(glm::abs(delta), V(.0001f)));
    const V marker = centrePoint + delta * std::min({t.x, t.y, 1.f});
    if (safe.contains(focus)) {
        const float span = glm::length(focus - marker);
        if (span > u * 32.f) {
            const V ray = (focus - marker) / span;
            for (float s = 18 * u; s < span - 15 * u; s += 9 * u)
                c.line(marker + s * ray, marker + (s + 4 * u) * ray, rgb(0xf0ffff, .75f), 1.1f * u);
            c.ring(focus, 8.f * u, rgb(0x06324a, .7f), 3 * u);
            c.ring(focus, 8.f * u, white, 1.4f * u);
            c.circle(focus, 2 * u, white);
        }
    }
    const auto arrow = [&](float size, Color color) {
        const V nose = forward * size * u, flank = right * size * u * .68f;
        const std::array path{marker + nose * 1.25f, marker - nose + flank, marker - nose * .55f, marker - nose - flank};
        c.polygon(path, color);
    };
    arrow(13, ink);
    arrow(10, white);

    const V north = {safe.max.x - 34.f * u, safe.min.y + 68.f * u};
    label(north - V(0, 25) * u, "N", 14, 1, .5f);
    const std::array west{north - V(0, 14) * u, north + V(0, 6) * u, north + V(-7, 11) * u};
    const std::array east{west[0], west[1], north + V(7, 11) * u};
    c.polygon(west, white);
    c.polygon(east, rgb(0xf2fff9, .45f));

    const V title(safe.min.x + 21 * u, safe.max.y - 27 * u);
    label(title, "TERN SPIT", 19);
    const float bar = step * 2 * view.scale;
    const V base(safe.max.x - 22 * u - bar, safe.max.y - 20 * u);
    c.line(base, base + V(bar, 0), white, 1.7f * u);
    for (float x : {0.f, bar * .5f, bar}) c.line(base + V(x, 0), base + V(x, -6 * u), white, 1.5f * u);
    label(base + V(bar * .5f, -16 * u), std::format("{} m", step * 2), 13, 1, .5f);
    const auto pointer = app.input().mousePosition();
    const bool hovering = safe.contains(pointer) && pointer.x > 0 && pointer.y > 0;
    const V fix = hovering ? view.world(pointer) : V(camera.target.x, camera.target.z);
    if (const auto h = sounding(fix); h && safe.size().x > 545.f * u) {
        label({safe.center().x, title.y}, std::format("{}   {:.2f} m", *h < 0.f ? "DEPTH" : "HEIGHT", std::abs(*h)),
              15, 1, .5f);
    }
}
} // namespace demo
