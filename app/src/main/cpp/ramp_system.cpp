#include "ramp_system.h"

#include <algorithm>
#include <cmath>

namespace nexus {
namespace {
constexpr float kGravity = 9.81f;
float finiteOr(float v, float fallback) { return std::isfinite(v) ? v : fallback; }
}  // namespace

bool RampAdd(RampField& field, const Ramp& ramp) {
    if (field.count < 0 || field.count >= kMaxRamps) return false;
    field.ramps[field.count++] = ramp;
    return true;
}

float RampSlope(const Ramp& ramp) {
    return ramp.length > 0.01f ? ramp.height / ramp.length : 0.0f;
}

float RampSurfaceHeight(const Ramp& ramp, float worldX, float worldZ) {
    const float dx = worldX - ramp.x;
    const float dz = worldZ - ramp.z;
    const float fx = std::sin(ramp.yaw), fz = -std::cos(ramp.yaw);
    const float rx = std::cos(ramp.yaw), rz = std::sin(ramp.yaw);
    const float u = dx * fx + dz * fz;
    const float v = dx * rx + dz * rz;
    if (u < 0.0f || u > ramp.length || std::fabs(v) > ramp.width * 0.5f) return 0.0f;
    return ramp.height * (u / ramp.length);
}

float RampFieldHeight(const RampField& field, float worldX, float worldZ) {
    float best = 0.0f;
    for (int i = 0; i < std::min(field.count, kMaxRamps); ++i)
        best = std::max(best, RampSurfaceHeight(field.ramps[i], worldX, worldZ));
    return best;
}

void ResetAirborne(AirborneState& state, float groundY) {
    state = AirborneState{};
    state.y = groundY;
    state.lastGround = groundY;
}

void StepAirborne(AirborneState& state, float groundY, float forwardSpeed, float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.05f);
    groundY = std::max(0.0f, finiteOr(groundY, 0.0f));
    forwardSpeed = std::max(0.0f, finiteOr(forwardSpeed, 0.0f));
    state.justLanded = false;

    const float groundVyNow = (groundY - state.lastGround) / dt;
    state.lastGround = groundY;

    if (!state.airborne) {
        const bool groundDropped = groundY < state.y - 0.03f;
        if (groundDropped && state.groundVy > 0.8f && forwardSpeed > 7.0f) {
            // Passou do labio subindo: decola com a velocidade vertical que o chao tinha.
            state.airborne = true;
            state.vy = std::min(state.groundVy, 16.0f);
            state.airTime = 0.0f;
        } else {
            if (groundDropped) {
                state.groundVy *= 0.5f;
            } else {
                state.groundVy += (groundVyNow - state.groundVy) * std::min(1.0f, dt * 18.0f);
            }
            state.y = groundY;
            state.vy = 0.0f;
            const float targetPitch = std::atan2(state.groundVy, std::max(forwardSpeed, 4.0f));
            state.pitch += (targetPitch - state.pitch) * std::min(1.0f, dt * 10.0f);
            return;
        }
    }

    state.airTime += dt;
    state.vy -= kGravity * dt;
    state.y += state.vy * dt;
    const float targetPitch = std::atan2(state.vy, std::max(forwardSpeed, 4.0f));
    state.pitch += (targetPitch - state.pitch) * std::min(1.0f, dt * 3.5f);
    if (state.y <= groundY) {
        state.landingImpact = std::max(0.0f, -state.vy);
        state.justLanded = true;
        state.y = groundY;
        state.vy = 0.0f;
        state.groundVy = 0.0f;
        state.airborne = false;
        state.airTime = 0.0f;
    }
    state.pitch = std::clamp(state.pitch, -0.6f, 0.6f);
}

} // namespace nexus
