#pragma once
namespace nexus {
bool IsTrafficSignalGreen(int direction, float cycleSeconds);
float TrafficApproachSpeed(float distanceToStop, int direction,
                           float cycleSeconds, float cruiseSpeed);
} // namespace nexus
