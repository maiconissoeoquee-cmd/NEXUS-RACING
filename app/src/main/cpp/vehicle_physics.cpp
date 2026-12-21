#include "vehicle_physics.h"
#include "track_world.h"

#include <algorithm>
#include <cmath>

namespace nexus {
namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kGravity = 9.81f;

float FiniteOrZero(float value) {
    return std::isfinite(value) ? value : 0.0f;
}
float ClampInput(float value) {
    return std::clamp(FiniteOrZero(value), 0.0f, 1.0f);
}
float ClampSteering(float value) {
    return std::clamp(FiniteOrZero(value), -1.0f, 1.0f);
}

void IntegrateSpring(float target, float dt, float frequency, float dampingRatio,
                     float& position, float& velocity, float minValue, float maxValue) {
    const float omega = 2.0f * kPi * frequency;
    const float acceleration = (target - position) * omega * omega
                             - 2.0f * dampingRatio * omega * velocity;
    velocity += acceleration * dt;
    position += velocity * dt;
    if (position < minValue) {
        position = minValue;
        if (velocity < 0.0f) velocity = 0.0f;
    } else if (position > maxValue) {
        position = maxValue;
        if (velocity > 0.0f) velocity = 0.0f;
    }
}

void ResolveBoundaryCollision(VehicleState& state, const TrackBounds& rawBounds) {
    if (rawBounds.followTrackCenterline) {
        const TrackSample sample = SampleTrack(rawBounds.trackId, TrackProgressFromZ(state.z));
        const float slope = sample.centerSlopePerProgress;
        const float normalLength = std::sqrt(1.0f + slope * slope);
        const float rightX = 1.0f / normalLength;
        const float rightZ = -slope / normalLength;
        const float forwardX = -slope / normalLength;
        const float forwardZ = -1.0f / normalLength;
        const float halfWidth = std::clamp(
            std::isfinite(rawBounds.roadHalfWidthMeters)
                ? rawBounds.roadHalfWidthMeters
                : kTrackRoadHalfWidthMeters,
            4.0f, 30.0f);
        const float vehicleMargin = 1.25f;
        const float safeOffset = halfWidth - vehicleMargin;
        float offset = (state.x - sample.centerX) * rightX;
        if (std::fabs(offset) > safeOffset) {
            const float side = offset >= 0.0f ? 1.0f : -1.0f;
            const float correction = side * safeOffset - offset;
            state.x += rightX * correction;
            state.z += rightZ * correction;

            const float carForwardX = std::sin(state.yaw);
            const float carForwardZ = -std::cos(state.yaw);
            const float carRightX = std::cos(state.yaw);
            const float carRightZ = std::sin(state.yaw);
            float velocityX = carForwardX * state.speed + carRightX * state.lateralSpeed;
            float velocityZ = carForwardZ * state.speed + carRightZ * state.lateralSpeed;
            float normalVelocity = velocityX * rightX + velocityZ * rightZ;
            float tangentVelocity = velocityX * forwardX + velocityZ * forwardZ;
            const float outwardVelocity = normalVelocity * side;
            state.collisionImpulse = outwardVelocity > 0.0f ? outwardVelocity : 0.0f;
            if (outwardVelocity > 0.0f) {
                const float restitution = std::clamp(FiniteOrZero(rawBounds.restitution), 0.0f, 0.5f);
                const float damping = std::clamp(FiniteOrZero(rawBounds.tangentialDamping), 0.0f, 1.0f);
                normalVelocity = -normalVelocity * restitution;
                tangentVelocity *= damping;
                state.yawRate *= 0.78f;
            }
            velocityX = forwardX * tangentVelocity + rightX * normalVelocity;
            velocityZ = forwardZ * tangentVelocity + rightZ * normalVelocity;
            state.speed = std::max(0.0f, velocityX * carForwardX + velocityZ * carForwardZ);
            state.lateralSpeed = velocityX * carRightX + velocityZ * carRightZ;
            state.collided = true;
        } else {
            state.collided = false;
            state.collisionImpulse = 0.0f;
        }
        return;
    }

    TrackBounds bounds = rawBounds;
    bounds.minX = FiniteOrZero(bounds.minX);
    bounds.maxX = std::isfinite(bounds.maxX) ? bounds.maxX : bounds.minX + 22.4f;
    bounds.minZ = std::isfinite(bounds.minZ) ? bounds.minZ : -1000000.0f;
    bounds.maxZ = std::isfinite(bounds.maxZ) ? bounds.maxZ : 1000000.0f;
    if (bounds.minX >= bounds.maxX) {
        bounds.minX = -11.2f;
        bounds.maxX = 11.2f;
    }
    if (bounds.minZ >= bounds.maxZ) {
        bounds.minZ = -1000000.0f;
        bounds.maxZ = 1000000.0f;
    }
    const float restitution = std::clamp(FiniteOrZero(bounds.restitution), 0.0f, 0.5f);
    const float tangentDamping = std::clamp(FiniteOrZero(bounds.tangentialDamping), 0.0f, 1.0f);

    const float forwardX = std::sin(state.yaw);
    const float forwardZ = -std::cos(state.yaw);
    const float rightX = std::cos(state.yaw);
    const float rightZ = std::sin(state.yaw);
    float velocityX = forwardX * state.speed + rightX * state.lateralSpeed;
    float velocityZ = forwardZ * state.speed + rightZ * state.lateralSpeed;
    bool changed = false;
    float largestImpulse = 0.0f;

    auto bounce = [&](float& normalVelocity, float& tangentVelocity, bool hit) {
        if (!hit) return;
        largestImpulse = std::max(largestImpulse, std::fabs(normalVelocity));
        normalVelocity = -normalVelocity * restitution;
        tangentVelocity *= tangentDamping;
        changed = true;
    };

    if (state.x < bounds.minX) {
        state.x = bounds.minX;
        bounce(velocityX, velocityZ, velocityX < 0.0f);
        changed = true;
    } else if (state.x > bounds.maxX) {
        state.x = bounds.maxX;
        bounce(velocityX, velocityZ, velocityX > 0.0f);
        changed = true;
    }
    if (state.z < bounds.minZ) {
        state.z = bounds.minZ;
        bounce(velocityZ, velocityX, velocityZ < 0.0f);
        changed = true;
    } else if (state.z > bounds.maxZ) {
        state.z = bounds.maxZ;
        bounce(velocityZ, velocityX, velocityZ > 0.0f);
        changed = true;
    }

    state.collided = changed;
    state.collisionImpulse = largestImpulse;
    if (changed) {
        const float newForward = velocityX * forwardX + velocityZ * forwardZ;
        const float newLateral = velocityX * rightX + velocityZ * rightZ;
        state.speed = std::clamp(newForward, 0.0f, 1000.0f);
        state.lateralSpeed = std::clamp(newLateral, -60.0f, 60.0f);
        const float impactDamping = std::clamp(1.0f - largestImpulse * 0.008f, 0.55f, 1.0f);
        state.yawRate *= impactDamping;
    }
}

} // namespace

