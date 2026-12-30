#pragma once

#include "FleetBoat.h"
#include "Hud.h"
#include "RoofPanel.h"
#include "ScreenGate.h"

namespace demo {
// Speed through water is signed along the keel. Thrust can already be
// astern while the hull is still making way ahead.
// The switch for the power trim of the boat at hand.
struct TiltReadout {
    const OutboardTilt* tilt = nullptr;
    float limit = 0;
    int engines = 1, running = 1;
    bool hot = false; // one of them has no cooling water
    float lower = 0; // signed angle at the lower stop
    bool idleOnly = false; // all running outboards have their propellers clear
    float gauge() const { return OutboardTilt::gauge(tilt->angle, limit); } // of the outboards
};

// What keeps the anchor of the Squall on board.
enum class AnchorNote { None, Quiet, Fast, Deep }; // Quiet: she cannot anchor here, and nobody asked

inline void helmDisplay(const hud::Readout& d, float speed, float yaw, float roll, float helm, float throttle,
                        bool capsized, const FleetBoat& craft, const RoofPanel* roof,
                        const ScreenGate* gate, const TiltReadout& trim, AnchorNote anchorNote, bool mobile, bool detail) {
    using namespace hud;
    if (capsized) {
        d.label(0, -20, 17, danger, "Capsized   /   Drive off");
        return;
    }
    const int heading = degrees(-glm::degrees(yaw));
    const bool rig = craft.rigged(), turbo = craft.type == FleetBoat::Thunder;
    const bool backing = speed < -.12f;
    const auto power = throttle < -.005f ? warm : sea;
    const float kn = std::abs(speed) * 1.94384f;
    d.label(-46, -26, 40, paper, std::format("{:.1f}", kn), 1);
    d.label(-38, -33, 17, backing ? warm : sea, backing ? "REV" : "KN", 0);
    d.label(-38, -14, 15, paper, std::format("{:.0f} km/h", std::abs(speed) * 3.6f), 0);
    d.stroke(27, -39, 27, -11, rgb(0xffffff, .9f), 1.65f);
    d.label(36, -25, 26, paper, std::format("{:03}°", heading), 0);
    d.label(116, -25, 17, sea, compass(heading), 1);
    d.lane(-111, -1, 222, std::abs(throttle), power);
    if (detail) {
        d.label(-110, -59, 14, power, std::format("{} {:+d}%", rig ? "AUX" : "PWR", int(std::round(throttle * 100))),
                0);
        d.label(1, -59, 14, silver, std::format("HELM {:+d}%", int(std::round(helm * 100))));
        d.label(111, -59, 14, std::abs(roll) > 22 ? warm : silver, std::format("HEEL {:.0f}°", std::abs(roll)), 1);
    } else if (std::abs(roll) > 22) {
        d.label(110, -59, 16, warm, std::format("Heel {:.0f}°", std::abs(roll)), 1);
    }
    // A tiller mark only while turning. A second bar is reserved for the jets.
    if (std::abs(helm) > .015f) {
        auto p = d.at(111 * std::clamp(helm, -1.f, 1.f), -1);
        dot(d.canvas, p, 3.3f * d.u, paper);
    }
    const float extra = detail || std::abs(roll) > 22 ? -83 : -59;
    if (turbo) {
        d.label(-110, extra, 15, warm, mobile ? "TURBO" : "Shift   TURBO", 0);
        d.lane(-2, extra, 112, craft.boost, warm);
    }
    // The roof and the folding top have their line while they move and while the boat lies or potters about.
    if (roof && (roof->moving() || std::abs(speed) < 2.5f)) {
        const auto state = roof->moving() ? (roof->open ? "Roof opening" : "Roof closing")
                           : roof->open   ? "Roof open"
                                          : "Roof closed";
        d.label(0, extra, 15, paper,
                std::format("{}{}", state,
                            mobile       ? ""
                            : roof->open ? "     G  Close"
                                         : "     G  Open"));
    }
    const auto& top = craft.bimini;
    const bool showingTop = craft.type == FleetBoat::Jet && (top.moving() || std::abs(speed) < 2.5f);
    if (showingTop) {
        const auto state = top.moving() ? (top.open ? "Top unfolding" : "Top folding") : top.open ? "Top up" : "Top folded";
        d.label(0, extra, 15, paper,
                std::format("{}{}", state, mobile ? "" : top.open ? "     G  Fold" : "     G  Unfold"));
    }
    // The manuals want the windscreen secured under way: an open gate stays on show then.
    const bool showingGate = gate && (gate->moving() || gate->open || std::abs(speed) < 2.5f);
    if (showingGate) {
        const auto state = gate->moving() ? (gate->open ? "opening" : "closing") : gate->open ? "open" : "closed";
        const bool over = craft.type == FleetBoat::Jet; // the top has the first line and the G key there
        d.label(0, extra - (showingTop ? 22 : 0), 15, gate->open && std::abs(speed) >= 2.5f ? warm : paper,
                std::format("Windscreen gate {}{}", state,
                            mobile ? std::string() : std::format("     {}  {}", over ? 'H' : 'G', gate->open ? "Close" : "Open")));
    }
    // The hatch in the wheelhouse roof of the Squall, and the switch of her searchlight.
    const auto& lid = craft.hatch;
    const bool showingLid = craft.type == FleetBoat::Squall && (lid.moving() || std::abs(speed) < 2.5f);
    if (showingLid) {
        const auto state = lid.moving() ? (lid.open ? "Hatch opening" : "Hatch closing") : lid.open ? "Hatch open" : "Hatch closed";
        d.label(0, extra, 15, paper,
                std::format("{}{}", state, mobile ? "" : lid.open ? "     G  Close" : "     G  Open"));
    }
    // Gale 38 has a pair of them and no hatch.
    const bool pair = craft.type == FleetBoat::Pilot;
    if ((craft.type == FleetBoat::Squall || pair) && !mobile && (std::abs(speed) < 2.5f || craft.lamps.search))
        d.label(0, extra - (pair ? 0 : showingLid ? 44 : 22), 15, paper,
                std::format("Searchlight{} {}", pair ? "s" : "", craft.lamps.search ? "on     N  Off" : "off     N  On"));
    // Her anchor, for as long as she lies to it or could, and why not for a moment after the key.
    const auto& gear = craft.anchor;
    const bool lyingTo = !gear.stowed() || gear.down;
    if (craft.type == FleetBoat::Squall && (lyingTo || anchorNote != AnchorNote::Quiet)) {
        const auto state = !lyingTo && anchorNote == AnchorNote::Fast ? std::string("Slow down to anchor")
                           : !lyingTo && anchorNote == AnchorNote::Deep ? std::string("No anchoring at this depth")
                           : !lyingTo                                   ? std::string("Anchor stowed")
                           : !gear.down                                 ? std::format("Anchor coming home {:.0f} m", gear.paid())
                           : gear.set && !gear.moving()                 ? std::format("At anchor, {:.0f} m of chain", gear.paid())
                                                                        : std::format("Anchor going down {:.0f} m", gear.paid());
        const bool ready = lyingTo || anchorNote == AnchorNote::None;
        d.label(0, extra - (mobile ? 22 : 44) - (showingLid ? 22 : 0), 15, paper,
                std::format("{}{}", state, mobile || !ready ? "" : gear.down ? "     X  Haul in" : "     X  Let go"));
    }
    // The tilt of the outboards stays on show for as long as they are not all the way down.
    if (const auto* tilt = trim.tilt; tilt && trim.lower < 0.f) {
        const bool showingRoof = roof && (roof->moving() || std::abs(speed) < 2.5f);
        d.label(0, extra - (showingRoof ? 22 : 0), 15, paper,
                std::format("Drive trim {:+.1f}°{}", glm::degrees(tilt->angle + trim.lower),
                            mobile ? "" : "     Q  In     E  Out"));
    } else if (tilt && (tilt->moving() || tilt->angle > 0 || std::abs(speed) < 2.5f)) {
        const float limit = tilt->pushed ? OutboardTilt::trimRange : trim.limit; // under power it stops there
        const auto engines = trim.engines > 1 ? "Engines" : "Engine";
        const auto raised = [&](std::string_view state) {
            return std::format("Trailer {:.1f}, {}", trim.gauge(), state);
        };
        const auto state = trim.hot                                 ? std::string("No cooling water")
                           : tilt->angle <= 0                       ? std::format("{} down", engines)
                           : tilt->angle <= OutboardTilt::trimRange ? std::format("Trim {:.1f}", trim.gauge())
                           : trim.running == 0                      ? raised("off")
                           : trim.running < trim.engines            ? raised(std::format("{} running", trim.running))
                                                                    : raised(trim.idleOnly ? "idle only" : "slow only");
        d.label(0, extra - (showingGate || showingLid ? 22 : 0), 15,
                trim.hot ? danger : tilt->angle > OutboardTilt::trimRange ? warm : paper,
                std::format("{}{}{}", state, mobile || tilt->angle <= 0 ? "" : "     Q  Lower",
                            mobile || tilt->angle >= limit ? "" : "     E  Raise"));
    }
    if (rig) {
        const auto& c = craft.control;
        const auto state = c.canvas == 0 ? "Bare poles" : glm::length(craft.loads.air) < 5.f ? "Luffing" : "Sailing";
        const auto hint = mobile ? "" : c.canvas == 0 ? "     G  Raise" : "     G  Lower";
        const auto sheet = c.canvas == 0 ? std::string()
                                         : std::format("    {:.0f}° / {:.0f}°",
                                                       glm::degrees(std::abs(craft.dynamics.sails.front().sheet)),
                                                       glm::degrees(craft.dynamics.sails.front().maxSheet));
        d.label(0, extra, 15, paper,
                std::format("{}{}{}{}", state, std::abs(throttle) > .015f ? " + aux" : "", sheet, hint));
    }
}
} // namespace demo
