#include "traffic_signal.h"
#include <algorithm>
#include <cmath>
namespace nexus {
namespace {
constexpr float kCycleSeconds=18.0f;
constexpr float kStopDistance=7.0f;
constexpr float kApproachDistance=14.0f;
}
bool IsTrafficSignalGreen(int direction,float cycleSeconds) {
    if(!std::isfinite(cycleSeconds)||direction==0)return false;
    float phase=std::fmod(cycleSeconds,kCycleSeconds);
    if(phase<0.0f)phase+=kCycleSeconds;
    if(direction>0)return phase<8.0f;
    return phase>=9.0f&&phase<17.0f;
}
float TrafficApproachSpeed(float distanceToStop,int direction,
                           float cycleSeconds,float cruiseSpeed) {
    if(!std::isfinite(cruiseSpeed)||cruiseSpeed<=0.0f)return 0.0f;
    cruiseSpeed=std::clamp(cruiseSpeed,0.0f,30.0f);
    if(!std::isfinite(distanceToStop)||distanceToStop<0.0f)return 0.0f;
    if(IsTrafficSignalGreen(direction,cycleSeconds)||distanceToStop>=kApproachDistance)
        return cruiseSpeed;
    if(distanceToStop<=kStopDistance)return 0.0f;
    const float alpha=(distanceToStop-kStopDistance)/(kApproachDistance-kStopDistance);
    return cruiseSpeed*std::clamp(alpha,0.0f,1.0f);
}
} // namespace nexus
