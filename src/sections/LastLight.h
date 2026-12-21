#pragma once

// Last Light runs on the water world's 120 Hz clock. Only the signal, the
// unpowered launch and mission rules live here. The player has the normal
// Cruiser hull, propulsion, steering, collision shape and sea state.
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace demo::rescue {
using V = glm::vec2;
struct Call {
    std::string_view name, report, weather;
    V firstFix, drift;
    float heading, seconds, swell, wind, sun;
    std::string_view sky;
    float departure;
    // On a visual search only the last position reported by the launch
    // is known. The unpowered boat has already drifted away from it.
    V lastReport{};
    V sector{}; // centre of the Cay's search orbit
};

// World bearings are clockwise from north (-Z), in degrees. The distressed
// launch remains in the same stretch of open water throughout each call.
inline constexpr std::array calls{
    Call{"Beacon Cut",
         "Engine fire out. Two aboard.",
         "Dusk",
         {55, -554},
         {.062f, -.06f},
         7.f,
         180.f,
         .13f,
         4.f,
         10.8f,
         "trades",
         6.1f},
    Call{"West Passage",
         "Taking water off the west bank.",
         "Rain",
         {-360, -543},
         {.11f, .083f},
         44.f,
         175.f,
         .26f,
         7.f,
         4.5f,
         "rain",
         -24.f},
    Call{"East Crossing",
         "Power lost beyond the bridge.",
         "Squall",
         {676, -263},
         {-.084f, -.135f},
         79.f,
         190.f,
         .47f,
         10.2f,
         2.8f,
         "storm",
         59.f},
    Call{"Dead Reckoning",
         "Blackout. Two aboard. No radio.",
         "Night mist",
         {-301, -217},
         {.06f, -.095f},
         -80.f,
         185.f,
         .17f,
         4.5f,
         0.f,
         "mist",
         -78.f,
         {-270, -245}},
    Call{"Eyes Above",
         "Three boats. One distress light.",
         "Late sun",
         {214, -543},
         {.068f, -.046f},
         24.f,
         215.f,
         .18f,
         4.7f,
         14.6f,
         "trades",
         31.25f,
         {},
         {225, -511}},
};
inline V forward(float heading) { return {std::sin(glm::radians(heading)), -std::cos(glm::radians(heading))}; }
inline V right(V bow) { return {-bow.y, bow.x}; }
inline float heading(V delta) { return glm::degrees(std::atan2(delta.x, -delta.y)); }
inline float angle(float delta) { return std::remainder(delta, 360.f); }

// One clock for the deck lamp, the glint in the finder and the observer.
struct DistressLight {
    static constexpr double period = 1.65, first = .2, second = .55;
    static double phase(double seconds) { return std::fmod(seconds, period); }
    static float intensity(double seconds) {
        const auto blink = [t = phase(seconds)](double peak) {
            return 1.f - glm::smoothstep(.056f, .18f, float(std::abs(t - peak)));
        };
        return blink(first) + blink(second);
    }
};

// Keep the lens locked to a patch of water as the aircraft banks round
// it. Keyboard panning is camera relative. A tap can also slew straight
// to a point on the water. Zoom trades coverage for finer control.
struct Observer {
    static constexpr float intro = 2.4f, radius = 62.f, tolerance = 9.f;
    V aim{}, pan{};
    float zoom = 0, onStation = 0;
    bool magnified = false;
    int pulses = 0;
    void train(V destination, V sector) {
        const auto d = destination - sector;
        aim = sector + d * std::min(1.f, radius / std::max(.01f, glm::length(d)));
    }
    bool observe(float dt, double elapsed, V sector, V launch) {
        if (elapsed < intro) return false;
        zoom += std::clamp(float(magnified) - zoom, -3.2f * dt, 3.2f * dt);
        train(aim + dt * glm::mix(32.f, 15.f, zoom) * pan, sector);
        if (glm::distance(aim, launch) > tolerance) {
            pulses = 0;
            onStation = 0;
            return false;
        }
        onStation += dt;
        // Count the two peaks of the actual deck lamp. The longer
        // interval between pairs prevents a late lock on the second pulse.
        const auto crossed = [phase = DistressLight::phase(elapsed), dt](double peak) {
            return phase >= peak && phase - dt < peak;
        };
        if (crossed(DistressLight::first)) pulses = 1;
        if (crossed(DistressLight::second) && pulses == 1) pulses = 2;
        return pulses == 2 && onStation >= .75f;
    }
};

// Keep the radio independent of a particular display size or audio device.
// A fix needs a few seconds of steady reception. Visual contact at close range
// also works, so passing the launch before acquiring a fix cannot soft-lock it.
enum class Phase { Dispatch, Search, Approach, Transfer, Return, Safe, Lost };
enum class Reason { None, Timeout, Capsized, Impact };
enum class Cue { None, Ping, Call, Fix, Clear, Complete, Mayday, Warning, Reply, Count };
struct Pose {
    V at{}, velocity{};
    float heading = 0;
    bool capsized = false;
};

struct Mission {
    static constexpr float knots = 1.9438445f;
    static constexpr float transferTime = 3.f, unloadTime = 1.35f;
    static constexpr float maxKnots = 3.f, homeKnots = 5.f;
    static constexpr float homeRadius = 21.f;
    static constexpr float acquisition = 3.2f;
    static constexpr float flareDuration = 10.5f;

    int index;
    V station;
    Phase phase = Phase::Dispatch;
    Reason reason = Reason::None;
    Cue pending = Cue::None;
    double elapsed = 0;
    double requested = -1;
    Pose player{};
    float stageTime = 0.f, reception = 0.f, hold = 0.f, condition = 100.f;
    float pingAge = 0.f, alarm = 0.f, sailed = 0.f;
    float lastSpeed = 0.f, previousHeading = 0.f;
    float departureSide = 0;
    bool scored = false, focus = false;
    int horns = 0;
    Observer lens;
    float sweep = 0, contact = 0;
    explicit Mission(int leg, V home) : index(leg), station(home) {
        player.at = station;
        lens.aim = call().sector;
    }
    const Call& call() const { return calls[index]; }
    bool done() const { return phase == Phase::Lost || phase == Phase::Safe; }
    bool running() const { return phase != Phase::Dispatch && !done(); }
    bool inbound() const { return phase == Phase::Return || phase == Phase::Safe; }
    V launch() const { return call().firstFix + call().drift * float(elapsed); }
    bool blackout() const { return call().lastReport != V(0); }
    bool patrol() const { return call().sector != V(0); }
    bool observing() const { return patrol() && phase == Phase::Search; }
    bool relaying() const { return patrol() && phase == Phase::Approach && elapsed - requested < .84; }
    bool scanning() const { return blackout() && phase == Phase::Search; }
    V objective() const { return inbound() ? station : scanning() ? call().lastReport : launch(); }
    float remaining() const { return std::max(0.f, call().seconds - float(elapsed)); }
    float range() const { return glm::distance(player.at, objective()); }
    float error() const { return angle(heading(objective() - player.at) - player.heading); }
    float relativeKnots() const { return glm::length(player.velocity - (inbound() ? V(0) : call().drift)) * knots; }
    // A bearing dead astern flips between ±180 on every wave. When
    // departing the casualty, favour the turn with open water ahead.
    float turnHint() const {
        const float delta = error();
        if (inbound() && glm::distance(player.at, launch()) < 36.f && std::abs(delta) > 155.f)
            return std::copysign(std::abs(delta), departureSide);
        return delta;
    }
    float strength() const { return 1.f - glm::smoothstep(4.f, 32.f, std::abs(error())); }
    bool canSignal() const {
        return !blackout() && !observing() && requested < 0 && (phase == Phase::Search || phase == Phase::Approach) &&
               range() > 45.f;
    }
    bool canUseReceiver() const { return scanning() || canSignal(); }
    void requestSignal() {
        if (scanning()) {
            focus = !focus;
            return;
        }
        if (!canSignal()) return;
        requested = elapsed;
        pending = Cue::Reply;
        pingAge = 0.f;
    }
    float flareAge() const { return requested < 0 ? -1.f : float(elapsed - requested) - .45f; }
    bool flareLit() const {
        const auto age = flareAge();
        return running() && age >= 0.f && age < flareDuration;
    }

    // The operator can lock the beam along the bow for extra reach.
    // These are also the azimuth, reach and cone used by the spotlight.
    float throwRatio() const {
        // Gradually open the lens while closing in. Switching back to a
        // short sweep the instant we get a distant fix loses the target.
        if (inbound() || !focus) return 0.f;
        return scanning() ? 1.f : glm::smoothstep(52.f, 104.f, range());
    }
    float reach() const { return 102.f + 43.f * throwRatio(); }
    float cone() const { return 10.f - 4.5f * throwRatio(); }
    V beam() const { return forward(player.heading + sweep); }
    float soundBearing() const { return angle(heading(launch() - player.at) - player.heading); }
    void scan(float dt) {
        // The beam turns at a finite speed even when changing modes.
        const auto offset = launch() - player.at;
        const float distance = glm::length(offset);
        const float want = scanning()  ? (focus ? 0.f : 32.f * std::sin(float(elapsed) * .86f))
                           : inbound() ? 0.f
                                       : std::clamp(soundBearing(), -78.f, 78.f);
        sweep += std::clamp(want - sweep, -dt * 42.f, dt * 42.f);
        if (!scanning()) return;

        if (elapsed >= 1.35 + horns * 6.5 + distance / 343.f) ++horns;
        const bool onTarget =
            distance < reach() && glm::dot(offset, beam()) > distance * std::cos(glm::radians(cone()));
        contact = std::clamp(contact + dt * (onTarget ? 3.6f : -2.f), 0.f, 1.f);
        // At touching distance the crew can see the hull even off the stern.
        if (contact >= 1.f || distance < 18.f) enter(Phase::Approach, Cue::Fix);
    }
    float transfer() const { return hold / (inbound() ? unloadTime : transferTime); }
    float progress() const { return float(elapsed) / call().seconds; }
    int score() const {
        return done() && inbound() ? int(std::round(condition * 7.f + 300.f * (1.f - progress()))) : 0;
    }

    bool alongside() const {
        const V axis = forward(call().heading), offset = player.at - launch();
        const float side = std::abs(glm::dot(right(axis), offset));
        return std::abs(glm::dot(axis, offset)) <= 10.f && side > 3.f && side <= 14.f;
    }
    bool inZone() const { return inbound() ? range() <= homeRadius : alongside(); }
    float flash() const { return (running() && !inbound() && !blackout()) ? DistressLight::intensity(elapsed) : 0.f; }

    void enter(Phase next, Cue event) {
        phase = next;
        stageTime = pingAge = hold = 0;
        pending = event;
    }
    void castOff() {
        if (phase != Phase::Dispatch) return;
        previousHeading = player.heading;
        enter(Phase::Search, Cue::Call);
    }
    void fail(Reason why) {
        reason = why;
        if (why == Reason::Capsized) condition = 0;
        enter(Phase::Lost, Cue::Mayday);
    }
    void tick(float dt, Pose pose) {
        if (!running()) return;
        player = pose;
        elapsed += dt;
        stageTime += dt;
        pingAge += dt;
        alarm = std::max(0.f, alarm - dt);
        if (pose.capsized) return fail(Reason::Capsized);
        if (elapsed >= call().seconds) return fail(Reason::Timeout);
        if (observing()) {
            if (lens.observe(dt, elapsed, call().sector, launch())) {
                enter(Phase::Approach, Cue::Fix);
                requested = elapsed;
            }
            return;
        }

        // A violent stop in a single physics tick indicates striking an obstacle.
        // On the way home, sustained lateral load matters too. A wide fast turn
        // is gentler on the rescued passengers than throwing the helm over.
        const float speed = glm::length(pose.velocity);
        sailed += speed * dt;
        const float deceleration = lastSpeed - speed;
        const float lateral = std::abs(glm::radians(angle(pose.heading - previousHeading))) * speed / dt;
        previousHeading = pose.heading;
        lastSpeed = speed;
        const float penalty = inbound() ? std::clamp(lateral - 3.2f, 0.f, 5.f) * 1.7f * dt : 0.f;
        if (deceleration > 1.35f || penalty > 0) {
            condition = std::max(0.f, condition - penalty - std::max(0.f, deceleration - 1.35f) * 5.f);
            if (condition <= 0) return fail(Reason::Impact);
            if (alarm <= 0 && stageTime > .6f) pending = Cue::Warning;
            alarm = 1.4f;
        }
        if (blackout()) scan(dt);
        if (phase == Phase::Search && !scanning()) {
            const float good = strength();
            // A visual bearing speeds the search only while the bow is
            // pointed at the casualty. The radio alone always works.
            const float sighted =
                flareLit() && flareAge() > .5f ? 1.f - glm::smoothstep(4.f, 10.f, std::abs(error())) : 0.f;
            reception = glm::clamp(reception + dt * (1.3f * good - .3f + 2.8f * sighted), 0.f, acquisition);
            if ((reception >= acquisition && glm::distance(pose.at, station) > 30.f) || range() < 80.f) {
                enter(Phase::Approach, Cue::Fix);
                return;
            }
            if (pingAge >= 1.4f - .85f * good) {
                pending = Cue::Ping;
                pingAge = 0;
            }
        }
        if (phase == Phase::Approach && range() < 42.f) enter(Phase::Transfer, Cue::Call);
        if (phase == Phase::Transfer && range() > 59.f) enter(Phase::Approach, Cue::None);
        if (phase == Phase::Transfer || phase == Phase::Return) {
            const bool ready = inZone() && relativeKnots() <= (inbound() ? homeKnots : maxKnots);
            hold = ready ? hold + dt : std::max(0.f, hold - dt * 2.f);
            if (transfer() >= 1.f) {
                if (inbound())
                    enter(Phase::Safe, Cue::Complete);
                else {
                    departureSide = glm::dot(right(forward(pose.heading)), pose.at - launch());
                    enter(Phase::Return, Cue::Clear);
                }
            }
        }
    }
};
} // namespace demo::rescue
