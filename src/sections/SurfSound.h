#pragma once

// The sound of the surf in the great bay. Nothing here runs on a timer or on a loop: what is heard follows from the crests
// that strike rock, rubble and walls (quench::water::Surf), from those that fall over on sand (SurfSand.h) and from what
// of the sea gets to the shores farther off. It knows the sea, the lee and the coast, and no place of any map.
//
// Who wants to change the mix finds it here: levels and laws in the .cpp, the takes in SurfTakes.h, the way from a take
// to the ear in SurfMix.h. Levels are LUFS of the loudest 400 ms at the ear.
#include "SurfLand.h"
#include "SurfMix.h"
#include "SurfSand.h"

#include <quench/core/Jobs.h>
#include <quench/water/Surf.h>

#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demo::surf {

enum class Layer : std::uint8_t { Strike, Body, Fall, Runoff, Wash, Lap, Near, Far, Count };
inline constexpr std::array<const char*, std::size_t(Layer::Count)> kLayers{"strike", "body", "fall", "runoff", "wash", "lap", "near", "far"};

// What a shore is to the ear.
enum class Kind : std::uint8_t { Spilling, Plunging, Rubble, Rock, Gully, Wall, Count };
inline constexpr std::array<const char*, std::size_t(Kind::Count)> kKinds{"spilling", "plunging", "rubble", "rock", "gully", "wall"};
inline bool sandy(Kind kind) { return kind == Kind::Spilling || kind == Kind::Plunging; }

// A take that was sent on its way, for tests and for a look at the mix.
struct Played {
    double time = 0; // s on the clock of the mixer, when its water strikes (of a tail: when it begins)
    double late = 0; // s after the moment at which it should have been heard
    Layer layer{};
    Kind kind{};
    int take = 0;
    float rate = 1, level = 0, distance = 0, wave = 0;
    int event = 0;
};

// The takes that rest. One that was heard waits until the ear has lost it, together with those that sound like it.
class Deck {
public:
    static constexpr double kRest = 10; // s
    static constexpr int kPicks = 6;    // and at least so many others in between
    static constexpr double kApart = 4; // s between a take in one deck and the same one in the other
    struct Choice {
        std::uint64_t takes[2]{}; // a bit for each
        Choice operator&(const Choice& o) const { return {{takes[0] & o.takes[0], takes[1] & o.takes[1]}}; }
        void add(std::size_t k) { takes[k / 64] |= std::uint64_t(1) << (k % 64); }
        bool has(std::size_t k) const { return takes[k / 64] >> (k % 64) & 1; }
    };
    // By chance among the rested ones, or only among the half of them that has waited longest: that spreads a few takes
    // evenly, but where nearly all of them are resting it would bring them round in one and the same order. Nothing if
    // none is rested. The other decks play at the same place, so what they have just used is left out.
    std::optional<int> pick(const Choice& from, double now, float chance, std::initializer_list<const Deck*> others = {}, bool any = false) const;
    bool rested(int take, double now) const;
    bool fresh(int take, double now) const;
    void played(int take, double now, double starts);
    void clear() { *this = {}; }

private:
    std::array<double, takes.size()> last = [] {
        std::array<double, takes.size()> a;
        a.fill(-1e9);
        return a;
    }();
    std::array<int, takes.size()> order{};
    int picks = 0;
};

// Everything that the director asks in a frame.
struct Scene {
    const quench::water::Surf* surf = nullptr; // and its depths, which also say what land lies between a wave and the ear
    const quench::water::Waves* waves = nullptr;
    const quench::water::Surface* surface = nullptr; // with its lee
    glm::vec3 eye{0}, forward{0, 0, -1}, up{0, 1, 0};
    float cabin = 0; // 0 an open helm .. 1 a closed cabin
    float night = 0; // 0 day .. 1 night
    float height = 1e9f; // of the eye over the water there (m), below 0 under it
};

// From the sea to takes. Without a mixer, for the tests.
class Director {
public:
    explicit Director(std::uint32_t seed = 1) : m_seed(seed ? seed : 1) {}
    // Once a frame, after Surf::update.
    void update(const Scene& scene, Breakers& out);
    void clear(); // after a pause, a jump of the clock or another place: nothing is made up for

    std::function<void(const Played&)> note;
    std::array<bool, std::size_t(Layer::Count)> on{true, true, true, true, true, true, true, true};
    struct Counts {
        int events = 0, full = 0, laps = 0, washes = 0, grains = 0, plays = 0;
        int drawn = 0;    // washes of the picture that were near and high enough to be heard, played or not
        int repeats = 0;  // takes that came again before they had rested
        int missing = 0;  // layers that were left out because nothing was rested
        float late = 0;   // the latest strike so far (s)
        float murmur = -99, loudest = -99; // the far shore now, and the loudest strike of the last second
    } counts;
    const Beaches& beaches() const { return m_beaches; }

private:
    struct Event {
        int id = 0;
        double first = 0; // s on the clock of the mixer
        double last = 0;  // its last strike that was heard
        glm::vec3 at{0};
        float distance = 0, speed = 0, volume = 0, wave = 0, level = -99;
        float heard = -99; // of its loudest strike with a voice
        float low = 20000; // Hz: what the land on the way leaves of it
        Kind kind{};
        bool full = false, settled = false;
    };
    struct Recent {
        double time;
        float level;
        glm::vec3 at;
        float low;
    };
    struct Hit {
        glm::vec3 at;
        float speed, volume, wave;
        Kind kind;
        float softer = 0; // dB: how much softer it breaks than on stone
    };
    struct Source { // of the murmur
        glm::vec3 at;
        float energy, low;
    };
    struct Lapper {
        glm::vec2 at{0}, before{0};
        bool sand = false;
        float wave = 0, low = 0, high = 0;
        quench::water::BandShares left{};
        bool falling = false, seen = false;
        double due = 1e9; // when it laps, and how loud
        float level = -99, dull = 20000; // Hz
    };

