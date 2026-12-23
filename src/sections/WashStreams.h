#pragma once

#include "PlumePass.h"

#include <quench/particles/Particles.h>

#include <numbers>
#include <utility>

namespace demo {

// The water that the drives of one vessel move. Each drive has its stream and what is left of the stream before a
// reversal. The water of a nozzle that has come out of the sea flies until it strikes the surface.
// A frame goes: begin(), one nozzle() or rotor() per running drive, finish().
class WashStreams {
public:
    using V3 = glm::vec3;
    static constexpr int kDrives = 3;

    struct Frame {
        WashPlume::Medium medium;
        V3 current{};       // of the water, m/s
        float dt = 0.f;     // 0 while the world stands still: the streams stay, the lens may move
        float amount = 1.f; // 0..1: fades all streams
    };
    struct Nozzle {
        V3 mouth{}, axis{0, 0, 1};
        float radius = .055f, speed = 0.f, strength = 0.f; // m/s against the nozzle
    };
    struct Rotor {
        V3 hub{}, axis{0, 0, 1};      // the way the slipstream leaves
        float size = 1.f;             // 1: about 0.36 m across
        float load = 0.f, rate = 0.f; // 0..1, rad/s
        float push = 0.f;             // m2/s2: DriveWash::push. 0: not known, its water goes by the load
        float hand = 1.f, vent = 0.f; // the way it turns, 0..1: air drawn from the surface
        float plane = 0.f;            // 0..1: it works behind the dry transom of a hull on the plane
        V3 gather{};                  // m: how far the hollow there carries its wash in as it closes
    };

    // The edge of a running bottom, off which the water shoots astern.
    struct Stern {
        V3 edge{}, side{}; // its middle, from there to one end
        V3 velocity{};     // over the ground
        float dry = 0.f;   // 0..1: how far the sea has left it
    };

    quench::Result<void> create(quench::gpu::Device& device, quench::render::Scene& scene, quench::JobSystem& jobs,
                                quench::render::SurfaceId surface) {
        auto pixels = WashPlume::noise(jobs);
        if (auto r = m_pass.create(device, pixels); !r) return r;
        const auto tubeMesh = WashPlume::proxy(), patchMesh = WashPlume::patch();
        const auto tube = scene.addMesh(tubeMesh.desc("aerated stream"));
        const auto ribbon = scene.addMesh(patchMesh.desc("aerated stream motion"));
        const auto grain = scene.addTexture({.width = WashPlume::kStrip,
                                             .height = WashPlume::kNoise,
                                             .pixels = std::move(pixels),
                                             .srgb = false,
                                             .mipmaps = false,
                                             .name = "plume noise"});
        if (!tube) return quench::Error{tube.error()};
        if (!ribbon) return quench::Error{ribbon.error()};
        if (!grain) return quench::Error{grain.error()};
        for (auto& d : m_drives)
            for (auto* p : {&d.now, &d.before}) p->create(scene, *tube, *ribbon, surface, *grain);
        return {};
    }

    // Forget everything: another vessel, a jump.
    void clear(quench::render::Scene& scene) {
        for (auto& d : m_drives) {
            for (auto* p : {&d.now, &d.before}) {
                p->hide(scene);
                p->clear();
            }
            d.known = d.steady = d.fed = false;
            d.carry = V3(0);
        }
        m_live = {};
        m_seen = 0;
        m_sterns = {};
    }

    // Holds until the next call.
    void stern(int index, const Stern& s) {
        if (index >= 0 && index < kSterns) m_sterns[std::size_t(index)] = s;
    }

    void begin(const Frame& frame) {
        m_frame = frame;
        for (auto& d : m_drives) d.fed = false;
    }

    // A pump's jet. `level`: the height of the water over a point, in the hollow behind a planing hull too.
    template <class Level>
    void nozzle(int index, const Nozzle& n, Level&& level) {
        auto& d = m_drives[std::size_t(index)];
        d.fed = true;
        if (m_frame.dt <= 0.f) return;
        const V3 carry = moved(d, n.mouth);
        turn(d, n.axis);
        WashPlume::Outlet o{
            .mouth = n.mouth, .velocity = n.axis * n.speed + carry, .radius = n.radius, .strength = n.strength};
        o.sea = level(n.mouth);
        const float gap = n.mouth.y - o.sea;
        if (gap > 0.f) {
            // Where the water strikes the surface. The nozzle has moved on by then.
            const auto over = [&](float t) {
                const V3 at = n.mouth + n.axis * (n.speed * t);
                o.sea = level(at);
                return n.mouth.y + (o.velocity.y - .5f * kFall * t) * t - o.sea;
            };
            float flies = 0.f, struck = kFlight;
            for (int k = 1; k <= 12; ++k) {
                const float t = kFlight * float(k * k) / 144.f;
                if (over(t) <= 0.f) {
                    struck = t;
                    break;
                }
                flies = t;
            }
            for (int k = 0; k < 5; ++k) {
                const float t = .5f * (flies + struck);
                (over(t) > 0.f ? flies : struck) = t;
            }
            o.flight = struck;
            over(struck);
        }
        const float far = n.speed * o.flight;
        o.landed = n.radius + kTear * far / (1.f + far / (kTorn * n.radius));
        d.now.follow(o, m_frame.current, m_frame.dt);
        d.shape = {.opening = .165f, .flat = 2.3f, .tear = kTear, .fine = 1.5f};
    }

