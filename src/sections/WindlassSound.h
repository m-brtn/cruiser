#pragma once

// The two approved Saltwind recordings of the windlass with her chain, always at the speed they were recorded. The gear
// moves by forces (AnchorGear.h), so the sound follows the wheel: what it passes picks the place in a recording, and how
// fast the chain runs sets how loud it is. The steady middle is repeated for the depth of water.
#include "AnchorGear.h"
#include "SoundSlice.h"

#include <quench/audio/AudioSystem.h>

#include <algorithm>
#include <cmath>

namespace demo {

struct WindlassSound {
    using Mix = quench::audio::AudioSystem;

    // Places in the recordings, s.
    static constexpr float clears = 2.21f, runs = 3.f, spent = 18.55f, clicks = 18.84f;        // PayOut
    static constexpr float slack = .55f, lifts = 5.94f, loaded = 9.f, near = 22.7f, seats = 25.56f; // HaulIn

    int cues = 0;  // times that a recording was started, for the test
    int stops = 0; // and that the wheel was heard to lock

    void update(Mix& mix, const AnchorGear& gear, const glm::mat4& boat, float dt) {
        if (!pay) {
            pay = mix.load("sounds/squall-33-windlass/PayOut.wav");
            haul = mix.load("sounds/squall-33-windlass/HaulIn.wav");
        }
        const glm::vec3 at = boat * glm::vec4(AnchorGear::shaft, 1);
        for (auto h : {voice, fading})
            if (h.valid() && mix.alive(h)) mix.setPosition(h, at);

        // The clutch lets the chain slip link by link while she falls back. That is one quiet rattle, not many starts.
        const float speed = std::abs(gear.rate);
        pace += (speed - pace) * std::min(1.f, (speed > pace ? 40.f : 14.f) * dt);
        const bool turns = phase == Phase::Idle ? speed > .03f : gear.moving() || pace > .02f;
        if (!turns || gear.stowed()) {
            if (phase == Phase::Idle) return;
            // The wheel locks at the end of a run. A stalled wheel and a reset at a berth must not play it.
            if (phase == Phase::Out && gear.down && !gear.stowed() && ran > 1.f) {
                play(mix, at, pay, clicks, 1.f);
                ++stops;
            } else if (phase != Phase::Seat || !gear.stowed())
                pause(mix);
            phase = Phase::Idle;
            ran = pace = 0;
            return;
        }
        ran += speed * dt;

        // A reversal takes time. Follow the wheel instead of the switch.
        Phase next = phase;
        if (gear.rate > .01f)
            next = Phase::Out;
        else if (gear.rate < -.01f)
            // An anchor that touches the bed again in a sea has been lifted all the same.
            next = gear.paid() <= .09f ? Phase::Seat : gear.set && phase != Phase::Lift ? Phase::Slack : Phase::Lift;
        const bool changed = next != phase;
        const auto& clip = next == Phase::Out ? pay : haul;
        if (!clip.ready()) return;
        if (changed) ran = 0;
        const float loud = next == Phase::Out ? running(gear) : 1.f;
        if (!changed && !voice.valid()) {
            play(mix, at, clip, cursor, loud); // resume a paused stroke
        } else if (next == Phase::Out) {
            // The shackle clears the lip. It falls out of the chute sooner than in the recording.
            if (changed)
                play(mix, at, pay, gear.out < .05f ? 0.f : gear.afloat() ? runs : clears - .3f, loud);
            else if (gear.afloat() && cursor < clears - .05f)
                play(mix, at, pay, clears, loud);
            else if (cursor >= spent)
                play(mix, at, pay, runs, loud);
        } else if (next == Phase::Seat) {
            const float contact = seats - gear.out / AnchorGear::ease;
            if (changed || std::abs(cursor - contact) > .1f) play(mix, at, haul, contact, loud);
        } else if (next == Phase::Slack) {
            if (changed || cursor >= 6.f) play(mix, at, haul, phase == Phase::Idle ? 0.f : slack, loud);
        } else if (changed) {
            if (!voice.valid() || phase != Phase::Slack || std::abs(cursor - lifts) > .08f)
                play(mix, at, haul, lifts, loud);
        } else if (cursor >= near) {
            play(mix, at, haul, loaded, loud);
        }
        if (voice.valid()) mix.setVolume(voice, volume * loud);
        phase = next;
        cursor += dt;
    }

    void pause(Mix& mix) {
        if (voice.valid()) mix.stop(voice, .04f);
        if (fading.valid()) mix.stop(fading, .04f);
        voice = fading = {};
    }

    void silence(Mix& mix) {
        pause(mix);
        phase = Phase::Idle;
        ran = pace = 0;
    }

private:
    enum class Phase { Idle, Out, Slack, Lift, Seat };
    using Clip = quench::assets::AssetRef<quench::audio::SoundAsset>;
    static constexpr float volume = .85f;
    Clip pay, haul;
    quench::audio::SoundHandle voice{}, fading{};
    Phase phase = Phase::Idle;
    float cursor = 0;
    float pace = 0, ran = 0; // m/s of the wheel without its jerks, m since it began to turn this way

    // The faster the chain runs, the harder and the more often its links strike the wheel. The fall is some 3 dB louder
    // than the slack that follows it (estimate).
    float running(const AnchorGear& gear) const {
        return gear.afloat() ? 1.3f * std::pow(std::clamp(pace / 1.8f, 0.f, 1.f), .4f) : 1.f;
    }

    void play(Mix& mix, glm::vec3 position, const Clip& clip, float offset, float loud) {
        if (fading.valid()) mix.stop(fading);
        fading = voice;
        const float blend = phase == Phase::Idle ? .012f : .04f;
        if (fading.valid()) mix.stop(fading, blend);
        cursor = offset;
        ++cues;
        voice = mix.play(soundFrom(clip->data(), offset), {.bus = mix.bus("effects"),
                                                           .volume = volume * loud,
                                                           .fadeIn = offset > 0 ? blend : 0,
                                                           .spatial = true,
                                                           .emitter = {.position = position,
                                                                       .minDistance = 5,
                                                                       .maxDistance = 60,
                                                                       .rolloff = .55f,
                                                                       .doppler = 0}});
    }
};

} // namespace demo
