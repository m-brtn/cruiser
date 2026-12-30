#pragma once

#include "AnchorGear.h"
#include "BiminiTop.h"
#include "BoatLamps.h"
#include "BoatWater.h"
#include "CockpitWater.h"
#include "HullWind.h"
#include "OutboardCooling.h"
#include "OutboardTilt.h"
#include "PilotDrive.h"
#include "PlaningTrim.h"
#include "Rib.h"
#include "RunningTrim.h"
#include "SailPrint.h"
#include "SailRig.h"
#include "ScreenGate.h"
#include "ScreenWipers.h"
#include "Whips.h"

#include <quench/physics/BoatDynamics.h>
#include <quench/physics/Buoyancy.h>
#include <quench/render/SceneAssets.h>

#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <vector>

namespace demo {

// Each member is a separate Saltwind mesh in the coordinate system of its
// boat. Positions below are relative to the design waterline at midships.
struct FleetBoat {
    enum Type { None, Jet, Sloop, Tiki, Spark, Pilot, Angler, Thunder, Squall };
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
        Lashings,
        AuxiliaryMount,
        AuxiliaryDrive,
        Propeller,
        Nozzle,
        Bucket,
        Wheel,
        Brake,
        Throttle,
        LCD,
        Rod,
        PortJet,
        StarboardJet,
        PortGate,
        StarboardGate,
        PortCylinder,
        StarboardCylinder,
        PortPiston,
        StarboardPiston,
        ReverseCylinder,
        ReversePiston,
        MainBow,
        MiddleBow,
        FrontBow,
        PropTube,
        PropRod,
        TopCanvas,
        WindscreenGate,
        Gear, // the Squall's, in the order of Rib::Member
        Count = Gear + Rib::Members
    };

    struct Rider {
        quench::render::SurfaceId surface;
        float throttle, speed;
        bool capsized;
        quench::render::SurfaceId fabric{};
        quench::render::SurfaceId bulkhead{};
        bool lamps = false;
        float revs = 1.f; // the engine's crank over its nominal speed
        std::array<float, 2> screws{}; // angles of a pair of propellers, port first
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
    // m2 of strakes, ride plate and sponsons under the stern of a jet boat. Without them it would not hold a course at
    // a crawl. The planing hull's own side load includes them.
    float skeg = 0.f;
    std::array<std::array<Id, Count>, 4> models{};
    int lod = -1;
    std::array<SailRig, 2> cloth{};
    std::array<quench::render::MaterialId, 2> canvasMaterial{};
    double lastWind = -1;
    float spin = 0.f;
    Display display{};
    float windFrom = 0.f, windKnots = 0.f, compass = 0.f;
    bool bulkheadLive = false;
    V jetPanel{}; // Lever, speed hand and drive hand angles from the authored rest pose.
    BiminiTop bimini; // The Jet 190's folding top, furled when she is launched.
    ScreenGate gate; // The one in the Jet 190's windscreen, closed when she is launched.
    OutboardTilt tilt; // Power trim and tilt of the outboards, which move together.
    PilotDrive pilotDrive;
    RoofHatch hatch;   // The Squall's, closed when she is launched.
    ScreenWipers wipers; // Hers too, and the Angler's. Parked when she is launched.
    bool liveGlass = false; // The water on her windscreen and side windows is drawn by WetGlass.h.
    RadioCord cord;    // The lead of her radio, which swings with the boat.
    std::optional<V> cordPace; // of its hook at the last tick
    AnchorGear anchor;  // The Squall's, stowed when she is launched.
    // Pieces of her chain by level of detail, as many as were ever out.
    std::array<std::vector<Id>, 3> rode;
    std::vector<AnchorGear::Link> links;
    std::optional<Whips> aerials; // the Squall's; the anchorage holds the Angler's
    std::array<float, 2> awash{}; // Share of her collar in the water, port and starboard, 0 to 1.
    float brace = 0.f;            // The same of the lower side in a turn, followed over a second.
    std::array<OutboardCooling, 3> cooling; // Each has its own pump: the outer two come out of the water first.
    float airTime = 0.f;

    // Saltwind nozzle pivots relative to the design waterline.
    static constexpr std::array<V, 2> jets{{{-.735f, -.101f, 6.245f}, {.735f, -.101f, 6.245f}}};
    static constexpr float pumpSpeed = 25.5f;
    static constexpr float hullCentre = .10f; // Rigid body above design waterline.
    static constexpr V throat{0, 0, .344f};
    static constexpr V scoopPin{0, .107f, .185f};
    static constexpr V cylinderPin{0, .045f, -.240f};
    static constexpr V pistonPin{0, .176f, .063f};
    static constexpr float deflectorTravel = 1.15f;
    // The Jet 190 carries the smaller centreline cartridge. Keep the
    // control points shared by the animation, force application and spray.
    static constexpr V singleJet{0, -.194f, 2.420f};
    static constexpr float singleScale = .435f;
    static constexpr V jetHub{.602f, .876f, -.193f}; // the wheel, to starboard
    static constexpr float singleBore = .126f * singleScale; // exit radius
    static constexpr V jetOutlet(V pivot, float scale = 1.f) { return pivot + scale * throat - V(0, hullCentre, 0); }

    // The point where the water leaves the running bottom, relative to the design waterline.
    V transomEdge(const Dynamics::Hull& hull) const {
        // Saltwind's Jet 190 ride plate ends at a step ahead of the nozzle.
        // The hull reaches its full draft farther forward, near the intake.
        if (type == Jet) return {0, -.304f, 2.255f};
        if (type == Pilot) return PilotDrive::transom;
        const float stern = type == Thunder ? 5.85f : type == Squall ? 3.95f : .5f * hull.length;
        return hull.centre + V(0, hullCentre - hull.draft, stern);
    }

    struct Reverser {
        M gate, cylinder, piston;
    };
    // The side pins share a plane normal to X. The body eye stays on the
    // nozzle and the piston eye follows the gate. Rotate the two pieces as
    // rigid parts around their pins, with the polished rod sliding inside.
    static Reverser reverser(const M& nozzle, V pivot, float bucket, float scale = 1.f) {
        const V axis = pivot + scale * scoopPin;
        const M pitch = glm::rotate(M(1), bucket * deflectorTravel, V(1, 0, 0));
        const M frame = glm::translate(nozzle, axis);
        const V pin = V(pitch * glm::vec4(pistonPin, 0));
        constexpr V rest = pistonPin - cylinderPin;
        const V live = pin - cylinderPin;
        const float inv = 1.f / std::sqrt(glm::dot(rest, rest) * glm::dot(live, live));
        const float c = glm::dot(rest, live) * inv, s = glm::cross(rest, live).x * inv;
        M swing(1);
        swing[1] = {0, c, s, 0};
        swing[2] = {0, -s, c, 0};
        return {glm::translate(frame * pitch, -axis),
                glm::translate(glm::translate(frame, scale * cylinderPin) * swing, -(axis + scale * cylinderPin)),
                glm::translate(glm::translate(frame, scale * pin) * swing, -(axis + scale * pistonPin))};
    }
    float boost = 0.f;
    bool boostHeld = false;
    float bank = 0.f; // Angler: how far a turn moves the support to the outer side, metres

    static M nozzlePose(V pivot, float angle) {
        return glm::translate(glm::rotate(glm::translate(M(1), pivot), angle, V(0, 1, 0)), -pivot);
    }

    bool harbourHull() const { return type == Pilot || type == Angler; }
    bool rigged() const { return type == Sloop || type == Tiki; }
    explicit operator bool() const { return type != None; }

    // ---- the outboards of the Angler and of the Squall, port to starboard

