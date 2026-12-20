#include "vehicle_physics.h"

#include <algorithm>
#include <cmath>

namespace nexus {
namespace {
constexpr float kPi = 3.14159265358979323846f;
float FiniteOrZero(float value) { return std::isfinite(value) ? value : 0.0f; }
float ClampInput(float value) { return std::clamp(FiniteOrZero(value), 0.0f, 1.0f); }
float ClampSteering(float value) { return std::clamp(FiniteOrZero(value), -1.0f, 1.0f); }
}

float MaxSpeedForVehicle(int vehicleId) {
    switch (vehicleId) {
        case 1: return 78.0f; // lightweight performance coupe
        case 2: return 66.0f; // high-torque street car
        default: return 72.0f; // sport sedan
    }
}

void StepVehicle(VehicleState& state, const DriveInput& rawInput, int vehicleId, float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.05f);
    const float maxSpeed = MaxSpeedForVehicle(vehicleId);

    // Recover deterministically if corrupted input/state reaches the simulation.
    state.x = FiniteOrZero(state.x);
    state.z = FiniteOrZero(state.z);
    state.yaw = std::remainder(FiniteOrZero(state.yaw), 2.0f * kPi);
    state.speed = std::clamp(FiniteOrZero(state.speed), 0.0f, maxSpeed);
    state.lateralSpeed = std::clamp(FiniteOrZero(state.lateralSpeed),
                                    -maxSpeed * 0.75f, maxSpeed * 0.75f);
    state.yawRate = std::clamp(FiniteOrZero(state.yawRate), -8.0f, 8.0f);
    state.driftAngle = FiniteOrZero(state.driftAngle);

    DriveInput input;
    input.steering = ClampSteering(rawInput.steering);
    input.throttle = ClampInput(rawInput.throttle);
    input.brake = ClampInput(rawInput.brake);
    input.handbrake = ClampInput(rawInput.handbrake);

    const float acceleration = (vehicleId == 2 ? 21.0f : 18.5f) * input.throttle;
    const float serviceBrake = 31.0f * input.brake;
    const float handbrakeDrag = (state.speed > 5.0f ? 5.5f : 1.0f) * input.handbrake;
    const float aerodynamicDrag = 0.018f * state.speed * state.speed;
    const float rollingDrag = state.speed > 0.05f ? 0.75f : 0.0f;

    state.speed = std::clamp(state.speed +
        (acceleration - serviceBrake - handbrakeDrag - aerodynamicDrag - rollingDrag) * dt,
        0.0f, maxSpeed);

    const float speedSteerLimit = 0.48f / (1.0f + state.speed * 0.035f);
    const float steerAngle = input.steering * speedSteerLimit;
    const bool handbrakeActive = input.handbrake > 0.15f && state.speed > 6.0f;
    const float wheelbase = vehicleId == 1 ? 2.55f : 2.78f;
    const float rearGrip = handbrakeActive ? 0.34f : 1.0f;
    const float desiredYawRate = (state.speed / wheelbase) * std::tan(steerAngle) *
                                 (handbrakeActive ? 1.28f : 1.0f);
    const float yawResponse = handbrakeActive ? 4.0f : 6.5f;
    state.yawRate += (desiredYawRate - state.yawRate) *
                     std::clamp(yawResponse * dt, 0.0f, 1.0f);

    if (handbrakeActive) {
        // The rear axle loses grip, allowing a controlled lateral slide under steering.
        const float lateralAcceleration = input.steering * state.speed * 0.72f *
                                           (1.0f - rearGrip);
        state.lateralSpeed += lateralAcceleration * dt;
        state.lateralSpeed *= std::exp(-0.72f * dt);
    } else {
        state.lateralSpeed *= std::exp(-3.8f * dt);
    }

    state.yaw += state.yawRate * dt;
    const float forwardX = std::sin(state.yaw);
    const float forwardZ = -std::cos(state.yaw);
    const float rightX = std::cos(state.yaw);
    const float rightZ = std::sin(state.yaw);
    state.x += (forwardX * state.speed + rightX * state.lateralSpeed) * dt;
    state.z += (forwardZ * state.speed + rightZ * state.lateralSpeed) * dt;

    const float safeForwardSpeed = std::max(1.0f, state.speed);
    state.driftAngle = std::atan2(state.lateralSpeed, safeForwardSpeed) *
                       (180.0f / kPi);
    state.drifting = state.speed > 8.0f && std::fabs(state.driftAngle) > 8.0f &&
                     (handbrakeActive || std::fabs(state.lateralSpeed) > 2.8f);

    const float speedKmh = state.speed * 3.6f;
    state.gear = speedKmh < 18.0f ? 1 : speedKmh < 45.0f ? 2 :
                 speedKmh < 78.0f ? 3 : speedKmh < 115.0f ? 4 :
                 speedKmh < 165.0f ? 5 : 6;
}

} // namespace nexus
