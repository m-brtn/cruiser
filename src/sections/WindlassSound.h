#pragma once

// The two Saltwind recordings include both the motor and the chain. Change the length of the
// steady run for the depth of water. The contacts with the rollers always play at recorded speed.
#include "AnchorGear.h"
#include "SoundSlice.h"

#include <quench/audio/AudioSystem.h>

namespace demo {

struct WindlassSound {
    using Mix = quench::audio::AudioSystem;

    void update(Mix& mix, const AnchorGear& gear, const glm::mat4& boat, float dt) {
        if (!pay) {
            pay = mix.load("sounds/squall-33-windlass/PayOut.wav");
            haul = mix.load("sounds/squall-33-windlass/HaulIn.wav");
        }
        const glm::vec3 at = boat * glm::vec4(AnchorGear::shaft, 1);
        for (auto h : {voice, fading})
            if (h.valid() && mix.alive(h)) mix.setPosition(h, at);

        // A stalled wheel and a reset at a berth must not play the landing.
        if (!gear.moving()) {
            if (phase == Phase::Idle) return;
            if (phase == Phase::Out && gear.down && !gear.stowed())
                play(mix, at, pay, 18.84f); // final click at 18.88 s
            else if (phase != Phase::Seat || !gear.stowed())
                pause(mix);
            phase = Phase::Idle;
            return;
        }

        // A reversal takes time. Follow the wheel instead of the switch.
        const Phase next = gear.rate > 0         ? Phase::Out
                           : gear.paid() <= .09f ? Phase::Seat
                           : gear.set            ? Phase::Slack
                                                 : Phase::Lift;
        // The shackle clears the lip 2.21 s into PayOut. It comes home 25.56 s into HaulIn.
        // On rejoining a moving wheel skip the pickup. On long runs pass over the middle again.
        const bool changed = next != phase;
        const auto& clip = next == Phase::Out ? pay : haul;
        if (!clip.ready()) return;
        if (!changed && !voice.valid()) {
            play(mix, at, clip, cursor); // resume a paused stroke
        } else if (next == Phase::Out) {
            if (changed) {
                const float along = 2.21f + (gear.out - AnchorGear::chute().length) / AnchorGear::ease;
                play(mix, at, pay, gear.out < .01f ? 0.f : std::min(along, 3.f));
            } else if (cursor >= 18.55f) {
                play(mix, at, pay, 3.f);
            }
        } else if (next == Phase::Seat) {
            const float contact = 25.56f - gear.out / AnchorGear::ease;
            if (changed || std::abs(cursor - contact) > .1f) play(mix, at, haul, contact);
        } else if (next == Phase::Slack) {
            if (changed || cursor >= 6.f) play(mix, at, haul, phase == Phase::Idle ? 0.f : .55f);
        } else if (changed) {
            if (!voice.valid() || phase != Phase::Slack || std::abs(cursor - 5.94f) > .08f)
                play(mix, at, haul, 5.94f);
        } else if (cursor >= 22.7f) {
            play(mix, at, haul, 9.f);
        }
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
    }

private:
    enum class Phase { Idle, Out, Slack, Lift, Seat };
    using Clip = quench::assets::AssetRef<quench::audio::SoundAsset>;
    Clip pay, haul;
    quench::audio::SoundHandle voice{}, fading{};
    Phase phase = Phase::Idle;
    float cursor = 0;

    void play(Mix& mix, glm::vec3 position, const Clip& clip, float offset) {
        if (fading.valid()) mix.stop(fading);
        fading = voice;
        const float blend = phase == Phase::Idle ? .012f : .04f;
        if (fading.valid()) mix.stop(fading, blend);
        cursor = offset;
        voice = mix.play(soundFrom(clip->data(), offset),
                         {.bus = mix.bus("effects"),
                          .volume = .85f,
                          .fadeIn = offset > 0 ? blend : 0,
                          .spatial = true,
                          .emitter = {.position = position, .minDistance = 5, .maxDistance = 60, .rolloff = .55f, .doppler = 0}});
    }
};

} // namespace demo