    template <class Level>
    void rotor(int index, const Rotor& r, Level&& level) {
        auto& d = m_drives[std::size_t(index)];
        d.fed = true;
        if (m_frame.dt <= 0.f) return;
        const V3 carry = moved(d, r.hub);
        turn(d, r.axis);
        // The faster the boat, the less the slipstream has on the water around it.
        const float advance = std::max(0.f, -glm::dot(carry - m_frame.current, r.axis));
        const float speed = r.push > 0.f ? std::min(std::sqrt(advance * advance + r.push) - advance, 9.f)
                                         : (2.2f + 6.3f * r.load) * (1.f - .5f * glm::smoothstep(1.f, 16.f, advance));
        // Few bubbles at low revs. Blades near the surface draw air down.
        // What a slow boat's screw throws astern comes to rest close behind her. It is seen longer and thinner, and
        // goes over into the band that the sea keeps there (WakePropellers::foam).
        const float slow = r.push > 0.f ? 1.f - glm::smoothstep(3.5f, 7.f, advance) : 0.f;
        const float air = std::pow(r.load, 1.4f) * glm::mix(.72f, 1.f, r.vent) * (1.f - .3f * slow);
        d.now.follow({.mouth = r.hub + r.axis * (.07f * r.size),
                      .velocity = r.axis * speed + m_frame.current,
                      .radius = .175f * r.size,
                      .strength = air,
                      .sea = level(r.hub),
                      .gather = r.gather * r.plane},
                     m_frame.current, m_frame.dt);
        // Faster than this a spiral is a blur: let it crawl along the stream instead.
        d.spin = std::remainder(d.spin + r.hand * std::min(std::abs(r.rate), 11.f) * m_frame.dt,
                                2.f * std::numbers::pi_v<float>);
        const float root = std::sqrt(r.size);
        d.shape = {.opening = .17f,
                   .limit = 9.f * root,
                   .life = glm::mix(std::min(1.8f * root, 2.5f), 2.5f, slow),
                   .reach = 15.f * root,
                   .settle = 4.2f * root,
                   .swirl = .5f * r.hand,
                   .tips = glm::smoothstep(.3f, .8f, r.load) * (1.f - .5f * r.vent),
                   .phase = d.spin,
                   .stands = glm::mix(.62f, 1.f, slow),
                   .band = r.plane,
                   .breadth = .43f * r.size,
                   .spread = .5f * root};
    }

    // Draws the streams. Those of drives that stand still live on until their water is quiet.
    template <class Level>
    void finish(quench::render::Scene& scene, Level&& level) {
        m_live = {};
        m_seen = 0;
        for (std::size_t i = 0; i < m_drives.size(); ++i) {
            auto& d = m_drives[i];
            const auto& f = m_frame;
            if (f.dt > 0.f) {
                if (!d.fed) d.now.starve(d.mouth, f.current, f.dt);
                d.before.starve(d.mouth, f.current, f.dt);
            }
            d.now.draw(scene, d.shape, f.medium, f.amount, level);
            d.before.draw(scene, d.old, f.medium, f.amount, level);
            for (const auto* p : {&d.now, &d.before}) {
                m_seen += p->live();
                if (f.medium.above() < 0.f) m_live[i] += p->live();
            }
        }
    }

    // Samples of a drive's stream that carry air, seen from the water. All that are seen at all.
    int live(int drive) const { return m_live[std::size_t(drive)]; }
    int seen() const { return m_seen; }

    // Inside a render pass: the streams for a lens in the air.
    void draw(quench::gpu::Device& device, quench::render::PassContext& context) {
        std::array<const WashPlume*, 2 * kDrives> all;
        std::size_t n = 0;
        for (const auto& d : m_drives)
            for (const auto* p : {&d.now, &d.before}) all[n++] = p;
        m_pass.draw(device, context, all, m_frame.medium);
    }

