#include "vehicle_physics.h"

#include <cassert>
#include <cmath>
#include <iostream>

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

    std::cout << "NEXUS vehicle physics tests passed\n";
    return 0;
}
