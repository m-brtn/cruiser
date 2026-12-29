#pragma once

#include "CayFlight.h"
#include "StrategyBoat.h"

namespace demo::strategy {

// The pilot only moves the Cay's controls. The flight model owns takeoff, attitude and float contact.
struct AirPilot {
    enum class Phase { Idle, Takeoff, Transit, Orbit, Skim, Approach, Final, Rollout, Holding, Blocked };
    static constexpr float radius = 115.f, height = 42.f;
    Phase phase = Phase::Idle;
    V target{}, runway{};
    float direction = 1.f, passTime = 0.f, holdUntil = 0.f;

    bool active() const { return phase != Phase::Idle && phase != Phase::Rollout; }
    bool landing() const { return phase == Phase::Holding || phase == Phase::Approach || phase == Phase::Final; }
    void order(const CayFlight& plane, V point, const Archipelago& sea = Archipelago{}) {
        if (plane.grounded) return;
        target = onChart(point, sea.radius);
        phase = plane.afloat ? Phase::Takeoff : Phase::Transit;
        runway = glm::distance(plane.pos, target) > 85.f ? target - plane.pos : plane.forward();
        if (glm::length(plane.pos) > sea.radius * .8f && glm::dot(runway, plane.pos) > 0)
            runway = -plane.pos;
        // Taxi and accelerate on open water even when the orbit is over land.
        if (plane.afloat) {
            const V axis = glm::normalize(runway);
            for (int i = 0; i <= 24; ++i) {
                const float a = glm::radians(15.f * ((i + 1) / 2)) * (i % 2 ? -1.f : 1.f);
                const V course = axis * std::cos(a) + clockwise(axis) * std::sin(a);
                if (!clearRunway(plane.pos, plane.pos + course * 300.f, -3.f, sea.islands)) continue;
                runway = course;
                break;
            }
        }
        direction = glm::dot(plane.forward(), clockwise(plane.pos - target)) < 0.f ? -1.f : 1.f;
    }
    // Hand back the actual aircraft. Manual flight supersedes a pending landing.
    void resume(const CayFlight& plane, const Archipelago& sea) {
        if (plane.grounded) phase = Phase::Idle;
        else if (plane.afloat) phase = Phase::Rollout;
        else order(plane, active() ? target : plane.pos, sea);
    }
    void land(const CayFlight& plane) {
        if (!active() || landing()) return;
        phase = plane.afloat ? Phase::Rollout : Phase::Holding;
        passTime = plane.elapsed;
        // Two circuits at cruise speed, with time to recover from a low pass.
        holdUntil = passTime + 48.f;
    }

    // The survey crew stays high and level around a fixed station. Use the
    // same speed, bank and lift controller without triggering a wing skim.
    static void survey(CayFlight& f, V station, float orbitRadius, float altitude) {
        AirPilot pilot;
        pilot.target = station;
        pilot.phase = Phase::Orbit;
        pilot.fly(f, orbitRadius, altitude);
    }

    void steer(CayFlight& f, const Soundings* chart = nullptr) {
        using enum Phase;
        // A new order or airborne handoff can follow a manual engine cut.
        if (active() && !f.ignition) f.toggleEngine();
        if (phase == Holding && f.elapsed >= passTime) {
            // Stay in the orbit until both floats have a clear run. Reuse the
            // surveyed bed even inside the chart symbol of an elongated key.
            if (!chart) phase = Approach;
            else if (f.elapsed >= holdUntil || chart->room(target) < clearance) phase = Blocked;
            else if (f.altitude > 12.f && clearApproach(f, *chart)) phase = Approach;
            passTime = f.elapsed + .75f;
        }
        const bool onFinal = phase == Final;
        fly(f);
        // A missed landing changes the next runway. Regain height before
        // surveying that path. Never skim the wing while a landing is pending.
        if (chart && onFinal && phase == Approach) {
            phase = Holding;
            passTime = f.elapsed + .75f;
            holdUntil = passTime + 48.f;
        }
    }

private:
    static constexpr float clearance = 8.f;

    bool clearApproach(CayFlight plane, const Soundings& chart) const {
        // The outbound leg and the bank on final both shift the touchdown
        // heading. Predict them with the same controls over still water. Stop
        // above the waves and leave room for the wingtips and rollout drift.
        AirPilot trial = *this;
        trial.phase = Phase::Approach;
        constexpr int hz = 30;
        for (int i = 0; i < 50 * hz; ++i) {
            trial.fly(plane);
            plane.step(1.f / hz, 0, 0, 0);
            if (trial.phase == Phase::Final && plane.altitude < 6.f)
                return chart.clear(plane.pos, target + 15.f * plane.forward(), clearance);
        }
        return false;
    }

