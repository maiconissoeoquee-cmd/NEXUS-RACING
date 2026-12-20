#include "vehicle_physics.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using namespace nexus;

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
    for (int i = 0; i < 160; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(std::fabs(state.lateralSpeed) < 2.0f);

    // Non-finite controls must never poison the simulation state.
    state = VehicleState{};
    input = DriveInput{};
    input.steering = std::numeric_limits<float>::quiet_NaN();
    input.throttle = std::numeric_limits<float>::infinity();
    input.brake = -std::numeric_limits<float>::infinity();
    input.handbrake = std::numeric_limits<float>::quiet_NaN();
    for (int i = 0; i < 20; ++i) StepVehicle(state, input, 0, 0.02f);
    assert(std::isfinite(state.x) && std::isfinite(state.z));
    assert(std::isfinite(state.speed) && std::isfinite(state.yaw));
    assert(state.speed >= 0.0f && state.speed <= MaxSpeedForVehicle(0));

    const VehicleState beforeInvalidDelta = state;
    StepVehicle(state, DriveInput{}, 0, std::numeric_limits<float>::quiet_NaN());
    assert(state.x == beforeInvalidDelta.x && state.z == beforeInvalidDelta.z);
    assert(state.speed == beforeInvalidDelta.speed);

    // A corrupted persisted state is recovered instead of propagating NaNs.
    state.x = std::numeric_limits<float>::quiet_NaN();
    state.yaw = std::numeric_limits<float>::infinity();
    state.speed = std::numeric_limits<float>::infinity();
    StepVehicle(state, DriveInput{}, 1, 0.016f);
    assert(std::isfinite(state.x) && std::isfinite(state.yaw));
    assert(std::isfinite(state.speed) && state.speed <= MaxSpeedForVehicle(1));

    std::cout << "NEXUS vehicle physics tests passed\n";
    return 0;
}
