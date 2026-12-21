#include "ramp_system.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    using namespace nexus;
    Ramp r; r.x = 0.0f; r.z = -50.0f; r.yaw = 0.0f; r.length = 9.0f; r.width = 5.0f; r.height = 1.8f;
    assert(RampSurfaceHeight(r, 0.0f, -49.0f) == 0.0f);
    assert(std::fabs(RampSurfaceHeight(r, 0.0f, -54.5f) - 0.9f) < 1e-4f);
    assert(std::fabs(RampSurfaceHeight(r, 0.0f, -58.99f) - 1.8f) < 0.01f);
    assert(RampSurfaceHeight(r, 0.0f, -59.5f) == 0.0f);
    assert(RampSurfaceHeight(r, 3.0f, -54.0f) == 0.0f);
    assert(std::fabs(RampSlope(r) - 0.2f) < 1e-6f);

    Ramp side = r; side.yaw = 1.57079632679f; side.x = 10.0f; side.z = 0.0f;
    assert(RampSurfaceHeight(side, 14.5f, 0.0f) > 0.8f);
    assert(RampSurfaceHeight(side, 5.0f, 0.0f) == 0.0f);

    RampField field;
    assert(RampAdd(field, r) && RampAdd(field, side) && field.count == 2);
    assert(RampFieldHeight(field, 0.0f, -54.5f) > 0.8f && RampFieldHeight(field, 100.0f, 100.0f) == 0.0f);
    for (int i = 0; i < 40; ++i) RampAdd(field, r);
    assert(field.count == kMaxRamps);

    AirborneState air; ResetAirborne(air);
    const float dt = 1.0f / 60.0f, speed = 25.0f;
    float z = -40.0f; bool tookOff = false, landed = false; float maxY = 0.0f, impact = 0.0f;
    for (int i = 0; i < 600; ++i) {
        z -= speed * dt;
        StepAirborne(air, RampSurfaceHeight(r, 0.0f, z), speed, dt);
        maxY = std::max(maxY, air.y);
        if (air.airborne) tookOff = true;
        if (air.justLanded) { landed = true; impact = air.landingImpact; break; }
    }
    assert(tookOff && landed);
    assert(maxY > 1.8f);
    assert(impact > 1.0f && impact < 16.5f);
    assert(!air.airborne && air.y == 0.0f);

    ResetAirborne(air);
    z = -50.0f; bool slowJump = false;
    for (int i = 0; i < 400; ++i) {
        z -= 3.0f * dt;
        StepAirborne(air, RampSurfaceHeight(r, 0.0f, z), 3.0f, dt);
        slowJump = slowJump || air.airborne;
    }
    assert(!slowJump && air.y == 0.0f);

    ResetAirborne(air);
    StepAirborne(air, NAN, NAN, 0.016f);
    StepAirborne(air, 0.0f, 10.0f, NAN);
    assert(std::isfinite(air.y) && std::isfinite(air.pitch) && std::isfinite(air.vy));
    std::cout << "Ramp system tests passed\n";
    return 0;
}
