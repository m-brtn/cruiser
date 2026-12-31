#include "MenuButtons.h"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace demo::menu {

using namespace quench;
using ui::Canvas;
using ui::Color;
using ui::Rect;
using ui::rgb;
using Point = glm::vec2;

constexpr auto kWhite = rgb(0xffffff), kGray = rgb(0xbbbbbb);

float unit(Point size, bool tall) {
    return std::min({size.x / (tall ? 360.f : 760.f), size.y / (tall ? 640.f : 420.f),
                     std::max(.85f, std::min(size.x / 1280.f, size.y / 720.f))});
}

bool contains(Rect r, Point p, float radius) {
    const Point inner = .5f * r.size() - Point(radius);
    return glm::length(glm::max(glm::abs(p - r.center()) - inner, Point(0))) <= radius;
}

float smooth(double t) {
    const float x = float(std::clamp(t, 0., 1.));
    return x * x * (3 - 2 * x);
}
Color faded(const Color& c, float alpha) { return {glm::vec3(c), c.a * alpha}; }

Color buttonTint(float lit) { return glm::mix(rgb(0x686868, .24f), rgb(0x888888, .32f), smooth(lit)); }

// Centre the capital H on every button so descenders and shadows never shift the baseline.
Point buttonText(Canvas& c, Point at, const ui::TextStyle& style, std::string_view label, float align) {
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
void arrowIcon(Canvas& c, Point at, float s, const Color& ink, float way) {
    const float w = .11f * s;
    c.line(at - Point(.40f * s * way, 0), at + Point(.38f * s * way, 0), ink, w);
    c.polyline(
        std::array{at + Point(.08f * way, -.32f) * s, at + Point(.40f * way, 0) * s, at + Point(.08f * way, .32f) * s},
        ink, w, false);
}

// `size`: of the letters, as in the journal's styles. ImGui's is the height of the font's line.
ui::TextStyle Buttons::type(float size, const Color& color) const {
    return {.font = font,
            .size = 1.366f * size,
            .color = color,
            .shadow = {0, color.g > .6f && shadows ? u : 0.f},
            .shadowColor = rgb(0, .45f)};
}
void Buttons::back(Canvas& c, Rect button) const {
    const float s = phone ? 4.f : 3.f * u;
    const Point at = phone ? button.center() : Point(button.min.x + 19 * u, button.center().y);
    c.polyline(std::array{at + Point(s, -2 * s), at - Point(s, 0), at + Point(s, 2 * s)}, kWhite, .6f * s, false);
    if (!phone) buttonText(c, {button.min.x + 32 * u, at.y}, type(15 * u, kWhite), "Back");
}

void Buttons::draw(Canvas& c, Rect r, std::string_view label, Kind kind, float light, float press,
                   std::string_view detail) const {
    const float push = 1.f - .065f * press;
    const bool primary = kind == Kind::Primary;
    const float lit = smooth(light);
    const auto tint = primary || kind == Kind::Exit
                        ? glm::mix(buttonTint(0), primary ? rgb(0x8af6d6, .72f * MenuGlass::fill)
                                                         : rgb(0xdf1766, .78f * MenuGlass::fill), lit)
                        : buttonTint(light);
    const float radius = phone ? cardRadius : cardRadius * u;
    const auto face = Rect::around(r.center(), r.size() * push);
    glass.rect(c, face, tint, radius);
    if (outlineFocus && lit > .01f && (kind == Kind::Plain || kind == Kind::Back))
        c.frame(face.grown(-u), faded(kWhite, .65f * lit), 1.5f * u, radius - u);
    const auto scale = c.transform(r.center(), 0, push, 1);
    if (kind == Kind::Back) return back(c, r);
    const auto text = type(phone ? 16.f : 15 * u, primary && lit > .42f ? rgb(0x090909) : kWhite);
    const bool center = phone && detail.empty();
    const float pad = phone ? 14.f : 16 * u;
    buttonText(c, center ? r.center() : Point(r.min.x + pad, r.center().y), text, label, center ? .5f : 0.f);
    if (!detail.empty())
        buttonText(c, {r.max.x - pad, r.center().y}, type(phone ? 14.f : 13 * u, faded(kWhite, .8f)), detail, 1.f);
}

void Buttons::choice(Canvas& c, Option& option, Style sizes, std::string_view label, std::string_view current,
                     std::span<const std::string_view> values, int selected, const char* off, float slider,
                     Rect& track) const {
    const bool rows = sizes.rows, hdr = sizes.hdr;
    const Rect& r = option.card;
    const float round = std::min(.75f * sizes.round, .3f * r.size().y);
    const float text = std::min(sizes.text, rows ? .42f * r.size().y : .255f * r.size().y);
    glass.rect(c, r, buttonTint(option.lit), round);
    if (outlineFocus && option.lit > .01f)
        c.frame(r.grown(-u), faded(kWhite, .65f * smooth(option.lit)), 1.5f * u, round - u);

    const float side = phone && rows ? 14.f : rows ? .32f * r.size().y : std::min(1.1f * text, .16f * r.size().y);
    const float high = phone ? std::min(42.f, (sizes.conditions && !rows ? .46f : .88f) * r.size().y)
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
    option.steps = !count || (!hdr && (rows || r.size().y < 4.8f * sizes.text)) || rest < 1.1f * text * float(count);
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
            track = {{start, control.min.y}, {std::max(start, end), control.max.y}};
            if (end > start + text) {
                const float thumb = glm::mix(start, end, slider);
                c.line({start, y}, {end, y}, faded(kWhite, .24f), .18f * text);
                c.line({start, y}, {thumb, y}, kWhite, .18f * text);
                c.circle({thumb, y}, (sizes.scrubbing ? .47f : .39f) * text, kWhite);
                buttonText(c, {edge - .24f * text, y}, value, current, 1.f);
                return;
            }
            track = {};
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
        glass.rect(c,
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

} // namespace demo::menu
