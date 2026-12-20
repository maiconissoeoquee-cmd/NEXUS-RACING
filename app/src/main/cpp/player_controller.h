#pragma once
namespace nexus {
struct PlayerState { float x=0.0f; float z=0.0f; float yaw=0.0f; float speed=0.0f; float walkPhase=0.0f; };
struct PlayerInput { float forward=0.0f; float strafe=0.0f; float lookDelta=0.0f; };
void ResetPlayer(PlayerState& state, float x, float z, float yaw);
void StepPlayer(PlayerState& state, const PlayerInput& input, float dt, int trackId);
}  // namespace nexus
