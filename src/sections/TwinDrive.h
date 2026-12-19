#pragma once

#include "BoatBuilder.h"
#include "Cruiser.h"
#include "Demo.h"

#include <glm/ext/matrix_transform.hpp>

namespace demo {

// The express cruiser carries two transom drives. Each turns with both coaxial screws.
// The yacht has fixed inclined shafts and turns the rudders downstream of the screws.
struct TwinDrive : private BoatBuilder {
    using Scene = quench::render::Scene;
    using Id = quench::render::InstanceId;
    static constexpr V up{0, 1, 0}, across{1, 0, 0}, aft{0, 0, 1};
    static constexpr V bronze{0.51f, 0.31f, 0.115f}, nickel{0.53f, 0.58f, 0.62f}, enamel{0.075f, 0.097f, 0.12f};
    static constexpr float lock = 0.43f;
    static constexpr float rotorSpacing = 0.164f;
    static constexpr float shaftPitch = 0.135f;
    static constexpr V sternPivot{0.87f, 0, Cruiser::transom + 0.13f}, screw{0, -0.73f, 0.46f};
    static constexpr V yachtHub{1.98f, -2.03f, 15.46f}, rudder{1.98f, -1.96f, 16.76f};

    struct Unit {
        Id support{}, steering{}, rotor{}, second{};
    };
    std::array<Unit, 2> units{};
    bool yacht = false;
    bool visible = false;

    static void barrel(Mesh& mesh, V centre, float length, float radius, V tint) {
        patch(mesh, tint, 20, 8, [&](float u, float v) {
            const float r = radius * std::min(1.f, 7.8f * std::min(v, 1.f - v));
            return centre + V(r * std::cos(u * 2 * pi), r * std::sin(u * 2 * pi), (v - 0.5f) * length);
        });
    }

    // Profiles are measured along the shaft. The forward hub stops
    // just short of the counter-rotating one. Only the rear gets a cone.
    template <std::size_t N>
    static void turn(Mesh& dst, V origin, V color, const std::array<glm::vec2, N>& profile) {
        patch(dst, color, 12, N - 1, [&](float u, float v) {
            const float i = v * (N - 1);
            const int k = std::min(int(i), int(N) - 2);
            const auto p = glm::mix(profile[k], profile[k + 1], i - k);
            return origin + V(p.y * std::cos(2 * pi * u), p.y * std::sin(2 * pi * u), p.x);
        });
    }

    static Mesh duoRotor(float radius, int blades, float hand) {
        Mesh mesh;
        const bool rear = blades == 4;
        if (rear)
            turn<6>(mesh, V(0), nickel, {{{-0.082f, 0.032f}, {-0.080f, 0.060f}, {0.037f, 0.056f},
                                           {0.063f, 0.047f}, {0.084f, 0.027f}, {0.089f, 0.f}}});
        else
            turn<5>(mesh, V(0), nickel, {{{-0.077f, 0.036f}, {-0.073f, 0.077f}, {0.054f, 0.068f},
                                           {0.075f, 0.064f}, {0.078f, 0.036f}}});
        for (int j = 0; j < blades; ++j) {
            // Wrap a closed foil around the hub. Concentrate the outer
            // rings at the rounded tip and thin both edges into the cup.
            patch(mesh, nickel, 7, 8, [&](float u, float v) {
                const float t = std::sin(u * 0.5f * pi);
                const float span = std::cos(u * 0.5f * pi);
                const float chord = std::cos(2 * pi * v) * span * (0.32f + 0.48f * t);
                const float angle = 2 * pi * j / blades + hand * (0.51f * t * t + chord * (1.48f - 0.46f * t));
                const float r = glm::mix(0.224f, 1.f, t);
                const float skin = hand * 0.026f * std::sin(2 * pi * v) * span * (1.f - 0.66f * t);
                const float pitch = chord * (0.46f - 0.18f * t) + 0.13f * chord * chord + 0.072f * t * t;
                return radius * V(r * std::cos(angle), r * std::sin(angle), pitch + skin);
            });
        }
        return mesh;
    }

