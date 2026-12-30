#pragma once

#include <quench/render/Scene.h>

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

// Water on the boats: what lands on them, how long it stays, and what it does on each finish. shaders/BoatWater.hlsli
// draws it. Everything on board goes through here, a new boat needs no code of her own.
namespace demo::boatwater {

using quench::render::MaterialDesc;
using quench::render::SurfaceId;

enum Kind { Dry, Beads, Film, Soaks };   // WATER_* in the shader
inline constexpr float paneCode = 1.25f; // WATER_PANE
inline constexpr float gelcoatCode = -11.f; // the gelcoat that sand.hlsl draws, in params[1].x

// Saltwind names its finishes. What lies behind glass or works under water stays as it is.
inline Kind kind(std::string_view name) {
    const auto any = [&](auto... words) { return ((name.find(words) != std::string_view::npos) || ...); };
    if (name == "Pilot / Fender" || name == "Pilot / Belting" || name == "Pilot / Deck grip" ||
        name == "Pilot / Boarding deck" || name == "Pilot / Landing")
        return Film;
    if (name == "Pilot / Bridge belts" || name == "Pilot / Lashing") return Soaks;
    if (name == "Pilot / Fascia" || name == "Pilot / Screen" || name == "Pilot / Radio" ||
        name == "Pilot / Dial glass" || name == "Pilot / Console" || name.starts_with("Pilot / Cabin "))
        return Dry;
    if (name.starts_with("Helm / ")) return Dry;
    if (any("instruments", "dials", "legends", "display", "Graphics", "Pointer", "Lens", "lens", "Propeller", "Lining",
            "Light", "Joinery", "cabin"))
        return Dry;
    if (any("eak", "anvas", "Cordage", "polyester", "sheet", "Mainsail", "/ Jib", "Cedar", "Treads", "timber", "Fabric",
            "fabric"))
        return any("Varnished") ? Beads : Soaks;
    if (any("inyl", "tread", "polymer", "keys", "trim", "/ Drive", "/ Fittings", "/ Helm", "grip", "Saddle", "cockpit",
            "upholstery", "chafe", "covers"))
        return Film;
    return Beads;
}

// The finishes of the Cay 172, which airframe.hlsl draws. Three of them serve in her cabin too.
struct Airframe {
    enum { Leave, Inside, Outside } where = Leave;
    Kind kind = Dry;
    bool both = false; // also in the cabin
};
inline Airframe airframe(std::string_view name) {
    const auto any = [&](auto... words) { return (name.ends_with(words) || ...); };
    if (any("livery", "Porcelain pearl", "Deep petrol", "Slate", "Flush wing skin", "Sea glass", "Champagne"))
        return {Airframe::Outside, Beads};
    if (any("Stainless steel")) return {Airframe::Outside, Beads, true};
    if (any("Graphite", "Rubber", "Wrinkle enamel")) return {Airframe::Outside, Film, true};
    if (any("Flush joints")) return {Airframe::Outside, Film};
    if (any("Port", "Starboard", "Landing", "Beacon", "Strobe", "Tail position", "lens")) return {};
    return {Airframe::Inside};
}

// Where a model has her middle and her waterline, for the reach of the spray. Metres.
struct Hull {
    float half = 0.f;      // half her length
    float waterline = 0.f; // y in the frame of the model
    float middle = 0.f;    // z there
};

// A wheelhouse that keeps a sea out, in metres from the waterline and in the frame of the model. The console of an open
// boat is one too: its glass and its shell shelter who stands behind them.
struct Cabin {
    float half = 0.f;             // half its width inside
    float foot = 0.f, aft = 0.f;  // z: where the windscreen stands and where the roof ends
    float sill = 0.f, rake = 0.f; // the windscreen starts at this height and leans aft by so much for each metre up
    float top = 0.f;              // under the roof
    bool express = false;         // that of the Sport Cruiser, with curved walls: expressIndoors in the shader
    // An open boat with a gate in her windscreen (openIndoors there): 1 the Jet 190, 2 the Bowrider. 3 is Gale 38 with her
    // wheelhouse and the flybridge over it (galeIndoors).
    int open = 0;
    // For MaterialDesc::params[1].yzw, in whole centimetres (boatIndoors in the shader).
    glm::vec3 packed() const {
        if (express) return {-1, 0, 0};
        if (open > 0) return {-1 - open, 0, 0};
        const auto cm = [](float v) { return std::round(100.f * v); };
        return {cm(foot) + 2048.f + 4096.f * cm(sill), cm(aft) + 2048.f + 4096.f * cm(rake),
                cm(half) + 1024.f * cm(top)};
    }
};

// Without a waterline: in the frame of the boat herself, for the finishes that the harbour's shader draws.
inline constexpr Cabin sportHouse{.express = true}, launchScreen{.open = 2}, galeHouse{.open = 3};
inline constexpr Hull aircraft{4.2f, .18f, 1.3f}; // in the frame of her cabin (PilotHead::cabin)
inline constexpr Hull bowrider{3.2f}, sport{4.6f}, angler{4.4f}, pilot{5.85f}, yacht{20.f};

// The models under vessels/ by the boat they belong to. Their origin is where FleetBoat::origin puts it.
inline Hull hull(std::string_view path) {
    const auto of = [&](std::string_view boat) { return path.find(boat) != std::string_view::npos; };
    if (of("jet-190")) return {2.9f, .34f};
    if (of("spark")) return {1.45f, .24f};
    if (of("sloop-22")) return {3.35f, 1.52f, -.3221f};
    if (of("tiki")) return {3.95f, .40f};
    if (of("thunder")) return {6.4f, .58f};
    // Her engines are packed one by one, the outer two on an origin of their own. All else shares that of the hull.
    if (of("angler-drive")) return {angler.half, .731f, -4.807f};
    if (of("angler")) return {angler.half, .914f, -.4497f};
    if (of("pilot-boat")) return pilot;
    if (of("squall-33")) return {5.28f, .5604f, .1f};
    if (of("saltwind-400")) return {5.28f, .8107f, -9.45f}; // in the frame of the engine's own model
    if (of("motor-yacht")) return yacht;
    if (of("bowrider")) return bowrider;
    return sport;
}

// Measured on the model, a hand's breadth inside the glass.
inline Cabin cabin(std::string_view path) {
    // From the glass of her console to the backs of the seats, between the side panes and under the hardtop.
    if (path.find("angler-deck") != std::string_view::npos) return {.69f, -1.25f, .95f, 1.505f, .31f, 2.42f};
    if (path.find("squall-33") != std::string_view::npos) return {.85f, -2.0f, 1.32f, 1.27f, 1.46f, 1.92f};
    if (path.find("jet-190-hull") != std::string_view::npos || path.find("jet-190-wheel") != std::string_view::npos)
        return {.open = 1};
    return {};
}

// What the shader has to know of the boat. y belongs to the light in a cabin (BridgeDisplay::deck).
inline glm::vec4 reach(const Hull& boat) { return {boat.half, 0, boat.middle, boat.waterline}; }
inline void reach(MaterialDesc& m, const Hull& boat) {
    const float shut = m.params[2].y;
    m.params[2] = reach(boat);
    m.params[2].y = shut;
}

// For what stands under a roof and is drawn by the engine's own shader. The engine remembers how far down the rain and the snow
// have come lately at a place in the world, and a boat under way brings her cabin there (rainOpen in BoatWater.hlsli).
inline MaterialDesc sheltered(MaterialDesc m) {
    m.wetness = m.snow = 0.f;
    return m;
}

// Gives a finish its water. One with a surface shader of its own calls BoatWater.hlsli itself.
inline void finish(MaterialDesc& m, SurfaceId surface, const Hull& boat, std::string_view name, const Cabin& in = {}) {
    if (surface && m.surface != SurfaceId{} && m.params[1].x == gelcoatCode && in.open > 0) m.params[1].y = in.packed().x;
    if (!surface || m.surface != SurfaceId{} || m.alphaCutoff > 0.f) return;
    const Kind what = kind(name);
    if (what == Dry) {
        // It lies inside, and the engine's own shader does not know that for the light of the waves either (WaveLight.hlsli).
        m.waterLight = false;
        m = sheltered(std::move(m));
        return;
    }
    m.surface = surface;
    // The blend tells a pane. An opaque paint can carry anything in the alpha of its texture.
    const bool pane = m.blend == quench::render::BlendMode::AlphaBlend;
    m.params[1].x = pane ? paneCode : float(what);
    if (!pane && (in.half > 0.f || in.express || in.open > 0)) m.params[1] = glm::vec4(m.params[1].x, in.packed());
    reach(m, boat);
}
inline void finish(MaterialDesc& m, SurfaceId surface, const Hull& boat) { finish(m, surface, boat, m.name); }

inline void airframe(MaterialDesc& m, SurfaceId surface) {
    const auto part = airframe(std::string_view(m.name));
    if (part.where == Airframe::Leave || !surface || m.surface != SurfaceId{}) return;
    if (part.where == Airframe::Inside) {
        m = sheltered(std::move(m));
        return;
    }
    m.surface = surface;
    m.params[1] = {m.blend == quench::render::BlendMode::AlphaBlend ? paneCode : float(part.kind), part.both ? 1.f : 0.f, 0, 0};
    m.params[2] = reach(aircraft);
}

// The colour of the sea in one number, six bits to a channel: exact also after the interpolation across a triangle.
inline float packed(glm::vec3 tint) {
    const auto bits = [](float v) { return std::round(63.f * std::sqrt(std::clamp(v, 0.f, 1.f))); };
    return bits(tint.r) * 4096.f + bits(tint.g) * 64.f + bits(tint.b);
}

// The water on one boat.
struct Coat {
    float wet = 0.f;   // 0 dry, 1 streaming
    float clock = 0.f; // runs while water lands: the age of the drops
    // The rain on her, 0 dry to 1 streaming, where it comes in passing showers: she takes it along when she leaves one,
    // and dries in the sun beyond it. Below 0 it rains everywhere or nowhere, and she is as wet as the ground.
    float soaked = -1.f;

