#include "LastLightDisplay.h"
#include "Hud.h"

#include <SDL3/SDL_scancode.h>
#include <imgui.h>
#include <quench/app/Input.h>

#include <format>

namespace demo::rescue {
namespace {
using namespace quench::ui;
using App = quench::app::App;
constexpr auto ink = rgb(0x051720), paper = rgb(0xfffaf0), mist = rgb(0xbad0d3), orange = rgb(0xffae59),
               mint = rgb(0x77f6d2), red = rgb(0xff805f);
std::string duration(float seconds) {
    const int whole = int(std::ceil(seconds));
    return std::format("{:02}:{:02}", whole / 60, whole % 60);
}

struct Panel {
    float u;
    V corner;
    bool portrait;
    explicit Panel(const App& app) {
        const auto a = app.safeArea();
        u = std::min({(a.height - 16.f) / 465.f, (a.width - 32.f) / 370.f, 1.75f});
        const float left = std::min((a.width - 360.f * u) * .5f, a.width * .054f);
        portrait = a.height > a.width * 1.15f;
        corner = {a.x + left, a.y + .5f * (a.height - 444 * u)};
        if (portrait) {
            u = std::min(u, a.height * .61f / 444.f);
            corner = V(a.x + (a.width - 360.f * u) * .5f, a.y + a.height - 457.f * u);
        }
    }
    V p(float x, float y) const { return corner + u * V{x, y}; }
    Rect previous() const { return Rect::at(p(-5, 135), V(44, 58) * u); }
    Rect next() const { return Rect::at(p(321, 135), V(44, 58) * u); }
    Rect go() const { return Rect::at(p(0, 340), V(360, 56) * u); }
    Rect leave(bool done) const { return Rect::at(p(done ? 0 : 88, 399), V(done ? 174 : 184, 45) * u); }
    Rect chart() const { return Rect::at(p(186, 399), V(174, 45) * u); }
};

struct Receiver {
    float u;
    V at;
    explicit Receiver(const App& app) {
        const auto a = app.safeArea();
        const bool phone = a.width < 515 && a.height > a.width;
        u = std::min({(a.width - (phone          ? 28.f
                                  : app.mobile() ? 166.f
                                                 : 134.f)) /
                          500.f,
                      std::clamp(a.height / 655.f, .98f, 1.68f), 1.65f});
        at = {a.x + .5f * a.width, a.y + (phone ? 74.f : 14.f) + 32.f * u};
    }
    Rect radio() const { return Rect::around(at - V(191 * u, 0), u * V(108, 64)); }
};

struct Finder {
    V centre, upper, lower;
    float u;
    explicit Finder(const App& app) {
        const auto a = app.safeArea();
        centre = V(app.windowWidth(), app.windowHeight()) * .5f;
        u = std::clamp(std::min((float(a.width) - 108.f) / 476.f, float(a.height) / 640.f), .72f, 1.6f);
        upper = V(a.x + .5f * a.width, a.y + 13.f + 23.f * u);
        lower = V(a.x + .5f * a.width, a.y + a.height - 15.f - 25.f * u);
        if (a.width < 478) upper.y = a.y + 81.f;
    }
    Rect zoomButton() const { return Rect::around(lower + V(158.f * u, 0), V(90.f * u, std::max(44.f, 52.f * u))); }
};

struct Ink {
    Canvas c;
    FontId font;
    bool inWorld = true;
    void label(V at, float size, Color color, std::string_view text, float align = 0.f) {
        if (inWorld)
            hud::text(c, font, at, size, color, text, align);
        else
            c.text(at, {.font = font, .size = size, .color = color}, text, {align, .5f});
    }
    void mark(V at, float scale, Color color, float pulse) {
        // A narrow lighthouse casting a split beam.
        const auto pt = [&](float x, float y) { return at + V(x, y) * scale; };
        c.polygon(std::array{pt(-2, -3), pt(2, -3), pt(4, 9), pt(-4, 9)}, color);
        c.rect(Rect::around(pt(0, -5), V(9, 2) * scale), color, .8f * scale);
        c.circle(pt(0, -9), 2.f * scale, color);
        for (float side : {-1.f, 1.f}) {
            const float edge = side * (13.f + pulse);
            c.polygon(std::array{pt(side * 4, -9), pt(edge, -12), pt(edge, -6)}, color);
            c.line(pt(0, 12), pt(side * 9, 12), color, 1.6f * scale);
        }
    }

