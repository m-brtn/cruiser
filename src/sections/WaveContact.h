#pragma once

#include "SlamFlight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace demo {

// One side of a hull or one float. Estimates for the mix only. The caller
// supplies the unweighted speed through water, even when almost clear.
struct WaveContact {
    struct Sample {
        float speed = 0, depth = 0, wet = 0; // m/s, m, fraction in contact
        bool pontoon = false;
        float sink = 0; // m/s down at the float before the landing arrests it
        std::uint32_t blow = 0; // HullSlam counter on this side
        float met = 0, volume = 0, age = 0; // m/s, m³ and seconds from the same blow
        float settled = 1; // 0 while a new body finds its waterline, then ease up to 1
    };
    struct Levels {
        float lap = 0;    // gate the whole slow layer, including earlier tails
        float chop = 0;   // local movement against the side
        float crest = 0;  // once per rising wave
        float knock = 0;  // wave against a moving, supported hull
        float strike = 0; // first contact only
        float thrown = 0; // water returning this frame
    };

    static float ramp(float lo, float hi, float x) {
        const float u = std::clamp((x - lo) / (hi - lo), 0.f, 1.f);
        return u * u * (3.f - 2.f * u);
    }

    Levels step(float dt, Sample s) {
        const float speed = std::abs(s.speed);
        Levels out;
        out.lap = s.wet * (1.f - ramp(.55f, 3.f, speed));
        // A newly placed hull settles even on a flat sea. Track its
        // changing waterline without turning that motion into a crest.
        // Leave the quiet bed running. A real landing still has priority.
        if (!primed || (s.settled == 0 && !s.pontoon && s.volume <= 0)) {
            if (s.settled == 0) armed = false;
            primed = true;
            previousWet = s.wet;
            previous = s.depth;
            lastBlow = s.blow;
            return out;
        }

        if (!(dt > 0)) return out;
        const float rate = std::clamp((s.depth - previous) / dt, -8.f, 8.f);
        const bool landed = s.pontoon && previous <= 0 && s.depth > 0 && dry >= .06f;
        dry = s.depth <= 0 ? dry + dt : 0.f;
        previous = s.depth;
        rise += (rate - rise) * -std::expm1(-dt * 26.f);
        const float activity = ramp(.012f, .34f, std::abs(rise));
        movement += (activity - movement) * -std::expm1(-dt * (activity > movement ? 16.f : 3.5f));
        out.chop = s.wet * movement * s.settled;
        quiet = std::max(0.f, quiet - dt);
        if (rise < -.025f || s.wet == 0) armed = true;

        // A fast skim can be very shallow. Forward speed drives the stream,
        // never the knock. Keep a short dry gap from doubling the landing.
        if (s.pontoon) {
            if (landed && quiet == 0) {
                out.strike = ramp(.08f, 3.6f, std::max(s.sink, rate));
                quiet = .16f;
                armed = false;
            }
        } else {
            if (lastBlow != s.blow && s.volume > 0) {
                out.strike = .12f + .88f * ramp(1.6f, 5.6f, s.met);
                // A second blow need not wait for the first sheet to land.
                sheets[slot] = {.blow = s.blow, .part = 0};
                slot = (slot + 1) % sheets.size();
                quiet = .38f;
                armed = false;
            }
            sidePressure(dt, s.wet, speed, out);
            lastBlow = s.blow;
            if (s.volume <= 0) sheets = {};
            for (auto& sheet : sheets) {
                if (sheet.part == SlamFlight::falls) continue;
                if (sheet.blow == s.blow) {
                    sheet.age = s.age;
                    sheet.launch = SlamFlight::launch(s.met, s.volume);
                    sheet.weight = ramp(1.6f, 4.6f, s.met) * std::sqrt(std::min(1.f, s.volume / 2.f));
                } else {
                    sheet.age += dt;
                }
                while (sheet.part < SlamFlight::falls && sheet.age >= SlamFlight::flightTime(sheet.launch, sheet.part)) {
                    out.thrown += sheet.weight * (1.f - .13f * sheet.part);
                    ++sheet.part;
                }
            }
            out.thrown = std::min(out.thrown, 1.f);
        }

        if (armed && quiet == 0 && rise > .055f && s.wet > .08f) {
            out.crest = s.wet * ramp(.015f, .26f, std::max(rise, rate)) * s.settled;
            armed = false;
            quiet = .18f;
        }
        return out;
    }

private:
    // A wave can load a chine without a landing. The two depth probes feed
    // wet, including the flank that stays down when the bow rides high.
    float previousWet = 0, loading = 0, delay = 0, gap = 0;
    bool unloaded = false;
    void sidePressure(float dt, float wet, float speed, Levels& out) {
        const float rate = (wet - previousWet) / dt;
        previousWet = wet;
        loading += (rate - loading) * -std::expm1(-dt * 26.f);
        gap = std::max(0.f, gap - dt);
        if (out.strike > 0) {
            delay = 0;
            gap = .38f;
            unloaded = false;
            return;
        }
        if (rise < -.12f) unloaded = true;
        // The probe can already be fully wet on a displacement hull.
        const bool loadingSide = loading > .50f || wet > .90f;
        const float way = ramp(1.f, 3.f, speed);
        if (delay > 0.f) {
            // Give HullSlam the first 32 ms of pressure. A landing replaces
            // this lighter knock instead of following it with a second blow.
            delay = std::max(0.f, delay - dt);
            if (delay == 0 && wet > .13f && rise > 0) {
                const float push = ramp(.25f, 1.65f, rise);
                out.knock = way * (.30f + .70f * push) * (.56f + .44f * std::sqrt(wet));
            }
        } else if (unloaded && gap == 0 && way > 0 && wet > .13f && rise > .50f && loadingSide) {
            unloaded = false;
            delay = .032f;
            gap = .28f;
        }
    }

    bool primed = false, armed = true;
    struct Sheet {
        std::uint32_t blow = 0;
        int part = SlamFlight::falls;
        float age = 0, launch = 0, weight = 0;
    };
    std::array<Sheet, 3> sheets{};
    std::size_t slot = 0;
    float dry = 0, previous = 0, rise = 0, movement = 0, quiet = 0;
    std::uint32_t lastBlow = 0;
};

} // namespace demo
