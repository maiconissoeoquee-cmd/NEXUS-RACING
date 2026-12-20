#include "vehicle_physics.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

namespace {
float FrontAverage(const nexus::VehicleState& state) {
    return 0.5f * (state.suspensionCompression[0] + state.suspensionCompression[1]);
}
float RearAverage(const nexus::VehicleState& state) {
    return 0.5f * (state.suspensionCompression[2] + state.suspensionCompression[3]);
}
float LeftAverage(const nexus::VehicleState& state) {
    return 0.5f * (state.suspensionCompression[0] + state.suspensionCompression[2]);
}
float RightAverage(const nexus::VehicleState& state) {
    return 0.5f * (state.suspensionCompression[1] + state.suspensionCompression[3]);
}
void AssertFinite(const nexus::VehicleState& state) {
    assert(std::isfinite(state.x) && std::isfinite(state.z));
    assert(std::isfinite(state.yaw) && std::isfinite(state.speed));
    assert(std::isfinite(state.lateralSpeed) && std::isfinite(state.yawRate));
    assert(std::isfinite(state.bodyPitch) && std::isfinite(state.bodyRoll));
    for (float value : state.suspensionCompression) assert(std::isfinite(value));
}
}

int main() {
    using namespace nexus;

    // Acceleration and service braking remain bounded and monotonic.
    VehicleState state;
    DriveInput input;
    input.throttle = 1.0f;
    for (int i = 0; i < 100; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(state.speed > 15.0f);
    assert(state.speed <= MaxSpeedForVehicle(0));

    const float cruisingSpeed = state.speed;
    input.throttle = 0.0f;
    input.brake = 1.0f;
    for (int i = 0; i < 30; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(state.speed < cruisingSpeed);

    // Handbrake can initiate a controlled slide and the car recovers grip later.
    state = VehicleState{};
    input = DriveInput{};
    input.throttle = 1.0f;
    for (int i = 0; i < 100; ++i) StepVehicle(state, input, 0, 0.02f);
    input.handbrake = 1.0f;
    input.steering = 0.85f;
    for (int i = 0; i < 80; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(std::fabs(state.driftAngle) > 8.0f);
    assert(state.drifting);
    assert(std::fabs(state.x) > 0.1f || std::fabs(state.z) > 0.1f);

    input.handbrake = 0.0f;
    input.steering = 0.0f;
    for (int i = 0; i < 180; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(std::fabs(state.lateralSpeed) < 3.5f);
    assert(!state.drifting);

    // Per-vehicle tuning: all three cars have unique, bounded performance profiles.
    for (int vehicleId = 0; vehicleId < 3; ++vehicleId) {
        VehicleState profileState;
        DriveInput fullThrottle;
        fullThrottle.throttle = 1.0f;
        for (int i = 0; i < 1600; ++i) StepVehicle(profileState, fullThrottle, vehicleId, 0.02f);
        assert(std::isfinite(profileState.speed));
        assert(profileState.speed <= MaxSpeedForVehicle(vehicleId));
        assert(profileState.speed > 0.0f);
        assert(profileState.gear >= 1 && profileState.gear <= 6);
        const VehicleTuning tuning = TuningForVehicle(vehicleId);
        assert(tuning.massKg > 1000.0f && tuning.wheelbaseMeters > 2.0f);
        assert(tuning.tireGrip > 0.8f && tuning.tireGrip < 1.3f);
    }
    assert(TuningForVehicle(0).wheelbaseMeters != TuningForVehicle(1).wheelbaseMeters);
    assert(TuningForVehicle(1).massKg != TuningForVehicle(2).massKg);

    // Mass-scaled engine output produces distinct launches for each profile.
    VehicleState launches[3];
    DriveInput launchInput;
    launchInput.throttle = 1.0f;
    for (int vehicleId = 0; vehicleId < 3; ++vehicleId) {
        for (int i = 0; i < 45; ++i) StepVehicle(launches[vehicleId], launchInput, vehicleId, 0.02f);
    }
    assert(launches[1].speed > launches[0].speed);
    assert(launches[2].speed > launches[0].speed);

    // Steering while parked cannot rotate the car using tire forces alone.
    VehicleState parked;
    DriveInput parkedSteering;
    parkedSteering.steering = 1.0f;
    for (int i = 0; i < 60; ++i) StepVehicle(parked, parkedSteering, 0, 0.02f);
    assert(std::fabs(parked.yaw) < 0.001f);

    // Braking transfers load toward the front axle (front suspension compresses).
    VehicleState braking;
    braking.speed = 28.0f;
    DriveInput brakeInput;
    brakeInput.brake = 1.0f;
    for (int i = 0; i < 18; ++i) StepVehicle(braking, brakeInput, 0, 0.016f);
    assert(FrontAverage(braking) > RearAverage(braking));
    assert(braking.bodyPitch < 0.0f);

    // Acceleration squat transfers load toward the rear axle.
    VehicleState accelerating;
    DriveInput throttleInput;
    throttleInput.throttle = 1.0f;
    for (int i = 0; i < 18; ++i) StepVehicle(accelerating, throttleInput, 0, 0.016f);
    assert(RearAverage(accelerating) > FrontAverage(accelerating));
    assert(accelerating.bodyPitch > 0.0f);

    // Cornering produces visible body roll and asymmetric left/right wheel travel.
    VehicleState cornering;
    cornering.speed = 24.0f;
    DriveInput turnInput;
    turnInput.steering = 1.0f;
    for (int i = 0; i < 35; ++i) StepVehicle(cornering, turnInput, 1, 0.016f);
    assert(std::fabs(cornering.bodyRoll) > 0.0005f);
    assert(std::fabs(LeftAverage(cornering) - RightAverage(cornering)) > 0.0005f);

    // Tire curves saturate at their grip limits instead of creating unlimited force.
    VehicleState saturated;
    saturated.speed = 30.0f;
    saturated.lateralSpeed = 35.0f;
    DriveInput fullTurn;
    fullTurn.steering = 1.0f;
    StepVehicle(saturated, fullTurn, 0, 0.016f);
    const float maxTireAcceleration = TuningForVehicle(0).tireGrip * 9.81f + 0.001f;
    assert(std::fabs(saturated.frontLateralAcceleration) <= maxTireAcceleration);
    assert(std::fabs(saturated.rearLateralAcceleration) <= maxTireAcceleration);
    assert(std::isfinite(saturated.frontSlipAngle) && std::isfinite(saturated.rearSlipAngle));

    // Road-edge collision clamps position, removes normal velocity, and reports impact.
    VehicleState wallImpact;
    wallImpact.x = 10.90f;
    wallImpact.yaw = 1.57079632679f; // facing +X
    wallImpact.speed = 20.0f;
    TrackBounds narrowTrack;
    narrowTrack.minX = -11.0f;
    narrowTrack.maxX = 11.0f;
    DriveInput coast;
    StepVehicle(wallImpact, coast, 0, 0.05f, narrowTrack);
    assert(wallImpact.collided);
    assert(wallImpact.collisionImpulse > 1.0f);
    assert(wallImpact.x <= narrowTrack.maxX);
    assert(wallImpact.speed < 20.0f);

    // Non-finite controls never poison the simulation.
    state = VehicleState{};
    input = DriveInput{};
    input.steering = std::numeric_limits<float>::quiet_NaN();
    input.throttle = std::numeric_limits<float>::infinity();
    input.brake = -std::numeric_limits<float>::infinity();
    input.handbrake = std::numeric_limits<float>::quiet_NaN();
    for (int i = 0; i < 20; ++i) StepVehicle(state, input, 0, 0.02f);
    AssertFinite(state);
    assert(state.speed >= 0.0f && state.speed <= MaxSpeedForVehicle(0));

    const VehicleState beforeInvalidDelta = state;
    StepVehicle(state, DriveInput{}, 0, std::numeric_limits<float>::quiet_NaN());
    assert(state.x == beforeInvalidDelta.x && state.z == beforeInvalidDelta.z);
    assert(state.speed == beforeInvalidDelta.speed);

    // Corrupted saved values are repaired before physics is advanced.
    state.x = std::numeric_limits<float>::quiet_NaN();
    state.yaw = std::numeric_limits<float>::infinity();
    state.speed = std::numeric_limits<float>::infinity();
    state.lateralSpeed = std::numeric_limits<float>::max();
    state.yawRate = std::numeric_limits<float>::max();
    state.bodyPitch = std::numeric_limits<float>::quiet_NaN();
    state.suspensionCompression[0] = std::numeric_limits<float>::infinity();
    StepVehicle(state, DriveInput{}, 1, 0.016f);
    AssertFinite(state);
    assert(state.speed <= MaxSpeedForVehicle(1));
    assert(std::fabs(state.lateralSpeed) <= MaxSpeedForVehicle(1) * 0.70f);
    assert(std::fabs(state.yawRate) <= 3.2f);

    std::cout << "NEXUS Stage 2 vehicle dynamics tests passed\n";
    return 0;
}