    void dispatch(const App& app, const Mission& run, int best, float time) {
        const Panel l(app);
        const float u = l.u;
        const auto p = [&](float x, float y) { return l.p(x, y); };
        const auto text = [&](float x, float y, float size, Color col, std::string_view name, float a = 0) {
            label(p(x, y), size * u, col, name, a);
        };
        // Full-height photographic fade. Keep the centre of the frame clear for the live boat.
        const float w = c.window().x, h = c.window().y;
        const float end = std::min(w, p(570, 0).x);
        const float dim = std::min(end, p(220, 0).x);
        const auto left = IM_COL32(2, 14, 24, 242), middle = IM_COL32(2, 17, 26, 217);
        const auto right = IM_COL32(2, 17, 26, w < p(510, 0).x ? 182 : 0);
        if (l.portrait) {
            const float bottom = p(0, 29).y;
            const auto clear = IM_COL32(2, 17, 26, 0);
            c.list()->AddRectFilledMultiColor({0, .51f * bottom}, {w, bottom}, clear, clear, middle, middle);
            c.list()->AddRectFilledMultiColor({0, bottom}, {w, h}, middle, middle, left, left);
        } else {
            c.list()->AddRectFilledMultiColor({0, 0}, {dim, h}, left, middle, middle, left);
            c.list()->AddRectFilledMultiColor({dim, 0}, {end, h}, middle, right, right, middle);
        }
        const bool complete = run.phase == Phase::Safe;
        const auto accent = complete ? mint : (run.done() ? red : orange);
        mark(p(16, 18), u, accent, std::sin(3.f * time) * 2.f);
        text(44, 18, 12.5f, accent, "SALTWIND    /    RESCUE SERVICE");
        text(-3, 73, 62, paper, "Last Light");
        c.line(p(0, 123), p(360, 123), rgb(0xd0eef4, .36f), u);
        const auto point = app.input().mousePosition();
        const auto hover = [&](Rect r) { return !app.mobile() && r.contains(point); };
        for (int sign : {-1, 1}) {
            const auto r = sign < 0 ? l.previous() : l.next();
            if (hover(r)) c.rect(r.grown(-3 * u), rgb(0xffffff, .1f), 8 * u);
            const auto at = r.center();
            for (float side : {-1.f, 1.f})
                c.line(at + V(3.f * sign, 0) * u, at + V(-4.f * sign, 7 * side) * u, accent, 2.1f * u);
        }
        text(180, 163, 23, paper, run.call().name, .5f);
        for (int j = 0; j < int(calls.size()); ++j)
            c.rect(Rect::around(p(180 + 29.f * (j - .5f * (calls.size() - 1)), 191), V(23, 2.8f) * u),
                   j == run.index ? accent : rgb(0xffffff, .23f), u);
        if (!run.done()) {
            text(0, 227, 17, paper, run.call().report);
            text(0, 253, 14.5f, mist,
                 run.patrol()     ? "Spot two flashes from the air. Relay the fix."
                 : run.blackout() ? "Sweep the last fix. Listen for their horn."
                                  : "Follow the signal. Bring both survivors home.");
            text(0, 298, 14, accent, std::format("{}   /   {}", run.call().weather, duration(run.call().seconds)));
            text(360, 298, 14, mist,
                 best           ? std::format("BEST   {}", best)
                 : run.patrol() ? "CAY 172  /  CRUISER"
                                : "SPORT CRUISER",
                 1);
        } else {
            const char* outcome = complete                         ? "Two survivors ashore"
                                  : run.reason == Reason::Timeout  ? "The harbour closed"
                                  : run.reason == Reason::Capsized ? "Rescue boat capsized"
                                                                   : "Too many hard impacts";
            text(0, 227, 21, accent, outcome);
            text(0, 258, 14, paper,
                 std::format("{}   /   {:.0f} m sailed   /   {:.0f}% care", duration(float(run.elapsed)), run.sailed,
                             run.condition));
            text(0, 300, 16, paper, std::format("SCORE    {}", run.score()));
            if (best) text(360, 300, 14, mist, std::format("BEST   {}", best), 1);
        }
        const auto go = l.go();
        c.rect(go, hover(go) ? paper : accent, 6 * u);
        text(19, 368, 17, ink, run.done() ? "Try again" : run.patrol() ? "Start air search" : "Cast off");
        const bool pad = app.input().gamepadConnected();
        if (!app.mobile()) text(308, 368, 12, ink, pad ? "A" : "ENTER", 1);
        c.line(p(320, 368), p(339, 368), ink, 2 * u);
        for (float dy : {-7.f, 7.f}) c.line(p(339, 368), p(332, 368 + dy), ink, 2 * u);
        text(run.done() ? 87 : 180, 422, 13.5f, hover(l.leave(run.done())) ? paper : mist,
             app.mobile() ? "Free cruise" : pad ? "Free cruise     B" : "Free cruise     F", .5f);
        if (run.done()) {
            text(273, 422, 13.5f, hover(l.chart()) ? paper : mint,
                 app.mobile() ? "Voyage log" : pad ? "Voyage log    X" : "Voyage log    M", .5f);
        }
    }

