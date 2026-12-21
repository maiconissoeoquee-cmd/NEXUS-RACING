#pragma once

#include <array>

namespace nexus {

struct DriveInput {
    float steering = 0.0f;   // -1 left, +1 right
    float throttle = 0.0f;   // 0..1
    float brake = 0.0f;      // 0..1
    float handbrake = 0.0f;  // 0..1
};

struct TrackBounds {
    float minX = -11.2f;
    float maxX = 11.2f;
    float minZ = -1000000.0f;
    float maxZ = 1000000.0f;
    float restitution = 0.12f;
    float tangentialDamping = 0.78f;
    bool followTrackCenterline = false;
    int trackId = 0;
    float roadHalfWidthMeters = 11.2f;
    bool cityBuildingCollision = false;
};

struct VehicleTuning {
    float massKg = 1550.0f;
    float maxSpeedMps = 72.0f;
    float accelerationMps2 = 18.5f;
    float brakeDecelerationMps2 = 31.0f;
    float wheelbaseMeters = 2.78f;
    float frontWeightBias = 0.56f;
    float tireGrip = 1.03f;
    float maxSteerAngleRad = 0.48f;
    float centerOfGravityHeightMeters = 0.56f;
    float trackWidthMeters = 1.64f;
    float suspensionFrequencyHz = 2.15f;
    float suspensionDampingRatio = 0.84f;
};

struct VehicleState {
    float x = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float speed = 0.0f;             // m/s, forward speed
    float lateralSpeed = 0.0f;      // m/s in vehicle-local right axis
    float yawRate = 0.0f;            // rad/s
    float driftAngle = 0.0f;         // degrees
    float bodyPitch = 0.0f;          // radians, nose-up positive
    float bodyPitchRate = 0.0f;
    float bodyRoll = 0.0f;           // radians, right-side-down positive
    float bodyRollRate = 0.0f;
    std::array<float, 4> suspensionCompression{{0.12f, 0.12f, 0.12f, 0.12f}};
    std::array<float, 4> suspensionVelocity{{0.0f, 0.0f, 0.0f, 0.0f}};
    float frontSlipAngle = 0.0f;
    float rearSlipAngle = 0.0f;
    float frontLateralAcceleration = 0.0f;
    float rearLateralAcceleration = 0.0f;
    float collisionImpulse = 0.0f;   // m/s of normal velocity removed at last contact
    int gear = 1;
    bool drifting = false;
    bool collided = false;
};

// Deterministic, frame-rate-independent vehicle model. Inputs and persisted state
// are sanitized before integration. Bounds represent the drivable region.
void StepVehicle(VehicleState& state, const DriveInput& input, int vehicleId,
                 float dt, const TrackBounds& bounds = TrackBounds{});
// Multiplicadores de upgrade (motor/pneus/freios). Padrao 1.0 = carro de fabrica.
struct VehicleUpgradeScale { float acceleration = 1.0f; float maxSpeed = 1.0f; float grip = 1.0f; float brake = 1.0f; };
void SetVehicleUpgradeScale(const VehicleUpgradeScale& scale);
VehicleTuning TuningForVehicle(int vehicleId);
float MaxSpeedForVehicle(int vehicleId);

} // namespace nexus
