#pragma once
#include "CayFlight.h"
#include "Hud.h"
#include <format>
#include <imgui.h>

namespace demo {
// Bank and pitch rotate the ladder through a fixed pair of wings. The gap
// at the centre preserves a view of the runway in the cockpit.
inline void flightDisplay(const CayFlight& f, const hud::Readout& d, bool mobile, bool cockpit, bool ready,
                          bool detail) {
    using namespace hud;
    if (!ready) {
        d.label(0, 0, 14, sea, "Preparing Cay 172…");
        return;
    }
    const float sn = std::sin(-f.bank), cs = std::cos(-f.bank);
    auto dial = [&](float u, float v) { return d.at(u * cs - v * sn, u * sn + v * cs); };
    const float h = glm::clamp(glm::degrees(f.pitch) * .75f, -23.f, 23.f);
    for (int i = -3; i <= 3; ++i) {
        float y = h + i * 7.5f;
        if (std::abs(y) > 23.f) continue;
        const float side = i == 0 ? 23.f : 5.f;
        line(d.canvas, dial(-side, y), dial(side, y), i == 0 ? paper : rgb(0xffffff, .68f),
             d.u * (i == 0 ? 1.65f : 1.05f));
    }
    for (float side : {-1.f, 1.f}) {
        d.stroke(17 * side, 0, 5 * side, 0, warm, 2.3f);
        d.stroke(5 * side, 0, 0, 4, warm, 2.3f);
    }
    const auto heading = degrees(f.heading());
    const bool warning = f.stall || (!f.afloat && std::abs(f.attack) > .202f);
    d.label(-69, -11, 28, paper, std::format("{:.0f}", f.speed * 1.94384f), 1);
    d.label(-63, -9, 15, sea, "KN", 0);
    d.label(-41, 15, 17, silver, std::format("{}  {:03}°", compass(heading), heading), 1);
    d.label(41, -11, 24, paper, std::format("{:.0f} ft", std::max(0.f, f.altitude * 3.28084f)), 0);
    d.label(41, 15, 15, silver,
            f.afloat ? "On water" : std::format("{:+} ft/min", int(std::round(f.climb * 19.685f)) * 10), 0);
    d.lane(-122, 33, 244, f.throttle, f.ignition ? sea : silver);
    const float shift = cockpit ? 1.f : -1.f;
    float y = shift * 51.f;
    if (f.grounded || warning) {
        d.label(0, y, 16, danger,
                f.grounded ? (mobile ? "Reset aircraft" : "R   Reset aircraft")
                : f.stall  ? "Stall"
                           : "High angle of attack");
        y += 22 * shift;
    }
    if (!f.grounded && (!f.ignition || f.cranking())) {
        d.label(0, y, 16, warm, f.cranking() ? "Starting engine…" : mobile ? "Engine off" : "I   Start engine");
        y += 20 * shift;
    }
    if (detail) {
        d.label(0, y, 15, silver,
                std::format("Throttle {:.0f}%     Flaps {:.0f}°     {} rpm", f.throttle * 100, f.flap,
                            int(std::round(f.rpm / 10)) * 10));
        y += 18 * shift;
        if (!f.afloat && !f.grounded) {
            d.label(0, y, 13, warning ? warm : silver,
                    std::format("AOA {:+.1f}°     {:+.1f} G", glm::degrees(f.attack), f.load));
            y += 18 * shift;
        }
    } else if (f.flap > 0 && !f.afloat && !warning) {
        d.label(0, y, 15, silver, std::format("Flaps {:.0f}°", f.flap));
    }
    if (!mobile && !cockpit && f.afloat && !f.grounded && f.ignition && !f.cranking() && f.speed < 3.f) {
        d.label(0, y, 13.5f, paper, "I   Stop engine     Space   Power     ↑ ↓   Pitch");
        if (detail) d.label(0, y - 18, 12.5f, silver, "Q E   Rudder     Z X   Flaps     V   View");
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