    // speed in m/s, sea: the significant height of the waves in metres, rain: 0 to 1.
    void update(float dt, float speed, float sea, float rain) {
        const float run = glm::smoothstep(1.5f, 13.f, std::abs(speed));
        const float thrown = run * (.42f + .58f * std::clamp(sea / .8f, 0.f, 1.f));
        // Spray wets a hull within seconds. She stays wet for minutes and takes some ten to dry.
        const float pace = thrown > wet ? 3.5f : 240.f;
        wet += (thrown - wet) * (1.f - std::exp(-dt / pace));
        if (thrown <= 0.f && wet < 1e-3f) wet = 0.f;
        clock += dt * (thrown / 2.6f + rain / 7.f);
    }

    // The rain alone, for what the roof keeps dry in one place and leaves in the open in another: a shader knows
    // where rain falls, but the spray would reach through the walls.
    Coat rainOnly() const {
        auto coat = *this;
        coat.wet = 0.f;
        return coat;
    }

    // A sea came over her, mm deep on the foredeck.
    void flood(float mm) { wet = std::max(wet, glm::smoothstep(0.f, 1.2f, mm)); }

    // rain: 0 to 1, what falls on her now out of a shower. Half a minute of it covers her. In sun and wind she is dry
    // some six minutes later (an estimate: thin water on warm gelcoat, for teak it is short).
    void rained(float dt, float rain) {
        const float full = glm::smoothstep(0.f, .22f, rain);
        soaked = std::max(soaked, 0.f);
        soaked += (full - soaked) * (1.f - std::exp(-dt / (full > soaked ? 14.f / std::max(full, .2f) : 105.f)));
        if (full <= 0.f && soaked < 4e-3f) soaked = 0.f;
        clock += dt * rain / 7.f;
    }

