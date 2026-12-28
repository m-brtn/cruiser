#pragma once

// Something that opens and closes, with one recording for each way that is cut to the motion. They play whole and as
// they are. After a change of mind on the way the other one takes over where the part is, so its end still falls on the
// end of the motion.
#include "SoundSlice.h"

#include <quench/audio/AudioSystem.h>

#include <glm/vec3.hpp>

namespace demo {

struct WaySound {
    using Mix = quench::audio::AudioSystem;

    struct Way {
        bool open, moving; // the crew's wish, and whether the part is still on its way there
        float share;       // of the way from closed to open
        float time;        // s each way
        float gather;      // s to turn round on the way
    };

    quench::assets::AssetRef<quench::audio::SoundAsset> opens, closes;
    quench::audio::SoundHandle voice{}, fading{};
    bool moving = false, open = false;

    void load(Mix& mix, const char* opening, const char* closing) {
        if (opens) return;
        opens = mix.load(opening);
        closes = mix.load(closing);
    }

    void update(Mix& mix, const Way& now, const glm::vec3& position, float resumeAt = 0) {
        if (now.moving && (!moving || open != now.open)) {
            const bool turned = moving;
            quench::audio::PlayParams how{.bus = mix.bus("effects"),
                                          .volume = 1,
                                          .fadeIn = turned ? now.gather : 0,
                                          .spatial = true,
                                          .emitter = {.position = position,
                                                      .minDistance = 5, // still plain from the chase camera
                                                      .maxDistance = 60,
                                                      .rolloff = .55f,
                                                      .doppler = 0}};
            const auto& pass = now.open ? opens : closes;
            if (turned) {
                if (fading.valid()) mix.stop(fading);
                fading = voice;
                mix.stop(fading, now.gather);
                const float done = now.open ? now.share : 1 - now.share;
                resumeAt = done * now.time - now.gather;
            }
            if (resumeAt > 0) {
                // Rejoining a moving part after silence must not replay its release.
                if (!turned) how.fadeIn = .01f;
                voice = {};
                if (!pass.ready()) {
                    moving = false;
                    return;
                }
                if (const auto rest = soundFrom(pass->data(), resumeAt)) voice = mix.play(rest, how);
            } else {
                voice = mix.play(pass, how);
            }
        }
        moving = now.moving;
        open = now.open;
        if (voice.valid() && mix.alive(voice)) mix.setPosition(voice, position);
        if (fading.valid() && mix.alive(fading)) mix.setPosition(fading, position);
    }

    void silence(Mix& mix) {
        if (voice.valid()) mix.stop(voice, .08f);
        if (fading.valid()) mix.stop(fading, .08f);
        voice = fading = {};
        moving = false;
    }
};

} // namespace demo
