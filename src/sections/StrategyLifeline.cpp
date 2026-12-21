#include "Hud.h"
#include "StrategyControls.h"

#include <chrono>
#include <format>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

namespace demo::strategy {
using namespace quench;
using ui::Rect;
using ui::rgb;

namespace {
constexpr auto bestFile = "lifeline-best-v1.txt";
std::string raceTime(int tenth) { return std::format("{:02}:{:02}.{}", tenth / 600, tenth / 10 % 60, tenth % 10); }
} // namespace

void Controls::loadRecord(bool transient) {
    if (transient || recordRead) return;
    recordRead = true;
    if (!fs::userExists(bestFile)) return;
    if (auto text = fs::readUserText(bestFile)) record.read(*text);
}

void Controls::dispatch(const std::array<V, 3>& half) {
    Lifeline::Hulls hulls;
    for (int i = 0; i < int(vessels.size()); ++i) hulls[i] = pilots[i].dimensions();
    mission.emplace(hulls, half);
    paused = overview = true;
    touchOrder = appendStop = false;
    interceptTimer = 0;
}

void Controls::watchTraffic(int id) {
    std::array<Anchorage, vessels.size() - 1 + Lifeline::calls.size()> ships;
    std::size_t count = 0;
    for (int i = 0; i < int(vessels.size()); ++i) {
        if (i == id || traffic.yielding(i)) continue;
        const auto& pose = poses[i];
        if (pose.capsized) continue;
        const auto& other = pilots[i];
        const auto& model = other.dimensions();
        V centre = pose.position;
        if (std::abs(pose.speed) > .6f && !(mission && i == Lifeline::carrier)) {
            // Reserve a final berth when the boat ahead is braking for it.
            // Plot around the stopped hull while there is still room to turn.
            if (other.itinerary().size() != 1 || other.legs() != 1 || pose.speed < 0 ||
                glm::dot(poses[id].forward(), pose.forward()) < .90f ||
                glm::dot(pose.position - poses[id].position, pose.forward()) < 0)
                continue;
            const auto target = *other.destination();
            if (glm::distance(pose.position, target) > pose.speed * pose.speed / 2.8f + model.approach()) continue;
            centre = target;
        }
        ships[count++] = {centre, pose.forward(), model.halfBeam, model.halfLength};
    }
    if (mission)
        for (const auto& boat : mission->boats) ships[count++] = boat;
    pilots[id].setMoorings(std::span(ships).first(count));
}

void Controls::order(V point, bool append, float snap) {
    if (!aircraft && shown().capsized) return;
    const auto start = std::chrono::steady_clock::now();
    const auto& yacht = poses[Lifeline::carrier];
    int service = -1;
    if (mission && (aircraft || selected != Vessel::Yacht)) service = mission->pick(point, yacht, snap);
    if (aircraft) {
        air.order(plane, service < 0 ? point : mission->mark(service, yacht), sea);
    } else {
        const int id = int(selected);
        watchTraffic(id);
        const auto& route = pilot().itinerary();
        if (service >= 0) {
            const auto from = append && !route.empty() ? route.back().path.front() : shown().position;
            point = mission->berth(id, service, from, yacht, &pilot().soundings());
        }
        const bool ok = pilot().order(point, shown().position, append, service, shown().forward());
        declined = ok ? 0.f : 2.5f;
    }
    orderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void Controls::updateFleet(float dt, bool transient) {
    if (dt <= 0) return;
    Traffic::Fleet tracks;
    for (int i = 0; i < Traffic::count; ++i) {
        const auto& captain = pilots[i];
        const bool atHelm = driving() && i == int(selected);
        tracks[i] = {poses[i], captain.dimensions(), !atHelm && captain.destination() && !captain.waiting(),
                     &captain.soundings()};
    }
    traffic.update(tracks);
    // The local obstacle list belongs to the unit, not the camera. Keep
    // it current when a ship moors or leaves after orders were issued.
    interceptTimer -= dt;
    const bool refresh = interceptTimer <= 0;
    if (refresh) {
        interceptTimer = .85f;
        for (int i = 0; i < int(vessels.size()); ++i)
            if (pilots[i].destination()) watchTraffic(i);
    }
    if (!mission || !mission->live()) return;
    auto& run = *mission;
    const bool searching = !run.located;
    const auto& yacht = poses[Lifeline::carrier];
    run.tick(dt, poses, plane.pos, plane.altitude, {pilots[0].service(), pilots[1].service()});
    if (!run.live()) {
        loadRecord(transient);
        newBest = record.submit(run);
        if (newBest && !transient) {
            if (auto saved = fs::writeUserText(bestFile, std::format("{}\n", record.tenths)); !saved)
                log::warning("cruiser", "Lifeline record: {}", saved.error());
        }
        paused = true;
        for (auto& unit : pilots) unit.stop();
        resetView();
        return;
    }
    for (int i = 0; i < 2; ++i) {
        auto& captain = pilots[i];
        if (searching && run.located) {
            watchTraffic(i);
            captain.locate(Lifeline::missing, run.mark(Lifeline::missing, yacht), poses[i].position);
        }
        if (run.crew[i].completed && captain.service() >= 0) {
            watchTraffic(i);
            captain.depart(poses[i].position);
        }
        const int station = captain.service();
        // Track the receiver only while heading there. Recompute queued
        // rendezvous on departure and snap a search order to a new fix.
        if (station < 0 || (station == Lifeline::missing && !run.located)) continue;
        if (!refresh && !run.crew[i].completed) continue;
        const auto from = poses[i].position;
        const bool stranded = captain.waiting() && run.range(i, station, from, yacht) > 2.6f;
        if (station != Lifeline::base && !stranded) continue;
        const auto next = run.berth(i, station, from, yacht, &captain.soundings());
        if (!stranded && glm::distance(next, captain.itinerary().front().request) < 3.f) continue;
        captain.intercept(next, from);
    }
}

BriefingLayout::BriefingLayout(const app::App& app) {
    const auto safe = app.safeArea();
    const V size(safe.width, safe.height);
    portrait = size.y > size.x * 1.06f;
    if (portrait) {
        u = std::min(size.x / 374.f, size.y / 510.f);
        const V sheet = V(350, 480) * u;
        area = Rect::at(V(safe.x, safe.y) + (size - sheet) * .5f, sheet);
        confirm = Rect::at(area.min + V(22, 408) * u, V(164, 50) * u);
        cancel = Rect::at(area.min + V(194, 408) * u, V(134, 50) * u);
        return;
    }
    u = std::min(size.x / 654.f, size.y / 435.f);
    const V sheet = V(605, 388) * u;
    area = Rect::at(V(safe.x, safe.y) + (size - sheet) * .5f, sheet);
    confirm = Rect::at(area.min + V(33, 310) * u, V(300, 49) * u);
    cancel = Rect::at(area.min + V(346, 310) * u, V(226, 49) * u);
}

namespace {
constexpr auto sky = rgb(0x071f2c), muted = rgb(0xb0cbd2), paper = rgb(0xf7ffff), mint = rgb(0x7dffdc),
               amber = rgb(0xffc270), coral = rgb(0xff9975);
std::string clockText(float time) {
    const int t = int(std::ceil(time));
    return std::format("{:02}:{:02}", t / 60, t % 60);
}
} // namespace

void Controls::drawBriefing(Context& c, ui::Canvas& canvas) const {
    const BriefingLayout b(c.app);
    const float u = b.u;
    const auto p = [&](float x, float y) { return b.area.min + V(x, y) * u; };
    const auto label = [&](V at, float size, ui::Color color, std::string_view text, float align = 0) {
        canvas.text(at, {.font = font, .size = size * u, .color = color}, text, {align, .5f});
    };
    const bool done = mission && !mission->live();
    const bool won = mission && mission->result == Lifeline::Result::Safe;
    const auto accent = !done || won ? mint : coral;
    canvas.rect(Rect::at(V(0), canvas.window()), rgb(0x03141e, .58f));
    canvas.rect(b.area, sky, 13 * u);
    canvas.frame(b.area, rgb(0x407689), u, 13 * u);
    const bool tall = b.portrait;
    const float left = tall ? 22 : 33, right = tall ? 328 : 572;
    const auto body = [&](float x, float y, float height, ui::Color color, std::string_view text) {
        canvas.text(p(x, y), {.font = font, .size = height * u, .color = color}, text, {0, 0}, (right - x) * u);
    };
    for (int i = 0; i < 3; ++i) {
        auto a = p(left + 6 * i, 37);
        canvas.line(a, a + V(4, -11) * u, accent, 3 * u);
    }
    label(p(left + 31, 31), 13, accent, "FLEET OPERATIONS     /     01");
    label(p(right, 31), 13, accent, mission && !done ? clockText(mission->left()) + "   LEFT" : "03:00   LIMIT", 1);
    label(p(left - 2, 83), tall ? 36 : 40, paper,
          !done                                          ? "Lifeline"
          : won                                          ? "All hands safe"
          : mission->result == Lifeline::Result::Timeout ? "Time ran out"
                                                         : "Vessel lost");
    if (!done && record.tenths) label(p(right, 85), 16, mint, "BEST   " + raceTime(record.tenths), 1);
    canvas.line(p(left, 120), p(right, 120), rgb(0x2a4b59), u);
    if (!done) {
        body(left, 135, 18, paper, "Bring six survivors to Motor Yacht. Keep both boats under 3 kn.");
        constexpr std::array steps{"Send Bowrider (2 seats) and Sport Cruiser (3) to A and B.",
                                   "Scout C from the air with Cay 172 or search by boat.",
                                   "Queue the yacht as a return stop. Move it closer to save time."};
        for (int i = 0; i < int(steps.size()); ++i) {
            const float top = tall ? 194.f + 53.f * i : 173.f + 26.f * i;
            body(left, top, 16, mint, std::format("0{}", i + 1));
            body(left + (tall ? 31 : 35), top, 16, paper, steps[i]);
        }
        body(left, tall ? 356 : 266, tall ? 15 : 14, muted,
             mission ? "Pause to plan without losing time."
                     : "Starting resets the fleet. Plan your first orders on the paused chart.");
    } else {
        const auto metric = [&](int i, float x, std::string_view name, std::string_view value, ui::Color color) {
            const float y = 155 + 50 * i;
            label(p(tall ? left : x, tall ? y : 151), tall ? 15 : 14, muted, name);
            label(p(tall ? right : x, tall ? y : 190), tall ? 24 : 32 - 3 * i, color, value, tall ? 1 : 0);
        };
        metric(0, left, "AT SAFETY", std::format("{} / 6", mission->delivered), accent);
        metric(1, 220, "ELAPSED", raceTime(mission->tenths()), paper);
        metric(2, 393, "TIKI 26 LOCATED", mission->byAir ? "By air" : mission->located ? "By sea" : "No fix", paper);
        body(left, tall ? 293 : 232, 17, paper,
             won ? "All three calls cleared. The fleet is accounted for."
                 : std::format("{} aboard the launches, {} still awaiting rescue.", mission->onboard(),
                               Lifeline::total - mission->delivered - mission->onboard()));
        if (won) {
            label(p(left, tall ? 359 : 273), 15, newBest ? mint : muted,
                  newBest ? "New personal best" : "Personal best   " + raceTime(record.tenths));
            label(p(tall ? left : right, tall ? 381 : 273), 15, muted, "Try moving the rendezvous.", tall ? 0 : 1);
        } else {
            body(left, tall ? 350 : 263, 15, muted, "Queue return stops and move the yacht closer to the next pickup.");
        }
    }
    const auto mouse = c.app.input().mousePosition();
    canvas.rect(b.confirm, b.confirm.contains(mouse) ? paper : accent, 7 * u);
    label(b.confirm.center(), 17, sky, !mission ? "Start planning" : done ? "Try again" : "Resume operation", .5f);
    canvas.rect(b.cancel, b.cancel.contains(mouse) ? rgb(0x274c60) : rgb(0x133747), 7 * u);
    label(b.cancel.center(), 16, paper, !mission ? "Cancel" : done ? "Free strategy" : "End operation", .5f);
}

static V caption(int id) {
    if (id == Lifeline::base) return {-29, 29};
    return {id == 0 ? -17.f : 17.f, -9};
}

bool Controls::pinAt(V p, Rect chart, float u, V& goal) const {
    const auto& yacht = poses[Lifeline::carrier];
    for (int id = 0; id <= Lifeline::base; ++id) {
        if (id != Lifeline::base && !mission->remaining[id]) continue;
        const V at = mission->mark(id, yacht);
        const V pin = chart.center() + at * chart.size() / (2 * chartRadius());
        const V offset = caption(id);
        const V label = pin + offset * u;
        const float width = id == Lifeline::base ? 82.f : 66.f;
        const auto bounds = Rect::at(label + V(offset.x < 0 ? -width : 0, -11) * u, V(width, 37) * u);
        if (glm::distance(p, pin) < 18 * u || bounds.contains(p)) {
            goal = at;
            return true;
        }
    }
    return false;
}

void Controls::drawContacts(ui::Canvas& canvas, Rect chart, float u, bool large) const {
    const auto& op = *mission;
    const auto& yacht = poses[Lifeline::carrier];
    const auto scale = chart.size().x / (2 * chartRadius());
    for (int id = 0; id <= Lifeline::base; ++id) {
        const auto p = chart.center() + op.mark(id, yacht) * scale;
        if (!chart.contains(p)) continue;
        const bool base = id == Lifeline::base;
        const bool clear = !base && !op.remaining[id];
        const bool search = id == Lifeline::missing && !op.located;
        const auto color = base || clear ? mint : amber;
        if (!large) {
            canvas.ring(p, (base ? 6.f : 4.f) * u, hud::edge, 3.8f * u);
            canvas.ring(p, (base ? 6.f : 4.f) * u, color, 1.7f * u);
            if (!clear && !base) hud::dot(canvas, p, 1.6f * u, color);
            continue;
        }
        if (search) {
            const auto radius = 80 * scale;
            canvas.circle(p, radius, rgb(0xffbb60, .095f));
            canvas.ring(p, radius, rgb(0xffbb60, .58f), 1.2f * u);
        }
        if (clear) {
            canvas.ring(p, 8.5f * u, rgb(0x7dffdc, .55f), 1.2f * u);
        } else if (!base) {
            hud::dot(canvas, p, 11 * u, color);
            canvas.text(p, {.font = font, .size = 14 * u, .color = sky}, std::format("{}", char('A' + id)), {.5f, .5f});
        } else {
            canvas.ring(p, 11.5f * u, mint, 1.5f * u);
        }
        const float side = base ? -1.f : id == 0 ? -1.f : 1.f;
        const auto offset = caption(id);
        if (base) canvas.line(p + V(-8, 8) * u, p + V(-24, 26) * u, mint, u);
        hud::text(canvas, font, p + offset * u, 14 * u, color,
                  base     ? "BASE"
                  : search ? "Search"
                           : std::string(op.calls[id].name),
                  side > 0 ? 0 : 1);
        hud::text(canvas, font, p + (offset + V(0, 17)) * u, 12 * u, paper,
                  base     ? "Motor Yacht"
                  : clear  ? "Clear"
                  : search ? "1 missing"
                           : std::format("{} waiting", op.remaining[id]),
                  side > 0 ? 0 : 1);
    }
}

void Controls::drawOperation(ui::Canvas& canvas, Rect button, float u, bool mobile,
                             std::span<const Rect> occupied) const {
    const auto p = button.center();
    if (!mission) {
        if (manual) return;
        const auto icon = p - V(mobile ? 43 : 53, 0) * u;
        canvas.ring(icon, 7 * u, hud::edge, 5.3f * u);
        canvas.ring(icon, 7 * u, hud::warm, 3.4f * u);
        for (float side : {-1.f, 1.f}) {
            canvas.line(icon + V(5, 0) * side * u, icon + V(9, 0) * side * u, paper, 3 * u);
            canvas.line(icon + V(0, 5) * side * u, icon + V(0, 9) * side * u, paper, 3 * u);
        }
        hud::text(canvas, font, p + V(mobile ? 9 : -1, 0) * u, 16 * u, paper, "Lifeline");
        if (!mobile) hud::text(canvas, font, p + V(42, 0) * u, 14 * u, hud::warm, "J");
        return;
    }
    const auto& op = *mission;
    const bool overhead = flying() && cockpit;
    if (overhead) u = hud::flightScale(canvas.safe().size());
    const auto at = overhead ? V(canvas.safe().center().x, canvas.safe().min.y + 15 * u)
                    : manual ? V(canvas.safe().center().x, button.max.y + 16 * u)
                             : p;
    const bool crowded = canvas.safe().size().x < 685 * u;
    const auto status = std::format("{}   ·   {}/6 safe", clockText(op.left()), op.delivered);
    hud::text(canvas, font, at, 18 * u, op.left() < 30 ? coral : paper, status);
    float transfer = 0;
    std::string action;
    auto color = hud::sea;
    for (int id = 0; id < 2; ++id) {
        const auto& pickup = op.crew[id];
        if (pickup.stop < 0) continue;
        transfer = std::clamp(pickup.held / Lifeline::handover, 0.f, 1.f);
        action =
            std::format("{}  ·  {}  {:.1f} s", id == 0 ? "Bowrider" : "Cruiser",
                        pickup.stop == Lifeline::base ? "Dropping off" : "Boarding", Lifeline::handover - pickup.held);
        break;
    }
    if (action.empty() && op.notice > 0) {
        switch (op.signal) {
        case Lifeline::Signal::Located: action = op.byAir ? "Cay 172 spotted Tiki 26" : "Visual contact at C"; break;
        case Lifeline::Signal::PickedUp: action = std::format("{} aboard  ·  Return to Motor Yacht", op.amount); break;
        case Lifeline::Signal::Delivered: action = std::format("{} transferred to Motor Yacht", op.amount); break;
        case Lifeline::Signal::Warning:
            action = "30 seconds left";
            color = coral;
            break;
        default: break;
        }
    }
    if (action.empty() && !manual) {
        if (aircraft)
            action = op.located ? "All positions confirmed" : "Search sector C";
        else if (selected == Vessel::Yacht)
            action = op.onboard() ? "Hold below 3 kn to receive" : "Move to a rendezvous";
        else {
            const auto& launch = op.crew[int(selected)];
            if (pilot().service() == Lifeline::base && std::abs(poses[Lifeline::carrier].speed) > Lifeline::slow)
                action = "Slow the yacht below 3 kn";
            else if (launch.aboard)
                action = std::format("{} / {} aboard   ·   Return to base", launch.aboard,
                                     Lifeline::capacity[int(selected)]);
            else if (paused)
                action = "Plan orders on the map";
            else if (!pilot().destination())
                action = op.remaining[0]   ? "Rescue A"
                         : op.remaining[1] ? "Rescue B"
                         : op.remaining[2] ? "Rescue C"
                                           : "Meet the yacht";
        }
    }
    if (!action.empty()) hud::text(canvas, font, at + V(0, 25) * u, (crowded ? 13.5f : 15.5f) * u, color, action);
    if (transfer > 0) {
        const auto start = at + V(-70, overhead ? 36 : 40) * u;
        hud::line(canvas, start, start + V(140, 0) * u, rgb(0xbdeaea, .37f), 1.2f * u);
        hud::line(canvas, start, start + V(140 * transfer, 0) * u, hud::sea, 2.4f * u);
    }
    const auto& yacht = poses[Lifeline::carrier];
    std::array<Rect, 6> tags;
    int count = 0;
    tags[count++] = button;
    tags[count++] = Rect::at(at - V(132, 13) * u, V(264, action.empty() ? 26 : 58) * u);
    for (int id = 0; id <= Lifeline::base; ++id) {
        const bool base = id == Lifeline::base;
        if (base && (!op.onboard() || selected == Vessel::Yacht || aircraft)) continue;
        if (!base && !op.remaining[id]) continue;
        const V at = op.mark(id, yacht);
        const auto to = camera.project(glm::vec3(at.x, base ? 5.f : 3.f, at.y), canvas.window());
        if (!to || !canvas.safe().contains(*to)) continue;
        const float distance = glm::distance(at, aircraft ? plane.pos : shown().position);
        const auto title = base ? std::string("BASE") : std::format("{}", char('A' + id));
        const auto color = base ? hud::sea : hud::warm;
        const auto label = std::format("{}  ·  {:.0f} m", title, distance);
        const auto extent = canvas.measure({.font = font, .size = 16 * u}, label);

        // A contact can appear behind a thumb control, a flight instrument
        // or another contact. Try above, below and either side in that order.
        // Leave the chevron pointing at the projection even on a narrow phone.
        auto place = [&](V direction, float gap) {
            const auto ideal = *to - direction * (.5f * extent + V(gap * u));
            // Slide along the edge without reversing the arrow. A contact
            // near the left or right edge can still show its full range.
            const auto across = V(1) - glm::abs(direction);
            const auto pad = .5f * extent + V(7 * u);
            const auto safe = canvas.safe();
            const auto pin = glm::mix(ideal, glm::clamp(ideal, safe.min + pad, safe.max - pad), across);
            const V offset = glm::max(.5f * extent - V(5 * u), V(0)) * across;
            const auto tip = pin + direction * (.5f * extent + V(8 * u)) + glm::clamp(*to - pin, -offset, offset);
            const auto ink = Rect::around(pin, extent);
            const auto bounds = Rect{glm::min(ink.min, tip), glm::max(ink.max, tip)}.grown(4 * u);
            if (!safe.contains(bounds.min) || !safe.contains(bounds.max)) return false;
            auto hit = [&](Rect r) {
                return r.min.x < bounds.max.x && r.max.x > bounds.min.x && r.min.y < bounds.max.y &&
                       r.max.y > bounds.min.y;
            };
            if (std::any_of(occupied.begin(), occupied.end(), hit) ||
                std::any_of(tags.begin(), tags.begin() + count, hit))
                return false;
            tags[count++] = bounds;
            hud::text(canvas, font, pin, 16 * u, color, label);
            for (float sign : {-1.f, 1.f})
                hud::line(canvas, tip, tip + (V(-direction.y, direction.x) * sign - direction) * (4 * u), color,
                          1.6f * u);
            return true;
        };
        for (float gap : {9.f, 28.f, 49.f, 72.f, 95.f}) {
            if (place({0, 1}, gap) || place({0, -1}, gap) || place({1, 0}, gap) || place({-1, 0}, gap)) break;
        }
    }
}
} // namespace demo::strategy
