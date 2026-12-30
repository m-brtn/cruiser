#pragma once

// Propagation of a mono catalog recording. All geometry is in metres.
// The direct ray and the first bounce share a bearing over water. A return
// from a wall has its own bearing. Quench supplies pan, rolloff and the tail.
#include <quench/audio/AudioSystem.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace demo::gulls {

struct Acoustics {
    float distance = 0, reflected = 0, bounce = 0, gain = 0, cutoff = 0, send = 0;
    float wall = 0, wallGain = 0;
    glm::vec3 wallAt{};

    // Clip the segment against a workshop's six walls and pitched roof.
    // The opening at the east end has no sheeting below its lintel.
    static bool screened(const auto& shop, glm::vec3 source, glm::vec3 eye) {
        const auto a = source - shop.door, b = eye - shop.door;
        float lo = 0, hi = 1;
        const auto plane = [&](float p, float q) {
            if (p > 0 && q > 0) return false;
            if (p > 0) lo = std::max(lo, p / (p - q));
            if (q > 0) hi = std::min(hi, p / (p - q));
            return hi > lo;
        };
        const float side = .5f * shop.width, slope = shop.rise / side;
        if (!plane(a.x, b.x) || !plane(-a.x - shop.depth, -b.x - shop.depth) ||
            !plane(shop.base - source.y, shop.base - eye.y)) return false;
        for (const float sign : {-1.f, 1.f}) {
            if (!plane(sign * a.z - side, sign * b.z - side) ||
                !plane(a.y + sign * slope * a.z - shop.rise, b.y + sign * slope * b.z - shop.rise)) return false;
        }
        const auto solid = [&](float t) {
            const auto p = glm::mix(source, eye, t);
            return p.x < shop.door.x - .01f || std::abs(p.z - shop.door.z) > .5f * shop.opening ||
                   p.y > shop.lintel || p.y < shop.base;
        };
        return (lo > .0001f && solid(lo)) || (hi < .9999f && solid(hi));
    }

    // Mirror the source in a finite east-facing surface. The two legs must
    // actually meet the panel, above the quay or outside an open door.
    void panel(glm::vec3 source, glm::vec3 eye, glm::vec3 centre, float width, float bottom,
               float aperture, float lintel, float strength) {
        if (source.x <= centre.x || eye.x <= centre.x) return;
        const glm::vec3 image(2 * centre.x - source.x, source.y, source.z);
        const auto at = glm::mix(image, eye, (centre.x - image.x) / (eye.x - image.x));
        const float dz = std::abs(at.z - centre.z);
        if (at.y < bottom || at.y > centre.y || dz > .5f * width || (dz < .5f * aperture && at.y < lintel)) return;
        const float path = glm::distance(image, eye);
        if (path <= distance + .35f || path > 175.f) return;
        const float spread = (distance + 4.f) / (path + 4.f);
        const float level = strength * spread * (1.f - glm::smoothstep(80.f, 175.f, path));
        if (level > wallGain) {
            wallGain = level;
            wall = path;
            wallAt = image;
        }
    }

    static Acoustics trace(glm::vec3 source, glm::vec3 eye, float level, float cabin, float shelter,
                           float floor, float hardness, glm::vec2 quay, const auto& shops) {
        Acoustics path;
        path.distance = glm::distance(source, eye);
        if (path.distance >= 145.f || eye.y < level - .3f) return path;
        const float gap = std::min(source.y, eye.y) - floor;
        if (gap > 0) {
            auto image = source;
            image.y = 2 * floor - source.y;
            path.reflected = glm::distance(image, eye);
            path.bounce = hardness * glm::smoothstep(0.f, .14f, gap) * (path.distance + 1.f) / (path.reflected + 1.f);
        }
        const float near = 1.f - glm::smoothstep(65.f, 160.f, glm::distance(glm::vec2(eye.x, eye.z), quay));
        bool blocked = false;
        if (near > 0) {
            path.panel(source, eye, {quay.x, level + 1.65f, quay.y}, 170.f, level, 0, 0, .45f);
            for (const auto& shop : shops) {
                const glm::vec3 datum(0, level, 0);
                blocked |= screened(shop, source - datum, eye - datum);
                path.panel(source, eye, shop.door + datum, shop.width, level + shop.base,
                           shop.opening, level + shop.lintel, .38f);
            }
        }
        // Estimates for a small open harbour. Lose brilliance first at a
        // distance, then through cabin glass, a wall or the water surface.
        const float muffled = std::max({blocked ? 1.f : 0.f, cabin * .88f,
                                        1.f - glm::smoothstep(-.25f, .05f, eye.y - level)});
        path.gain = .64f * (1.f - glm::smoothstep(75.f, 145.f, path.distance)) * (1.f - .74f * muffled);
        path.cutoff = glm::mix(14300.f / (1.f + .026f * path.distance), 1050.f, muffled);
        path.send = (.075f + .27f * near + .39f * shelter) * (1.f - .55f * cabin);
        path.wallGain *= near * (1.f - muffled);
        return path;
    }
};

// Read the same immutable PCM at the travel times of the direct and
// reflected paths. Delay is fixed for one syllable to avoid a pitch sweep
// on a camera cut. The filter tracks the listener on the audio thread.
class GullNote final : public quench::audio::Generator {
public:
    using Recording = std::shared_ptr<const quench::audio::SoundData>;

    GullNote(Recording sound, const Acoustics& path, float speed, bool wall)
        : Generator(sound->format), pcm(std::move(sound)), reflection(wall ? 0.f : path.bounce),
          delay(samples(wall ? path.wall : path.distance, speed)),
          echo(std::max(delay, samples(wall ? path.wall : path.reflected, speed))), fromWall(wall) {
        follow(path);
        roll = target.load();
    }

    void follow(const Acoustics& path) {
        const float hz = fromWall ? std::min(2450.f, path.cutoff) : path.cutoff;
        target.store(1.f - std::exp(-6.2831853f * hz / float(format().sampleRate)), std::memory_order_relaxed);
    }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        const float wanted = target.load(std::memory_order_relaxed);
        const auto& s = pcm->samples;
        const auto count = std::min(frames, unsigned(s.size()) + echo + 128 - cursor);
        for (unsigned i = 0; i < count; ++i, ++cursor) {
            const unsigned direct = cursor - delay, bounce = cursor - echo;
            const float sample = direct < s.size() ? s[direct] : 0.f;
            const float water = bounce < s.size() ? s[bounce] : 0.f;
            reflected += .38f * (water - reflected);
            roll += .002f * (wanted - roll);
            low += roll * (sample + reflection * reflected - low);
            out[i] = low;
        }
        return count;
    }

private:
    unsigned samples(float metres, float speed) const {
        return unsigned(std::round(metres * float(format().sampleRate) / std::max(speed, 1.f)));
    }
    Recording pcm;
    float reflection;
    unsigned delay, echo, cursor = 0;
    bool fromWall;
    std::atomic<float> target{};
    float roll = 0, low = 0, reflected = 0;
};
} // namespace demo::gulls
