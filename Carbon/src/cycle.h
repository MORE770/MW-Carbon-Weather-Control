#pragma once
#include <stdint.h>
constexpr int kMinFogDensity=50;
struct Settings { int mode=2, lo=kMinFogDensity, hi=100, dryLo=2,dryHi=8,fogLo=1,fogHi=5,fadeIn=20,fadeOut=20,lang=0; };
inline int clampi(int v,int a,int b){return v<a?a:v>b?b:v;}
inline void normalize(Settings& s){s.mode=clampi(s.mode,0,2);s.lo=clampi(s.lo,kMinFogDensity,100);s.hi=clampi(s.hi,s.lo,100);s.dryLo=clampi(s.dryLo,1,60);s.dryHi=clampi(s.dryHi,s.dryLo,60);s.fogLo=clampi(s.fogLo,1,60);s.fogHi=clampi(s.fogHi,s.fogLo,60);s.fadeIn=clampi(s.fadeIn,1,60);s.fadeOut=clampi(s.fadeOut,1,60);s.lang=clampi(s.lang,0,1);}
struct Cycle {
 float value=0,target=0,remaining=0; bool active=false; int prev=-1; uint32_t rng=0x9e3779b9;
 int pick(int a,int b){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return a+(int)(rng%(uint32_t)(b-a+1));}
 void reset(){prev=-1;remaining=0;active=false;}
 void tick(const Settings& s,float dt,bool drive){
  if(!drive){value=target=0;reset();return;}
  if(prev!=s.mode){prev=s.mode;active=false;remaining=0;if(s.mode==2)remaining=(float)pick(s.dryLo,s.dryHi)*60;}
  if(s.mode==0)target=0;
  else if(s.mode==1)target=(float)s.hi;
  else {remaining-=dt;if(remaining<=0){active=!active;remaining=(float)(active?pick(s.fogLo,s.fogHi):pick(s.dryLo,s.dryHi))*60;target=active?(float)pick(s.lo,s.hi):0;}if(!active)target=0;else {if(target<s.lo)target=(float)s.lo;if(target>s.hi)target=(float)s.hi;}}
  float step=100*dt/(float)(target>value?s.fadeIn:s.fadeOut);if(value<target){value+=step;if(value>target)value=target;}else if(value>target){value-=step;if(value<target)value=target;}
 }
};
