#pragma once
#include "CayFlight.h"
#include <format>
#include <imgui.h>

namespace demo {
// A compact flight display in safe-area points. The horizon stays level in the world.
inline void flightDisplay(const CayFlight& f, ImDrawList& draw, ImVec2 origin, float available, bool mobile,
                          bool cockpit, bool ready) {
    const float s = std::min(1.18f, available / 396.f);
    auto point = [&](float x, float y) { return ImVec2(origin.x + x * s, origin.y + y * s); };
    constexpr ImU32 white = IM_COL32(241, 251, 255, 255), mint = IM_COL32(136, 247, 216, 255),
                    dim = IM_COL32(169, 197, 208, 255), orange = IM_COL32(255, 176, 81, 255);
    auto label = [&](float x, float y, float size, ImU32 color, const std::string& str) {
        draw.AddText(ImGui::GetFont(), size * s, point(x, y), color, str.c_str());
    };
    draw.AddRectFilled(point(-193, -42), point(193, 42), IM_COL32(5, 21, 32, 220), 12 * s);
    if (!ready) {
        label(-86, -8, 14, mint, "Preparing Cay 172...");
        return;
    }
    const float a = -f.bank;
    auto dial = [&](float u, float v) {
        return point(u * std::cos(a) - v * std::sin(a), u * std::sin(a) + v * std::cos(a));
    };
    const float h = glm::clamp(glm::degrees(f.pitch) * .98f, -26.f, 26.f);
    draw.AddCircleFilled(point(0, 0), 35 * s, IM_COL32(58, 133, 173, 255), 52);
    // Circle segment below the rotated horizon.
    const float cut = std::asin(h / 35.f);
    for (int i = 0; i <= 40; ++i) {
        float t = cut + (glm::radians(180.f) - 2 * cut) * float(i) / 40.f;
        draw.PathLineTo(dial(35 * std::cos(t), 35 * std::sin(t)));
    }
    draw.PathFillConvex(IM_COL32(151, 96, 60, 255));
    const float chord = std::sqrt(35 * 35 - h * h);
    draw.AddLine(dial(-chord, h), dial(chord, h), white, 1.35f * s);
    for (int i = -3; i <= 3; ++i)
        if (i && std::abs(h + 9.8f * i) < 31.f) draw.AddLine(dial(-7, h + 9.8f * i), dial(7, h + 9.8f * i), white, s);
    for (float side : {-1.f, 1.f}) {
        draw.AddLine(point(19 * side, 0), point(6 * side, 0), orange, 2.4f * s);
        draw.AddLine(point(6 * side, 0), point(0, 4), orange, 2.4f * s);
    }
    draw.AddCircle(point(0, 0), 35 * s, IM_COL32(85, 116, 132, 255), 52, 1.4f * s);
    label(-180, -31, 11, dim, "KNOTS");
    label(-180, -16, 23, white, std::format("{:03}", int(std::round(f.speed * 1.94384f))));
    label(-180, 14, 12, mint, std::format("PWR {:3}%", int(std::round(f.throttle * 100))));
    label(-109, -31, 11, dim, "HDG");
    label(-109, -16, 21, white, std::format("{:03}", int(std::round(f.heading())) % 360));
    label(-109, 14, 12, mint, std::format("FLAP {:02}", int(std::round(f.flap))));
    label(48, -31, 11, dim, "ALT FT");
    label(48, -16, 21, white, std::format("{:04}", std::max(0, int(std::round(f.altitude * 3.28084f)))));
    label(48, 14, 12, mint, std::format("{:+} FPM", int(std::round(f.climb * 19.685f)) * 10));
    label(125, -31, 11, dim, "RPM");
    label(125, -16, 18, white, std::to_string(int(std::round(f.rpm / 10)) * 10));
    label(125, 14, 12, f.stall || f.grounded ? orange : mint,
          f.grounded ? "RESET"
          : f.afloat ? "WATER"
          : f.stall  ? "STALL"
                     : "FLIGHT");
    if (!f.afloat && !f.grounded) {
        const float y = cockpit ? 46.f : -70.f;
        const bool warning = f.stall || std::abs(f.attack) > .202f;
        draw.AddRectFilled(point(-105, y), point(105, y + 24), IM_COL32(5, 21, 32, 220), 8 * s);
        label(-94, y + 5, 13, warning ? orange : mint, std::format("AOA {:+.1f}", glm::degrees(f.attack)));
        label(22, y + 5, 13, f.stall ? orange : white, f.stall ? "STALL" : std::format("{:+.1f} G", f.load));
    }
    if (!mobile && !cockpit && f.afloat && f.speed < 3.f) {
        draw.AddRectFilled(point(-193, -104), point(193, -46), IM_COL32(5, 21, 32, 207), 9 * s);
        label(-181, -98, 12, white, "Space Full/Idle   W/S Power   Arrows Pitch/Bank");
        label(-181, -81, 12, white, "A/D Bank          Q/E Rudder  Z/X Flaps");
        label(-181, -64, 12, mint, "V Cockpit         C Chase     R Reset");
    }
}

// The fixed pilot view projects the readouts onto the three radio bezels in the model.
template <typename Project>
inline void cayStack(const CayFlight& f, ImDrawList& draw, const char* beacon, glm::vec2 destination,
                     Project project) {
    const float bearing = std::fmod(540.f - glm::degrees(std::atan2(destination.x, destination.y)), 360.f);
    const int seconds = int(f.elapsed);
    const std::string rows[]{std::format("{} {:03}", beacon, int(std::round(bearing)) % 360),
                             std::format("{:.2f} NM", glm::length(destination) / 1852.f),
                             std::format("T {:02}:{:02}", seconds / 60, seconds % 60)};
    for (int i = 0; i < 3; i++) {
        const float y = 1.71f - .072f * i;
        // Project the four corners of the actual 132 x 38 mm receiver
        // glass. Lay out the live lettering once, then carry each glyph
        // with the panel as the pilot looks down or across the cabin.
        const auto tl = project({.067f, y + .020f, .707f}), tr = project({-.067f, y + .020f, .707f});
        const auto bl = project({.067f, y - .020f, .707f}), br = project({-.067f, y - .020f, .707f});
        if (!tl || !tr || !bl || !br) continue;
        const auto min = draw.GetClipRectMin(), max = draw.GetClipRectMax();
        const auto lo = glm::min(glm::min(*tl, *tr), glm::min(*bl, *br));
        const auto hi = glm::max(glm::max(*tl, *tr), glm::max(*bl, *br));
        if (hi.x < min.x || lo.x > max.x || hi.y < min.y || lo.y > max.y) continue;
        draw.AddQuadFilled({tl->x, tl->y}, {tr->x, tr->y}, {br->x, br->y}, {bl->x, bl->y}, IM_COL32(4, 16, 19, 255));
        auto* font = ImGui::GetFont();
        constexpr float width = 134.f, height = 40.f;
        const char* text = rows[i].c_str();
        const float w = font->CalcTextSizeA(24.f, 1000.f, 0, text).x;
        const float scale = std::min(1.15f, width * .92f / w);
        const ImVec2 origin{min.x + 4, min.y + 4};
        const int start = draw.VtxBuffer.Size;
        draw.AddText(font, 24.f, origin, i == 2 ? IM_COL32(255, 199, 97, 255) : IM_COL32(122, 238, 206, 255), text);
        for (int j = start; j < draw.VtxBuffer.Size; ++j) {
            auto& p = draw.VtxBuffer[j].pos;
            const float u = .5f + (p.x - origin.x - w * .5f) * scale / width;
            const float v = .5f + (p.y - origin.y - 12.f) * scale / height;
            const auto eye = glm::mix(glm::mix(*tl, *tr, u), glm::mix(*bl, *br, u), v);
            p = {eye.x, eye.y};
        }
    }
}
} // namespace demo
