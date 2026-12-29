#pragma once

#include "HullStream.h"
#include "WaveContact.h"

#include <quench/audio/AudioSystem.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>

namespace demo {

enum class HullVoice { Light, Standard, Heavy, Pontoon, Hollow };

// Decode once for the fleet. Each voice holds the immutable PCM during a fade or reload.
struct WaveBank {
    enum Layer : unsigned { Lap, Wash, Spray, Tear, Hull, Float, Sheet, Fall, Crest, Scatter, Count };
    static constexpr unsigned takes(unsigned layer) { return layer <= Tear ? 2 : 4; }
    static constexpr unsigned index(unsigned layer) { return layer <= Tear ? layer * 2 : 8 + (layer - Hull) * 4; }
    using Sound = std::shared_ptr<const quench::audio::SoundData>;
    using Clips = std::array<Sound, 32>;
    std::array<quench::assets::AssetRef<quench::audio::SoundAsset>, 32> assets;
    Clips clips;
    bool ready = false;

    static std::string path(unsigned layer, unsigned take) {
        constexpr std::array names{"Lap", "Wash", "Spray", "Tear", "Hull", "Float", "Sheet", "Fall", "Crest", "Scatter"};
        return std::string("sounds/hull-water/") + names[layer] + "-" + std::to_string(take + 1) + ".wav";
    }

    void load(quench::audio::AudioSystem& mix) {
        if (ready) return;
        if (!assets[0]) {
            for (unsigned l = 0; l < Count; ++l)
                for (unsigned i = 0; i < takes(l); ++i)
                    assets[index(l) + i] = mix.load(path(l, i));
        }
        for (unsigned i = 0; i < assets.size(); ++i) {
            if (!assets[i].ready()) return;
            clips[i] = assets[i]->data();
            const auto& s = clips[i];
            if (!s || s->format.channels != 1 || s->format.sampleRate != 48000 || s->frames() < 2) return;
        }
        ready = true;
    }
};

// One mono generator per side. All cursors and filters live on the audio thread.
// The game submits continuous targets and retains the strongest attack between callbacks.
class HullWaterSound final : public quench::audio::Generator {
    using Bank = WaveBank;
    Bank::Clips clips;
    HullStream stream;
    const unsigned side;
    const HullVoice profile;
    const bool pontoon;
    std::uint32_t seed;
    std::array<unsigned, Bank::Count> last{};
    std::array<unsigned, 3> loop{};
    std::atomic<float> speed{}, lap{}, wash{}, spray{}, enclosure{}, crest{}, knock{}, strike{}, returning{};
    std::atomic<float> sheetSpeed{};
    std::atomic<bool> touching{};
    float contact = 0, slow = 0, brush = 0, mist = 0, inside, body = 0, through = 0;

    static void offer(std::atomic<float>& peak, float value) {
        if (value <= 0) return;
        float old = peak.load(std::memory_order_relaxed);
        while (value > old && !peak.compare_exchange_weak(old, value, std::memory_order_relaxed)) {}
    }

    enum class Attack { Direct, Lap, Knock, Slap };
    struct Part {
        const float* samples = nullptr;
        unsigned length = 0, delay = 0;
        float level = 0, cursor = 0, step = 1;
        Attack attack = Attack::Direct;
        bool hull = false;
    };
    std::array<Part, 40> parts{};
    unsigned playing = 0;

    void play(Bank::Layer layer, float gain, unsigned delay = 0, Attack attack = Attack::Direct) {
        if (playing == parts.size() || gain <= 0) return;
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        auto& take = last[layer];
        take = (take + 1 + seed % (Bank::takes(layer) - 1)) % Bank::takes(layer);
        const auto& pcm = clips[Bank::index(layer) + take]->samples;
        const bool shell = layer == Bank::Hull;
        parts[playing++] = {pcm.data(), unsigned(pcm.size()), delay, gain, 0, shell ? pitch() : 1.f, attack, shell};
    }
    float loopSample(unsigned layer) {
        const auto& pcm = clips[Bank::index(layer) + side]->samples;
        auto& at = loop[layer];
        if (at >= pcm.size()) at = 0;
        return pcm[at++];
    }

