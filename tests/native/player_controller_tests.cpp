#include "player_controller.h"
#include "track_world.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
int main(){
 nexus::PlayerState s; nexus::ResetPlayer(s,0.0f,-20.0f,0.0f);
 assert(std::fabs(s.z+20.0f)<0.001f);
 nexus::PlayerInput in; in.forward=1.0f; nexus::StepPlayer(s,in,0.05f,0);
 assert(s.z< -20.0f && s.speed>0.0f && s.speed<=6.0f);
 const float z=s.z; nexus::StepPlayer(s,in,std::numeric_limits<float>::quiet_NaN(),0);
 assert(std::fabs(s.z-z)<0.0001f);
 in={}; in.lookDelta=0.25f; nexus::StepPlayer(s,in,0.016f,0); assert(s.yaw>0.0f);
 nexus::ResetPlayer(s,1000.0f,-100.0f,0.0f); in={}; nexus::StepPlayer(s,in,0.016f,0);
 assert(std::fabs(nexus::TrackLateralOffset(0,s.x,s.z))<=90.01f);
 const nexus::TrackSample city=nexus::SampleTrack(0,18.0f);
 const float normal=std::sqrt(1.0f+city.centerSlopePerProgress*city.centerSlopePerProgress);
 nexus::ResetPlayer(s,city.centerX+26.2f*normal,-18.0f,0.0f);
 in={}; nexus::StepPlayer(s,in,0.016f,0);
 const float resolvedLateral=nexus::TrackLateralOffset(0,s.x,s.z);
 assert(resolvedLateral>31.0f && resolvedLateral<34.0f);
 nexus::ResetPlayer(s,0.0f,0.0f,0.0f); in={}; in.forward=100.0f; in.strafe=100.0f;
 nexus::StepPlayer(s,in,0.05f,1);
 assert(std::isfinite(s.x)&&std::isfinite(s.z)&&s.z<=0.0f&&s.z>=-nexus::kTrackLengthMeters);
 // Releasing movement must decelerate smoothly instead of leaving residual speed.
 const float movingSpeed=s.speed;
 in={}; nexus::StepPlayer(s,in,0.05f,1);
 assert(s.speed>=0.0f && s.speed<movingSpeed);
 // Non-finite input must never poison the player transform.
 in.forward=std::numeric_limits<float>::infinity();
 in.strafe=std::numeric_limits<float>::quiet_NaN();
 in.lookDelta=std::numeric_limits<float>::quiet_NaN();
 nexus::StepPlayer(s,in,0.05f,1);
 assert(std::isfinite(s.x)&&std::isfinite(s.z)&&std::isfinite(s.yaw)&&std::isfinite(s.speed));
 // Excessive frame deltas are clamped; state remains within the playable route.
 in={}; in.forward=1.0f; nexus::StepPlayer(s,in,2.0f,1);
 assert(std::isfinite(s.x)&&std::isfinite(s.z)&&s.z<=0.0f&&s.z>=-nexus::kTrackLengthMeters);
 std::cout<<"Player controller tests passed\\n"; return 0;
}