    unsigned outboardCount() const { return type == Angler ? unsigned(outboards.size()) : type == Squall ? 2u : 0u; }
    float outboardSide(unsigned i) const { return type == Squall ? Rib::sides[i] : outboards[i]; }
    float tiltLimit() const { return type == Squall ? Rib::limit : OutboardTilt::angler.limit; }
    // The angle that turns the thrust: from a level shaft, not from the stop.
    float shaftAngle() const {
        if (type == Pilot) return PilotDrive::shaftAngle();
        return type == Squall ? tilt.angle + Rib::down : tilt.angle;
    }
    float screwDiameter() const { return type == Squall ? Rib::diameter : anglerDiameter; }
    // Where a propeller turns, and the pump of the tilt, in the hull's frame.
    M outboardHub(unsigned i) const {
        const float x = outboardSide(i), angle = control.helm * dynamics.drives[i].helm;
        if (type == Squall) return glm::translate(Rib::raised(x, tilt.angle, angle), Rib::hub);
        return glm::translate(outboardPose(x, angle, tilt.angle), anglerHub(x));
    }
    V outboardPump(unsigned i) const {
        const float x = outboardSide(i);
        if (type == Squall) return Rib::tube + V(x, Rib::foot.x, Rib::foot.y);
        const auto pin = OutboardTilt::angler.hinge + OutboardTilt::angler.foot;
        return {x, pin.x + outboardLift(x), pin.y};
    }

    // Dashboard and engine audio share the same idle and full-load limits.
    static constexpr float sternThrottle = .8f; // demand of a propeller at full astern
    static constexpr float harbourIdle = 760.f, anglerRated = 5900.f;
    static constexpr float jetIdle = .16f;
    static constexpr std::array outboards{-.625f, 0.f, .625f};
    // The XL units are centred on the leg. The XXL uses the common Angler origin.
    // State is 100 mm above the model datum. The drive outlets and foils use
    // the same steering frame as the meshes.
    static constexpr V anglerBody = -cockpit::anglerOrigin;
    static constexpr V anglerWing = -cockpit::wingOrigin;
    static constexpr V anglerOrigin(float x) { return x == 0 ? anglerBody : anglerWing; }
    static constexpr V anglerHub(float x) { return V(0, x == 0 ? -.657f : -.474f, 5.053f); }
    static constexpr V anglerOutlet(float x) { return anglerHub(x) - V(0, .1f, 0); }
    static constexpr V anglerFoil(float x) { return anglerOutlet(x) + V(0, .049f, -.309f); }
    static constexpr float anglerDiameter = .36f;
    // Full lock is for manoeuvring: 26 degrees leave 34 mm between the engines. The helm closes it to the second value
    // before the hull comes onto the plane.
    static constexpr float anglerLock = .46f, anglerRunningLock = .38f;
    // Rivaro exports are centred independently of their host boats.
    // Keep the discharge and the rotating propeller on the same axis.
    struct Auxiliary {
        V origin, shaft;
        V outlet() const { return shaft - V(0, hullCentre, 0); }
        M rotor(const M& hull, float angle) const {
            const auto turn = glm::rotate(glm::translate(hull, shaft), angle, V(0, 0, 1));
            return glm::translate(turn, origin - shaft);
        }
    };
    static constexpr Auxiliary sloopMotor{{-.527f, -.416f, 3.61f}, {-.527f, -.277f, 3.789f}};
    static constexpr Auxiliary tikiMotor{{0, -.354f, 2.62f}, {0, -.215f, 2.871f}};
    static constexpr V tikiOrigin{0, .40f, 0};
    static constexpr V tikiAxis{0, 1, .4465f}, tikiLink{0, 1.05f, 2.627f};
    static constexpr V tikiPivot(float x) { return V(x, 0, 3.452f); }
    static M tikiTurn(float angle) { return glm::rotate(M(1), angle, glm::normalize(tikiAxis)); }
    static M tikiStock(const M& turn, V pivot) { return glm::translate(glm::translate(M(1), pivot) * turn, -pivot); }
    static std::array<M, 3> tikiLashings(const M& turn) {
        return {M(1), tikiStock(turn, tikiPivot(-1.7f) + tikiOrigin), tikiStock(turn, tikiPivot(1.7f) + tikiOrigin)};
    }
    static V tikiTravel(const M& turn) {
        const V arm = tikiLink - tikiPivot(0);
        return V(turn * glm::vec4(arm, 0.f)) - arm;
    }
    static constexpr V anglerPropCentre() { return anglerHub(0.f) + cockpit::anglerOrigin; }
    static M anglerRotor(const M& motor, float x, float phase) {
        // Instance the two-sided catalog propeller with the opposite hand at port.
        const float hand = x < 0.f ? -1.f : 1.f;
        const M shaft = glm::rotate(glm::translate(motor, anglerHub(x)), hand * phase, V(0, 0, 1));
        return glm::translate(glm::scale(shaft, V(hand, 1.f, 1.f)), -anglerPropCentre());
    }
    // The outer two engines hang higher on the same brackets.
    static constexpr float outboardLift(float x) { return x == 0 ? 0.f : OutboardTilt::wing; }
    static M outboardPose(float x, float angle, float tilt = 0.f) {
        return glm::translate(M(1), V(x, 0, 0)) * OutboardTilt::engine(OutboardTilt::angler, tilt, angle, outboardLift(x));
    }

    // Joints of the rigging sleeves and of the tilt gear, port to starboard, in the catalogue frame of their meshes.
    static constexpr std::size_t sleeveJoints = outboards.size() * OutboardTilt::bones;
    static constexpr std::size_t gearJoints = outboards.size() * OutboardTilt::gears;
    static std::array<M, sleeveJoints> riggingPose(float angle, float tilt) {
        static const OutboardTilt::Sleeve centre(OutboardTilt::angler), outer(OutboardTilt::angler, OutboardTilt::wing);
        const std::array poses{outer.pose(tilt, angle), centre.pose(tilt, angle)};
        std::array<M, sleeveJoints> joints;
        for (size_t i = 0; i < joints.size(); ++i) {
            const float x = outboards[i / OutboardTilt::bones];
            joints[i] = catalogue(poses[x == 0 ? 1 : 0][i % OutboardTilt::bones], x);
        }
        return joints;
    }
    static std::array<M, gearJoints> gearPose(float tilt) {
        std::array<M, gearJoints> joints;
        for (size_t i = 0; i < outboards.size(); ++i) {
            const auto gear = OutboardTilt::gear(OutboardTilt::angler, tilt, outboardLift(outboards[i]));
            for (size_t k = 0; k < gear.size(); ++k) joints[i * gear.size() + k] = catalogue(gear[k], outboards[i]);
        }
        return joints;
    }
    static M catalogue(const M& pose, float x) {
        const V to = cockpit::anglerOrigin + V(x, 0, 0);
        return glm::translate(glm::translate(M(1), to) * pose, -to);
    }