    float random(); // 0..1
    float random(float a, float b) { return a + (b - a) * random(); }
    float levelOf(float source, float distance) const;
    Kind kindAt(const quench::water::Surf& surf, const quench::water::SurfBlow& blow) const;
    void strike(const Hit& hit, Breakers& out);
    void finish(Event& event, Breakers& out);
    void grain(int chain, double& next, float level, glm::vec3 place, float low, Breakers& out);
    void murmur(const Scene& scene, float dt, Breakers& out);
    void laps(const Scene& scene, Breakers& out);
    void washes(float level, Breakers& out);
    struct Ask {
        Layer layer;
        Kind kind;
        double at;           // on the clock of the mixer, when `mark` is heard
        float mark = 0;      // s in the take
        float from = 0, until = 1e9f;
        float level = -40;   // LUFS at the ear
        float rate = 1, in = .006f, out = .12f, low = 20000, tilt = 0, lean = 0, air = 1;
        glm::vec3 place{0};
        float distance = 0, wave = 0;
        int event = 0;
    };
    void send(int take, const Ask& ask, Breakers& out);
    // What plays if nothing of the mix is rested: nothing, any shore, or only what is soft enough for sand.
    enum class Else : std::uint8_t { Nothing, Any, Sand };
    std::optional<int> choose(std::initializer_list<std::pair<Shore, float>> shores, int strength, Else otherwise);
    std::optional<int> tail(float beach); // and the rest of them from a cove
    static bool beds(Layer layer) { return layer == Layer::Near || layer == Layer::Far; }
    static bool tails(const Ask& ask) { return ask.layer == Layer::Wash || (ask.layer == Layer::Runoff && sandy(ask.kind)); }

    std::uint32_t m_seed;
    Beaches m_beaches;
    Hills m_hills;
    // The blow of a take, its end on the sand and its place in the murmur are three sounds. Each has a deck, and a moment lies
    // between them.
    Deck m_near, m_tails, m_bed;
    std::deque<Event> m_events;
    std::deque<std::pair<double, float>> m_levels; // of the events of the last minute
    std::deque<std::pair<int, int>> m_pairs;       // the last takes that were heard together
    std::deque<Recent> m_recent;                   // all strikes near by of the last seconds
    std::vector<Lapper> m_lappers;
    std::array<double, 4> m_chains{}; // when the next take of the murmur is due: of the near shore, and three of the far one
    std::vector<Source> m_sources;
    double m_surveyed = -1e9, m_lapped = -1e9, m_found = -1e9;
    std::uint32_t m_serial = 0;
    double m_time = -1;  // of the surface
    double m_now = 0;    // on the clock of the mixer
    glm::vec3 m_eye{1e9f};
    float m_sounds = -99; // what sounds now (LUFS) ...
    double m_since = 0;   // ... and when that was
    float m_far = -99, m_air = 1, m_speed = 343;
    float m_lately = 0, m_mean = 0; // energy of the blows out there over two seconds and over half a minute
    float m_listened = 0;           // s at this place
    float m_length = 60; // m, of the waves that arrive
    int m_ids = 0;
    glm::vec2 m_last{1e9f}; // the last place that lapped
};

// The director with its voice in the game.
class SurfSound {
public:
    // Once a frame after the last move of the eye. silent: the game stands still or another sea is shown.
    void update(quench::audio::AudioSystem& mix, quench::JobSystem& jobs, const Scene& scene, bool silent, bool scripted);
    void silence(quench::audio::AudioSystem& mix);
    std::optional<double> value(std::string_view name) const;
    bool set(std::string_view name, bool on); // surf_sound, surf_log and each layer, like surf_far

private:
    struct Loading {
        std::shared_ptr<Bank> bank = std::make_shared<Bank>();
        std::atomic<int> left{int(takes.size())}, failed{0};
    };
    std::shared_ptr<Loading> m_loading;
    std::optional<Director> m_director;
    std::shared_ptr<Breakers> m_voice;
    quench::audio::SoundHandle m_handle;
    double m_clock = 0; // of the voices before this one, so that a take still rests after a pause
    std::array<bool, std::size_t(Layer::Count)> m_on{true, true, true, true, true, true, true, true};
    bool m_off = false, m_log = false;
};

} // namespace demo::surf
