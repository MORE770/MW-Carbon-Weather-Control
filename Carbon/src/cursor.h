#pragma once
struct MenuCursor {
 float x=0,y=0;
 int w=0,h=0;
 static float limit(float v,int extent){return v<0?0:v>extent-1?(float)(extent-1):v;}
 void bounds(int width,int height){
  if(width<1||height<1||(width==w&&height==h))return;
  if(w>0&&h>0){x*=float(width)/w;y*=float(height)/h;}
  w=width;h=height;place(x,y);
 }
 void place(float a,float b){if(w>0&&h>0){x=limit(a,w);y=limit(b,h);}}
 void move(float a,float b){place(x+a,y+b);}
};
