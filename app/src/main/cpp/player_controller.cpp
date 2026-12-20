#include "player_controller.h"
#include "track_world.h"
#include <algorithm>
#include <cmath>
namespace nexus {
namespace {
constexpr float kPi=3.14159265358979323846f;
float finiteOrZero(float v){return std::isfinite(v)?v:0.0f;}
float clampInput(float v){return std::clamp(finiteOrZero(v),-1.0f,1.0f);}
}
void ResetPlayer(PlayerState& s,float x,float z,float yaw){
 s=PlayerState{}; s.x=finiteOrZero(x); s.z=finiteOrZero(z);
 s.yaw=std::remainder(finiteOrZero(yaw),2.0f*kPi);
}
void StepPlayer(PlayerState& s,const PlayerInput& in,float dt,int trackId){
 if(!std::isfinite(dt)||dt<=0.0f)return;
 dt=std::clamp(dt,0.0f,0.05f); if(dt<=0.0f)return;
 s.x=finiteOrZero(s.x); s.z=std::clamp(finiteOrZero(s.z),-kTrackLengthMeters,0.0f);
 s.yaw=std::remainder(finiteOrZero(s.yaw),2.0f*kPi);
 s.speed=std::clamp(finiteOrZero(s.speed),0.0f,6.0f); s.walkPhase=finiteOrZero(s.walkPhase);
 s.yaw=std::remainder(s.yaw+std::clamp(finiteOrZero(in.lookDelta),-0.65f,0.65f),2.0f*kPi);
 float f=clampInput(in.forward), r=clampInput(in.strafe);
 const float len=std::sqrt(f*f+r*r);
 if(len>1.0f){f/=len;r/=len;}
 const float target=5.2f*std::min(1.0f,std::sqrt(f*f+r*r));
 const float response=target>s.speed?10.0f:13.0f;
 s.speed+=(target-s.speed)*std::min(1.0f,response*dt);
 const float sy=std::sin(s.yaw), cy=std::cos(s.yaw);
 s.x+=(sy*f+cy*r)*s.speed*dt;
 s.z=std::clamp(s.z+(-cy*f+sy*r)*s.speed*dt,-kTrackLengthMeters,0.0f);
 const TrackSample sample=SampleTrack(trackId,TrackProgressFromZ(s.z));
 const float normalScale=1.0f/std::sqrt(1.0f+sample.centerSlopePerProgress*sample.centerSlopePerProgress);
 const float lateral=(s.x-sample.centerX)*normalScale;
 const float roamLimit=trackId==0?90.0f:72.0f;
 s.x=sample.centerX+std::clamp(lateral,-roamLimit,roamLimit)/normalScale;
 if(trackId==0 && ResolveCityBuildingCollision(s.x,s.z)) s.speed*=0.18f;
 if(s.speed>0.08f)s.walkPhase=std::remainder(s.walkPhase+s.speed*dt*2.35f,2.0f*kPi);
}
}  // namespace nexus
