#pragma once
#include "cycle.h"
struct RainSurface {
 float value=0;
 void tick(float target,float dt,bool drive,int wetSeconds,int drySeconds){
  if(!drive){value=0;return;}
  float step=100.f*dt/(float)clampi(target>value?wetSeconds:drySeconds,1,60);
  if(value<target){value+=step;if(value>target)value=target;}
  else if(value>target){value-=step;if(value<target)value=target;}
 }
};

// Rain always uses the full native preset. The cycle value is only a transition envelope.
inline void tickNativeRain(Cycle& cycle,const Settings& saved,float dt,bool drive){
 Settings s=saved; s.lo=s.hi=100; cycle.tick(s,dt,drive);
}