    void instruments(const App& app, const Mission& job, const Sounder& radar) {
        const auto a = app.safeArea();
        const bool stacked = a.height > a.width;
        const float u = std::clamp(std::min(a.width / (stacked ? 370.f : 950.f), a.height / 670.f), .91f, 1.55f);
        const float pad = app.mobile() ? std::clamp(std::min(a.width * .073f, a.height * .087f), 24.f, 36.f) : 0.f;
        const float base = a.y + a.height;
        // The narrow layout sits above the rudder pads, in the gap between
        // the throttle column and the left edge of the safe area.
        const bool raised = app.mobile() && a.width - 9 * pad < 242.f;
        const float gap = a.width - (raised ? 4 * pad + 44.f : 9 * pad);
        const float scale = std::min(u, (gap - 12.f) / 222.f);
        const float lift = raised ? 2 * pad + 21.f : 0.f;
        const V at{a.x + (app.mobile() ? a.width * .5f : a.width - 137 * scale), base - lift - 22 * scale};
        const hud::Readout d{c, font, at, scale};
        const auto heading = hud::degrees(job.player.heading);
        d.label(-48, -25, 34, paper, std::format("{:.1f}", std::abs(radar.speed) * Mission::knots), 1);
        d.label(-41, -19, 16, radar.speed < -.12f ? orange : mint, radar.speed < -.12f ? "REV" : "KN", 0);
        d.label(23, -23, 25, paper, std::format("{:03}°", heading));
        d.label(110, -21, 17, radar.throttle < -.01f ? orange : hud::silver,
                std::format("{}%", int(std::round(100 * radar.throttle))), 1);
        d.lane(-110, -1, 220, std::abs(radar.throttle), radar.throttle < 0 ? orange : mint);
        if (std::abs(radar.helm) > .015f) hud::dot(c, d.at(109 * radar.helm, -1), 3.2f * scale, paper);

        // Heading-up sounder. Each scan line batches equal depth bands.
        // Leave enough space for steering on a touch screen.
        const float bottom = base - (stacked ? lift + 72 * scale : app.mobile() ? 2 * pad + 24.f : 16.f);
        const float radius = std::min({72.f * u, (bottom - a.y - 2 * pad - 41.f) * .5f,
                                       stacked ? .17f * a.width : (a.width * .5f - 146 * scale - 28.f) * .5f + pad});
        if (radius < 32.f) return;
        const V centre{a.x + radius + 16.f, bottom - radius};
        const auto facing = forward(job.player.heading), beam = right(facing);
        const bool close = job.phase == Phase::Transfer || (job.inbound() && job.range() < 50);
        const float metres = close ? 55.f : 160.f;
        auto local = [&](V world) {
            const V delta = world - job.player.at;
            return V(glm::dot(beam, delta), -glm::dot(facing, delta)) * (radius / metres);
        };
        // Only non-navigable ground and shallow water carry a tint.
        c.ring(centre, radius, hud::edge, 3.2f * u);
        constexpr int half = 36;
        const float pixel = radius / half;
        for (int j = -half; j < half; ++j) {
            const float y = j + .5f;
            const int col = int(std::sqrt(half * half - y * y) + .5f);
            int start = -col, band = 0;
            for (int i = -col; i <= col; ++i) {
                const auto q = job.player.at + ((i + .5f) * beam - y * facing) * (metres / half);
                const float depth = i == col ? 10.f : radar.depth(q);
                const int next = depth < .95f ? 2 : depth < 2.25f ? 1 : 0;
                if (next == band) continue;
                if (band) {
                    const V topLeft = centre + V(start, j) * pixel;
                    c.rect(Rect::at(topLeft, V(pixel * (i - start), pixel + .1f)),
                           band == 2 ? rgb(0xffdd94, .63f) : rgb(0x89f4dd, .45f));
                }
                start = i;
                band = next;
            }
        }
        c.ring(centre, radius, rgb(0xe4fffb, .91f), 1.2f * u);
        c.ring(centre, .5f * radius, rgb(0xa7eeea, .23f), u);
        for (int i = 0; i < 24; i++) {
            const V dir = forward(i * 15.f - job.player.heading);
            c.line(centre + dir * (radius - (i % 6 ? 3 : 7) * u), centre + dir * radius,
                   i % 6 ? rgb(0xffffff, .36f) : paper, u);
        }
        const V north = centre + forward(-job.player.heading) * (radius - 15 * u);
        label(north, 11 * u, paper, "N", .5f);
        for (V post : radar.piers) {
            const auto v = local(post);
            if (glm::length(v) < radius - 2 * u) hud::dot(c, centre + v, 1.8f * u, red);
        }
        for (V other : radar.contacts) {
            const auto v = local(other);
            if (glm::length(v) < radius - 2 * u) hud::dot(c, centre + v, 2.1f * u, paper);
        }
        const auto pin = [&](V pos, Color col, bool edge) {
            V v = local(pos);
            const auto length = glm::length(v);
            if (length > radius - 3 * u) {
                if (!edge) return;
                v *= (radius - 3 * u) / length;
            }
            c.ring(centre + v, 6 * u, col, 1.1f * u);
            hud::dot(c, centre + v, 2.8f * u, col);
        };
        if (job.phase != Phase::Search) pin(job.launch(), orange, !job.inbound());
        if (job.scanning()) {
            // The ring is the reported search area, never a live GPS fix.
            const auto fix = local(job.call().lastReport);
            const float size = 58.f * radius / metres;
            for (int i = 0; i < 36; i += 2) {
                const V a = fix + forward(i * 10.f) * size;
                const V b = fix + forward((i + 1) * 10.f) * size;
                if (glm::length(a) < radius && glm::length(b) < radius)
                    c.line(centre + a, centre + b, orange, 1.4f * u);
            }
            pin(job.call().lastReport, orange, true);
            const auto end = [&](float angle) { return centre + forward(angle) * radius * (job.reach() / metres); };
            const V a = end(job.sweep - job.cone()), b = end(job.sweep + job.cone());
            c.polygon(std::array{centre, a, b}, rgb(0xbde9ff, .29f));
            c.line(centre, end(job.sweep), paper, 1.4f * u);
        }
        if (job.inbound()) pin(job.station, mint, true);
        const auto xy = [&](float x, float y) { return centre + u * V(x, y); };
        c.polyline(std::array{xy(0, -8), xy(5, 5), xy(0, 3), xy(-5, 5)}, hud::edge, 2.6f * u, true);
        c.polygon(std::array{xy(0, -8), xy(5, 5), xy(0, 3)}, paper);
        c.polygon(std::array{xy(0, -8), xy(0, 3), xy(-5, 5)}, mint);
        if (radius > 58 * u) {
            const V text = centre + V(0, radius - 13 * u);
            if (glm::distance(north, text) > 22 * u) label(text, 13 * u, mist, close ? "55 m" : "160 m", .5f);
        }
    }

