#pragma once

#include "FleetBoat.h"

#include <imgui.h>

namespace demo {
// Speed through water is signed along the keel. The direction of thrust
// can already be astern while the hull is still making way ahead.
inline void helmDisplay(ImDrawList& draw, ImVec2 base, float width, float speed, float yaw, float roll, float helm,
                        float throttle, bool capsized, const FleetBoat& craft, bool mobile) {
    constexpr auto mint = IM_COL32(136, 247, 216, 255), white = IM_COL32(241, 251, 255, 255),
                   dim = IM_COL32(169, 197, 208, 255), amber = IM_COL32(255, 182, 97, 255);
    const float s = std::min(1.18f, width / 366.f);
    auto at = [&](float x, float y) { return ImVec2(base.x + x * s, base.y + y * s); };
    auto label = [&](float x, float y, float size, ImU32 color, const std::string& str) {
        auto font = ImGui::GetFont();
        float half = font->CalcTextSizeA(size * s, FLT_MAX, 0, str.c_str()).x * .5f;
        draw.AddText(font, size * s, {base.x + x * s - half, base.y + y * s}, color, str.c_str());
    };
    if (capsized) {
        draw.AddRectFilled(at(-115, -32), at(115, 0), IM_COL32(5, 21, 32, 220), 10 * s);
        label(0, -24, 15, amber, "CAPSIZED   |   DRIVE OFF");
        return;
    }
    const bool rig = craft.rigged();
    const bool turbo = craft.type == FleetBoat::Thunder;
    draw.AddRectFilled(at(-182, rig || turbo ? -90 : -69), at(182, 0), IM_COL32(5, 21, 32, 222), 11 * s);
    if (turbo) {
        label(-108, -83, 13, amber, mobile ? "TURBO" : "[SHIFT] TURBO");
        draw.AddRectFilled(at(-36, -79), at(163, -74), IM_COL32(67, 87, 96, 255), 2 * s);
        if (craft.boost > .005f)
            draw.AddRectFilled(at(-36, -79), at(-36 + 199 * craft.boost, -74), amber, 2 * s);
    }
    if (rig) {
        const auto& c = craft.control;
        const auto state = c.canvas == 0 ? "BARE" : glm::length(craft.loads.air) < 5.f ? "LUFF" : "SAIL";
        const auto hint = mobile ? "" : c.canvas == 0 ? "    [G] RAISE" : "    [G] LOWER";
        label(0, -83, 13, mint,
              std::format("{}{}    SHEET {:.0f} / {:.0f} DEG{}", state, std::abs(throttle) > .015f ? " + AUX" : "",
                          glm::degrees(std::abs(craft.dynamics.sails.front().sheet)),
                          glm::degrees(craft.dynamics.sails.front().maxSheet), hint));
    }
    label(-136, -61, 11, dim, "KNOTS");
    label(-136, -47, 24, white, std::format("{:.1f}", std::abs(speed) * 1.94384f));
    label(-136, -18, 12, mint, std::format("{:.0f} KM/H", std::abs(speed) * 3.6f));
    label(-53, -61, 11, dim, "HDG");
    label(-53, -47, 23, white, std::format("{:03}", int(std::round(360.f - glm::degrees(yaw))) % 360));
    label(-53, -18, 12, speed < -.12f ? amber : mint, speed < -.12f ? "ASTERN" : speed > .12f ? "AHEAD" : "STOP");
    label(34, -61, 11, dim, "HELM");
    label(34, -47, 21, white, std::abs(helm) < .005f ? "0%" : std::format("{:+.0f}%", 100.f * helm));
    draw.AddRectFilled(at(-5, -15), at(73, -11), IM_COL32(69, 96, 109, 255), 2 * s);
    draw.AddRectFilled(at(34 + std::min(0.f, helm) * 39, -15), at(34 + std::max(0.f, helm) * 39, -11), mint);
    draw.AddLine(at(34, -18), at(34, -8), white, s);
    label(133, -61, 11, dim, rig ? "AUX" : "POWER");
    label(133, -47, 21, throttle < -.01f ? amber : white,
          std::format("{:.0f}%", std::abs(throttle) < .005f ? 0.f : 100.f * throttle));
    label(133, -18, 12, std::abs(roll) > 22 ? amber : mint, std::format("HEEL {:.0f} DEG", std::abs(roll)));
}
} // namespace demo
