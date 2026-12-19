#pragma once

#include <quench/physics/BoatDynamics.h>
#include <quench/render/SceneAssets.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace demo {

// Each member is a separate Saltwind mesh in the coordinate system of its
// boat. Positions below are relative to the design waterline at midships.
struct FleetBoat {
    enum Type { None, Jet, Sloop, Tiki, Spark, Pilot, Angler };
    using Dynamics = quench::BoatDynamics;
    using Assets = quench::render::SceneAssets;
    using Id = quench::render::ModelInstanceId;
    using V = glm::vec3;
    using M = glm::mat4;
    enum Part {
        Body,
        Main,
        Jib,
        Boom,
        Rudder,
        SecondRudder,
        TillerLink,
        Propeller,
        Nozzle,
        Bucket,
        Wheel,
        Brake,
        Throttle,
        LCD,
        Rod,
        Count
    };

    struct Rider {
        quench::render::SurfaceId surface;
        float throttle, speed;
        bool capsized;
    };
    struct Display {
        quench::render::MaterialId material{};
        int kmh = 0, rpm = 0, gear = 0;
        bool operator==(const Display&) const = default;
    };

    Type type = None;
    Dynamics dynamics;
    Dynamics::Control control;
    Dynamics::Loads loads;
    V half{}, origin{};
    std::array<std::array<Id, Count>, 4> models{};
    int lod = -1;
    std::array<bool, 2> mirrored{};
    float spin = 0.f;
    Display display{};

    bool harbourHull() const { return type == Pilot || type == Angler; }
    bool rigged() const { return type == Sloop || type == Tiki; }
    explicit operator bool() const { return type != None; }

