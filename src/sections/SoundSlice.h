#pragma once

#include <quench/audio/Sound.h>

#include <algorithm>
#include <memory>

namespace demo {

// The recording from `seconds` on.
inline std::shared_ptr<const quench::audio::SoundData>
soundFrom(const std::shared_ptr<const quench::audio::SoundData>& whole, float seconds) {
    if (!whole || seconds <= 0) return whole;
    const auto frames = std::size_t(seconds * whole->format.sampleRate);
    const auto skip = std::min(whole->samples.size(), frames * whole->format.channels);
    if (skip == whole->samples.size()) return {};
    auto rest = std::make_shared<quench::audio::SoundData>();
    rest->format = whole->format;
    rest->samples.assign(whole->samples.begin() + std::ptrdiff_t(skip), whole->samples.end());
    return rest;
}

} // namespace demo