    // For InstanceDesc::custom of the finishes: y and z. With rain of her own, y holds both: twice a whole number,
    // which is 1 to 256 for `soaked`, and the spray over it.
    glm::vec4 custom(float x = 0.f, float w = 0.f) const {
        return {x, soaked < 0.f ? wet : 2.f * (1.f + std::round(255.f * soaked)) + wet, clock, w};
    }
};

// The seas that come over her bow and run off. The shader needs when the last two of them struck, how much water they
// brought and the air that drives it aft. They ride on top of the heading and the switches of her lamps in
// InstanceDesc::custom.x and w, as whole numbers.
struct Seas {
    struct Sea {
        double at = -100.; // s, on the clock of the picture
        float mm = 0.f;    // how deep it lies on the foredeck
        // 0 to 3: nothing, the foredeck and the tubes, up to the roof, all of her.
        unsigned size(double now) const {
            return now - at > lasts || mm < .15f ? 0u : mm < .6f ? 1u : mm < 1.4f ? 2u : 3u;
        }
        unsigned step() const { return unsigned(std::llround(at / tick) % 32); }
    };
    static constexpr double tick = .2, lasts = 5.8; // the clock of the shader goes round in 32 ticks
    Sea last, before;
    float air = 0.f;  // m/s from ahead
    float gate = 0.f; // how far the gate in her windscreen stands open: then they come through it as well