    void load(Assets& assets, Type choice) {
        type = choice;
        auto& b = dynamics;
        auto member = [&](Part part, const char* name) {
            for (int level = 0; level < 4; ++level) {
                auto path = std::format("vessels/{}-lod{}.qmodel", name, level);
                models[level][part] = assets.addModel(assets.loadModel(path, 1.f), M(1), false);
            }
        };
        // Add skipper, fuel and stores to the light displacement. Positions
        // in dynamics are relative to the body COM, 10 cm above the waterline.
        // The two resident harbour meshes (including their glass and
        // lighting) stay owned by the anchorage. Use the existing shaft,
        // rudder and outboard centres, with estimated loaded displacements.
        if (harbourHull()) {
            lod = 0;
            if (type == Pilot) {
                half = {1.49f, .84f, 4.4f};
                b.mass = 7600.f;
                b.hulls.push_back({{0, -.1f, 0}, 8.6f, 2.95f, .73f, .112f});
                b.foils.push_back({{0, -1.13f, 4.32f}, .22f, .51f});
                b.drives.push_back(
                    {.outlet = {0, -1.157f, 3.83f}, .thrust = 16500, .freeSpeed = 12.f, .diameter = .576f});
            } else {
                half = {1.31f, .59f, 4.15f};
                b.mass = 3840.f;
                b.hulls.push_back({{0, -.1f, 0}, 7.94f, 2.57f, .43f, .026f, 10.2f});
                for (float x : {-.625f, 0.f, .625f})
                    b.drives.push_back({.outlet = {x, -.391f, 4.784f},
                                        .thrust = 7100,
                                        .freeSpeed = 26.f,
                                        .helm = .38f,
                                        .diameter = .36f});
            }
            return;
        }
        if (type == Jet) {
            member(Body, "jet-190-hull");
            member(Nozzle, "jet-190-nozzle");
            member(Bucket, "jet-190-bucket");
            member(Wheel, "jet-190-wheel");
            half = {1.16f, .44f, 2.77f};
            origin = {0, .34f, 0};
            b.mass = 1410; // 1.376 cubic metres displaced at the modeled waterline
            b.hulls.push_back({{0, -.1f, 0}, 5.35f, 2.18f, .34f, .0082f, 9.f});
            b.drives.push_back({.type = Dynamics::Propulsion::Waterjet,
                                .outlet = {0, -.29f, 2.57f},
                                .intake = {0, -.37f, 1.58f},
                                .helm = .39f,
                                .diameter = .155f,
                                .jetSpeed = 21.f});
        } else if (type == Spark) {
            member(Body, "spark-hull");
            member(Wheel, "spark-bars");
            member(Brake, "spark-brake");
            member(Throttle, "spark-throttle");
            member(LCD, "spark-lcd");
            member(Rod, "spark-rod");
            member(Nozzle, "spark-nozzle");
            member(Bucket, "spark-bucket");
            half = {.54f, .34f, 1.30f};
            origin = {0, .24f, 0};
            b.mass = 306.f; // dry with bucket, 30 L and one rider
            b.hulls.push_back({{0, -.1f, 0}, 2.56f, 1.08f, .24f, .00305f, 6.f});
            b.drives.push_back({.type = Dynamics::Propulsion::Waterjet,
                                .outlet = {0, -.236f, 1.352f},
                                .intake = {0, -.332f, .86f},
                                .helm = .38f,
                                .diameter = .113f,
                                .jetSpeed = 20.55f});
        } else if (type == Sloop) {
            member(Body, "sloop-22");
            member(Main, "sloop-22-main");
            member(Jib, "sloop-22-jib");
            member(Boom, "sloop-22-boom");
            member(Rudder, "sloop-22-rudder");
            member(Propeller, "sloop-22-prop");
            half = {1.13f, .61f, 3.2f};
            origin = {0, 1.52f, -.3221f};
            b.mass = 1190;
            b.hulls.push_back({{0, -.1f, 0}, 5.89f, 2.05f, .51f, .032f});
            b.foils = {{{0, -1.03f, 0}, .86f}, {{0, -.52f, 3.35f}, .24f, .55f}};
            b.sails = {{{0, 3.45f, .48f}, 10.38f, 1.4f, .29f, .914f}, {{0, 3.1f, -1.37f}, 8.66f, 1.1f, .24f, .96f}};
            b.drives.push_back(
                {.outlet = {-.527f, -.377f, 3.789f}, .thrust = 840, .freeSpeed = 4.5f, .helm = .32f, .diameter = .22f});
        } else {
            member(Body, "tiki-26");
            member(Main, "tiki-main");
            member(Propeller, "tiki-prop");
            member(Jib, "tiki-jib");
            member(Rudder, "tiki-rudder-port");
            member(SecondRudder, "tiki-rudder-starboard");
            member(TillerLink, "tiki-link");
            half = {2.30f, .50f, 3.90f};
            origin = {0, .40f, 0};
            b.mass = 1070;
            for (float x : {-1.7f, 1.7f}) {
                b.hulls.push_back({{x, -.1f, 0}, 6.84f, 1.2f, .4f, .011f});
                b.foils.push_back({{x, -.34f, .02f}, .45f});
                b.foils.push_back({{x, -.36f, 3.52f}, .145f, .5f});
            }
            b.sails = {{{0, 4.24f, .81f}, 17.09f, 1.39f, .29f, 1.185f}, {{0, 3.45f, -1.54f}, 9.37f, 1.04f, .24f, .91f}};
            b.drives.push_back(
                {.outlet = {0, -.225f, 2.87f}, .thrust = 850, .freeSpeed = 5.f, .helm = .35f, .diameter = .22f});
        }
    }

    float steer(float input, float speed, float yawRate) const {
        if (type == Angler) return input * glm::mix(1.f, .21f, glm::smoothstep(3.f, 17.f, std::abs(speed)));
        if (type != Spark) return input;
        // A rider eases the bars as the jet accelerates. Feed back turn
        // rate to avoid a snap spin when the intake re-enters the water.
        // This only aims the nozzle. There is no steering force at idle.
        const float run = glm::smoothstep(0.f, 18.f, std::abs(speed));
        const float lock = glm::mix(.58f, .113f, run);
        const float desired = input * glm::mix(1.7f, .46f, run);
        return std::clamp(input * lock + .22f * (desired + yawRate), -1.f, 1.f);
    }