    static void sternDrive(Mesh& base, Mesh& fin) {
        constexpr V casing{0.115f, 0.148f, 0.171f}, gasket{0.014f, 0.021f, 0.028f};
        // The fixed transom shield and collar enclose the steering pivot.
        bevelBox(base, {0, 0, -0.114f}, {0.225f, 0.285f, 0.058f}, 0.047f, enamel);
        turn<5>(base, V(0), gasket, {{{-0.094f, 0.183f}, {-0.047f, 0.192f}, {-0.035f, 0.169f},
                                       {0.018f, 0.17f}, {0.064f, 0.13f}}});
        // Sections give height, fore-aft centre, half beam and half chord.
        const auto shell = [&](V color, const auto& rings) {
            const int n = int(rings.size()) - 1;
            patch(fin, color, 10, n, [&](float u, float v) {
                const float i = v * n, a = 2 * pi * u;
                const int k = std::min(int(i), n - 1);
                const auto p = glm::mix(rings[k], rings[k + 1], i - k);
                return V(p.z * std::sin(a) * (1.f - 0.23f * std::cos(a)), p.x, p.y + p.w * std::cos(a));
            });
        };
        using Ring = glm::vec4;
        shell(casing, std::array{Ring(0.226f, .156f, 0, 0), Ring(.22f, .156f, .127f, .139f),
                                 Ring(.184f, .16f, .155f, .183f), Ring(-.078f, .168f, .147f, .193f),
                                 Ring(-.186f, .181f, .122f, .168f), Ring(-.249f, .182f, .096f, .158f),
                                 Ring(-.443f, .191f, .078f, .166f), Ring(-.71f, .219f, .048f, .139f)});
        shell(gasket, std::array{Ring(.17f, .16f, .159f, .186f), Ring(.153f, .16f, .159f, .186f)});
        shell(enamel, std::array{Ring(-.415f, .30f, 0, 0), Ring(-.43f, .34f, .191f, .316f),
                                 Ring(-.448f, .34f, .19f, .314f), Ring(-.455f, .30f, 0, 0)});
        // Taper the skeg into the torpedo, with a swept leading edge.
        shell(enamel, std::array{Ring(-.77f, .222f, .04f, .139f), Ring(-1.014f, .28f, .016f, .074f),
                                 Ring(-1.04f, .3f, .009f, .039f), Ring(-1.04f, .3f, 0, 0)});
        turn<7>(fin, up * screw.y, casing, {{{-.012f, 0}, {.009f, .047f}, {.074f, .08f}, {.171f, .096f},
                                             {.318f, .092f}, {.372f, .084f}, {.38f, .078f}}});
        turn<4>(fin, up * screw.y, gasket, {{{.372f, .083f}, {.378f, .08f}, {.382f, .031f}, {.594f, .031f}}});
        for (float s : {-1.f, 1.f}) {
            const V pin(s * .157f, .007f, .132f);
            tube(fin, nickel, .043f, 1, [&](float u) { return pin + s * across * (.023f - .05f * u); }, up, 8);
            patch(fin, nickel, 8, 1, [&](float u, float v) {
                return pin + s * across * .023f + .043f * v * V(0, std::cos(2 * pi * u), std::sin(2 * pi * u));
            });
            for (float y : {-.535f, -.564f, -.593f})
                tube(fin, gasket, .008f, 1, [&](float u) { return V(s * .061f, y, .122f + .092f * u); }, up, 4);
        }
    }

    static Mesh propeller(float radius, int blades, float handed, V tint) {
        Mesh mesh;
        barrel(mesh, V(0), radius * 0.55f, radius * 0.245f, tint);
        barrel(mesh, aft * (radius * 0.27f), radius * 0.20f, radius * 0.15f, nickel);
        for (int j = 0; j < blades; j++) {
            // A swept blade with decreasing pitch and a rounded tip.
            patch(mesh, tint, 12, 8, [&](float u, float v) {
                const float chord = (v - 0.5f) * std::sqrt(1.f - u * u) * (0.86f + 0.38f * u);
                const float a = j * (2 * pi / blades) + handed * (0.78f * u * u + 1.48f * chord);
                const float r = 0.19f + 0.81f * u;
                return radius * V(r * std::cos(a), r * std::sin(a), chord * (0.48f - 0.17f * u) + 0.085f * u * u);
            });
        }
        return mesh;
    }