    void receiver(const App& app, const Mission& job, const Sounder& radar, const std::optional<V>& target) {
        const auto a = app.safeArea();
        const Receiver layout(app);
        const float u = layout.u, cy = layout.at.y;
        const auto at = layout.at;
        const auto p = [&](float x, float y) { return at + u * V(x, y); };
        const auto box = [&](float x, float y, float w, float h) { return Rect::around(p(x, y), u * V(w, h)); };
        const auto text = [&](float x, float y, float size, Color color, std::string_view s, float align = .5f) {
            label(p(x, y), size * u, color, s, align);
        };
        const bool search = job.phase == Phase::Search;
        const bool transfer = job.phase == Phase::Transfer;
        const bool home = job.inbound();
        const bool docking = transfer || (home && job.range() < 50.f);
        const auto accent = home ? mint : orange;
        const float gap = job.turnHint();
        const auto urgency = job.remaining() < 25.f ? red : paper;
        hud::line(c, p(-136, -11), p(-136, 11), rgb(0xffffff, .85f), 1.6f * u);
        hud::line(c, p(139, -11), p(139, 11), rgb(0xffffff, .85f), 1.6f * u);
        if (job.scanning()) {
            const char* action = job.focus ? "SWEEP" : "FOCUS";
            text(-191, -13, 14, job.focus ? mint : hud::warm,
                 app.mobile() ? std::string(action)
                              : std::format("{}   {}", app.input().gamepadConnected() ? 'X' : 'Q', action));
        } else if (job.canSignal()) {
            text(-191, -13, 14, hud::warm,
                 app.mobile()                     ? "CALL FLARE"
                 : app.input().gamepadConnected() ? "X   FLARE"
                                                  : "Q   FLARE");
        } else {
            text(-191, -14, 14.5f, accent, home ? "ON BOARD" : search ? "VHF  16" : "PILOT  867");
        }
        const auto left = job.scanning() ? std::format("{:.0f} m", job.range())
                          : search       ? std::format("{}%", int(100.f * job.reception / Mission::acquisition))
                          : home         ? std::format("2  /  {:.0f}%", job.condition)
                                         : std::format("{:.0f} m", job.range());
        text(-191, 10, 23, paper, left);
        text(192, -14, 14.5f, mist, "TIME LEFT");
        text(192, 10, 23, urgency, duration(job.remaining()));

        if (job.scanning() && job.range() < 90.f) {
            text(0, -14, 16, paper, job.contact > 0 ? "IN THE BEAM" : job.focus ? "FIXED BEAM" : "SWEEPING");
            hud::line(c, p(-100, 11), p(100, 11), mist, 1.7f * u);
            const float centre = job.sweep * 2.3f, edge = job.cone() * 2.3f;
            c.rect(box(centre, 11, 2.f * edge, 7), job.contact > 0 ? mint : paper, 2.f * u);
            c.line(p(0, 5), p(0, 17), orange, 1.8f * u);
        } else if (!docking) {
            const int degrees = int(std::round(std::abs(gap)));
            const bool port = gap < 0;
            const auto course = degrees <= 4 ? std::string("STEADY")
                                : search     ? std::string(port ? "TURN LEFT" : "TURN RIGHT")
                                             : std::format("{}  {}°", port ? "LEFT" : "RIGHT", degrees);
            text(0, -14, 16, paper, job.scanning() ? "LAST FIX  /  " + course : course);
            const float dx = std::clamp(gap / (search ? 36.f : 65.f), -1.f, 1.f) * 114.f;
            const float pulse = search ? std::exp(-job.pingAge * 3.f) : .6f;
            for (int i = -12; i <= 12; ++i) {
                const float x = 9.5f * i;
                const float level =
                    (1.f - glm::smoothstep(0.f, search ? 50.f : 31.f, std::abs(x - dx))) * (.63f + .37f * pulse);
                const auto tint = glm::mix(rgb(0xe1faf8, .91f), accent, level);
                const auto h = 2.f + 7.f * level;
                hud::line(c, p(x, 10 - h), p(x, 10 + h), tint, u * (1.7f + 1.65f * level));
            }
            c.polygon(std::array{p(-4, 24), p(0, 19), p(4, 24)}, paper);
        } else {
            const float limit = home ? Mission::homeKnots : Mission::maxKnots;
            const bool slow = job.relativeKnots() <= limit;
            const std::string instruction = job.inZone() ? (!slow  ? "EASE OFF"
                                                            : home ? "LANDING"
                                                                   : "TAKING ABOARD")
                                            : std::abs(gap) > 25.f
                                                ? std::format("{}  {:.0f}°", gap < 0 ? "LEFT" : "RIGHT", std::abs(gap))
                                            : home ? "ENTER HARBOUR"
                                                   : "COME ALONGSIDE";
            text(0, -14, 16, paper, instruction);
            text(0, 6, 14.5f, slow ? mint : orange,
                 std::format("{:.1f} kn    /    {:.0f} kn max", job.relativeKnots(), limit));
            c.bar(box(0, 21, 216, 4), job.transfer(), accent, rgb(0x32505d), 2 * u);
        }

        const bool shoal = radar.shoalAhead(job);
        std::string hint;
        if (job.alarm > 0)
            hint = "Hard manoeuvre. Ease off the throttle.";
        else if (shoal)
            hint = "Shallow water ahead. Check the sounder.";
        else if (job.flareLit() && !home && !docking) {
            if (job.flareAge() < 4.f) hint = "Pilot 867 fired a flare. Steer towards the glow.";
        } else if (job.scanning()) {
            hint = job.range() > 90.f ? "Steer towards the last reported position."
                   : job.focus        ? "Aim the bow or switch back to sweep."
                                      : "Slow down. Sweep towards the horn.";
        } else if (search && (job.stageTime < 7.f || job.reception >= Mission::acquisition))
            hint = job.reception >= Mission::acquisition ? "Move out of the harbour to confirm."
                   : app.mobile()                        ? "Keep the signal centred."
                   : app.input().gamepadConnected()      ? "RT / LT   Throttle      Left stick   Steer"
                                                         : "W / S   Throttle      A / D   Keep the signal centred";
        else if (transfer)
            hint = job.inZone() ? "Hold alongside for 3 seconds." : "Approach either side within 14 m.";
        else if (home && job.stageTime < 6.f)
            hint = "Both aboard. Make a gentle turn for home.";
        else if (home && docking)
            hint = "Stop inside the harbour marker.";
        else if (!home && job.stageTime < 5.f)
            hint = job.blackout() ? "Visual contact. Slow to 3 knots." : "Position fixed. Look for a double flash.";
        // The narrow windscreen runs below the hardtop. Pin the message to
        // the fascia to keep the horizon and the approaching launch clear.
        const bool onDash = radar.atWheel && a.width >= a.height;
        if (!hint.empty()) {
            // The sounder occupies the lower left of a tall screen. Keep
            // the flare instruction with the receiver in that layout.
            const bool overWake = job.flareLit() && a.width >= a.height;
            const float line = onDash     ? (a.y + .49f * a.height - cy) / u
                               : overWake ? (a.y + .78f * a.height - cy) / u
                                          : 56.f;
            text(0, line, 16.5f, job.alarm > 0 || shoal ? red : paper, hint);
        }
        // The marker is tied to the physical target. The receiver above still
        // works when the launch is outside the camera or behind the player.
        if (target && !search) {
            const float x = target->x;
            const float y = std::min(target->y, a.y + .68f * a.height);
            const float top = cy + (hint.empty() || onDash ? 63 : 99) * u;
            if (onDash && y > a.y + .44f * a.height) return;
            if (x < a.x + 36 * u || x > a.x + a.width - 36 * u || target->y < top) return;
            const V spot{x, y};
            const float flash = home ? 0.f : job.flash();
            const auto color = glm::mix(accent, paper, flash);
            const auto dist = std::format("{:.0f} m", job.range());
            label(spot - V(0, 23 * u), 14 * u, color, dist, .5f);
            for (float sign : {-1.f, 1.f}) {
                const V v = spot + V(sign * 10, -6) * u;
                c.line(spot, v, ink, 5 * u);
                c.line(spot, v, color, 2.7f * u);
            }
        }
    }
};
} // namespace

Choice choose(const App& app, const Mission& job) {
    if (job.running()) return Choice::None;
    const auto& input = app.input();
    using enum quench::app::GamepadButton;
    if (input.keyPressed(SDL_SCANCODE_LEFT) || input.keyPressed(SDL_SCANCODE_A) || input.gamepadPressed(DpadLeft))
        return Choice::Previous;
    if (input.keyPressed(SDL_SCANCODE_RIGHT) || input.keyPressed(SDL_SCANCODE_D) || input.gamepadPressed(DpadRight))
        return Choice::Next;
    if (input.keyPressed(SDL_SCANCODE_RETURN) || input.gamepadPressed(South) ||
        (!job.done() && input.keyPressed(SDL_SCANCODE_W)))
        return Choice::Go;
    if (input.keyPressed(SDL_SCANCODE_F) || input.gamepadPressed(East)) return Choice::Leave;
    if (job.done() && (input.keyPressed(SDL_SCANCODE_M) || input.gamepadPressed(West))) return Choice::Chart;
    const Panel panel(app);
    auto hit = [&](V p) {
        if (panel.go().contains(p)) return Choice::Go;
        if (panel.previous().contains(p)) return Choice::Previous;
        if (panel.next().contains(p)) return Choice::Next;
        if (panel.leave(job.done()).contains(p)) return Choice::Leave;
        if (job.done() && panel.chart().contains(p)) return Choice::Chart;
        return Choice::None;
    };
    if (!input.mouseFromTouch() && input.mousePressed(quench::app::MouseButton::Left))
        return hit(input.mousePosition());
    for (const auto& finger : input.fingers())
        if (finger.pressed) return hit(finger.position);
    return Choice::None;
}
bool callForSignal(const App& app) {
    const auto& input = app.input();
    if (input.keyPressed(SDL_SCANCODE_Q) || input.gamepadPressed(quench::app::GamepadButton::West)) return true;
    const auto radio = Receiver(app).radio();
    if (!input.mouseFromTouch() && input.mousePressed(quench::app::MouseButton::Left) &&
        radio.contains(input.mousePosition()))
        return true;
    for (const auto& finger : input.fingers())
        if (finger.pressed && radio.contains(finger.position)) return true;
    return false;
}

SurveyInput surveyInput(const App& app) {
    const auto& input = app.input();
    SurveyInput controls;
    const auto key = [&](int a, int b) { return float(input.keyDown(a) || input.keyDown(b)); };
    using namespace quench::app;
    controls.axes = V(key(SDL_SCANCODE_D, SDL_SCANCODE_RIGHT) - key(SDL_SCANCODE_A, SDL_SCANCODE_LEFT),
                      key(SDL_SCANCODE_W, SDL_SCANCODE_UP) - key(SDL_SCANCODE_S, SDL_SCANCODE_DOWN)) +
                    V(input.gamepadAxis(GamepadAxis::RightX), -input.gamepadAxis(GamepadAxis::RightY));
    controls.axes /= std::max(1.f, glm::length(controls.axes));
    controls.zoom = input.keyPressed(SDL_SCANCODE_Q) || input.gamepadPressed(GamepadButton::West);
    auto press = [&](V p) {
        if (Finder(app).zoomButton().contains(p))
            controls.zoom = true;
        else
            controls.pick = p;
    };
    if (!input.mouseFromTouch() && input.mousePressed(MouseButton::Left)) press(input.mousePosition());
    for (const auto& finger : input.fingers())
        if (finger.pressed) press(finger.position);
    return controls;
}

void surveyDisplay(const App& app, quench::ui::FontId font, const Mission& job, float altitude, float heading,
                   std::optional<V> projected) {
    Ink draw{Canvas::screen(app), font};
    auto& c = draw.c;
    const Finder layout(app);
    const auto u = layout.u;
    const auto above = [&](float x, float y) { return layout.upper + V(x, y) * u; };
    const auto below = [&](float x, float y) { return layout.lower + V(x, y) * u; };

    const bool locked = job.relaying();
    const auto light = locked ? mint : orange;
    const auto count = job.lens.pulses;
    c.circle(above(-184, 0), 3.5f * u, light);
    draw.label(above(-171, 0), 14 * u, paper, "CAY 172");
    draw.label(above(-80, 0), 13 * u, mist,
               std::format("ALT  {:.0f} m      HDG  {:03d}°", altitude, int(std::round(heading)) % 360));
    draw.label(above(185, 0), 16 * u, paper, duration(job.remaining()), 1);
    const bool outside = job.elapsed < Observer::intro;
    if (outside || locked) {
        draw.label(layout.lower, 14 * u, light,
                   locked ? "FIX SENT    /    SPORT CRUISER" : "ON STATION    /    EYES ABOVE", .5f);
        return;
    }

    // A lens glint follows the actual deck light. Nothing marks the boat
    // between flashes. Use a dark hairline so the finder works over sun glare.
    if (const float f = job.flash(); projected && f > 0) {
        const auto p = *projected;
        for (int j = 5; j > 0; --j) c.circle(p, (2.f + j * 3.f) * u, rgb(0xff8e32, .18f * f));
        c.line(p - V(20.f * u, 0), p + V(20.f * u, 0), rgb(0xffda7a, f * .8f), 1.4f * u);
        c.circle(p, 4.f * u, rgb(0xfff1d9, f));
    }
    const auto stroke = [&](V a, V b) {
        c.line(layout.centre + a * u, layout.centre + b * u, rgb(0x021922, .65f), 3.2f * u);
        c.line(layout.centre + a * u, layout.centre + b * u, count ? mint : paper, 1.45f * u);
    };
    for (float x : {-1.f, 1.f}) {
        for (float y : {-1.f, 1.f}) {
            stroke({30 * x, 20 * y}, {19 * x, 20 * y});
            stroke({30 * x, 20 * y}, {30 * x, 11 * y});
        }
        stroke({0, 3 * x}, {0, 6 * x});
        stroke({3 * x, 0}, {6 * x, 0});
    }
    for (int i = 0; i < 2; ++i) {
        const auto p = layout.centre + V(i ? 9 : -9, 29) * u;
        c.frame(Rect::around(p, V(15, 4) * u), hud::edge, 1.1f * u, u);
        c.rect(Rect::around(p, V(14, 3) * u), count > i ? mint : rgb(0xa6c8ce, .7f), u);
    }
    draw.label(below(-186, -10), 14.f * u, count ? mint : paper,
               count ? "Hold for the double flash" : "Find the boat flashing twice");
    draw.label(below(-186, 10), 12.5f * u, mist,
               app.mobile() ? "Tap a boat and hold it in view"
               : app.input().gamepadConnected() ? "Right stick to aim    /    X to zoom"
                                                : "Click to aim    /    W A S D to pan");
    const auto x = job.lens.magnified ? "1x" : "3x";
    draw.label(below(158, 0), 17.f * u, hud::warm,
               app.mobile() ? std::string(x) : std::format("{}   {}", app.input().gamepadConnected() ? 'X' : 'Q', x),
               .5f);
}
std::optional<V> button(const App& app, std::string_view id, bool done) {
    if (id == "rescue_zoom") return Finder(app).zoomButton().center();
    if (id == "rescue_signal") return Receiver(app).radio().center();
    const Panel panel(app);
    if (id == "rescue_go") return panel.go().center();
    if (id == "rescue_leave") return panel.leave(done).center();
    if (id == "rescue_chart" && done) return panel.chart().center();
    if (id == "rescue_next") return panel.next().center();
    if (id == "rescue_previous") return panel.previous().center();
    return {};
}
void draw(const App& app, quench::ui::FontId font, const Mission& job, int best, const Sounder& radar,
          std::optional<V> projected, float time) {
    Ink ink{quench::ui::Canvas::screen(app), font, job.running()};
    if (job.running()) {
        ink.receiver(app, job, radar, projected);
        ink.instruments(app, job, radar);
    } else
        ink.dispatch(app, job, best, time);
}
} // namespace demo::rescue
