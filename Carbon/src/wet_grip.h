#pragma once
#include "cycle.h"
// Carbon adaptation of the MW 1.0 wetness behavior; no MW memory addresses.
struct WetGrip {
 float wet=0;
 static float target(float rainPercent){return rainPercent<=5?0.f:rainPercent>=85?1.f:(rainPercent-5.f)/80.f;}
 void tick(float rainPercent,float dt,bool drive,int soak,int dry){
  if(!drive){wet=0;return;}
  float t=target(rainPercent),step=dt/clampi(t>wet?soak:dry,1,60);
  if(t>wet){wet+=step;if(wet>t)wet=t;}else if(t<wet){wet-=step;if(wet<t)wet=t;}
 }
 float scale(int percent)const{return 1.f-wet*(100-clampi(percent,50,100))*.01f;}
};