    // What a blow throws over the bow within a third of a second is one sea.
    void strike(double now, float mm) {
        if (now - last.at > .33) {
            before = last;
            last = {std::floor(now / tick) * tick, 0.f};
        }
        last.mm += mm;
    }
    void clear() { *this = {}; }
    glm::vec4 over(glm::vec4 lamps, double now) const {
        const unsigned a = last.size(now), b = before.size(now);
        const unsigned wind = unsigned(std::clamp(air, 1.f, 31.f) + .5f); // never 0: this boat has running water
        const unsigned x = (a ? last.step() + 32u * a : 0u) + 128u * wind, w = b ? before.step() + 32u * b : 0u;
        // The heading keeps off the whole numbers, or the interpolation across a triangle takes it over one.
        lamps.x = std::clamp(lamps.x, .002f, .998f) + float(x);
        lamps.w += 2048.f * float(w + 128u * unsigned(std::lround(3.f * std::clamp(gate, 0.f, 1.f))));
        return lamps;
    }
    // The same two numbers for MaterialDesc::params, where a finish needs its InstanceDesc::custom for itself.
    glm::vec2 apart(double now) const {
        const auto both = over(glm::vec4(0), now);
        return {both.x, both.w};
    }
    // And both in one, for a finish with a single number to spare (seasOf in the shader).
    static float single(glm::vec2 apart) { return apart.x + 2.f * apart.y; }
};

// The finishes of a scene that read the water from their instances.
struct Finishes {
    std::vector<quench::render::MaterialId> ids;

    void add(quench::render::MaterialId id) { ids.push_back(id); }
    // part: a BoatModule.
    // live: WetGlass.h draws the water on her panes.
    void pour(quench::render::Scene& scene, const auto& part, const Coat& coat, const Seas* seas = nullptr,
              double now = 0., bool live = false) const {
        if (part.lod < 0) return;
        auto custom = seas ? seas->over(coat.custom(), now) : coat.custom();
        if (live) custom.z = -1.f - custom.z;
        for (const auto& cut : part.cuts[part.lod])
            if (std::find(ids.begin(), ids.end(), cut.surface) != ids.end())
                scene.setInstanceColor(cut.instance, glm::vec4(1), custom);
    }
};

} // namespace demo::boatwater