    void unload(Assets& assets) {
        for (auto& level : models)
            for (auto id : level)
                if (id) assets.removeModel(id);
        *this = {};
    }

    void updateDisplay(Assets& assets, Rider rider, const Dynamics::Drive& drive) {
        // The LCD owns one material. A new LOD or a successful hot reload
        // supplies a new handle even when the readings haven't changed.
        const auto& model = assets.model(models[lod][LCD]);
        if (!rider.surface || !model.ready() || model->parts().empty() || model->textures().empty() ||
            !model->textures()[0])
            return;
        Display next{model->parts()[0].material};
        if (!rider.capsized) {
            next.kmh = std::min(99, int(std::round(std::abs(rider.speed) * 3.6f)));
            next.rpm = int(std::round(1300.f + 6600.f * std::abs(drive.rpm)));
            // Neutral while the bucket crosses the jet, and on release
            // even if the hull is coasting in the previous direction.
            if (rider.throttle > .03f && drive.bucket < .35f) next.gear = 1;
            if (rider.throttle < -.03f && drive.bucket > .66f) next.gear = -1;
        }
        if (next == display) return;
        display = next;
        assets.scene().setMaterial(display.material,
                                   {.surface = rider.surface,
                                    .roughness = .36f,
                                    .doubleSided = true,
                                    .textures = {model->textures()[0]->texture()},
                                    .params = {glm::vec4(0), glm::vec4(-10, display.kmh, display.rpm, display.gear)},
                                    .name = "Skipper LCD",
                                    .wetness = 0.f,
                                    .snow = 0.f});
    }

