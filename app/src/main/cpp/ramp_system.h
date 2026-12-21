#pragma once

namespace nexus {

// Rampa em cunha. Sobe na direcao da frente definida por yaw
// (frente = (sin yaw, 0, -cos yaw), igual ao resto do motor).
struct Ramp {
    float x = 0.0f;
    float z = 0.0f;       // centro da base da rampa (onde comeca a subir)
    float yaw = 0.0f;
    float length = 9.0f;
    float width = 5.0f;
    float height = 1.7f;  // altura no labio
};

constexpr int kMaxRamps = 16;
struct RampField {
    Ramp ramps[kMaxRamps];
    int count = 0;
};

bool RampAdd(RampField& field, const Ramp& ramp);
float RampSurfaceHeight(const Ramp& ramp, float worldX, float worldZ);   // 0 fora da rampa
float RampFieldHeight(const RampField& field, float worldX, float worldZ);
float RampSlope(const Ramp& ramp);

// Estado vertical do carro (a fisica principal continua plana em x/z).
struct AirborneState {
    float y = 0.0f;
    float vy = 0.0f;
    float pitch = 0.0f;          // radianos, nariz para cima positivo
    bool airborne = false;
    float airTime = 0.0f;
    float lastGround = 0.0f;
    float groundVy = 0.0f;
    float landingImpact = 0.0f;
    bool justLanded = false;
};

void ResetAirborne(AirborneState& state, float groundY = 0.0f);
void StepAirborne(AirborneState& state, float groundY, float forwardSpeed, float dt);

} // namespace nexus