    // Single bubbles, sharp points of light that rise slowly.
    static quench::particles::ParticleDesc bubbleDesc() {
        using namespace quench::particles;
        return {.maxParticles = 1024,
                .seed = 1731,
                .rate = 0,
                .lifetime = {.5f, 1.5f},
                .speed = {.02f, .22f},
                .spread = 3.14f,
                .size = {.0022f, .0095f},
                .gravity = {0, .42f, 0},
                .drag = 2.2f,
                .noise = .16f,
                .noiseScale = .35f,
                .noiseRate = 1.1f,
                .color = {.50f, .98f, 1.f},
                .opacity = .85f,
                .sizeOverLife = {{0, .8f}, {.3f, 1.f}, {1, .7f}},
                .colorOverLife = {{0.f, glm::vec4(1.f, 1.f, 1.f, 0.f)},
                                  {.06f, glm::vec4(1.f)},
                                  {.6f, glm::vec4(1.f)},
                                  {1.f, glm::vec4(1.f, 1.f, 1.f, 0.f)}},
                .brightnessVariation = .6f,
                .twinkle = .7f,
                .twinkleRate = 5.f,
                .blend = Blend::Alpha,
                .sprite = Sprite::Glow,
                .softness = .01f,
                .nearFade = .12f,
                .minPixels = 1.6f,
                .lit = true};
    }
    // Drops of all sizes, drawn along their flight.
    static quench::particles::ParticleDesc dropDesc(float scale) {
        using namespace quench::particles;
        return {.maxParticles = 1024,
                .seed = 871,
                .rate = 0,
                .lifetime = {.16f, .42f},
                .speed = {.05f, .75f},
                .spread = 3.14f,
                .size = {.0025f * scale, .017f * scale},
                .gravity = {0, -9.81f, 0},
                .drag = .7f,
                .color = {.88f, .95f, .97f},
                .opacity = .8f,
                .sizeOverLife = {{0, 1.f}, {.6f, .85f}, {1, .5f}},
                .colorOverLife = {{0.f, glm::vec4(1.f)}, {.7f, glm::vec4(1.f)}, {1.f, glm::vec4(1.f, 1.f, 1.f, 0.f)}},
                .brightnessVariation = .4f,
                .blend = Blend::Alpha,
                .sprite = Sprite::Soft,
                .facing = Facing::Velocity,
                .stretch = .008f,
                .softness = .02f,
                .minPixels = 1.4f,
                .lit = true};
    }

    // Bubbles that stray from the streams near a lens in the water.
    template <class Random, class Level>
    void bubbles(quench::render::Scene& scene, quench::render::ParticleSystemId system, Random& random, float density,
                 Level&& level) {
        const auto& f = m_frame;
        if (f.dt <= 0.f) return;
        for (auto& d : m_drives) {
            const auto& p = d.now;
            if (!p.live()) continue;
            m_carry += 1700.f * density * f.amount * f.dt;
            for (; m_carry >= 1.f; m_carry -= kBatch) {
                const float u = random.uniform(0.f, 1.f), age = p.begins() + .7f * d.shape.life * u * u;
                const auto w = p.water(age);
                // Only what the lens can make out.
                const V3 lies = p.afloat(w, level);
                if (random.uniform(0.f, 1.f) > w.strength || glm::distance(lies, f.medium.eye) > 5.f) continue;
                const float width = p.radius(glm::distance(lies, p.mouth()));
                std::array<V3, kBatch> at;
                for (V3& b : at) b = lies + ball(random) * (1.35f * width);
                scene.emitParticles(system, at, glm::mix(f.current, w.velocity, .8f));
            }
        }
    }

