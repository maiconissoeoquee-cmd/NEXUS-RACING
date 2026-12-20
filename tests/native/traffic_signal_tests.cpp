#include "traffic_signal.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
int main() {
    assert(nexus::IsTrafficSignalGreen(1,2.0f));
    assert(!nexus::IsTrafficSignalGreen(1,10.0f));
    assert(!nexus::IsTrafficSignalGreen(-1,2.0f));
    assert(nexus::IsTrafficSignalGreen(-1,12.0f));
    assert(!nexus::IsTrafficSignalGreen(0,12.0f));
    assert(!nexus::IsTrafficSignalGreen(1,std::numeric_limits<float>::quiet_NaN()));
    assert(std::fabs(nexus::TrafficApproachSpeed(20.0f,1,10.0f,12.0f)-12.0f)<0.001f);
    assert(nexus::TrafficApproachSpeed(5.0f,1,10.0f,12.0f)==0.0f);
    const float approach=nexus::TrafficApproachSpeed(10.5f,1,10.0f,14.0f);
    assert(approach>0.0f&&approach<14.0f);
    assert(nexus::TrafficApproachSpeed(5.0f,1,2.0f,12.0f)==12.0f);
    assert(nexus::TrafficApproachSpeed(5.0f,1,2.0f,
        std::numeric_limits<float>::quiet_NaN())==0.0f);
    std::cout<<"Traffic signal tests passed\n";
    return 0;
}