static VehicleTuning BaseTuningForVehicle(int vehicleId) {
    switch (vehicleId) {
        case 1: // lighter performance coupe: quick turn-in and stronger tire grip
            return {1370.0f, 78.0f, 19.5f, 32.0f, 2.55f, 0.54f, 1.10f, 0.49f, 0.51f, 1.58f, 2.35f, 0.80f};
        case 2: // heavier high-torque street car: stronger launch, calmer steering
            return {1660.0f, 66.0f, 21.0f, 32.5f, 2.86f, 0.58f, 0.99f, 0.45f, 0.60f, 1.68f, 1.95f, 0.88f};
        default: // balanced sport sedan
            return {1550.0f, 72.0f, 18.5f, 31.0f, 2.78f, 0.56f, 1.03f, 0.47f, 0.56f, 1.64f, 2.15f, 0.84f};
    }
}

static VehicleUpgradeScale gUpgradeScale;

void SetVehicleUpgradeScale(const VehicleUpgradeScale& scale) {
    auto clampScale = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.5f, 2.0f) : 1.0f; };
    gUpgradeScale = {clampScale(scale.acceleration), clampScale(scale.maxSpeed), clampScale(scale.grip), clampScale(scale.brake)};
}

VehicleTuning TuningForVehicle(int vehicleId) {
    VehicleTuning t = BaseTuningForVehicle(vehicleId);
    t.accelerationMps2 *= gUpgradeScale.acceleration;
    t.maxSpeedMps *= gUpgradeScale.maxSpeed;
    t.tireGrip *= gUpgradeScale.grip;
    t.brakeDecelerationMps2 *= gUpgradeScale.brake;
    return t;
}

float MaxSpeedForVehicle(int vehicleId) {
    return TuningForVehicle(vehicleId).maxSpeedMps;
}

