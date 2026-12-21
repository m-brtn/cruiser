#pragma once

#include "StrategyBoat.h"

#include <array>
#include <charconv>
#include <string_view>

namespace demo::strategy {

// A fleet operation in the home keys. Geometry and navigation use the same
// moorings. The launch carrying a survivor still has to make the return trip.
struct Lifeline {
    static constexpr int total = 6, carrier = int(Vessel::Yacht), base = 3, missing = 2;
    static constexpr float limit = 180.f, handover = 2.5f, slow = 3.f / 1.9438445f;
    static constexpr std::array<int, 2> capacity{2, 3};
    static constexpr V report{28, 245};
    struct Station {
        V position;
        float yaw;
        int people;
        std::string_view name;
    };
    static constexpr std::array<Station, 3> calls{
        {{{-207, -143}, 27, 2, "Sloop 22"}, {{216, -151}, -39, 3, "Jet 190"}, {{-12, 283}, 61, 1, "Tiki 26"}}};
    using Fleet = std::array<Pose, vessels.size()>;
    using Hulls = std::array<NavigationHull, vessels.size()>;
    enum class Result { Live, Safe, Timeout, Lost };
    enum class Signal { None, Start, Located, PickedUp, Delivered, Warning, Won, Lost };
    struct Launch {
        int aboard = 0, stop = -1;
        float held = 0;
        bool completed = false;
    };
    std::array<Anchorage, 3> boats{};
    Hulls hulls;
    std::array<int, 3> remaining{};
    std::array<Launch, 2> crew{};
    int delivered = 0;
    float elapsed = 0, notice = 0;
    bool located = false, byAir = false;
    int amount = 0;
    Result result = Result::Live;
    Signal signal = Signal::Start;
    unsigned serial = 1;
    bool live() const { return result == Result::Live; }
    int tenths() const { return std::max(1, int(std::lround(elapsed * 10.f))); }
    float left() const { return std::max(0.f, limit - elapsed); }
    int onboard() const { return crew[0].aboard + crew[1].aboard; }
    explicit Lifeline(const Hulls& hulls, const std::array<V, 3>& half) : hulls(hulls) {
        for (int i = 0; i < base; ++i) {
            const auto& call = calls[i];
            const float a = glm::radians(call.yaw);
            boats[i] = {call.position, {-std::sin(a), -std::cos(a)}, half[i].x, half[i].y};
            remaining[i] = call.people;
        }
    }