    void attacks() {
        if (const float v = crest.exchange(0)) {
            if (lap.load() > 0) {
                play(Bank::Crest, .24f * v, 0, Attack::Lap);
                play(Bank::Hull, .14f * v, 1920, Attack::Lap);
            }
            play(Bank::Sheet, (pontoon ? .027f : .059f) * v * sheetSpeed.load());
        }
        const float tap = knock.exchange(0);
        if (const float v = strike.exchange(0)) {
            play(pontoon ? Bank::Float : Bank::Hull, (pontoon ? .59f : .91f) * v);
            play(Bank::Tear, (pontoon ? .153f : .225f) * v, 384);
            play(Bank::Sheet, (pontoon ? .17f : .24f) * v, 1200);
            play(Bank::Crest, .19f * v);
            play(Bank::Scatter, .108f * v, 3072);
            if (pontoon) {
                play(Bank::Scatter, .15f * v, 6720);
                play(Bank::Fall, .065f * v, 15360);
            }
        } else if (tap > 0 && !pontoon) {
            play(Bank::Hull, .43f * tap, 0, Attack::Knock);
            // The thump alone lies under the note of the outboards. Aboard one also hears the wave slap the panels.
            if (enclosure.load() > 0) play(Bank::Crest, .20f * tap, 0, Attack::Slap);
        }
        if (const float v = returning.exchange(0)) {
            play(Bank::Scatter, .18f * v);
            play(Bank::Sheet, .081f * v);
        }
    }

    // What sounds in this sample. A cabin lets each of them in by a way of its own.
    struct Heard {
        float bed = 0;   // idle taps and everything on the aircraft floats
        float blow = 0;  // a sea or a landing against the hull
        float spray = 0; // the water it throws, breaking and coming down
    };
    Heard transients() {
        Heard heard;
        float taps = 0, shell = 0;
        for (unsigned i = 0; i < playing;) {
            auto& p = parts[i];
            if (p.attack == Attack::Lap && slow <= 0) {
                p = parts[--playing];
                continue;
            }
            if (p.delay) {
                --p.delay;
                ++i;
                continue;
            }
            const auto j = unsigned(p.cursor);
            const float sample = std::lerp(p.samples[j], p.samples[j + 1], p.cursor - j);
            const bool lapping = p.attack == Attack::Lap;
            float& into = p.hull ? (lapping ? taps : shell) : lapping || pontoon ? heard.bed : heard.spray;
            into += p.level * sample * (lapping ? slow : p.attack == Attack::Slap ? inside : 1.f);
            if (p.attack == Attack::Knock) p.level *= .99986f; // about 150 ms to lose 8.7 dB
            p.cursor += p.step;
            if (p.cursor >= p.length - 1) p = parts[--playing];
            else ++i;
        }
        heard.bed += tapped.tick(profile, taps);
        heard.blow = struck.tick(profile, shell);
        return heard;
    }

    // The structure carries a blow into a closed cabin, and the water comes down on the roof and the glass right over
    // the crew. Both have to stand out from the outboards. The gains are listening estimates. The hardest landings are
    // held back softly, so that small seas gain the most and nothing clips.
    struct Cabin {
        static constexpr float full = 1.5f;
        float thump = 0, panel = 0, roof = 0, glass = 0;
        float tick(float blow, float spray) {
            const float heard = 1.36f * HullStream::low(thump, blow, .063f) +
                                1.20f * HullStream::low(panel, blow, .26f) +
                                1.68f * HullStream::low(roof, spray, .20f) + .27f * HullStream::low(glass, spray, .55f);
            return full * std::tanh(heard / full);
        }
    } shelter;

    // Listening estimates, applied to the hull alone. The sheets and drops
    // retain their recorded timing. The float has its own pressure recording.
    float pitch() const {
        switch (profile) {
        case HullVoice::Heavy: return .76f;
        case HullVoice::Light: return 1.64f;
        case HullVoice::Hollow: return 1.30f;
        default: return 1.f;
        }
    }