    // A template so that tests/RunningTrimTests.cpp can float the same boat without a GPU.
    void load(auto& assets, Type choice) {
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
                half = PilotDrive::half;
                PilotDrive::install(b, hullCentre);
            } else {
                half = {1.31f, .59f, 4.15f};
                b.mass = 3840.f;
                b.hulls.push_back({{0, -.1f, 0}, 7.94f, 2.57f, .43f, .026f, 10.2f});
                // Effective lateral area of the keel and the three lower units.
                b.foils.push_back({{0, -.42f, -.75f}, .065f});
                for (float x : outboards) {
                    // The submerged lower units steer even when the props unload on plane.
                    b.foils.push_back({anglerFoil(x) + V(x, 0, 0), .045f, anglerLock});
                    b.drives.push_back({.outlet = anglerOutlet(x) + V(x, 0, 0),
                                        .thrust = 7100,
                                        .freeSpeed = 26.f,
                                        .helm = anglerLock,
                                        .diameter = anglerDiameter});
                }
            }
            return;
        }
        if (type == Squall) {
            aerials.emplace(Whips::squall);
            member(Body, "squall-33-hull");
            member(Wheel, "squall-33-wheel");
            for (int i = 0; i < Rib::Members; ++i) {
                for (int level = 0; level < Rib::levels(i); ++level) {
                    const auto id = assets.addModel(
                        assets.loadModel(std::format("vessels/{}-lod{}.qmodel", Rib::names[i], level), 1.f), M(1), false);
                    if (Rib::pane(i)) assets.setCastsShadows(id, false);
                    models[level][Gear + i] = id;
                }
            }
            half = {1.43f, .60f, 4.70f};
            origin = Rib::origin;
            // 3800 kg with both engines as listed for the prototype, two people, half her fuel and gear.
            b.mass = 4500.f;
            // The bottom without the collar, which is a load of its own (collarLoads). She lies some two and a half degrees by
            // the stern, as the prototype does on photographs: her weight sits aft of the middle of the hull.
            b.hulls.push_back({{0, -.1f, -.55f}, 8.42f, 1.86f, .50f, .0045f, 10.5f});
            b.foils.push_back({{0, -.45f, -.8f}, .07f});
            for (float x : Rib::sides) {
                b.foils.push_back({Rib::flank + V(x, -hullCentre, 0), .12f, Rib::lock});
                b.drives.push_back({.outlet = Rib::hub + V(x, -hullCentre, 0),
                                    .thrust = Rib::screwThrust,
                                    .freeSpeed = Rib::screwPitch,
                                    .helm = Rib::lock,
                                    .diameter = Rib::diameter});
            }
        } else if (type == Thunder) {
            member(Body, "thunder-hull");
            member(PortJet, "thunder-nozzle-0");
            member(StarboardJet, "thunder-nozzle-1");
            member(PortGate, "thunder-bucket-0");
            member(StarboardGate, "thunder-bucket-1");
            member(PortCylinder, "thunder-sleeve-0");
            member(StarboardCylinder, "thunder-sleeve-1");
            member(PortPiston, "thunder-rod-0");
            member(StarboardPiston, "thunder-rod-1");
            half = {1.26f, .66f, 6.1f};
            origin = cockpit::thunderOrigin;
            b.mass = 6500.f;
            b.hulls.push_back({{0, -.1f, 0}, 11.9f, 2.45f, .53f, .014f, 11.f});
            for (V pivot : jets) {
                b.drives.push_back({.type = Dynamics::Propulsion::Waterjet,
                                    .outlet = jetOutlet(pivot),
                                    .intake = {pivot.x * .58f, -.49f, 4.81f},
                                    .helm = .39f,
                                    .diameter = .252f,
                                    .jetSpeed = pumpSpeed,
                                    .gateSteers = true});
            }
        } else if (type == Jet) {
            member(Body, "jet-190-hull");
            member(Nozzle, "jet-190-nozzle");
            member(Bucket, "jet-190-bucket");
            member(ReverseCylinder, "jet-190-sleeve");
            member(ReversePiston, "jet-190-rod");
            member(MainBow, "jet-190-bimini-main");
            member(MiddleBow, "jet-190-bimini-middle");
            member(FrontBow, "jet-190-bimini-front");
            member(PropTube, "jet-190-bimini-tube");
            member(PropRod, "jet-190-bimini-rod");
            member(TopCanvas, "jet-190-bimini-top");
            member(WindscreenGate, "jet-190-gate");
            member(Propeller, "jet-190-rotor");
            member(Wheel, "jet-190-wheel");
            half = {1.16f, .44f, 2.77f};
            origin = cockpit::jetOrigin;
            b.mass = 1410; // 1.376 cubic metres displaced at the modeled waterline
            b.hulls.push_back({{0, -.1f, 0}, 5.35f, 2.18f, .34f, .0082f, 9.f});
            b.drives.push_back({.type = Dynamics::Propulsion::Waterjet,
                                .outlet = jetOutlet(singleJet, singleScale),
                                .intake = {0, -.37f, 1.58f},
                                .helm = .39f,
                                .diameter = .155f,
                                .jetSpeed = 21.f,
                                .idle = jetIdle, // 1300 rpm: it steers with the throttle released while the boat has way
                                .gateSteers = true});
            skeg = .02f;
            b.foils.push_back({{0, -.36f, 2.2f}, skeg});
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
                                .jetSpeed = 20.55f}); // the gate stays with the hull: astern the bow follows the bars
            skeg = .015f;
            b.foils.push_back({{0, -.30f, 1.1f}, skeg});
        } else if (type == Sloop) {
            member(Body, "sloop-22");
            member(Main, "sloop-22-main");
            member(Jib, "sloop-22-jib");
            member(Boom, "sloop-22-boom");
            member(Rudder, "sloop-22-rudder");
            member(AuxiliaryMount, "sloop-22-mount");
            member(AuxiliaryDrive, "sloop-22-drive");
            member(Propeller, "sloop-22-prop");
            half = {1.13f, .61f, 3.2f};
            origin = cockpit::sloopOrigin;
            b.mass = 1190;
            b.hulls.push_back({{0, -.1f, 0}, 5.89f, 2.05f, .51f, .032f});
            b.foils = {{{0, -1.03f, 0}, .86f}, {{0, -.52f, 3.35f}, .24f, .55f}};
            b.sails = {{{0, 3.45f, .48f}, 10.38f, SailRig::cut(false, false).maxSheet(), .29f, .914f},
                       {{0, 3.1f, -1.37f}, 8.66f, SailRig::cut(false, true).maxSheet(), .24f, .96f}};
            b.drives.push_back(
                {.outlet = sloopMotor.outlet(), .thrust = 840, .freeSpeed = 4.5f, .helm = .32f, .diameter = .22f});
        } else {
            member(Body, "tiki-26");
            member(Main, "tiki-main");
            member(AuxiliaryMount, "tiki-mount");
            member(AuxiliaryDrive, "tiki-drive");
            member(Propeller, "tiki-prop");
            member(Jib, "tiki-jib");
            member(Rudder, "tiki-rudder-port");
            member(SecondRudder, "tiki-rudder-starboard");
            member(TillerLink, "tiki-link");
            member(Lashings, "tiki-hinges");
            half = {2.30f, .50f, 3.90f};
            origin = tikiOrigin;
            b.mass = 1070;
            for (float x : {-1.7f, 1.7f}) {
                b.hulls.push_back({{x, -.1f, 0}, 6.84f, 1.2f, .4f, .011f});
                b.foils.push_back({{x, -.34f, .02f}, .45f});
                b.foils.push_back({{x, -.36f, 3.52f}, .145f, .5f});
            }
            b.sails = {{{0, 4.24f, .81f}, 17.09f, SailRig::cut(true, false).maxSheet(), .29f, 1.185f},
                       {{0, 3.45f, -1.54f}, 9.37f, SailRig::cut(true, true).maxSheet(), .24f, .91f}};
            b.drives.push_back(
                {.outlet = tikiMotor.outlet(), .thrust = 850, .freeSpeed = 5.f, .helm = .35f, .diameter = .22f});
        }
    }

    // The most that one of the outboards gives at the tilt and the temperature it has.
    float outboardPower(std::size_t i) const {
        return cooling[i].stopped ? 0.f
                                  : OutboardTilt::power(tilt.angle, cooling[i].hot(), type == Squall ? Rib::slow : OutboardTilt::slow);
    }

    // How far the hull has come onto the plane, as BoatDynamics takes it: 0 afloat, 1 planing.
    float onPlane(float speed) const {
        const float planing = dynamics.hulls.front().planingSpeed;
        return planing > 0.f ? glm::smoothstep(.35f, 1.f, speed / planing) : 0.f;
    }

    // BoatDynamics already steers each immersed drive and reports the longitudinal part of its
    // load. Rotate that part about the tilt tube, leaving transverse thrust along the tube unchanged.
    PlaningTrim tiltThrust(const Dynamics::Motion& body, V ahead, float speed) {
        if (type == Pilot) {
            PilotDrive::forces(dynamics, loads, body, ahead, speed, control.helm);
            PilotDrive::entry(dynamics, loads, ahead);
            return {};
        }
        const float shaft = shaftAngle();
        if (outboardCount() == 0 || shaft == 0) return {};
        const float up = std::sin(shaft), level = 1 - std::cos(shaft);
        float moment = 0;
        for (const auto& d : dynamics.drives) {
            const V force = body.rotation * (d.load * V(0, -up, level));
            loads.force += force;
            loads.propulsion += force;
            loads.torque += glm::cross(body.rotation * d.outlet, force);
            moment += d.load * up * d.outlet.z;
        }
        const auto& hull = dynamics.hulls.front();
        const float weight = dynamics.mass * 9.81f;
        const float contact = std::clamp((loads.force.y - loads.propulsion.y) / weight, 0.f, 1.f);
        // By Savitsky's method some 55% of the Angler's waterline is wet on the plane. Take 70%, and only with the hull
        // well in the water: more throws the bow up off a head sea. The Squall is fitted without it.
        const float gain =
            type == Angler ? glm::mix(1.f, RunningTrim::angler.shaftGain(.7f, speed), contact * contact * contact) : 1.f;
        const auto trim = PlaningTrim::estimate(speed, .52f * onPlane(speed) * contact, weight, hull.length,
                                                hull.beam, hull.draft, gain * moment);
        loads.force += V(0, trim.lift, 0) - ahead * trim.drag;
        loads.torque += V(-ahead.z, 0, ahead.x) * (weight * trim.arm + (gain - 1.f) * moment);
        return trim;
    }

    // heel: radians, starboard side down.
    void setControls(float dt, float throttle, float rudder, float speed, float yawRate, float heel = 0.f,
                     bool ignition = true) {
        control.helm = rudder;
        // One in/out control pays out each sheet in proportion to its
        // usable travel. The aerodynamic solver sees the same stop as the rig.
        if (rigged()) {
            for (size_t i = 0; i < cloth.size(); ++i)
                dynamics.sails[i].maxSheet = SailRig::cut(type == Tiki, i == 1).maxSheet(control.sheetLimit);
        }
        // A propeller turning backwards works on the wrong side of its blades. Yachting Monthly measured about .65 of
        // the thrust of ahead on a fixed three-blade one (2009). The jets lose theirs in the bucket.
        for (auto& motor : dynamics.drives)
            motor.command =
                motor.type == Dynamics::Propulsion::Propeller && throttle < 0.f ? sternThrottle * throttle : throttle;
        // The fin trails the hull ahead. Astern it would lead and throw the hull off its course.
        if (skeg > 0.f) dynamics.foils.front().area = skeg * (1.f - onPlane(speed)) * glm::smoothstep(-.8f, 0.f, speed);
        auto& drive = dynamics.drives.front();
        if (type == Pilot) pilotDrive.control(dynamics, dt, throttle, speed);
        if (type == Jet) {
            drive.idle = ignition ? jetIdle : 0.f;
            const auto swivel = nozzlePose(singleJet, control.helm * drive.helm);
            drive.outlet = V(swivel * glm::vec4(jetOutlet(singleJet, singleScale), 1));
            // On plane the outside chine takes more of the load. Shift the
            // support opposite the turn, proportional to lateral acceleration.
            // Starboard turns have negative yaw rate in world coordinates.
            const float lateralG = -speed * yawRate / 9.81f;
            const float limit = .12f * dynamics.hulls.front().beam;
            control.balance = onPlane(speed) * std::clamp(.40f * lateralG, -limit, limit);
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
                pump.outlet = V(swivel * glm::vec4(jetOutlet(jets[i]), 1));
                pump.jetSpeed = pumpSpeed + 13.5f * boost;
            }
        }
        if (type == Angler) {
            const float turn = OutboardTilt::steering(tilt.angle) * control.helm *
                               glm::mix(1.f, .88f, glm::smoothstep(3.f, 17.f, std::abs(speed)));
            const float lock = glm::mix(anglerLock, anglerRunningLock, glm::smoothstep(2.f, 6.f, std::abs(speed)));
            control.helm = turn * (lock / anglerLock);
            const float angle = control.helm * drive.helm;
            for (size_t i = 0; i < outboards.size(); ++i) {
                const auto swivel = outboardPose(outboards[i], angle, tilt.angle);
                auto& command = dynamics.drives[i].command;
                const float most = outboardPower(i);
                command = std::clamp(command, -most, most);
                dynamics.drives[i].outlet = V(swivel * glm::vec4(anglerHub(outboards[i]), 1)) - V(0, hullCentre, 0);
                dynamics.foils[1 + i].centre = V(swivel * glm::vec4(anglerFoil(outboards[i]) + V(0, hullCentre, 0), 1)) - V(0, hullCentre, 0);
            }
            // In a turn the hull slides outwards, and the outer half of its vee bottom takes more of the load. That
            // follows the turn, not the wheel, and builds up with it: about 34 degrees of heel per g, as in Sadati et
            // al., "Simulation of turning manoeuvre of planing craft" (2022). Heeled to the angle of the vee (taken
            // as 23 degrees), the outer half lies flat and pushes no further, so a wave cannot roll the boat over.
            const float lateralG = -speed * yawRate / 9.81f;
            const float load = glm::smoothstep(1.5f, 7.f, speed) * std::clamp(1.05f * lateralG, -.46f, .46f);
            bank += (load - bank) * (1.f - std::exp(-3.f * dt));
            control.balance = bank * (1.f - glm::smoothstep(.26f, .40f, bank < 0.f ? -heel : heel));
        }
        if (type == Squall) {
            const float way = std::abs(speed);
            // At speed the helm answers a full turn of the wheel with less: with all of it she would pull 1.7 g at 48 knots.
            control.helm *= OutboardTilt::steering(tilt.angle) * glm::mix(1.f, .88f, glm::smoothstep(3.f, 17.f, way)) *
                            glm::mix(1.f, .28f, glm::smoothstep(10.f, 25.f, way));
            const float angle = control.helm * Rib::lock;
            for (unsigned i = 0; i < outboardCount(); ++i) {
                auto& motor = dynamics.drives[i];
                if (throttle < 0.f) motor.command = Rib::stern * throttle;
                const float most = outboardPower(i);
                motor.command = std::clamp(motor.command, -std::min(most, Rib::revs(-speed)), std::min(most, Rib::revs(speed)));
                const M leg = Rib::raised(Rib::sides[i], tilt.angle, angle);
                motor.outlet = V(leg * glm::vec4(Rib::hub, 1)) - V(0, hullCentre, 0);
                dynamics.foils[1 + i].centre = V(leg * glm::vec4(Rib::flank, 1)) - V(0, hullCentre, 0);
            }
            // As on the Angler. The deeper vee lets her lean further, to some 18 degrees: there her lower tube lies in the
            // water and holds her, on the side of a wave too. Leaning on to 25 she ran it under the sea. Estimates.
            const float lateralG = -speed * yawRate / 9.81f, gain = glm::mix(1.f, 1.6f, glm::smoothstep(9.f, 28.f, speed));
            const float load = glm::smoothstep(1.5f, 7.f, speed) * std::clamp(gain * lateralG, -.75f, .75f);
            bank += (load - bank) * (1.f - std::exp(-3.f * dt));
            brace += (awash[bank > 0.f] - brace) * (1.f - std::exp(-dt));
            control.balance = bank * (1.f - glm::smoothstep(.28f, .38f, bank < 0.f ? -heel : heel)) *
                              (1.f - .6f * glm::smoothstep(.10f, .60f, brace));
        }
        if (type == Spark) {
            // Ease the pump onto plane. Keep full bucket braking available.
            if (throttle > 0) drive.command *= glm::mix(.69f, 1.f, glm::smoothstep(2.f, 12.f, speed));
            // Starboard helm gives negative world yaw. Ease the nozzle as
            // the turn develops, and open it again as the hull slows down.
            const float run = glm::smoothstep(3.f, 19.f, std::abs(speed));
            // Going astern the hull swings on by itself, so the rider asks for less and holds it harder.
            const float back = glm::smoothstep(0.f, 1.2f, -speed) * glm::smoothstep(0.f, .3f, -throttle);
            const float desired = rudder * glm::mix(1.22f, .80f, run) * glm::mix(1.f, .42f, back);
            control.helm = std::clamp(
                rudder * glm::mix(.58f, .10f, run) + glm::mix(.52f, 5.f, back) * (desired + yawRate), -1.f, 1.f);
            // 82 kg rider moving up to 48 cm, plus the shift in chine load.
            const float arm = 82.f * .48f / dynamics.mass + .06f * glm::smoothstep(7.f, 15.f, speed);
            const float lean = arm * rudder * glm::smoothstep(2.f, 9.f, speed);
            control.balance += (lean - control.balance) * (1.f - std::exp(-4.f * dt));
        }
        for (auto& pump : dynamics.drives)
            if (pump.type == Dynamics::Propulsion::Waterjet && pump.command < 0.f)
                pump.command *= glm::mix(.47f, 1.f, glm::smoothstep(-2.8f, 1.f, speed));
    }

    // The way that a sea takes from her. BoatDynamics carries a hull square to the surface, so all that a crest costs on the
    // way up comes back behind it. Call it after tiltThrust.
    void headSea(float dt, const Dynamics::Motion& body, V ahead, float speed, const auto& water) {
        if (type != Pilot) return;
        const float reach = .35f * dynamics.hulls.front().length, weight = dynamics.mass * 9.81f;
        const auto fore = water(body.position + ahead * reach), aft = water(body.position - ahead * reach);
        // How fast the waves lift the sea under her, times how fast she runs up it: above zero against the waves, below
        // zero with them.
        const float lift = .5f * (fore.velocity.y + aft.velocity.y);
        const float run = speed * (fore.height - aft.height) / (2.f * reach);
        const float contact = std::clamp((loads.force.y - loads.propulsion.y) / weight, 0.f, 1.f);
        loads.force -= ahead * (contact * weight * pilotDrive.seaway(dt, lift * run, speed));
    }

    // No default: the compiler asks for a new boat.
    static const HullWind& windage(Type type) {
        static constexpr HullWind none;
        switch (type) {
        case None: break;
        case Squall: return HullWind::squall;
        case Angler: return HullWind::angler;
        case Pilot: return HullWind::pilot;
        case Jet: return HullWind::jet;
        case Spark: return HullWind::spark;
        case Thunder: return HullWind::thunder;
        case Sloop: return HullWind::sloop;
        case Tiki: return HullWind::tiki;
        }
        return none;
    }

    const RunningTrim* runningCurve() const {
        return type == Squall  ? &RunningTrim::squall
               : type == Angler ? &RunningTrim::angler
               : type == Jet    ? &RunningTrim::jet
               : type == Spark  ? &RunningTrim::spark
                                : nullptr;
    }

    // She climbs her bow wave with the bow high and comes down at speed: shift the support by the curve of her hull, and
    // take the drag of the climb. Call it before collarLoads: the collar carries no planing load.
    void runningTrim(V ahead, float speed) {
        const auto* curve = runningCurve();
        if (!curve) return;
        const auto& hull = dynamics.hulls.front();
        const float weight = dynamics.mass * 9.81f;
        const float contact = std::clamp((loads.force.y - loads.propulsion.y) / weight, 0.f, 1.f);
        const float stiffness = contact * weight * hull.length * hull.length / (12.f * hull.draft);
        loads.torque += V(-ahead.z, 0, ahead.x) * (stiffness * curve->angle(speed));
        loads.force -= ahead * (contact * weight * curve->resistance(speed));
    }

    // The inflated collar: it floats her when she heels or falls off a crest, and lies clear of the water on the plane.
    void collarLoads(const Dynamics::Motion& body, const auto& water) {
        if (type != Squall) return;
        constexpr float rho = quench::Buoyancy::kWaterDensity, r = Rib::tubeRadius;
        awash = {};
        constexpr float whole = glm::pi<float>() * r * r * Rib::collarLength();
        for (const auto& tube : Rib::tubes)
            for (int side = 0; side < 2; ++side) {
                const V arm = body.rotation * V(side ? tube.centre.x : -tube.centre.x, tube.centre.y, tube.centre.z);
                const V at = body.position + arm;
                const auto sea = water(at);
                const float depth = std::min(sea.height - at.y + r, 2.f * r);
                if (depth <= 0.f) continue;
                const float chord = std::sqrt(std::max(0.f, (2.f * r - depth) * depth)), angle = std::acos(1.f - depth / r);
                const float wet = r * r * angle - (r - depth) * chord;
                awash[side] += wet * tube.length / whole;
                const V motion = body.velocity + glm::cross(body.angular, arm);
                const V flow = glm::conjugate(body.rotation) * (sea.velocity - motion);
                const float closing = sea.velocity.y - motion.y, run = std::max(0.f, flow.z);
                const float lift = rho * tube.length * (9.81f * wet + chord * (std::abs(closing) * closing + .012f * run * run));
                const V force = V(0, std::max(0.f, lift), 0) +
                                body.rotation * V(.5f * rho * depth * tube.length * std::abs(flow.x) * flow.x, 0,
                                                  .5f * rho * .005f * 2.f * r * angle * tube.length * std::abs(flow.z) * flow.z);
                loads.force += force;
                loads.torque += glm::cross(arm, force);
            }
    }

    // The solver takes the same share of a turn away every second, at a crawl as at full speed. Off the plane that held
    // the bow harder than the water does, which BoatDynamics works out from the boat's way: give the share back there.
    void turnFreely(const Dynamics::Motion& body, float speed, float damping) {
        const float run = onPlane(speed);
        const float inertia = dynamics.mass / 3.f * (half.x * half.x + half.z * half.z);
        const V up = body.rotation * V(0, 1, 0);
        loads.torque += up * (damping * (1.f - run) * inertia * glm::dot(body.angular, up));
    }

    // A crest breaks away under a hull that it already throws up. Boats still leap off the big ones, but lower: in full
    // follow of the steepest faces a light hull would clear the next wave.
    void crestGivesWay(const Dynamics::Motion& body) {
        const float support = std::max(0.f, loads.force.y - loads.propulsion.y);
        loads.force.y -= .75f * glm::smoothstep(2.5f, 6.f, body.velocity.y) * support;
    }

    void waterjetRide(const Dynamics::Motion& body, V current, V ahead, float speed, const auto& water) {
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
        const V right(-ahead.z, 0, ahead.x);
        // The sea under the running surface keeps rising and tilting: the waves pass, and the hull climbs them.
        // Damp the motion against that surface. Against still water the hull lags a steep face and cuts the crest.
        const auto& hull = dynamics.hulls.front();
        const V centre = body.position + body.rotation * hull.centre;
        const float span = .7f * hull.length, over = glm::dot(body.velocity, ahead);
        const auto fore = water(centre + ahead * (.5f * span)), mid = water(centre),
                   aft = water(centre - ahead * (.5f * span));
        const float slope = (fore.height - aft.height) / span;
        const float rise = (fore.velocity.y + mid.velocity.y + aft.velocity.y) / 3.f + over * slope;
        const float tilt = (fore.velocity.y - aft.velocity.y) / span +
                           over * (fore.height - 2.f * mid.height + aft.height) / (.25f * span * span);
        const float closing = std::clamp(rise - body.velocity.y, -8.f, 8.f);
        const float relief = (type == Spark ? 1.f : 2.9f) * run - 3.f * closing;
        loads.force.y -= std::min(support, wetMass * relief);
        const float spin = glm::dot(body.angular, right) - std::clamp(tilt, -1.5f, 1.5f);
        loads.torque -= wetMass * right * spin * (type == Spark ? 1.1f : 5.f);
        if (type == Jet) {
            // Absorb part of the upward impulse in the added water mass
            // rather than launching off a crest. The spray costs some speed.
            const float impact = std::max(0.f, loads.force.y - loads.propulsion.y - mass * 9.81f);
            loads.force.y -= .15f * run * impact;
            loads.force -= ahead * (.1f * run * impact);
            return;
        }

        // The narrow V rides on its lifting strakes at speed. Move the
        // resultant forward by up to 6% of the waterline to counter the
        // bow-down moment of the low ram intake. Only redistribute existing
        // support, easing off as the pump unloads or the hull leaves the sea.
        const float fast = glm::smoothstep(hull.planingSpeed, 3.5f * hull.planingSpeed, speed);
        const float pump = glm::smoothstep(0.f, .35f, dynamics.drives.front().rpm);
        const float arm = fast * hull.length * (.022f + .038f * pump);
        loads.torque += right * (arm * std::min(support, mass * 9.81f));

        // A short hull can cross a crest faster than the static buoyancy
        // response. Resolve the water entering the V over the support span.
        // Bound the impact, and spend forward momentum on lift and spray.
        if (run > 0.f && wetMass > 0.f) {
            const float depth = .25f * (fore.height + 2.f * mid.height + aft.height) - centre.y;
            // Once the lifting strakes are submerged, the wetted beam
            // grows quickly. Additional pressure builds over the V.
            const float entry = std::max(0.f, depth + .075f);
            // Shed the load on exit. The water cannot pull the craft down.
            const float reaction = wetMass * run * std::clamp(9.f * closing + 52.f * entry, -20.f, 23.f);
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
        if (type == Sloop) {
            // Same sample as the sails, even when running under auxiliary power.
            // The wand points into the flow. In a calm, keep the last bearing.
            windKnots = glm::length(glm::vec2(apparent.x, apparent.z)) * 1.9438445f;
            if (windKnots >= .5f) windFrom = std::atan2(-apparent.x, apparent.z);
        }
        for (size_t i = 0; i < cloth.size(); ++i) cloth[i].advance(dt, apparent, dynamics.sails[i].sheet, i == 1);
    }

    void unload(Assets& assets) {
        for (auto& level : models)
            for (auto id : level)
                if (id) assets.removeModel(id);
        for (auto& level : rode)
            for (auto id : level) assets.removeModel(id);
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
            next.rpm = 10 * int(std::round((130.f + 660.f * std::abs(drive.rpm)) * rider.revs));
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

    void bindFabric(Assets& assets, Rider rider, Id id, int index) {
        const auto& model = assets.model(id);
        const auto parts = model->parts();
        const auto maps = model->textures();
        const SailPrint print(type == Tiki, index == 1, parts.size());
        if (!rider.fabric || parts.size() <= print.part || maps.size() != 2 || !maps[0] || !maps[1]) return;
        auto& handle = canvasMaterial[index];
        if (handle == parts[print.part].material) return;
        handle = parts[print.part].material;
        assets.scene().setMaterial(handle, {.surface = rider.fabric,
                                            .roughness = print.roughness,
                                            .doubleSided = true,
                                            .textures = {maps[0]->texture(), {}, maps[1]->texture()},
                                            .name = index ? "Jib fabric" : "Mainsail fabric"});
    }

    void updateBulkhead(Assets& assets, Rider rider, const M& hull) {
        bulkheadLive = false;
        if (lod != 0 || !rider.bulkhead) return;
        const auto& model = assets.model(models[lod][Body]);
        const auto parts = model->parts();
        const auto maps = model->textures();
        if (parts.size() <= BulkheadPrint::part || maps.size() != BulkheadPrint::textures || !maps[BulkheadPrint::map])
            return;
        // The hull's bow is -Z. Clockwise headings put east at +90 degrees.
        compass = std::atan2(-hull[2].x, hull[2].z);
        const glm::vec4 rotation(std::cos(compass), std::sin(compass), std::cos(windFrom), -std::sin(windFrom));
        const float readout = rider.capsized ? -1.f : std::clamp(std::round(windKnots), 0.f, 99.f);
        const float lamp = rider.capsized ? 0.f : rider.lamps ? .29f : .042f;
        assets.scene().setMaterial(
            parts[BulkheadPrint::part].material,
            {.surface = rider.bulkhead,
             .roughness = BulkheadPrint::roughness,
             .metallic = BulkheadPrint::metallic,
             .doubleSided = true,
             .textures = {maps[BulkheadPrint::map]->texture()},
             .params = {rotation, glm::vec4(readout, lamp, 0, 0), boatwater::reach(boatwater::hull("sloop-22"))},
             .name = "Mistral paint and instruments"});
        bulkheadLive = !rider.capsized;
    }

    void updateJetPanel(Assets& assets, Rider rider, bool cut) {
        jetPanel = {};
        const auto id = models[lod][Body];
        const auto skins = assets.model(id)->skins();
        if (skins.empty()) return; // Far levels have no cockpit controls.
        const auto& bind = skins[0].inverseBindMatrices;
        if (bind.size() != 1 && bind.size() != 3) return;
        const float command = rider.capsized ? 0.f : rider.throttle;
        jetPanel.x = -command * (command > 0.f ? .45f : .29f);
        if (bind.size() == 3) {
            // Dial zero is 135 degrees left of vertical. The two existing
            // pointers are parked at different angles in the library.
            const auto travel = [](float t) { return glm::radians(135.f - 270.f * std::clamp(t, 0.f, 1.f)); };
            const float rpm = rider.capsized ? 0.f : std::abs(dynamics.drives.front().rpm) * rider.revs;
            jetPanel.y = travel(std::abs(rider.speed) * (1.9438445f / 50.f)) - 2.32f;
            jetPanel.z = travel(rpm) - 1.945f;
        }
        std::array<M, 3> rotations;
        for (std::size_t i = 0; i < bind.size(); ++i) {
            // Each rigid joint's local +Z is the pivot axis from Saltwind.
            const M frame(glm::transpose(glm::mat3(bind[i])));
            const M basis = glm::translate(frame, -V(bind[i][3]));
            rotations[i] = glm::rotate(basis, jetPanel[int(i)], V(0, 0, 1)) * bind[i];
        }
        assets.setJointPalette(id, 0, std::span(rotations).first(bind.size()), cut);
    }

    static bool selectLevel(Assets& assets, const auto& group, float distance, int& current) {
        // Keep the entire previous level visible until every member of
        // the next level has arrived. Use a dead band on return.
        constexpr float range[] = {24, 65, 155};
        int next = std::max(0, current);
        while (next < 3 && distance > range[next]) ++next;
        while (next > 0 && distance < range[next - 1] * .88f) --next;
        auto complete = [&](int level) {
            for (auto id : group[level]) {
                if (!id) continue;
                const auto& model = assets.model(id);
                if (!model.ready()) return false;
                // A model can finish several uploads before its maps. Avoid
                // exposing a white hull while the livery is still streaming.
                // A failed map retains the engine's normal missing-map path.
                for (const auto& map : model->textures())
                    if (map.state() == quench::assets::AssetState::Loading) return false;
            }
            return true;
        };
        if (!complete(next)) {
            const int wanted = next;
            next = current;
            // Initial streaming may finish a different authored level first.
            if (next < 0)
                for (int i = 0; i < 4; ++i)
                    if (complete(i) && (next < 0 || std::abs(i - wanted) < std::abs(next - wanted))) next = i;
        }
        if (next < 0 || current == next) return false;
        if (current >= 0)
            for (auto id : group[current])
                if (id) assets.setVisible(id, false);
        current = next;
        return true;
    }

    boatlamps::Switches lamps;
    boatlamps::Rig lampRig() const {
        return type == Thunder ? boatlamps::Rig::Sternlight
               : type == Sloop ? boatlamps::Rig::Sloop
               : type == Tiki  ? boatlamps::Rig::Ketch
                               : boatlamps::Rig::Motor;
    }
    void switchLamps(bool lit, bool manned) {
        const bool motor = !rigged() || (!dynamics.drives.empty() && std::abs(dynamics.drives.front().rpm) > .015f);
        lamps.update(lampRig(), {.lit = lit, .manned = manned, .motor = motor});
    }

    // The water on everything of the level on show (BoatWater.h), and the switches of her lenses (BoatLamps.h).
    void drench(Assets& assets, const boatwater::Coat& coat, const M& hull, const boatwater::Seas* seas = nullptr,
                double now = 0.) {
        if (harbourHull() || lod < 0) return;
        auto custom = boatlamps::custom(coat.custom(), lamps, boatlamps::turn(hull));
        if (seas && (type == Squall || type == Jet)) custom = seas->over(custom, now);
        for (const auto id : models[lod])
            if (id) assets.setInstanceColor(id, glm::vec4(1), custom);
        if (!liveGlass) return;
        custom.z = -1.f - custom.z; // hull.hlsl leaves these panes alone
        if (type == Jet)
            for (const auto part : {Body, WindscreenGate})
                if (const auto id = models[lod][part]) assets.setInstanceColor(id, glm::vec4(1), custom);
        if (type != Squall) return;
        for (int i = Rib::PortSash; i <= Rib::StarboardScreen; ++i)
            if (const auto id = models[lod][Gear + i]) assets.setInstanceColor(id, glm::vec4(1), custom);
    }

    void placeSquall(Assets& assets, const M& hull, bool cut, const Rider& rider) {
        const auto draw = [&](int part, const M& pose, V from = Rib::origin) {
            const auto id = models[lod][part];
            if (!id) return;
            assets.setTransform(id, glm::translate(hull * pose, -from), cut);
            assets.setVisible(id, true);
        };
        // Joints move in the frame of the cooked model.
        const auto bend = [&](Rib::Member member, auto joints, V from) {
            const auto id = models[lod][int(Gear) + int(member)];
            if (!id) return;
            const M in = glm::translate(M(1), -from), out = glm::translate(M(1), from);
            for (auto& joint : joints) joint = out * joint * in;
            assets.setJointPalette(id, 0, joints, cut);
        };
        const float command = rider.capsized ? 0.f : rider.throttle;
        draw(Wheel, Rib::turn(Rib::wheel, Rib::column, -control.helm * Rib::wheelTurn));
        const auto lid = RoofHatch::pose(hatch.share);
        wipers.shown = wipers.phase;
        const std::array sweep{ScreenWipers::pose(ScreenWipers::squall[0], wipers.share()),
                               ScreenWipers::pose(ScreenWipers::squall[1], wipers.share())};
        for (int i = 0; i < Rib::Pedestal; ++i) {
            const auto& unit = sweep[std::size_t(i - Rib::PortWiperArm) % 2];
            const M pose = i == Rib::PortLever || i == Rib::StarboardLever ? Rib::lever(command)
                           : i == Rib::PortWiperArm || i == Rib::StarboardWiperArm     ? unit.arm
                           : i == Rib::PortWiperLink || i == Rib::StarboardWiperLink   ? unit.link
                           : i == Rib::PortWiperBlade || i == Rib::StarboardWiperBlade ? unit.blade
                           : i == Rib::Lid                                 ? lid[0]
                           : i == Rib::LidBar                              ? lid[1]
                                                                           : M(1);
            if (i == Rib::Windlass) {
                draw(Gear + i, anchor.wheel());
            } else if (i == Rib::Anchor && !anchor.stowed()) {
                const auto id = models[lod][Gear + i];
                assets.setTransform(id, glm::translate(anchor.anchor(hull), -Rib::origin), cut);
                assets.setVisible(id, true);
            } else {
                draw(Gear + i, pose);
            }
        }
        // The chain between the wheel and the anchor at rest gives way to single links.
        if (const auto id = models[lod][int(Gear) + int(Rib::Chain)]) assets.setVisible(id, anchor.stowed());
        bend(Rib::Cord, cord.pose(), Rib::packOrigin);
        if (aerials) assets.setJointPalette(models[lod][Body], 0, aerials->pose(Rib::packOrigin), cut);
        for (int i = 0; i < 2; ++i) {
            const float x = Rib::sides[i], steer = control.helm * dynamics.drives[i].helm;
            const M leg = Rib::raised(x, tilt.angle, steer);
            const auto gear = Rib::gear(x, tilt.angle, steer);
            const auto part = [&](Rib::Member first, const M& pose) {
                draw(int(Gear) + int(first) + i, pose, Rib::engineOrigin);
            };
            part(Rib::Pedestal, glm::translate(M(1), V(x, 0, 0)));
            part(Rib::Head, Rib::steered(x, steer));
            part(Rib::Rams, gear.rams);
            part(Rib::Rods, gear.rods);
            part(Rib::Leg, leg);
            part(Rib::Screw, Rib::screw(leg, i, rider.screws[i]));
            bend(Rib::Member(Rib::PortHarness + i), Rib::hosePose(i, tilt.angle, steer), Rib::origin);
        }
    }

    // The chain that is out, twenty links a piece.
    void layChain(Assets& assets, const M& hull, V eye, const boatwater::Coat& coat, bool cut) {
        if (type != Squall) return;
        anchor.links(hull, links);
        const std::size_t pieces = (links.size() + AnchorGear::piece - 1) / AnchorGear::piece;
        for (std::size_t k = 0; k < std::max(pieces, rode[0].size()); ++k) {
            int level = -1;
            V at(0);
            if (k < pieces) {
                at = links[std::min(links.size() - 1, k * AnchorGear::piece + AnchorGear::piece / 2)].at;
                const float far = glm::distance(at, eye);
                level = far < 5.f ? 0 : far < 22.f ? 1 : 2;
            }
            for (int i = 0; i < 3; ++i) {
                if (k >= rode[i].size()) {
                    const auto model = assets.loadModel(std::format("vessels/squall-33-rode-lod{}.qmodel", i), 1.f);
                    rode[i].push_back(assets.addModel(model, M(1), false));
                }
                const auto id = rode[i][k];
                assets.setVisible(id, i == level);
                if (i != level) continue;
                std::array<M, AnchorGear::piece> joints;
                for (int j = 0; j < AnchorGear::piece; ++j) {
                    const auto& link = links[std::min(links.size() - 1, k * AnchorGear::piece + j)];
                    const V rest = AnchorGear::spare + V(0, 0, AnchorGear::pitch * float(j)) + Rib::packOrigin;
                    joints[j] = glm::translate(glm::translate(M(1), link.at - at) * M(link.turn), -rest);
                }
                assets.setTransform(id, glm::translate(M(1), at), cut);
                assets.setJointPalette(id, 0, joints, cut);
                assets.setInstanceColor(id, glm::vec4(1), coat.custom());
            }
        }
    }

    // The lead of the Squall's radio swings with the wheelhouse it hangs in. Nobody sees that from further away than the
    // finest level reaches: there it hangs as built.
    void swingCord(const Dynamics::Motion& body, float dt) {
        if (type != Squall) return;
        if (lod != 0) {
            cord.place();
            cordPace.reset();
            return;
        }
        const auto axes = glm::mat3_cast(body.rotation);
        const V middle = RadioCord::home[RadioCord::joints / 2] - V(0, hullCentre, Rib::aft);
        const V pace = body.velocity + glm::cross(body.angular, axes * middle);
        const V gain = (pace - cordPace.value_or(pace)) / dt;
        cordPace = pace;
        cord.step(glm::transpose(axes) * (V(0, -RadioCord::gravity, 0) - gain), dt);
    }
    // Where no physics moves her it hangs plumb while she rolls.
    void hangCord(const M& hull, float dt) {
        if (type != Squall || lod != 0) return;
        cordPace.reset();
        cord.step(glm::transpose(glm::mat3(hull)) * V(0, -RadioCord::gravity, 0), std::clamp(dt, 0.f, .1f));
    }

    void place(Assets& assets, M hull, float distance, float dt, bool cut, Rider rider) {
        if (harbourHull()) return;
        if (selectLevel(assets, models, distance, lod)) cut = true;
        if (lod < 0) return;
        auto placeMember = [&](Part part, M transform, bool visible = true) {
            auto id = models[lod][part];
            assets.setTransform(id, transform, cut);
            assets.setVisible(id, visible);
        };
        auto draw = [&](Part part, M transform, bool visible = true) {
            placeMember(part, glm::translate(transform, -origin), visible);
        };
        const V up{0, 1, 0};
        auto rotate = [](M base, V pivot, V axis, float angle) {
            return glm::translate(glm::rotate(glm::translate(base, pivot), angle, glm::normalize(axis)), -pivot);
        };
        draw(Body, hull);
        if (type == Sloop) updateBulkhead(assets, rider, hull);
        const auto& drive = dynamics.drives[0];
        const float helm = control.helm;
        if (type == Squall) {
            placeSquall(assets, hull, cut, rider);
            return;
        }
        if (type == Thunder) {
            for (size_t i = 0; i < jets.size(); ++i) {
                const auto& pump = dynamics.drives[i];
                const M jet = hull * nozzlePose(jets[i], helm * pump.helm);
                draw(Part(PortJet + i), jet);
                const auto linkage = reverser(jet, jets[i], pump.bucket);
                draw(Part(PortGate + i), linkage.gate);
                draw(Part(PortCylinder + i), linkage.cylinder);
                draw(Part(PortPiston + i), linkage.piston);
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
            const M jet = hull * nozzlePose(singleJet, helm * drive.helm);
            const auto linkage = reverser(jet, singleJet, drive.bucket, singleScale);
            draw(Nozzle, jet);
            draw(Bucket, linkage.gate);
            draw(ReverseCylinder, linkage.cylinder);
            draw(ReversePiston, linkage.piston);
            // The rotor stays on the pump shaft while the ball turns.
            // Stay below half a blade pitch per frame to avoid reversal.
            const float shaft = rider.capsized || rider.revs == 0 ? 0.f : std::max(drive.rpm, drive.idle);
            spin = std::remainder(spin + .94f * std::tanh(shaft * 185.f * dt / .94f), glm::two_pi<float>());
            draw(Propeller, rotate(hull, singleJet, {0, 0, 1}, spin));
            draw(Wheel, rotate(hull, jetHub, {0, .382683f, .92388f}, -helm * 2.f));
            updateJetPanel(assets, rider, cut);
            airTime = std::fmod(airTime + dt, BiminiTop::tremble);
            auto fold = BiminiTop::pose(bimini.share, BiminiTop::lift(bimini.share, rider.speed, airTime));
            draw(MainBow, hull * fold.main);
            draw(MiddleBow, hull * fold.middle);
            draw(FrontBow, hull * fold.front);
            draw(PropTube, hull * fold.sleeve);
            draw(PropRod, hull * fold.rod);
            // The canvas and the gate are skinned, and stored relative to the model's origin.
            const M in = glm::translate(M(1), -origin), out = glm::translate(M(1), origin);
            for (auto& joint : fold.cloth) joint = out * joint * in;
            assets.setJointPalette(models[lod][TopCanvas], 0, fold.cloth, cut);
            draw(TopCanvas, hull);
            auto swing = ScreenGate::pose(ScreenGate::jet, gate.share);
            for (auto& joint : swing) joint = out * joint * in;
            assets.setJointPalette(models[lod][WindscreenGate], 0, swing, cut);
            draw(WindscreenGate, hull);
            return;
        }
        bool cat = type == Tiki;
        auto canvas = [&](Part part, int i) {
            const auto plan = SailRig::cut(cat, i == 1);
            const auto sheet = dynamics.sails[i].sheet;
            const auto transform = rotate(hull, plan.tack, plan.axis, -sheet);
            const auto id = models[lod][part];
            bindFabric(assets, rider, id, i);
            if (control.canvas > 0.f) assets.setJointPalette(id, 0, cloth[i].pose(origin, plan, sheet), cut);
            draw(part, transform, control.canvas > 0.f);
            return transform;
        };
        const M boom = canvas(Main, 0);
        canvas(Jib, 1);
        // The auxiliaries stay locked down. The transom rudders steer both boats.
        const auto& motor = cat ? tikiMotor : sloopMotor;
        const M mount = glm::translate(hull, motor.origin);
        placeMember(AuxiliaryMount, mount);
        placeMember(AuxiliaryDrive, mount);
        // Stay below half a blade interval per frame, as on Pilot and Angler.
        // Mistral has four blades and Moana three.
        const float limit = cat ? .94f : .72f;
        const float step = limit * std::tanh(drive.rpm * 185.f * dt / limit);
        spin = std::remainder(spin + step, glm::two_pi<float>());
        placeMember(Propeller, motor.rotor(hull, spin));
        if (cat) {
            const M turn = tikiTurn(helm * .5f);
            for (float x : {-1.7f, 1.7f}) draw(x < 0 ? Rudder : SecondRudder, hull * tikiStock(turn, tikiPivot(x)));
            // Keep each crossing seated in its two bored lands. Only its
            // middle ring blends between the stock and the rigid stern.
            assets.setJointPalette(models[lod][Lashings], 0, tikiLashings(turn), cut);
            draw(Lashings, hull);
            // Both parallel tillers move their pins by the same amount.
            // Translate the crossbar in hull space to keep both ends seated.
            draw(TillerLink, glm::translate(hull, tikiTravel(turn)));
        } else {
            draw(Boom, boom);
            draw(Rudder, rotate(hull, {0, .2f, 3.35f}, up, helm * .55f));
        }
    }
};
} // namespace demo