    // Drops for a lens in the air: what tears off a jet, and what flies where a stream breaks the surface.
    template <class Random, class Level>
    void drops(quench::render::Scene& scene, quench::render::ParticleSystemId system, Random& random, float density,
               Level&& level) {
        const auto& f = m_frame;
        if (f.dt <= 0.f) return;
        const float rate = density * f.amount * f.dt;
        // The sheet that leaves the bottom is smooth. Threads of drops lie on it along the flow, most of them near the
        // chines.
        for (const auto& s : m_sterns) {
            const float speed = glm::length(s.velocity), wide = glm::length(s.side);
            if (s.dry <= 0.f || speed < 1.f || wide <= 0.f) continue;
            const V3 ahead = s.velocity / speed;
            for (m_carry += 760.f * wide * s.dry * rate; m_carry >= 1.f; m_carry -= kBatch) {
                const float u = random.uniform(-1.f, 1.f), aft = random.uniform(0.f, 1.6f);
                const float thread = random.uniform(.05f, .26f);
                std::array<V3, kBatch> at;
                for (V3& b : at) {
                    // Closer together at its head.
                    const float on = random.uniform(0.f, 1.f);
                    b = s.edge + s.side * (std::copysign(std::sqrt(std::abs(u)), u)) -
                        ahead * (aft + thread * on * on) + ball(random) * (.004f + .012f * on);
                    b.y = level(b) + .012f;
                }
                scene.emitParticles(system, at,
                                    f.current + s.velocity * random.uniform(.02f, .22f) +
                                        s.side * (.5f * u / wide) + V3(0, random.uniform(.1f, .9f), 0));
            }
        }
        for (auto& d : m_drives) {
            if (!d.fed) continue;
            const float r0 = d.now.radius(0.f), fall = d.now.flight();
            if (d.now.live() && fall > 0.f) {
                const auto lip = d.now.water(0.f);
                for (m_carry += 900.f * rate * lip.strength; m_carry >= 1.f; m_carry -= kBatch) {
                    const float age = fall * std::sqrt(random.uniform(0.f, 1.f));
                    const auto w = d.now.water(.98f * age);
                    if (w.strength <= 0.f) continue;
                    const float width = d.now.radius(glm::distance(w.at, lip.at));
                    std::array<V3, kBatch> at;
                    for (V3& b : at) {
                        b = w.at + ball(random) * (1.4f * width);
                        b.y = std::max(b.y, level(b) + .01f);
                    }
                    scene.emitParticles(system, at, .94f * w.velocity + ball(random) * .6f);
                }
            }
            if (!d.now.live()) continue;
            for (m_carry += 1500.f * rate; m_carry >= 1.f; m_carry -= kBatch) {
                // A deep screw's stream comes up some way behind it, with less force.
                const float u = random.uniform(0.f, 1.f), later = u * u;
                const auto w = d.now.water(fall + .02f + .98f * later);
                const V3 lies = d.now.shown(w, level);
                const float x = glm::distance(lies, d.now.mouth()), width = d.now.radius(x);
                const float sea = level(lies), bare = (lies.y + 1.1f * width - sea) / width;
                if (random.uniform(0.f, 1.f) > w.strength * glm::smoothstep(0.f, 1.2f, bare)) continue;
                std::array<V3, kBatch> at;
                const V3 out = ball(random);
                for (V3& b : at) {
                    const V3 off = ball(random);
                    b = lies + V3(off.x, 0, off.z) * (.9f * width) + V3(out.x, 0, out.z) * (.5f * width);
                    b.y = sea + .02f;
                }
                const float throwing = std::sqrt(r0 / .06f) * random.uniform(.5f, 1.7f) * (1.f - .5f * later);
                scene.emitParticles(system, at,
                                    glm::mix(f.current, w.velocity, .35f) +
                                        V3(.9f * out.x, .6f + std::abs(out.y), .9f * out.z) * throwing);
            }
        }
    }

private:
    static constexpr float kFall = 9.81f, kFlight = .6f; // m/s2, s: the longest flight
    // Water that leaves a pump under pressure comes apart as soon as it is free: a white body of strands and drops,
    // several times as wide as the bore. The tangent at which it opens, and the bores after which it does so half as
    // much.
    static constexpr float kTear = .24f, kTorn = 85.f;
    static constexpr int kBatch = 6, kSterns = 3;
    struct Drive {
        WashPlume now, before;
        V3 mouth{}, axis{}, carry{};
        WashPlume::Shape shape, old;
        float spin = 0.f;
        bool known = false, steady = false, fed = false;
    };

    // The drive's own speed over the ground.
    V3 moved(Drive& d, V3 mouth) {
        const V3 speed = d.known ? (mouth - d.mouth) / m_frame.dt : V3(0);
        d.carry = d.known && d.steady ? glm::mix(speed, d.carry, std::exp(-m_frame.dt / .03f)) : speed;
        d.steady = d.known;
        d.known = true;
        d.mouth = mouth;
        return d.carry;
    }
    // Water that left the other way goes on without the drive.
    void turn(Drive& d, V3 axis) {
        if (d.now.flowing() && glm::dot(axis, d.axis) < -.2f) {
            std::swap(d.now, d.before);
            d.old = d.shape;
            d.now.clear();
        }
        d.axis = axis;
    }
    template <class Random>
    static V3 ball(Random& random) {
        const float a = random.uniform(0.f, 2.f * std::numbers::pi_v<float>), y = random.uniform(-1.f, 1.f);
        const float r = std::sqrt(1.f - y * y), k = std::cbrt(random.uniform(.2f, 1.f));
        return k * V3(r * std::cos(a), y, r * std::sin(a));
    }

    std::array<Drive, kDrives> m_drives;
    std::array<Stern, kSterns> m_sterns{};
    PlumePass m_pass;
    Frame m_frame;
    std::array<int, kDrives> m_live{};
    int m_seen = 0;
    float m_carry = 0.f;
};

} // namespace demo
