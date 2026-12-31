#pragma once

#include "HornField.h"
#include "saltwind/horns/Fleet.h"

#include <glm/glm.hpp>
#include <quench/audio/AudioSystem.h>

#include <atomic>
#include <cmath>
#include <memory>
#include <utility>

namespace demo {

// Saltwind's live marine-horns bench in the air of the scene (HornField.h). Keep one voice across a release and the next
// press so the bells can still be ringing, the compressor can still have pressure and the last echo is still on its way.
struct MarineHorn {
    using Mix = quench::audio::AudioSystem;

    static constexpr const horns::Profile* profile(int route) {
        if (route >= 0 && route <= 4) return &horns::sportCruiser;
        switch (route) {
        case 5: return &horns::bowrider;
        case 6: return &horns::motorYacht;
        case 9: return &horns::jet190;
        case 10: return &horns::sloop22;
        case 11: return &horns::tiki26;
        case 13: return &horns::pilot;
        case 14: return &horns::angler;
        case 15: return &horns::thunder;
        case 16: return &horns::squall33;
        default: return nullptr;
        }
    }
    static constexpr bool available(int route) { return profile(route) != nullptr; }
    static constexpr int frequency(int route) { return available(route) ? profile(route)->low : 0; }

    // The mouth of the trumpet in the frame of the boat, between the two of a pair, and half her width at the helm.
    // Measured on the Saltwind models of Sport Cruiser, Gale 38, Angler and Squall 33. The other models show no horn yet:
    // theirs are estimates, behind the dash, on the yacht's mast and in the hand of the crew on the two sailing boats.
    struct Mount {
        glm::vec3 at;
        float beam;
    };
    static constexpr Mount mount(int route) {
        switch (route) {
        case 5: return {{.62f, .62f, -.98f}, 1.05f};
        case 6: return {{0, 9.7f, 4.4f}, 2.9f};
        case 9: return {{.60f, .66f, -.62f}, .95f};
        case 10: return {{.42f, 1.42f, 2.32f}, .95f};
        case 11: return {{.70f, 1.76f, 2.30f}, 1.7f};
        case 13: return {{0, 2.58f, -1.65f}, 1.24f};
        case 14: return {{-.474f, 2.62f, -.59f}, 1.2f};
        case 15: return {{0, 1.05f, -1.9f}, 1.1f};
        case 16: return {{-.464f, 2.134f, -.05f}, .95f};
        default: return {{0, 2.669f, 3.67f}, 1.5f};
        }
    }

    int starts = 0;
    bool held = false;
    float gain = 0;                // of the straight way
    hornfield::Arrivals arrivals{}; // of the last frame that sounded
    hornfield::Shores shores;
    // Also while only the echoes are left.
    bool playing() const { return voice && !voice->finished(); }
    // Several ways taken together, as power.
    float level(int first, int last) const {
        float sum = 0;
        for (int i = first; i < last; ++i) sum += arrivals[i].gain * arrivals[i].gain;
        return std::sqrt(sum);
    }
    int stage() const { return voice ? voice->stage.load(std::memory_order_relaxed) : 0; }

    void silence(Mix& mix) {
        stop(mix);
        held = false;
        aboard = -1;
    }

    // space(): the Space of this frame, ground(p): what stands over the sea at p. Neither is asked while the horn is silent.
    void update(Mix& mix, int route, bool pressed, auto&& space, auto&& ground) {
        if (route != aboard) {
            silence(mix);
            aboard = route;
        }
        const auto* horn = profile(route);
        if (!horn) return;
        if (voice && (!mix.alive(handle) || voice->finished())) stop(mix);
        const bool change = pressed != held;
        held = pressed;
        if (change && held) ++starts;
        if (!held && !voice) return;

        const hornfield::Space s = space();
        if (shores.stale(s.bell)) shores.look(s.bell, s.level, ground);
        else shores.follow(s.bell, s.level, ground);
        arrivals = hornfield::trace(s, shores, mix.listener());
        const float distance = glm::distance(mix.listener().position, s.bell);
        // Estimated level and range in the engine mix. Keep the relative levels from Saltwind.
        const float volume = .9f * (1.f - glm::smoothstep(800.f, 1600.f, distance));
        gain = volume * arrivals[hornfield::Direct].gain * glm::mix(1.f, .5f, s.cabin);
        // The ear moves with the boat or glides past her. A larger step is a change of view.
        const glm::vec3 offset = mix.listener().position - s.bell;
        const bool cut = glm::distance(offset, std::exchange(ear, offset)) > .6f;
        if (!voice) {
            auto next = std::make_shared<hornfield::Air>(*horn);
            next->set(arrivals, s.cabin, false);
            handle = mix.playGenerator(next, {.bus = mix.bus("effects"), .volume = volume});
            if (!handle.valid()) return;
            voice = std::move(next);
        } else {
            voice->set(arrivals, s.cabin, cut);
            mix.setVolume(handle, volume);
            if (change) voice->changes.fetch_add(1, std::memory_order_relaxed);
        }
    }

private:
    void stop(Mix& mix) {
        if (handle.valid()) mix.stop(handle, .006f);
        handle = {};
        voice.reset();
        arrivals = {};
        gain = 0;
    }

    int aboard = -1;
    glm::vec3 ear{};
    quench::audio::SoundHandle handle;
    std::shared_ptr<hornfield::Air> voice;
};

} // namespace demo