void StepVehicle(VehicleState& state, const DriveInput& rawInput, int vehicleId,
                 float dt, const TrackBounds& rawBounds) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.05f);
    if (dt <= 0.0f) return;
    const VehicleTuning tuning = TuningForVehicle(vehicleId);

    // Repair invalid values before they enter any trigonometric or integration path.
    state.x = FiniteOrZero(state.x);
    state.z = FiniteOrZero(state.z);
    state.yaw = std::remainder(FiniteOrZero(state.yaw), 2.0f * kPi);
    state.speed = std::clamp(FiniteOrZero(state.speed), 0.0f, tuning.maxSpeedMps);
    state.lateralSpeed = std::clamp(FiniteOrZero(state.lateralSpeed),
                                    -tuning.maxSpeedMps * 0.75f,
                                    tuning.maxSpeedMps * 0.75f);
    state.yawRate = std::clamp(FiniteOrZero(state.yawRate), -3.5f, 3.5f);
    state.driftAngle = FiniteOrZero(state.driftAngle);
    state.bodyPitch = std::clamp(FiniteOrZero(state.bodyPitch), -0.20f, 0.20f);
    state.bodyPitchRate = std::clamp(FiniteOrZero(state.bodyPitchRate), -2.0f, 2.0f);
    state.bodyRoll = std::clamp(FiniteOrZero(state.bodyRoll), -0.20f, 0.20f);
    state.bodyRollRate = std::clamp(FiniteOrZero(state.bodyRollRate), -2.0f, 2.0f);
    for (std::size_t i = 0; i < state.suspensionCompression.size(); ++i) {
        state.suspensionCompression[i] =
            std::clamp(FiniteOrZero(state.suspensionCompression[i]), 0.0f, 0.30f);
        state.suspensionVelocity[i] =
            std::clamp(FiniteOrZero(state.suspensionVelocity[i]), -3.0f, 3.0f);
    }

    DriveInput input;
    input.steering = ClampSteering(rawInput.steering);
    input.throttle = ClampInput(rawInput.throttle);
    input.brake = ClampInput(rawInput.brake);
    input.handbrake = ClampInput(rawInput.handbrake);

    const float previousSpeed = state.speed;
    const float engineDrag = 0.018f * state.speed * state.speed
                           + (state.speed > 0.05f ? 0.75f : 0.0f);
    const float handbrakeDrag = (state.speed > 5.0f ? 5.5f : 1.0f) * input.handbrake;
    const float massScale = 1550.0f / tuning.massKg;
    const float netLongitudinalAcceleration =
        tuning.accelerationMps2 * massScale * input.throttle
        - tuning.brakeDecelerationMps2 * massScale * input.brake
        - handbrakeDrag - engineDrag;
    state.speed = std::clamp(state.speed + netLongitudinalAcceleration * dt,
                             0.0f, tuning.maxSpeedMps);
    const float longitudinalAcceleration = (state.speed - previousSpeed) / dt;

    // Speed-sensitive steering avoids an abrupt high-speed steering response.
    const float steeringAngle = input.steering * tuning.maxSteerAngleRad
                              / (1.0f + state.speed * 0.075f);
    const bool handbrakeActive = input.handbrake > 0.15f && state.speed > 6.0f;

    // Bicycle-model axle slip angles feed saturating tire curves. The rear axle
    // deliberately loses grip under handbrake, but never produces unbounded force.
    const float frontAxle = tuning.wheelbaseMeters * (1.0f - tuning.frontWeightBias);
    const float rearAxle = tuning.wheelbaseMeters * tuning.frontWeightBias;
    const float safeSpeed = std::max(2.0f, state.speed);
    state.frontSlipAngle = steeringAngle
        - std::atan2(state.lateralSpeed + frontAxle * state.yawRate, safeSpeed);
    state.rearSlipAngle = -std::atan2(state.lateralSpeed - rearAxle * state.yawRate, safeSpeed);

    const float grip = tuning.tireGrip;
    const float rearGripScale = handbrakeActive ? 0.34f : 1.0f;
    const float frontGripLimit = grip * kGravity;
    const float rearGripLimit = grip * rearGripScale * kGravity;
    const float tireAuthority = std::clamp(std::max(state.speed, std::fabs(state.lateralSpeed)) / 3.0f,
                                           0.0f, 1.0f);
    state.frontLateralAcceleration = frontGripLimit
        * std::tanh(2.6f * state.frontSlipAngle) * tireAuthority;
    state.rearLateralAcceleration = rearGripLimit
        * std::tanh(2.6f * state.rearSlipAngle) * tireAuthority;

    const float frontLoadShare = tuning.frontWeightBias;
    const float rearLoadShare = 1.0f - frontLoadShare;
    const float lateralAcceleration =
        frontLoadShare * state.frontLateralAcceleration
        + rearLoadShare * state.rearLateralAcceleration;

    const float yawInertiaScale = std::max(0.5f,
        frontLoadShare * frontAxle * frontAxle
        + rearLoadShare * rearAxle * rearAxle);
    const float yawAcceleration =
        (frontAxle * frontLoadShare * state.frontLateralAcceleration
         - rearAxle * rearLoadShare * state.rearLateralAcceleration) / yawInertiaScale;
    state.yawRate += (yawAcceleration - state.yawRate * 0.42f) * dt;
    state.yawRate = std::clamp(state.yawRate, -3.2f, 3.2f);

    // Lateral velocity is expressed in the rotating vehicle frame.
    state.lateralSpeed += (lateralAcceleration - state.yawRate * state.speed) * dt;
    state.lateralSpeed *= std::exp(-(handbrakeActive ? 0.42f : 1.7f) * dt);
    state.lateralSpeed = std::clamp(state.lateralSpeed,
                                    -tuning.maxSpeedMps * 0.70f,
                                    tuning.maxSpeedMps * 0.70f);

    state.yaw += state.yawRate * dt;
    const float forwardX = std::sin(state.yaw);
    const float forwardZ = -std::cos(state.yaw);
    const float rightX = std::cos(state.yaw);
    const float rightZ = std::sin(state.yaw);
    state.x += (forwardX * state.speed + rightX * state.lateralSpeed) * dt;
    state.z += (forwardZ * state.speed + rightZ * state.lateralSpeed) * dt;

    ResolveBoundaryCollision(state, rawBounds);
    if (rawBounds.cityBuildingCollision && ResolveCityBuildingCollision(state.x, state.z)) {
        state.collisionImpulse = std::max(state.collisionImpulse, state.speed * 0.72f);
        state.speed *= 0.30f;
        state.lateralSpeed *= 0.30f;
        state.yawRate *= 0.62f;
        state.collided = true;
    }
    state.speed = std::clamp(state.speed, 0.0f, tuning.maxSpeedMps);
    state.lateralSpeed = std::clamp(state.lateralSpeed,
                                    -tuning.maxSpeedMps * 0.70f,
                                    tuning.maxSpeedMps * 0.70f);
    state.yawRate = std::clamp(state.yawRate, -3.2f, 3.2f);

    // Four independent spring-damper corners respond to braking, acceleration,
    // and lateral load transfer. Corner order: front-left, front-right,
    // rear-left, rear-right.
    const float longitudinalTransfer = std::clamp(
        -longitudinalAcceleration / kGravity
        * (tuning.centerOfGravityHeightMeters / tuning.wheelbaseMeters) * 0.86f,
        -0.075f, 0.075f);
    const float lateralTransfer = std::clamp(
        lateralAcceleration / kGravity
        * (tuning.centerOfGravityHeightMeters / tuning.trackWidthMeters) * 0.34f,
        -0.065f, 0.065f);
    const float baseCompression = 0.12f;
    const float targets[4] = {
        baseCompression + longitudinalTransfer + lateralTransfer,
        baseCompression + longitudinalTransfer - lateralTransfer,
        baseCompression - longitudinalTransfer + lateralTransfer,
        baseCompression - longitudinalTransfer - lateralTransfer
    };
    for (std::size_t i = 0; i < state.suspensionCompression.size(); ++i) {
        IntegrateSpring(targets[i], dt, tuning.suspensionFrequencyHz, tuning.suspensionDampingRatio,
                        state.suspensionCompression[i], state.suspensionVelocity[i],
                        0.015f, 0.285f);
    }

    const float frontAverage =
        0.5f * (state.suspensionCompression[0] + state.suspensionCompression[1]);
    const float rearAverage =
        0.5f * (state.suspensionCompression[2] + state.suspensionCompression[3]);
    const float leftAverage =
        0.5f * (state.suspensionCompression[0] + state.suspensionCompression[2]);
    const float rightAverage =
        0.5f * (state.suspensionCompression[1] + state.suspensionCompression[3]);
    const float targetPitch = std::clamp((rearAverage - frontAverage) * 0.55f, -0.14f, 0.14f);
    const float targetRoll = std::clamp((rightAverage - leftAverage) * 0.55f, -0.14f, 0.14f);
    IntegrateSpring(targetPitch, dt, 1.7f, 0.90f,
                    state.bodyPitch, state.bodyPitchRate, -0.16f, 0.16f);
    IntegrateSpring(targetRoll, dt, 1.7f, 0.90f,
                    state.bodyRoll, state.bodyRollRate, -0.16f, 0.16f);

    state.driftAngle = std::atan2(state.lateralSpeed, std::max(1.0f, state.speed))
                     * (180.0f / kPi);
    state.drifting = state.speed > 8.0f
                  && std::fabs(state.driftAngle) > 8.0f
                  && (handbrakeActive || std::fabs(state.lateralSpeed) > 2.8f);

    const float speedKmh = state.speed * 3.6f;
    state.gear = speedKmh < 18.0f ? 1 : speedKmh < 45.0f ? 2 :
                 speedKmh < 78.0f ? 3 : speedKmh < 115.0f ? 4 :
                 speedKmh < 165.0f ? 5 : 6;
}

} // namespace nexus
