#pragma once

// What the Jet 190's folding top sounds like. Saltwind has one recording for each way (Library/sounds/jet-190-top),
// cut to the motion: the cloth over the frame, the front bow at its stop, the fasteners. They play whole and as they
// are.
#include "BiminiTop.h"

#include <quench/audio/AudioSystem.h>

#include <algorithm>
#include <memory>

namespace demo {

struct BiminiSound {
    using Mix = quench::audio::AudioSystem;
    using Data = quench::audio::SoundData;
    static constexpr float level = 1.f;

    quench::assets::AssetRef<quench::audio::SoundAsset> unfold, fold;
    quench::audio::SoundHandle voice{};
    bool moving = false, open = false;

    void load(Mix& mix) {
        if (unfold) return;
        unfold = mix.load("sounds/jet-190-top/Unfold-Soft.wav");
        fold = mix.load("sounds/jet-190-top/Fold-Soft.wav");
    }

    void update(Mix& mix, const BiminiTop& top, const glm::mat4& boat) {
        load(mix);
        const auto now = BiminiTop::shape(top.share);
        const auto middle = glm::mix(now.main, now.front, .4f);
        const auto position = glm::vec3(boat * glm::vec4(0, middle.y, -middle.x, 1));
        if (top.moving() && (!moving || open != top.open)) {
            const bool turned = moving;
            quench::audio::PlayParams how{.bus = mix.bus("effects"),
                                          .volume = level,
                                          .fadeIn = turned ? BiminiTop::gather : 0,
                                          .spatial = true,
                                          .emitter = {.position = position,
                                                      .minDistance = 5, // still plain from the chase camera
                                                      .maxDistance = 60,
                                                      .rolloff = .55f,
                                                      .doppler = 0}};
            const auto& pass = top.open ? unfold : fold;
            if (turned) {
                // A change of mind on the way: the other recording takes over where the top is, so that its end
                // still falls on the end of the motion.
                mix.stop(voice, BiminiTop::gather);
                voice = {};
                const float done = top.open ? top.share : 1 - top.share;
                if (const auto rest = from(pass->data(), done * BiminiTop::time - BiminiTop::gather))
                    voice = mix.play(rest, how);
            } else {
                voice = mix.play(pass, how);
            }
        }
        moving = top.moving();
        open = top.open;
        if (voice.valid() && mix.alive(voice)) mix.setPosition(voice, position);
    }

    void silence(Mix& mix) {
        if (voice.valid()) mix.stop(voice, .08f);
        voice = {};
        moving = false;
    }

    // The recording from `seconds` on.
    static std::shared_ptr<const Data> from(const std::shared_ptr<const Data>& whole, float seconds) {
        if (!whole || seconds <= 0) return whole;
        const auto skip = std::min<std::size_t>(whole->samples.size(), std::size_t(seconds * whole->format.sampleRate) *
                                                                           whole->format.channels);
        auto rest = std::make_shared<Data>();
        rest->format = whole->format;
        rest->samples.assign(whole->samples.begin() + std::ptrdiff_t(skip), whole->samples.end());
        return rest->samples.empty() ? nullptr : rest;
    }
};

} // namespace demo