    void place(Assets& assets, M hull, float distance, float dt, bool cut, Rider rider) {
        if (harbourHull()) return;
        // Keep the entire previous level visible until every member of
        // the next level has arrived. Use a dead band on return.
        constexpr float range[] = {24, 65, 155};
        int next = std::max(0, lod);
        while (next < 3 && distance > range[next]) ++next;
        while (next > 0 && distance < range[next - 1] * .88f) --next;
        auto complete = [&](int level) {
            for (auto id : models[level])
                if (id && !assets.model(id).ready()) return false;
            return true;
        };
        if (!complete(next)) {
            const int wanted = next;
            next = lod;
            // Initial streaming may finish a different authored level first.
            if (next < 0)
                for (int i = 0; i < 4; ++i)
                    if (complete(i) && (next < 0 || std::abs(i - wanted) < std::abs(next - wanted))) next = i;
        }
        if (next < 0) return;
        if (lod != next) {
            if (lod >= 0)
                for (auto id : models[lod])
                    if (id) assets.setVisible(id, false);
            lod = next;
            cut = true;
        }
        auto draw = [&](Part part, M transform, bool visible = true) {
            auto id = models[lod][part];
            assets.setTransform(id, glm::translate(transform, -origin), cut);
            assets.setVisible(id, visible);
        };
        const V up{0, 1, 0};
        auto rotate = [](M base, V pivot, V axis, float angle) {
            return glm::translate(glm::rotate(glm::translate(base, pivot), angle, glm::normalize(axis)), -pivot);
        };
        draw(Body, hull);
        const auto& drive = dynamics.drives[0];
        const float helm = control.helm;
        if (type == Spark) {
            M jet = rotate(hull, {0, -.136f, 1.244f}, up, helm * drive.helm);
            draw(Nozzle, jet);
            draw(Bucket, rotate(jet, {0, -.105f, 1.289f}, {1, 0, 0}, drive.bucket * 1.1f));
            const V column{0, .956305f, .292372f};
            const float turn = -helm * .54f;
            const M bars = rotate(hull, {0, .684f, -.313f}, column, turn);
            draw(Wheel, bars);
            // The eye follows the 62 mm arm. Aim the other end through
            // the fixed ferrule as the pushrod slides in its guide.
            const V eye{0, .6055393f, -.4018205f};
            const float stroke = -.062f * std::sin(turn);
            const float sag = .062f * (1.f - std::cos(turn));
            const V offset{stroke, -sag * column.z, sag * column.y};
            draw(Rod, rotate(glm::translate(hull, offset), eye, column, std::atan2(sag, .125f - stroke)));
            const float command = rider.capsized ? 0.f : rider.throttle;
            // Saltwind's trigger pivots are in hull space, prior to bar rotation.
            auto trigger = [&](float side, float travel) {
                return rotate(bars, {side * .198687265f, .743404631f, -.277662425f},
                              {-side * .022685135f, .999735452f, -.003796194f},
                              travel * std::clamp(side * command, 0.f, 1.f));
            };
            draw(Throttle, trigger(1.f, -.30f));
            draw(Brake, trigger(-1.f, .33f));
            updateDisplay(assets, rider, drive);
            draw(LCD, hull);
            return;
        }
        if (type == Jet) {
            M jet = rotate(hull, {0, -.19f, 2.38f}, up, helm * drive.helm);
            draw(Nozzle, jet);
            draw(Bucket, rotate(jet, {0, -.15f, 2.49f}, {1, 0, 0}, drive.bucket * 1.1f));
            draw(Wheel, rotate(hull, {.602f, .876f, -.193f}, {0, .382683f, .92388f}, -helm * 2.f));
            return;
        }
        bool cat = type == Tiki;
        V mast = cat ? V(0, 1.697f, -.375f) : V(0, 1.91f, -.434f);
        V tack = cat ? V(0, 1.04f, -3.48f) : V(0, .976f, -3.09f);
        V stay = cat ? V(0, 7.11f, 2.928f) : V(0, 7.349f, 2.52f);
        M boom = rotate(hull, mast, up, -dynamics.sails[0].sheet);
        // The published cloth has its belly towards +X. Flip the
        // camber on the opposite tack, keeping the luff on its stay.
        auto belly = [&](M base, int sail) {
            float sheet = dynamics.sails[sail].sheet;
            if (std::abs(sheet) > .015f && (sheet > 0) != mirrored[sail]) {
                mirrored[sail] = sheet > 0;
                cut = true;
            }
            return mirrored[sail] ? glm::scale(base, V(-1, 1, 1)) : base;
        };
        draw(Main, belly(boom, 0), control.canvas > 0.f);
        draw(Jib, belly(rotate(hull, tack, stay, -dynamics.sails[1].sheet), 1), control.canvas > 0.f);
        spin = std::remainder(spin + drive.rpm * 185.f * dt, glm::two_pi<float>());
        if (cat) {
            draw(Propeller, rotate(hull, {0, -.125f, 2.871f}, {0, 0, 1}, spin));
            const V axis{0, 1, .4465f};
            const float angle = helm * .5f;
            for (float x : {-1.7f, 1.7f})
                draw(x < 0 ? Rudder : SecondRudder, rotate(hull, {x, 0, 3.452f}, axis, angle));
            // Both parallel tillers move their pins by the same amount.
            // Translate the crossbar in hull space to keep both ends seated.
            const V arm{0, 1.05f, 2.627f - 3.452f};
            const M turn = glm::rotate(M(1), angle, glm::normalize(axis));
            draw(TillerLink, glm::translate(hull, V(turn * glm::vec4(arm, 0.f)) - arm));
        } else {
            draw(Boom, boom);
            draw(Rudder, rotate(hull, {0, .2f, 3.35f}, up, helm * .55f));
            draw(Propeller, rotate(hull, {-.527f, -.277f, 3.789f}, {0, 0, 1}, spin));
        }
    }
};
} // namespace demo
