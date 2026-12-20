#pragma once

#include "SailRig.h"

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
    enum Type { None, Jet, Sloop, Tiki, Spark, Pilot, Angler, Thunder };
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
        PortJet, StarboardJet,
        PortGate, StarboardGate,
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
    std::array<SailRig, 2> cloth{};
    double lastWind = -1;
    float spin = 0.f;
    Display display{};

    // Saltwind nozzle pivots relative to the design waterline.
    static constexpr std::array<V, 2> jets{{{-.735f, -.101f, 6.245f}, {.735f, -.101f, 6.245f}}};
    static constexpr float pumpSpeed = 25.5f;
    float boost = 0.f;
    bool boostHeld = false;

    static M nozzlePose(V pivot, float angle) {
        return glm::translate(glm::rotate(glm::translate(M(1), pivot), angle, V(0, 1, 0)), -pivot);
    }

    bool harbourHull() const { return type == Pilot || type == Angler; }
    int riderViews() const { return type == Spark ? 2 : type == Jet ? 1 : 0; }
    bool rigged() const { return type == Sloop || type == Tiki; }
    explicit operator bool() const { return type != None; }

    static constexpr std::array outboards{-.625f, 0.f, .625f};
    static M outboardPose(float x, float angle) {
        const V pivot{0, 0, 4.58f};
        return glm::translate(glm::rotate(glm::translate(M(1), pivot + V(x, 0, 0)), angle, V(0, 1, 0)), -pivot);
    }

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
                // Effective lateral area of the keel and the three lower units.
                b.foils.push_back({{0, -.42f, -.75f}, .065f});
                for (float x : outboards) {
                    // The submerged lower units steer even when the props unload on plane.
                    b.foils.push_back({{x, -.39f, 4.74f}, .045f, .38f});
                    b.drives.push_back({.outlet = {x, -.391f, 4.784f},
                                        .thrust = 7100,
                                        .freeSpeed = 26.f,
                                        .helm = .38f,
                                        .diameter = .36f});
                }
            }
            return;
        }
        if (type == Thunder) {
            member(Body, "thunder-hull");
            member(PortJet, "thunder-nozzle-0");
            member(StarboardJet, "thunder-nozzle-1");
            member(PortGate, "thunder-bucket-0");
            member(StarboardGate, "thunder-bucket-1");
            half = {1.26f, .66f, 6.1f};
            origin = {0, .58f, 0};
            b.mass = 6500.f;
            b.hulls.push_back({{0, -.1f, 0}, 11.9f, 2.45f, .53f, .014f, 11.f});
            for (V pivot : jets) {
                b.drives.push_back({.type = Dynamics::Propulsion::Waterjet,
                                    .outlet = pivot + V(0, -.1f, .344f),
                                    .intake = {pivot.x * .58f, -.49f, 4.81f},
                                    .helm = .39f,
                                    .diameter = .252f,
                                    .jetSpeed = pumpSpeed});
            }
        } else if (type == Jet) {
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
            b.hulls.push_back({{0, -.1f, 0}, 2.56f, 1.08f, .24f, .0038f, 6.f});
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

    void setControls(float dt, float throttle, float rudder, float speed, float yawRate) {
        control.helm = rudder;
        for (auto& motor : dynamics.drives) motor.command = throttle;
        auto& drive = dynamics.drives.front();
        if (type == Jet) {
            // On plane the outside chine takes more of the load. Shift the
            // support opposite the turn, proportional to lateral acceleration.
            // Starboard turns have negative yaw rate in world coordinates.
            const auto& hull = dynamics.hulls.front();
            const float run = glm::smoothstep(.35f * hull.planingSpeed, hull.planingSpeed, speed);
            const float lateralG = -speed * yawRate / 9.81f;
            const float limit = .12f * hull.beam;
            control.balance = run * std::clamp(.40f * lateralG, -limit, limit);
        }
        if (type == Thunder) {
            // Accelerate the pumps together. Limit vectoring as jet momentum
            // rises and unload boost progressively near full lock.
            float demand = boostHeld ? glm::smoothstep(.55f, .95f, throttle) * glm::smoothstep(3.f, 12.f, speed) : 0.f;
            demand *= 1.f - glm::smoothstep(.42f, .98f, std::abs(rudder));
            boost += (demand - boost) * (1.f - std::exp(-(demand > boost ? 2.6f : 4.8f) * dt));
            const float run = glm::smoothstep(5.f, 50.f, std::abs(speed));
            control.helm *= glm::mix(1.f, .14f, run);
            const float lateral = -speed * yawRate / 9.81f;
            control.balance = glm::smoothstep(4.f, 12.f, speed) * std::clamp(.63f * lateral, -.39f, .39f);
            for (size_t i = 0; i < jets.size(); ++i) {
                auto& pump = dynamics.drives[i];
                const auto swivel = nozzlePose(jets[i], control.helm * pump.helm);
                pump.outlet = V(swivel * glm::vec4(jets[i] + V(0, -.1f, .344f), 1));
                pump.jetSpeed = pumpSpeed + 13.5f * boost;
            }
        }
        if (type == Angler) {
            control.helm *= glm::mix(1.f, .88f, glm::smoothstep(3.f, 17.f, std::abs(speed)));
            const float angle = control.helm * drive.helm;
            for (size_t i = 0; i < outboards.size(); ++i) {
                const auto swivel = outboardPose(outboards[i], angle);
                dynamics.drives[i].outlet = V(swivel * glm::vec4(0, -.391f, 4.784f, 1));
                dynamics.foils[1 + i].centre = V(swivel * glm::vec4(0, -.39f, 4.74f, 1));
            }
            // The outside chine carries more load in a powered turn.
            control.balance = .20f * control.helm * glm::smoothstep(2.f, 11.f, speed);
        }
        if (type == Spark) {
            // Ease the pump onto plane. Keep full bucket braking available.
            if (throttle > 0) drive.command *= glm::mix(.69f, 1.f, glm::smoothstep(2.f, 12.f, speed));
            // Starboard helm gives negative world yaw. Ease the nozzle as
            // the turn develops, and open it again as the hull slows down.
            const float run = glm::smoothstep(3.f, 19.f, std::abs(speed));
            const float desired = rudder * glm::mix(1.22f, .80f, run);
            control.helm = std::clamp(rudder * glm::mix(.58f, .10f, run) + .52f * (desired + yawRate), -1.f, 1.f);
            // 82 kg rider moving up to 48 cm, plus the shift in chine load.
            const float arm = 82.f * .48f / dynamics.mass + .06f * glm::smoothstep(7.f, 15.f, speed);
            const float lean = arm * rudder * glm::smoothstep(2.f, 9.f, speed);
            control.balance += (lean - control.balance) * (1.f - std::exp(-4.f * dt));
        }
        for (auto& pump : dynamics.drives)
            if (pump.type == Dynamics::Propulsion::Waterjet && pump.command < 0.f)
                pump.command *= glm::mix(.47f, 1.f, glm::smoothstep(-2.8f, 1.f, speed));
    }

    void waterjetRide(const Dynamics::Motion& body, V current, V ahead, float speed, const auto& waterHeight) {
        if (type == Thunder) {
            // Trim the twin jets slightly up at speed. The reaction at the
            // transom opposes the bow-down moment of the low ram intakes.
            const float run = glm::smoothstep(8.f, 42.f, speed);
            const float thrust = std::max(0.f, glm::dot(loads.propulsion, ahead));
            const V trim = body.rotation * V(0, -.21f * run * thrust, 0);
            loads.force += trim;
            loads.torque += glm::cross(body.rotation * V(0, -.201f, 6.589f), trim);
            return;
        }
        if (type != Jet && type != Spark) return;
        // Scale the added water loads by actual support, excluding the jet.
        // Reduce planing lift on the deeper V, damp heave and pitch, and
        // never pull a dry hull down onto the wave.
        const float mass = dynamics.mass;
        const float support = std::max(0.f, loads.force.y - loads.propulsion.y);
        const float wetMass = std::min(mass, support / 4.f);
        const float run = glm::smoothstep(2.f, 8.f, speed);
        const auto relative = body.velocity - current;
        const float relief = (type == Spark ? 1.f : 3.65f) * run + 3.f * relative.y;
        loads.force.y -= std::min(support, wetMass * relief);
        const V right(-ahead.z, 0, ahead.x);
        loads.torque -= wetMass * right * glm::dot(body.angular, right) * (type == Spark ? 1.1f : 5.f);
        if (type == Jet) {
            // Running into a crest costs speed. Absorb part of the upward
            // impulse in the added water mass rather than launching off it.
            const float impact = std::max(0.f, loads.force.y - loads.propulsion.y - mass * 9.81f);
            loads.force.y -= .35f * run * impact;
            loads.force -= ahead * (.27f * run * impact);
            return;
        }

        // The narrow V rides on its lifting strakes at speed. Move the
        // resultant forward by up to 6% of the waterline to counter the
        // bow-down moment of the low ram intake. Only redistribute existing
        // support, easing off as the pump unloads or the hull leaves the sea.
        const auto& hull = dynamics.hulls.front();
        const float fast = glm::smoothstep(hull.planingSpeed, 3.5f * hull.planingSpeed, speed);
        const float pump = glm::smoothstep(0.f, .35f, dynamics.drives.front().rpm);
        const float arm = fast * hull.length * (.022f + .038f * pump);
        loads.torque += right * (arm * std::min(support, mass * 9.81f));

        // A short hull can cross a crest faster than the static buoyancy
        // response. Resolve the water entering the V over the support span.
        // Bound the impact, and spend forward momentum on lift and spray.
        if (run > 0.f && wetMass > 0.f) {
            const V at = body.position + body.rotation * hull.centre;
            const float span = .7f * hull.length;
            const V offset = ahead * (.5f * span);
            const float front = waterHeight(at + offset), rear = waterHeight(at - offset);
            const float slope = (front - rear) / span;
            const float depth = .25f * (front + 2.f * waterHeight(at) + rear) - at.y;
            const float closing = std::clamp(speed * slope, -3.f, 3.f) - relative.y;
            // Once the lifting strakes are submerged, the wetted beam
            // grows quickly. Additional pressure builds over the V.
            const float entry = std::max(0.f, depth + .075f);
            // Shed the load on exit. The water cannot pull the craft down.
            const float reaction = wetMass * run * std::clamp(9.f * closing - 2.f * relative.y + 52.f * entry, -20.f, 23.f);
            loads.force.y += std::max(loads.propulsion.y - loads.force.y, reaction);
            loads.force -= ahead * (std::max(0.f, reaction) * (.06f + std::clamp(slope, 0.f, .25f)));
        }

        // Sponson bite opposes sideslip. Induced drag follows the actual
        // yaw rate, so full pump demand can sustain a tight circle without
        // carrying straight-line speed into it. No change to yaw or pose.
        const float turn = std::min(1.f, std::abs(body.angular.y));
        const float drag = speed * std::min(1.f, .062f * speed) * turn * turn;
        loads.force -= wetMass * run * (ahead * drag + right * glm::dot(relative, right) * 6.f);
        const float bank = (body.rotation * V(1, 0, 0)).y;
        const float lean = 2.1f * control.balance;
        loads.torque += ahead * wetMass * (4.f * (bank + lean) - .95f * glm::dot(body.angular, ahead));
    }

    void trimCloth(double time, V apparent) {
        const float dt = lastWind < 0 ? 1.f : float(std::clamp(time - lastWind, 0., .1));
        lastWind = time;
        for (size_t i = 0; i < cloth.size(); ++i) cloth[i].advance(dt, apparent, dynamics.sails[i].sheet, i == 1);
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
        if (type == Thunder) {
            for (size_t i = 0; i < jets.size(); ++i) {
                const auto& pump = dynamics.drives[i];
                const M jet = hull * nozzlePose(jets[i], helm * pump.helm);
                draw(Part(PortJet + i), jet);
                draw(Part(PortGate + i), rotate(jet, {jets[i].x, .006f, 6.43f}, {1, 0, 0}, pump.bucket * 1.15f));
            }
            return;
        }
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
        auto canvas = [&](Part part, int i, M transform, V pivot, V axis) {
            const auto id = models[lod][part];
            if (control.canvas > 0.f) assets.setJointPalette(id, 0, cloth[i].pose(pivot + origin, axis), cut);
            draw(part, transform, control.canvas > 0.f);
        };
        canvas(Main, 0, boom, mast, up);
        canvas(Jib, 1, rotate(hull, tack, stay, -dynamics.sails[1].sheet), tack, stay);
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
