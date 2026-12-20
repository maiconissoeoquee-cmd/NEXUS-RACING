#pragma once

namespace nexus {

struct DriveInput {
    float steering = 0.0f;   // -1 left, +1 right
    float throttle = 0.0f;   // 0..1
    float brake = 0.0f;      // 0..1
    float handbrake = 0.0f;  // 0..1
};

struct VehicleState {
    float x = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float speed = 0.0f;       // m/s
    float lateralSpeed = 0.0f; // m/s in vehicle-local right axis
    float yawRate = 0.0f;      // rad/s
    float driftAngle = 0.0f;   // degrees
    int gear = 1;
    bool drifting = false;
};

// Deterministic, frame-rate-independent arcade handling model. All input is clamped.
void StepVehicle(VehicleState& state, const DriveInput& input, int vehicleId, float dt);
float MaxSpeedForVehicle(int vehicleId);

} // namespace nexus