    void fly(CayFlight& f, float orbitRadius = radius, float surveyHeight = 0.f) {
        using enum Phase;
        if ((phase == Approach || phase == Final) && f.afloat) phase = Rollout;
        if (phase == Rollout && f.afloat && f.speed == 0.f && f.throttle == 0.f) phase = Idle;
        if (phase == Idle || phase == Rollout) {
            f.flapStep = 1;
            f.input = {-1, 0, f.speed > 12.f ? -.45f : 0.f, 0};
            return;
        }
        if (f.afloat) {
            phase = Takeoff;
            f.flapStep = 1;
            const float turn = angle(f, runway);
            const float gas = std::abs(turn) > .42f && f.speed > 5.f ? -.65f : 1.f;
            f.input = {gas, 0, .92f * glm::smoothstep(22.f, 29.f, f.speed), control(2.f * turn)};
            return;
        }
        const bool landing = phase == Approach || phase == Final;
        if (phase == Takeoff) {
            phase = Transit;
            direction = glm::dot(f.forward(), clockwise(f.pos - target)) < 0.f ? -1.f : 1.f;
        }
        const V delta = f.pos - target;
        const float distance = glm::length(delta);
        const V radial = distance > .01f ? delta / distance : -f.forward();
        const V tangent = direction * clockwise(radial);
        const float error = (distance - orbitRadius) / orbitRadius;
        const float alignment = glm::dot(tangent, f.forward());
        if (phase == Transit && f.altitude > 15.f && std::abs(error) < .14f && alignment > .95f) {
            phase = Orbit;
            passTime = f.elapsed + 15.f;
        }
        // Once settled, skim a wave with the inside wing. Contacts come from the physical wing probes.
        if (phase == Orbit && surveyHeight <= 0.f && f.elapsed >= passTime && f.altitude > 30.f && alignment > .98f &&
            std::abs(error) < .1f && f.speed > 38.f) {
            phase = Skim;
            passTime = f.elapsed;
        }
        if (phase == Skim && (f.contacts[2].depth > 0 || f.contacts[3].depth > 0 ||
                               f.altitude < 1.8f || f.elapsed > passTime + 16.f || f.speed < 34.f)) {
            phase = Orbit;
            passTime = f.elapsed + 48.f;
        }

        // A tangent over the circle, a converging intercept from either side of it.
        const V course = tangent - 2.5f * error * radial;
        const float headingError = angle(f, course);
        const float speed = std::max(24.f, f.speed);
        const float feed = std::atan(speed * speed / (CayFlight::gravity * orbitRadius));
        float bank = direction * feed / (1.f + 5.f * error * error) + 1.6f * headingError;
        float level = surveyHeight > 0.f ? surveyHeight : phase == Skim ? 2.25f : height;
        if (landing) {
            // Make room for a straight final, then line up on the ordered point.
            const float bearing = angle(f, -radial);
            // A wave can keep the floats skimming past the touchdown zone.
            // Go around while there is still airspeed for a wings-level climb.
            if (phase == Final && distance < 170.f && f.altitude < 3.f) phase = Approach;
            if (phase == Approach && distance >= 410.f) phase = Final;
            bank = phase == Approach ? 0.f : 2.1f * bearing;
            level = 23.f;
            if (phase == Final && std::abs(bearing) < .55f)
                level = glm::clamp((distance - 282.f) * .115f, -4.f, 23.f);
        }
        // Leave lift in reserve for the turn. Full bank is available only at speed and clear of the water.
        const float pressure = .0096f * speed * speed;
        const float liftBank = std::acos(std::min(1.f, CayFlight::gravity / (pressure * 1.30f)));
        const float limit = landing ? .84f : std::min(glm::radians(65.f), liftBank);
        bank = std::clamp(bank, -limit, limit);
        if (phase == Skim) bank = direction * glm::radians(55.f);
        else if (phase == Orbit && f.altitude < 10.f) bank = direction * glm::radians(42.f);
        else bank *= glm::smoothstep(2.f, 14.f, f.altitude);
        const float cruise = landing ? 30.f : 39.f;
        const float compensation = landing ? 0.f : 2.5f * glm::smoothstep(.5f, 1.f, std::abs(f.bank));
        const float rate = (level - f.altitude) * (phase == Skim ? .44f : .42f) + compensation;
        float climb = glm::clamp(rate, -3.8f, landing ? 3.5f : 5.f);
        if (landing && level < 0.f) climb = -glm::clamp(.55f * f.altitude, 1.25f, 3.8f);
        f.flapStep = landing ? 3 : 1;
        const float power = .50f + .12f * (cruise - f.speed) + .09f * climb + .23f * std::abs(f.bank);
        // Trim for lift at the current airspeed and bank. Climb feedback supplies the remaining elevator.
        const float cl = CayFlight::gravity / (pressure * std::max(landing ? .65f : .45f, std::cos(f.bank)));
        const float alpha = (cl - .34f - .016f * f.flap) / 4.8f;
        const float trim = (alpha - .057f) / .255f;
        const float elevator = trim + .18f * (climb - f.climb) - .55f * f.pitchRate;
        f.input = {control(5.f * (std::clamp(power, 0.f, 1.f) - f.throttle)),
                   control((landing ? 2.4f : 3.3f) * (bank - f.bank) - .55f * f.rollRate), control(elevator),
                   control(.65f * std::sin(f.bank))};
    }

    static V clockwise(V v) { return {-v.y, v.x}; }
    static float angle(const CayFlight& f, V course) {
        return std::atan2(glm::dot(course, clockwise(f.forward())), glm::dot(course, f.forward()));
    }
    static float control(float x) { return std::clamp(x, -1.f, 1.f); }
};
} // namespace demo::strategy