    V mark(int id, const Pose& yacht) const {
        if (id == base) return yacht.position;
        return id == missing && !located ? report : boats[id].position;
    }
    Anchorage tenderBase(const Pose& yacht) const {
        const auto& h = hulls[carrier];
        return {yacht.position, yacht.forward(), h.halfBeam, h.halfLength};
    }
    // Reserve separate landing places along the yacht. Approach the nearer
    // side so an arriving launch need not cross the transom to unload.
    V berth(int launch, int stop, V from, const Pose& yacht, const Soundings* chart = nullptr) const {
        if (stop == missing && !located) return report;
        const auto h = stop == base ? tenderBase(yacht) : boats[stop];
        const V axis = h.forward, side(-axis.y, axis.x);
        const float margin = hulls[launch].standOff() + .85f;
        const float reach = h.halfBeam + margin;
        const float offset = h.halfLength * (launch == 0 ? -.61f : .61f);
        const V first =
            stop == base ? h.position + axis * offset + side * std::copysign(reach, glm::dot(from - h.position, side))
                         : h.position;
        if (!chart) return first;

        // A bank or a second tender can occupy the preferred berth. A
        // clipped goal beyond handover range would leave the crew waiting
        // forever. Try the other shoulder, the far side and both ends.
        const auto fits = [&](V target) {
            const auto actual = chart->destination(from, target, hulls[launch]);
            return range(launch, stop, actual, yacht) <= 2.6f;
        };
        if (fits(first)) return first;
        V best = first;
        float cost = std::numeric_limits<float>::max();
        const auto tryBerth = [&](V target) {
            const float distance = glm::distance(from, target);
            if (distance < cost && fits(target)) {
                cost = distance;
                best = target;
            }
        };
        for (float sign : {-1.f, 1.f}) {
            const V flank = h.position + side * (sign * reach);
            tryBerth(flank + axis * offset);
            tryBerth(flank - axis * offset);
            tryBerth(flank);
            tryBerth(h.position + axis * (sign * (h.halfLength + margin)));
        }
        return best;
    }
    float range(int launch, int id, V from, const Pose& yacht) const {
        const auto& h = hulls[launch];
        return (id == base ? tenderBase(yacht) : boats[id]).room(from) - h.standOff();
    }
    // An order over the search area does not reveal the lost boat's fix.
    int pick(V point, const Pose& yacht, float radius) const {
        int hit = -1;
        for (int i = 0; i <= base; ++i) {
            if (i < base && !remaining[i]) continue;
            const float distance = glm::distance(point, mark(i, yacht));
            if (distance < radius) {
                hit = i;
                radius = distance;
            }
        }
        return hit;
    }
    void notify(Signal s, int people = 0) {
        signal = s;
        ++serial;
        notice = 3.25f;
        amount = people;
    }
    void tick(float dt, const Fleet& ships, V plane, float altitude, const std::array<int, 2>& orders) {
        if (!live() || dt <= 0) return;
        const auto& yacht = ships[carrier];
        const float before = left();
        elapsed = std::min(elapsed + dt, limit);
        notice = std::max(0.f, notice - dt);
        if (yacht.capsized || (ships[0].capsized && ships[1].capsized) || (ships[0].capsized && crew[0].aboard) ||
            (ships[1].capsized && crew[1].aboard)) {
            result = Result::Lost;
            notify(Signal::Lost);
            return;
        }
        if (left() <= 0.f) {
            result = Result::Timeout;
            notify(Signal::Lost);
            return;
        }
        if (before > 30 && left() <= 30) notify(Signal::Warning);
        if (!located) {
            const V at = boats[missing].position;
            byAir = altitude > 6 && glm::distance(plane, at) < 177.f;
            located = byAir;
            for (const auto& vessel : ships)
                if (!vessel.capsized && glm::distance(vessel.position, at) < 84.f) located = true;
            if (located) notify(Signal::Located);
        }
        for (int i = 0; i < 2; ++i) {
            auto& tender = crew[i];
            const auto& boat = ships[i];
            const int order = orders[i];
            const auto available = [&](int id) {
                if (id == base) return tender.aboard > 0;
                return (id != missing || located) && remaining[id] > 0 && tender.aboard < capacity[i];
            };
            // If the other launch emptied a station first, continue to the
            // next stop. A search assignment is kept until the fix arrives.
            tender.completed = order >= 0 && (order != missing || located) && !available(order);
            int next = -1;
            if (!boat.capsized && std::abs(boat.speed) <= slow) {
                for (int id = 0; id <= base; ++id) {
                    if ((order >= 0 && order != id) || !available(id)) continue;
                    if (id == base && std::abs(yacht.speed) > slow) continue;
                    if (range(i, id, boat.position, yacht) > 2.6f) continue;
                    next = id;
                    break;
                }
            }
            if (next != tender.stop) {
                tender.held = 0;
                tender.stop = next;
            }
            if (next < 0) continue;
            tender.held += dt;
            if (tender.held < handover) continue;
            if (next == base) {
                delivered += tender.aboard;
                notify(Signal::Delivered, tender.aboard);
                tender.aboard = 0;
            } else {
                const int count = std::min(remaining[next], capacity[i] - tender.aboard);
                remaining[next] -= count;
                tender.aboard += count;
                notify(Signal::PickedUp, count);
            }
            tender.completed = true;
            tender.stop = -1;
            tender.held = 0;
        }
        if (delivered == total) {
            result = Result::Safe;
            notify(Signal::Won);
        }
    }
};

// Stored as an integer so ordering and the time displayed to the player
// agree to the last tenth, even on different platforms.
struct PersonalBest {
    int tenths = 0;
    void read(std::string_view text) {
        if (text.ends_with('\n')) text.remove_suffix(1);
        if (text.ends_with('\r')) text.remove_suffix(1);
        if (text.empty() || text.size() > 4) return;
        int n = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), n);
        if (error == std::errc{} && end == text.data() + text.size() && n > 0 && n <= int(Lifeline::limit * 10))
            tenths = n;
    }
    bool submit(const Lifeline& run) {
        if (run.result != Lifeline::Result::Safe || (tenths && tenths <= run.tenths())) return false;
        tenths = run.tenths();
        return true;
    }
};

} // namespace demo::strategy
