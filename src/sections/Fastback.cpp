#include "Fastback.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <quench/physics/PhysicsWorld.h>

namespace demo {
namespace {
using namespace JPH;
using quench::PhysicsLayers;
constexpr float tick = 1.f / 120, datum = .60f;
Vec3 vec(glm::vec3 v) { return {v.x, v.y, v.z}; }
glm::vec3 vec(Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
glm::mat4 matrix(RMat44Arg m) {
    return {glm::vec4(vec(m.GetAxisX()), 0), glm::vec4(vec(m.GetAxisY()), 0), glm::vec4(vec(m.GetAxisZ()), 0),
            glm::vec4(vec(Vec3(m.GetTranslation())), 1)};
}
} // namespace

// The car has its own static street geometry. No vehicle listener or dynamic
// chassis survives a route switch, even when the boat world stays loaded.
struct Fastback::Simulation {
    quench::PhysicsWorld world;
    Ref<VehicleConstraint> vehicle;
    Body* body;
    float steering = 0, gas = 0;
    Simulation(quench::JobSystem* jobs, const Road& road, glm::vec3 spawn)
        : world(jobs, {.maxBodies = std::max(2048u, unsigned(road.blocks.size()) + 4),
                       .tempAllocatorBytes = 8 * 1024 * 1024}) {
        auto fixed = [&](const Shape* shape, RVec3Arg centre, float friction) {
            BodyCreationSettings s(shape, centre, Quat::sIdentity(), EMotionType::Static, PhysicsLayers::kStatic);
            s.mFriction = friction;
            world.bodies().CreateAndAddBody(s, EActivation::DontActivate);
        };
        for (auto& b : road.blocks) fixed(new BoxShape(vec(b.half), .01f), RVec3(vec(b.centre)), 1.08f);
        if (!road.surfaces.empty()) {
            TriangleList tris;
            tris.reserve(road.surfaces.size());
            for (auto& t : road.surfaces) tris.emplace_back(vec(t[0]), vec(t[1]), vec(t[2]));
            auto mesh = MeshShapeSettings(tris).Create();
            if (mesh.IsValid()) fixed(mesh.Get(), RVec3::sZero(), .86f);
        }
        // Low centre of mass, 54% static front load. Keep the steering and
        // suspension mounts in model coordinates, independent of the COM offset.
        ConvexHullShapeSettings hull;
        auto station = [&](float z, float width, float sill, float shoulder) {
            for (float side : {-1.f, 1.f}) {
                hull.mPoints.emplace_back(side * (width - .058f), sill - datum, z);
                hull.mPoints.emplace_back(side * width, shoulder - datum, z);
            }
        };
        station(-2.39f, .68f, .29f, .95f);
        station(-2.13f, .91f, .23f, 1.02f);
        station(-1.36f, .95f, .17f, 1.03f);
        station(-.82f, .7f, 1.13f, 1.31f);
        station(-.24f, .62f, 1.32f, 1.4f);
        station(.15f, .63f, 1.29f, 1.35f);
        station(.88f, .894f, .17f, .945f);
        station(1.46f, .94f, .17f, .91f);
        station(2.2f, .87f, .17f, .8f);
        station(2.39f, .65f, .19f, .765f);
        RefConst<Shape> shell = hull.Create().Get();
        RefConst<Shape> chassis =
            OffsetCenterOfMassShapeSettings(Vec3(0, -.076f, .109f) - shell->GetCenterOfMass(), shell.GetPtr())
                .Create()
                .Get();
        BodyCreationSettings s(chassis, RVec3(vec(spawn) + Vec3(0, datum + .035f, 0)), Quat::sIdentity(),
                               EMotionType::Dynamic, PhysicsLayers::kMoving);
        s.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
        s.mMassPropertiesOverride.mMass = 1800;
        s.mMotionQuality = EMotionQuality::LinearCast;
        s.mLinearDamping = .012f;
        s.mAngularDamping = .12f;
        body = world.bodies().CreateBody(s);
        world.bodies().AddBody(body->GetID(), EActivation::Activate);

        VehicleConstraintSettings setup;
        for (int i = 0; i < 4; i++) {
            const bool front = i < 2;
            auto* w = new WheelSettingsWV;
            w->mPosition = Vec3((i % 2 ? -1.f : 1.f) * (front ? .791f : .805f), .038f, front ? axle : -axle);
            w->mRadius = tire;
            w->mWidth = front ? .255f : .275f;
            w->mInertia = front ? 1.57f : 1.75f;
            // Slip ratio and slip angle (degrees). The wider rear tires hold
            // slightly more lateral load before the peak.
            auto& longitudinal = w->mLongitudinalFriction;
            longitudinal.Clear();
            longitudinal.AddPoint(0, 0);
            longitudinal.AddPoint(.045f, .94f);
            longitudinal.AddPoint(.11f, 1.22f);
            longitudinal.AddPoint(.31f, .96f);
            longitudinal.AddPoint(1, .77f);
            auto& lateral = w->mLateralFriction;
            lateral.Clear();
            lateral.AddPoint(0, 0);
            lateral.AddPoint(2, .76f);
            lateral.AddPoint(6, front ? 1.13f : 1.19f);
            lateral.AddPoint(12, 1.01f);
            lateral.AddPoint(32, .78f);
            w->mMaxSteerAngle = front ? .59f : 0;
            w->mSuspensionMinLength = .195f;
            w->mSuspensionMaxLength = .369f;
            w->mSuspensionSpring.mFrequency = front ? 1.77f : 1.88f;
            w->mSuspensionSpring.mDamping = .68f;
            w->mMaxBrakeTorque = front ? 2280.f : 1370.f;
            w->mMaxHandBrakeTorque = front ? 0 : 3400.f;
            setup.mWheels.push_back(w);
        }
        setup.mAntiRollBars.resize(2);
        setup.mAntiRollBars[0].mStiffness = 1150;
        setup.mAntiRollBars[1].mLeftWheel = 2;
        setup.mAntiRollBars[1].mRightWheel = 3;
        setup.mAntiRollBars[1].mStiffness = 840;
        auto* drive = new WheeledVehicleControllerSettings;
        drive->mEngine.mMinRPM = 820;
        drive->mEngine.mMaxRPM = 7550;
        drive->mEngine.mMaxTorque = 565;
        drive->mEngine.mInertia = .36f;
        auto& torque = drive->mEngine.mNormalizedTorque;
        torque.Clear();
        torque.AddPoint(0, .52f);
        torque.AddPoint(.23f, .74f);
        torque.AddPoint(.44f, .9f);
        torque.AddPoint(.65f, 1.f);
        torque.AddPoint(.87f, .94f);
        torque.AddPoint(.96f, .86f);
        torque.AddPoint(1, .75f);
        drive->mTransmission.mGearRatios = {3.25f, 2.23f, 1.61f, 1.24f, 1.f, .68f};
        drive->mTransmission.mShiftUpRPM = 7040;
        drive->mTransmission.mShiftDownRPM = 2750;
        drive->mTransmission.mSwitchTime = .15f;
        drive->mTransmission.mClutchReleaseTime = .19f;
        drive->mDifferentials.resize(1);
        auto& rear = drive->mDifferentials.front();
        rear.mLeftWheel = 2;
        rear.mRightWheel = 3;
        rear.mDifferentialRatio = 3.73f;
        rear.mLimitedSlipRatio = 1.7f;
        setup.mController = drive;
        vehicle = new VehicleConstraint(*body, setup);
        vehicle->SetVehicleCollisionTester(new VehicleCollisionTesterCastSphere(PhysicsLayers::kMoving, .115f));
        // Combine cornering and acceleration within one contact budget.
        // Overloaded outside tires lose efficiency as weight transfers.
        controller().SetTireMaxImpulseCallback([](unsigned index, float& along, float& across, float load,
                                                  float longitudinal, float lateral, float slip, float, float dt) {
            const float staticLoad = (index < 2 ? 4768.f : 4062.f) * dt;
            const float sensitivity = glm::clamp(1.09f - .09f * load / staticLoad, .78f, 1.06f);
            float scale = load * sensitivity / std::max(1.f, std::hypot(longitudinal, lateral) / 1.14f);
            along = scale * longitudinal;
            across = scale * lateral * (1.f - .75f * glm::smoothstep(.14f, .95f, slip));
        });
        world.system().AddConstraint(vehicle);
        world.system().AddStepListener(vehicle);
        world.optimizeBroadPhase();
    }
    ~Simulation() {
        world.system().RemoveStepListener(vehicle);
        world.system().RemoveConstraint(vehicle);
        vehicle = nullptr;
        world.bodies().RemoveBody(body->GetID());
        world.bodies().DestroyBody(body->GetID());
    }
    WheeledVehicleController& controller() { return *static_cast<WheeledVehicleController*>(vehicle->GetController()); }
    float forward() const { return body->GetLinearVelocity().Dot(body->GetRotation().RotateAxisZ()); }
    void step(Controls input, State& state) {
        const float v = forward();
        const float lock = .072f + .928f / (1.f + .006f * v * v);
        const float rate = tick * (input.steer * steering <= 0 ? 4.8f : 2.55f);
        steering += glm::clamp(input.steer - steering, -rate, rate);
        // Brake first. Reverse is selected by the automatic gearbox only at walking pace.
        const bool opposed = input.pedal * v < -.35f;
        // Ease torque when the driven tires outrun the road. Leave some slip
        // for corner exit and keep the handbrake independent of the throttle.
        const float rim =
            .5f * tire * (vehicle->GetWheel(2)->GetAngularVelocity() + vehicle->GetWheel(3)->GetAngularVelocity());
        const float spin = std::abs(rim) - 1.08f * std::abs(v);
        const float traction = 1.f - .48f * glm::smoothstep(.5f, 3.8f, spin);
        const float reverse = 1.f - glm::smoothstep(6.f, 10.f, -v);
        const float request =
            opposed || input.handbrake ? 0 : input.pedal * traction * (input.pedal < 0 ? .65f * reverse : 1.f);
        gas = std::abs(request) <= std::abs(gas) ? request : gas + glm::clamp(request - gas, -tick * 3.6f, tick * 3.6f);
        state.braking = opposed || input.handbrake;
        // Ease service brake pressure on incipient lock. The handbrake
        // deliberately bypasses modulation so the rear can break away.
        float brake = opposed ? 1.f : 0.f;
        if (opposed && std::abs(v) > 3) {
            for (int i = 0; i < 4; i++) {
                auto* w = vehicle->GetWheel(i);
                if (!w->HasContact()) continue;
                const float ratio = std::abs(tire * w->GetAngularVelocity() / v);
                brake = std::min(brake, glm::smoothstep(.62f, .91f, ratio));
            }
        }
        controller().SetDriverInput(gas, steering * lock, brake, input.handbrake ? 1.f : 0.f);
        if (input.pedal || input.steer || input.handbrake) world.bodies().ActivateBody(body->GetID());
        if (body->IsActive()) {
            auto velocity = body->GetLinearVelocity();
            world.bodies().AddForce(body->GetID(), velocity * (-.43f * velocity.Length()));
        }
        world.step(tick);
    }
    void sample(State& s) {
        s.pose = glm::translate(matrix(body->GetWorldTransform()), {0, -datum, 0});
        s.rpm = controller().GetEngine().GetCurrentRPM();
        s.gear = controller().GetTransmission().GetCurrentGear();
        s.steer = steering;
        s.speed = body->GetLinearVelocity().Length();
        s.forward = forward();
        s.slip = body->GetLinearVelocity().Dot(body->GetRotation().RotateAxisX());
        s.contacts = 0;
        for (int i = 0; i < 4; i++) {
            auto* w = vehicle->GetWheel(i);
            s.contacts += w->HasContact();
            s.travel[i] = w->GetSuspensionLength();
            s.wheels[i] = matrix(vehicle->GetWheelWorldTransform(i, -Vec3::sAxisX(), Vec3::sAxisY()));
        }
    }
};

Fastback::Fastback(quench::JobSystem* jobs, const Road& road, glm::vec3 spawn)
    : sim(std::make_unique<Simulation>(jobs, road, spawn)) {
    for (int i = 0; i < 60; ++i) sim->step({}, state);
    sim->sample(state);
}
Fastback::~Fastback() = default;
void Fastback::update(float seconds, Controls input) {
    remainder += std::clamp(seconds, 0.f, .1f);
    while (remainder >= tick) {
        sim->step(input, state);
        remainder -= tick;
    }
    sim->sample(state);
}
} // namespace demo
