#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <span>

namespace demo {

// How the crank speeds of one boat's engines move about the speed that the
// throttle and the load ask for. The gauges and the sound share the result.
// It does not feed back into the thrust.
//
// - A governor never holds one exact speed. A test engine at 700 rpm wanders by
//   about 5 rpm over a few seconds (Sharma et al., University of Melbourne),
//   and generator sets under a steady load are specified at 0.25%.
// - Engines on one boat idle independently. Under way the controls hold them
//   together (Volvo Penta EVC, Yamaha digital controls), from about 800 rpm and
//   with the levers close to each other.
// - In a head sea the shafts of a 20 m planing yacht swing with the pitch by a
//   few tenths of a percent (Pigazzini et al., 2020). A propeller that leaves
//   the water loses its load, and the engine races up to its limiter.
//
// The sizes of the swing and the race on these boats are estimates.
struct EngineRevs {
    static constexpr std::size_t most = 3;
    struct Engine {
        float nominal = 0.f; // rpm
        float idle = 700.f, rated = 3000.f;
        float load = 0.f;      // 0..1
        float immersion = 1.f; // 0..1, the wetted part of the propeller or the pump's intake
    };

    unsigned seed = 1;
    std::array<float, most> crank{};  // rpm
    std::array<float, most> figure{}; // what a digital gauge shows, in steps of 10 rpm

    std::size_t count() const { return m_count; }
    // Over the nominal speed, for whatever turns with the engine.
    float ratio(std::size_t i) const { return m_nominal[i] > 0.f ? crank[i] / m_nominal[i] : 1.f; }

    // The trim is the bow's rise in radians.
    void update(std::span<const Engine> engines, float trim, float dt) {
        const auto count = std::min(engines.size(), most);
        const bool fresh = count != m_count;
        if (fresh) {
            m_count = count;
            m_trim = trim;
            m_refresh = 0.f;
            crank = figure = m_nominal = m_race = {};
            for (std::size_t i = 0; i < count; ++i) m_wet[i] = engines[i].immersion;
        }
        if (count == 0) return;
        m_time += dt;
        m_trim += (trim - m_trim) * ease(dt, 4.f);
        m_refresh -= dt;
        const bool refresh = m_refresh <= 0.f;
        if (refresh) m_refresh = std::max(0.f, m_refresh + .25f);

        float low = engines[0].nominal, high = low;
        for (const auto& e : engines.first(count)) {
            low = std::min(low, e.nominal);
            high = std::max(high, e.nominal);
        }
        float sync = 0.f;
        if (count > 1 && high > 0.f)
            sync = glm::smoothstep(800.f, 1200.f, low) * (1.f - glm::smoothstep(.1f, .2f, (high - low) / high));
        const float shared = wander(seed * 16u + 15u, m_time);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = engines[i];
            const float underWay = glm::smoothstep(e.idle, 2.f * e.idle, e.nominal);
            const float own = wander(seed * 16u + unsigned(i), m_time);
            const float error = glm::mix(.01f, .003f, underWay) * glm::mix(own, shared, sync) + .0008f * sync * own;
            const float swing = underWay * glm::clamp(.055f * (trim - m_trim), -.006f, .006f);
            // A propeller that always runs half out of the water is what the
            // rated speed was set for. Only a loss against its usual depth counts.
            m_wet[i] += (e.immersion - m_wet[i]) * ease(dt, 3.f);
            const float loss = std::max(0.f, m_wet[i] - e.immersion);
            const float race = loss * glm::mix(.015f, .16f, glm::clamp(e.load, 0.f, 1.f));
            m_race[i] += (race - m_race[i]) * ease(dt, race > m_race[i] ? .18f : .12f);
            const float limit = std::max(e.nominal, 1.035f * e.rated);
            m_nominal[i] = e.nominal;
            crank[i] = std::min(e.nominal * (1.f + m_race[i]), limit) * (1.f + error + swing);
            // A little more than half a step, or a figure would flip back and forth on an edge.
            if ((refresh || fresh) && std::abs(crank[i] - figure[i]) > 5.5f)
                figure[i] = 10.f * std::round(.1f * crank[i]);
        }
    }

    // Smooth noise in -1..1. A pure function of the time, so it does not depend on the frame rate.
    static float wander(unsigned stream, double time) {
        return .65f * lattice(stream * 2u, time / 2.3) + .35f * lattice(stream * 2u + 1u, time / .7);
    }

private:
    static float ease(float dt, float seconds) { return -std::expm1(-dt / seconds); }
    static float chance(unsigned stream, unsigned cell) {
        unsigned n = stream * 0x9e3779b9u + cell;
        n = (n ^ 61u) ^ (n >> 16);
        n *= 9u;
        n ^= n >> 4;
        n *= 0x27d4eb2du;
        n ^= n >> 15;
        return float(n & 0xffffu) / 32767.5f - 1.f;
    }
    static float lattice(unsigned stream, double at) {
        const double cell = std::floor(at);
        const auto n = unsigned(cell);
        const float t = float(at - cell);
        return glm::mix(chance(stream, n), chance(stream, n + 1u), t * t * (3.f - 2.f * t));
    }

    double m_time = 0;
    float m_trim = 0.f, m_refresh = 0.f;
    std::size_t m_count = 0;
    std::array<float, most> m_nominal{}, m_wet{}, m_race{};
};

} // namespace demo
