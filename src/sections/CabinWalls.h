#pragma once

// What the walls and the glass of a helm do to a sound from outside (stereo, 48 kHz, on the audio thread): they keep
// the brilliance out, and what comes in rings for a moment between them. The horn and the surf share it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace demo {

class CabinWalls {
public:
    static constexpr float rate = 48000.f;
    static float pole(float hz) { return 1.f - std::exp(-6.2831853f * std::min(hz, 20000.f) / rate); }

    // closed: 0 an open helm .. 1 a closed cabin. An open helm leaves the sound as it is.
    void pass(float* out, std::uint32_t n, float closed) {
        inside += (closed - inside) * (1.f - std::exp(-float(n) / (.05f * rate)));
        if (inside < .002f && closed <= 0) {
            if (std::exchange(ringing, false)) {
                shut = {};
                for (auto& room : rooms) room.fill(0.f);
            }
            cursor += n;
            return;
        }
        ringing = true;
        const float dull = pole(16000.f * std::pow(.056f, inside)), through = (1.f - inside) + .5f * inside;
        for (std::uint32_t k = 0; k < n; ++k, ++cursor) {
            for (int c = 0; c < 2; ++c) {
                shut[c] += dull * (out[2 * k + c] - shut[c]);
                shut[c + 2] += dull * (shut[c] - shut[c + 2]);
                out[2 * k + c] = through * shut[c + 2];
            }
            const float in = .5f * (out[2 * k] + out[2 * k + 1]);
            for (int r = 0; r < 4; ++r) {
                auto& sample = rooms[r][cursor % lengths[r]];
                const float back = sample;
                damp[r] += .35f * (back - damp[r]);
                sample = in + .56f * damp[r];
                out[2 * k + (r & 1)] += .26f * inside * back;
            }
        }
    }

private:
    static constexpr std::array<std::uint32_t, 4> lengths{331, 419, 487, 571};
    std::array<std::array<float, 571>, 4> rooms{};
    std::array<float, 4> shut{}, damp{};
    float inside = 0;
    bool ringing = false;
    std::uint64_t cursor = 0;
};

} // namespace demo