    quench::Result<void> build(Scene& scene, bool shafts) {
        yacht = shafts;
        Mesh base, fin;
        if (yacht) {
            // Shaft and A-bracket, in the inclined shaft frame.
            barrel(base, -aft * 2.52f, 5.15f, 0.059f, nickel);
            barrel(base, -aft * 4.55f, 1.96f, 0.17f, enamel);
            barrel(base, -aft * 0.71f, 0.55f, 0.14f, bronze);
            for (float side : {-1.f, 1.f})
                tube(
                    base, enamel, 0.073f, 1, [&](float t) { return V(side * 0.61f * t, t * 1.52f, -0.71f - 0.2f * t); },
                    across);
            tube(fin, bronze, 0.1f, 1, [](float t) { return up * (1.51f * t); }, across);
            patch(fin, enamel, 24, 6, [](float u, float v) {
                float a = 2 * pi * u;
                return V(0.094f * std::sin(a), 0.84f - 1.64f * v,
                         0.23f + 0.17f * v + (0.71f - 0.16f * v) * std::cos(a));
            });
        } else {
            sternDrive(base, fin);
        }
        const auto support = addMesh(scene, base), steering = addMesh(scene, fin);
        if (!support) return quench::Error{support.error()};
        if (!steering) return quench::Error{steering.error()};
        const auto paint =
            scene.addMaterial({.roughness = 0.36f, .metallic = 0.44f, .doubleSided = true, .name = "running gear"});
        const auto alloy =
            scene.addMaterial({.roughness = 0.30f, .metallic = 0.73f, .doubleSided = true, .name = "screw alloy"});
        const auto add = [&](auto mesh, auto material) {
            return scene.addInstance({.mesh = mesh, .material = material, .visible = false, .castsShadows = false});
        };
        for (int j = 0; j < 2; j++) {
            const float side = j ? 1.f : -1.f;
            const auto rotor =
                addMesh(scene, yacht ? propeller(0.77f, 5, side, bronze) : duoRotor(0.232f, 3, side));
            if (!rotor) return quench::Error{rotor.error()};
            units[j] = {add(*support, paint), add(*steering, paint), add(*rotor, alloy)};
            if (!yacht) {
                const auto second = addMesh(scene, duoRotor(0.21f, 4, -side));
                if (!second) return quench::Error{second.error()};
                units[j].second = add(*second, alloy);
            }
        }
        return {};
    }

    static glm::mat4 hub(const glm::mat4& hull, bool shafts, float side, float helm) {
        const V mirror(side, 1, 1);
        if (shafts) return glm::rotate(glm::translate(hull, yachtHub * mirror), shaftPitch, across);
        return glm::translate(glm::rotate(glm::translate(hull, sternPivot * mirror), lock * helm, up), screw);
    }

    void update(Scene& scene, const glm::mat4& hull, bool show, float helm, float phase) {
        if (show != visible) {
            for (auto unit : units)
                for (auto id : {unit.support, unit.steering, unit.rotor, unit.second})
                    if (id) scene.setVisible(id, show);
            visible = show;
        }
        if (!show) return;
        for (int j = 0; j < 2; j++) {
            const float side = j ? 1.f : -1.f;
            const V mirror(side, 1, 1);
            const auto& unit = units[j];
            const auto pose = hub(hull, yacht, side, helm);
            scene.setTransform(unit.support, yacht ? pose : glm::translate(hull, sternPivot * mirror));
            scene.setTransform(unit.steering, yacht
                                                  ? glm::rotate(glm::translate(hull, rudder * mirror), 0.56f * helm, up)
                                                  : glm::translate(pose, -screw));
            scene.setTransform(unit.rotor, glm::rotate(pose, side * phase, aft));
            if (unit.second)
                scene.setTransform(unit.second, glm::rotate(glm::translate(pose, rotorSpacing * aft), -side * phase, aft));
        }
    }
};
} // namespace demo