    struct Mode {
        float gain = 0, a = 0, b = 0, u = 0, v = 0;
        void tune(float hz, float seconds, float level) {
            const float r = std::exp(-1.f / (48000.f * seconds));
            a = 2.f * r * std::cos(6.2831853f * hz / 48000.f);
            b = r * r;
            gain = level * (1.f - r);
        }
        float tick(float x) {
            const float y = gain * x + u;
            u = a * y + v;
            v = -gain * x - b * y;
            if (std::abs(u) + std::abs(v) < 1e-18f) u = v = 0;
            return y;
        }
    };
    struct Shell {
        Mode mode;
        float deep = 0;
        void tune(HullVoice voice) {
            if (voice == HullVoice::Heavy) mode.tune(67, .071f, 2.1f);
            if (voice == HullVoice::Light) mode.tune(123, .026f, 2.7f);
            if (voice == HullVoice::Hollow) mode.tune(115, .010f, .49f);
        }
        float tick(HullVoice voice, float x) {
            switch (voice) {
            case HullVoice::Heavy: return .98f * HullStream::low(deep, x, .018f) + mode.tick(x);
            case HullVoice::Light: return .76f * x + mode.tick(x);
            case HullVoice::Hollow: return .99f * x + mode.tick(x);
            default: return x;
            }
        }
    } tapped, struck;

public:
    HullWaterSound(const WaveBank& bank, HullStream rush, unsigned i, HullVoice voice, float cabin,
                   std::uint64_t elapsed = 0)
        : Generator({1, 48000}), clips(bank.clips), stream(rush), side(i), profile(voice),
          pontoon(voice == HullVoice::Pontoon), seed(rush.seed), inside(cabin) {
        loop = {48000 + i * 256320, 20640 + i * 185280, 72000 + i * 122880};
        // The sea keeps moving through the fleet menu. Rejoining a boat
        // should not replay the same first tap on each side.
        for (unsigned l = 0; l < loop.size(); ++l) {
            const auto length = clips[Bank::index(l) + side]->frames();
            loop[l] = unsigned((elapsed + loop[l]) % length);
        }
        last.fill(i);
        last[Bank::Tear] = 1 - i;
        tapped.tune(profile);
        struck.tune(profile);
    }

    void update(WaveContact::Levels levels, float way, float wet, float flow, float cabin) {
        const float run = std::pow(std::min(1.f, way / (pontoon ? 25.f : 14.f)), .81f);
        speed.store(stream.target(way * flow));
        touching.store(wet > 0);
        lap.store(levels.lap);
        wash.store(.00115f + .003f * WaveContact::ramp(.12f, 3.12f, way) + .010f * levels.chop);
        // A boat rocking at its berth makes a wash, but has no running
        // spray. A breaking crest or a hard entry has its own one-shots.
        const float streaming = pontoon ? 1.f : WaveContact::ramp(.55f, 3.f, way);
        spray.store(streaming * ((.005f + .013f * run) * run * std::sqrt(wet) + .009f * levels.chop));
        enclosure.store(cabin);
        sheetSpeed.store(std::min(1.f, way / 5.f));
        offer(crest, levels.crest);
        offer(knock, levels.knock);
        offer(strike, levels.strike);
        offer(returning, levels.thrown);
    }

    std::uint32_t generate(float* out, std::uint32_t frames) override {
        if (!frames) return 0;
        attacks();
        const float run = speed.load(), gate = lap.load(), movement = wash.load();
        const float air = spray.load(), cabin = enclosure.load();
        const float wet = touching.load() ? 1.f : 0.f;
        const float slope = (gate - slow) / float(frames);
        for (std::uint32_t i = 0; i < frames; ++i) {
            slow += slope;
            // The foam envelope alone can hiss long after a float has lifted.
            // Close only the stream. Water already in flight still comes down.
            HullStream::low(contact, wet, wet > 0 ? .004f : .00042f);
            HullStream::low(brush, movement, .002f);
            HullStream::low(mist, air, .002f);
            HullStream::low(inside, cabin, .00065f);
            // The three beds have 32x headroom for the irregular taps.
            const float taps = .00135f * loopSample(Bank::Lap) + brush * loopSample(Bank::Wash);
            const Heard hit = transients();
            const float water =
                contact * stream.sample(run) + 32.f * (slow * taps + mist * loopSample(Bank::Spray)) + hit.bed;
            const float muffled = .60f * HullStream::low(body, water, .063f) +
                                  .16f * HullStream::low(through, water, .14f) + .075f * water;
            out[i] = std::lerp(water + hit.blow + hit.spray, muffled + shelter.tick(hit.blow, hit.spray), inside);
        }
        slow = gate;
        return frames;
    }
};

} // namespace demo
