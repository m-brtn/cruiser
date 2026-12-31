#pragma once

#include <quench/audio/AudioSystem.h>

#include <atomic>
#include <memory>

namespace demo {

// Sport Cruiser's pumps sit inside the transom. The deck carries their vibration
// to the helm. The hull muffles the whine further for a listener outside.
// Estimated transmission at 48 kHz. Keep the same cursor as the camera moves.
struct TrimPump : quench::audio::Generator {
    using Data = std::shared_ptr<const quench::audio::SoundData>;
    using View = std::shared_ptr<std::atomic<bool>>;

    TrimPump(const Data& clip, const View& helm, bool repeat, float offset)
        : Generator(clip->format), source(clip), aboard(helm), loop(repeat),
          cursor(std::size_t(offset * float(clip->format.sampleRate))),
          view(float(helm->load(std::memory_order_relaxed))) {}

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const float target = float(aboard->load(std::memory_order_relaxed));
        for (std::uint32_t i = 0; i < frames; ++i) {
            if (cursor >= source->samples.size()) {
                if (!loop) return i;
                cursor = 0;
            }
            const float pump = source->samples[cursor++];
            deck += .16f * (pump - deck);
            panel += .055f * (deck - panel);
            shell += .115f * (deck - shell);
            view += .002f * (target - view);
            const float helm = .75f * deck + .42f * panel + .10f * pump;
            const float outside = .52f * shell + .25f * panel + .06f * deck;
            out[i] = outside + view * (helm - outside);
        }
        return frames;
    }

private:
    Data source;
    View aboard;
    bool loop;
    std::size_t cursor;
    float view, deck = 0, panel = 0, shell = 0;
};

} // namespace demo
