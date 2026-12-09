#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <commctrl.h>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <algorithm>
#include "weather_hotkey_win.h"
#include "cycle.h"
#include "cursor.h"
#include "rain.h"
#include "weather_status.h"
#include "wet_grip.h"
#include "grip_hooks.h"
static_assert(sizeof(void*)==4,"Build x86 only");
static HMODULE self; static wchar_t cfg[MAX_PATH];
static Settings weather[2]; static Cycle cycles[2]; // 0 rain, 1 fog
static RainSurface surface;
static WetGrip wetGrip;
static int gripPct=80,longPct=75,rearPct=78;
static int tab=0,lang=0,wetSeconds=5,drySeconds=30;
static bool rainReady=false,rainOwned=false;
static float rainBase[3]={1.f,.45f,1.f};
static const uintptr_t rainAddresses[]={0xA797D0,0xA79850,0xA798D4};
static const uintptr_t rainFlag=0xB74D20;
static const float dryReflection=.25f;
static Settings& selected(){return weather[tab];}
static int rows(){return tab==0?11:8;}
static bool visible=false,mini=false,owned=false;
static int px=30,py=45,pw=560,ph=590,drag=0,dx=0,dy=0,editing=-1,number=0,digits=0;
static MenuCursor cursor;
static HWND cursorWindow=nullptr;
static bool rawMouse=false,ownRawMouse=false,subclassed=false,absoluteMouse=false;
static HCURSOR previousCursor=nullptr;
static LONG rawX=0,rawY=0;
static bool oldMouse=false,keys[256]={}; static ULONGLONG last=0,saveAt=0;
static const uintptr_t fogFlag=0xB74D64, gameState=0xA99BBC;
static const uintptr_t addresses[]={0xA72C68,0xA72C6C,0xA72C64,0xA72C70,0xA72C84};
static const float original[]={212.f,200.f,.74f,.74f,.000862f};
static void paths(){GetModuleFileNameW(self,cfg,MAX_PATH);wchar_t* p=wcsrchr(cfg,L'\\');if(p)p[1]=0;wcscat_s(cfg,L"NFSC_WeatherControl.cfg");}
static bool readSettings(FILE* f,Settings& a){return fscanf_s(f,"%d %d %d %d %d %d %d %d %d",&a.mode,&a.lo,&a.hi,&a.dryLo,&a.dryHi,&a.fogLo,&a.fogHi,&a.fadeIn,&a.fadeOut)==9;}
static void save(){FILE* f=nullptr;_wfopen_s(&f,cfg,L"w");if(f){fprintf(f,"NFSCWC1\n");for(const auto& a:weather)fprintf(f,"%d %d %d %d %d %d %d %d %d\n",a.mode,a.lo,a.hi,a.dryLo,a.dryHi,a.fogLo,a.fogHi,a.fadeIn,a.fadeOut);fprintf(f,"%d %d %d %d %d %d %d %d\n",lang,tab,wetSeconds,drySeconds,px,py,pw,ph);fprintf(f,"%d %d %d\n",gripPct,longPct,rearPct);fclose(f);}saveAt=0;}
static void load(){
 weather[0].mode=2;weather[0].lo=weather[0].hi=100;weather[0].fogLo=1;weather[0].fogHi=3;weather[0].dryLo=1;weather[0].dryHi=4;
 FILE* f=nullptr;_wfopen_s(&f,cfg,L"r");if(f){char header[32]={};Settings a,b;int l,t,wet,dry,x,y,w,h;if(fscanf_s(f,"%31s",header,(unsigned)sizeof header)==1&&!strcmp(header,"NFSCWC1")&&readSettings(f,a)&&readSettings(f,b)&&fscanf_s(f,"%d %d %d %d %d %d %d %d",&l,&t,&wet,&dry,&x,&y,&w,&h)==8){weather[0]=a;weather[1]=b;lang=clampi(l,0,1);tab=clampi(t,0,1);wetSeconds=clampi(wet,1,60);drySeconds=clampi(dry,1,60);px=clampi(x,0,10000);py=clampi(y,0,10000);pw=clampi(w,500,850);ph=clampi(h,450,650);int g,lng,r;if(fscanf_s(f,"%d %d %d",&g,&lng,&r)==3){gripPct=clampi(g,50,100);longPct=clampi(lng,50,100);rearPct=clampi(r,50,100);}}fclose(f);}else{
  wchar_t old[MAX_PATH];wcscpy_s(old,cfg);wchar_t* p=wcsrchr(old,L'\\');if(p){p[1]=0;wcscat_s(old,L"NFSC_FogControl.cfg");_wfopen_s(&f,old,L"r");if(f){Settings a;int l;if(readSettings(f,a)&&fscanf_s(f,"%d",&l)==1){weather[1]=a;lang=clampi(l,0,1);}fclose(f);}}
 }
 for(auto& a:weather)normalize(a);
 // Old configuration files retain their layout, but rain intensity is no longer configurable.
 weather[0].lo=weather[0].hi=100;
}
static void setRain(float amount,float wet,bool drive){
 if(!rainReady)return;
 if(!drive){if(rainOwned){*(volatile DWORD*)rainFlag=0;for(int i=0;i<3;i++)*(volatile float*)rainAddresses[i]=rainBase[i];rainOwned=false;}return;}
 const float t=amount*.01f,w=wet*.01f;
 // Keep native force path active at zero so track-defined rain cannot override OFF.
 *(volatile float*)rainAddresses[0]=rainBase[0]*t;
 *(volatile float*)rainAddresses[1]=rainBase[1]*t;
 *(volatile float*)rainAddresses[2]=dryReflection+(rainBase[2]-dryReflection)*w;
 *(volatile DWORD*)rainFlag=1;
 rainOwned=true;
}
static void setFog(float value){
 // Same native preset at 100%. Lower values extend the fog range and attenuate scalar parameters.
 if(value<=0.001f){if(owned){*(volatile DWORD*)fogFlag=0;for(int i=0;i<5;i++)*(volatile float*)addresses[i]=original[i];owned=false;}else if(*(volatile DWORD*)fogFlag!=0){*(volatile DWORD*)fogFlag=0;}return;}
 float t=value*.01f;float range=1.f/std::max(.015f,t);*(volatile float*)addresses[0]=original[0]*range;*(volatile float*)addresses[1]=original[1]*range;for(int i=2;i<5;i++)*(volatile float*)addresses[i]=original[i]*t;
 *(volatile DWORD*)fogFlag=1;owned=true;
}
static int& val(int i){auto& s=selected();int* v[]={&s.lo,&s.hi,&s.dryLo,&s.dryHi,&s.fogLo,&s.fogHi,&s.fadeIn,&s.fadeOut,&wetSeconds,&drySeconds,&gripPct,&longPct,&rearPct};return *v[i+(tab==0?2:0)];}
static const wchar_t* fogRu[]={L"Плотность мин., %",L"Плотность макс., %",L"Без тумана мин., мин",L"Без тумана макс., мин",L"Туман мин., мин",L"Туман макс., мин",L"Появление, сек",L"Рассеивание, сек"};
static const wchar_t* fogEn[]={L"Min density, %",L"Max density, %",L"Clear min, min",L"Clear max, min",L"Fog min, min",L"Fog max, min",L"Fade in, sec",L"Fade out, sec"};
static const wchar_t* rainRu[]={L"Без дождя мин., мин",L"Без дождя макс., мин",L"Дождь мин., мин",L"Дождь макс., мин",L"Появление, сек",L"Прекращение, сек",L"Намокание, сек",L"Высыхание, сек",L"Общее сцепление, %",L"Продольное, %",L"Задняя ось (бок.), %"};
static const wchar_t* rainEn[]={L"Dry min, min",L"Dry max, min",L"Rain min, min",L"Rain max, min",L"Fade in, sec",L"Fade out, sec",L"Road wetting, sec",L"Road drying, sec",L"Wet grip, %",L"Longitudinal grip, %",L"Rear lateral grip, %"};
static int vmin(int i){return tab==0?(i>=8?50:1):(i<2?kMinFogDensity:1);}
static int vmax(int i){return (tab==0?i>=8:i<2)?100:60;}
static void dirty(){saveAt=GetTickCount64()+700;}
static void change(int i,int v){auto& s=selected();val(i)=clampi(v,vmin(i),vmax(i));i+=tab==0?2:0;if(i==0&&s.lo>s.hi)s.hi=s.lo;if(i==1&&s.hi<s.lo)s.lo=s.hi;if(i==2&&s.dryLo>s.dryHi)s.dryHi=s.dryLo;if(i==3&&s.dryHi<s.dryLo)s.dryLo=s.dryHi;if(i==4&&s.fogLo>s.fogHi)s.fogHi=s.fogLo;if(i==5&&s.fogHi<s.fogLo)s.fogLo=s.fogHi;normalize(s);dirty();}
static void commit(){if(editing>=0&&digits)change(editing,number);editing=-1;digits=number=0;}
static bool edge(int k){bool down=(GetAsyncKeyState(k)&0x8000)!=0;bool hit=down&&!keys[k];keys[k]=down;return hit;}
static bool in(int x,int y,int l,int t,int r,int b){return x>=l&&x<r&&y>=t&&y<b;}
static int rowY(int i){return 125+i*(ph-175)/rows();}
static int rowH(){return std::min(25,(ph-175)/rows()-1);}
// Only register a raw mouse if no other component has already registered one.
// If the existing receiver is this HWND (or the focused window), observe its messages.
static bool mouseRegistration(RAWINPUTDEVICE& mouse,bool& found){
 found=false;UINT n=0;
 if(GetRegisteredRawInputDevices(nullptr,&n,sizeof(RAWINPUTDEVICE))==(UINT)-1)return false;
 if(!n)return true;
 std::vector<RAWINPUTDEVICE> list(n);
 UINT count=GetRegisteredRawInputDevices(list.data(),&n,sizeof(RAWINPUTDEVICE));
 if(count==(UINT)-1)return false;
 for(UINT i=0;i<count;i++)if(list[i].usUsagePage==1&&list[i].usUsage==2){mouse=list[i];found=true;break;}
 return true;
}
static LRESULT CALLBACK cursorProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 if(w==cursorWindow&&visible&&GetForegroundWindow()==w){
  if(msg==WM_SETCURSOR&&LOWORD(lp)==HTCLIENT){SetCursor(nullptr);return TRUE;}
  if(msg==WM_INPUT&&rawMouse){
   RAWINPUT ri={};UINT n=sizeof ri;
   if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&ri,&n,sizeof(RAWINPUTHEADER))!=(UINT)-1&&ri.header.dwType==RIM_TYPEMOUSE){
    if(ri.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE){absoluteMouse=true;rawX=rawY=0;}
    else{absoluteMouse=false;rawX+=ri.data.mouse.lLastX;rawY+=ri.data.mouse.lLastY;}
   }
  }
 }
 if(msg==WM_NCDESTROY){RemoveWindowSubclass(w,cursorProc,id);subclassed=false;}
 return DefSubclassProc(w,msg,wp,lp);
}
static void endCursor(){
 HWND w=cursorWindow;if(!w)return;
 if(ownRawMouse){RAWINPUTDEVICE current={};bool found=false;
  if(mouseRegistration(current,found)&&found&&current.hwndTarget==w&&current.dwFlags==0){RAWINPUTDEVICE remove={1,2,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(&remove,1,sizeof remove);}
 }
 if(subclassed&&IsWindow(w))RemoveWindowSubclass(w,cursorProc,1);
 if(subclassed&&GetForegroundWindow()==w&&GetCursor()==nullptr)SetCursor(previousCursor);
 cursorWindow=nullptr;rawMouse=ownRawMouse=subclassed=absoluteMouse=false;rawX=rawY=0;
}
static void beginCursor(HWND w,int vw,int vh){
 cursorWindow=w;cursor.bounds(vw,vh);cursor.place((float)(px+std::min(pw/2,150)),(float)(py+18));
 rawX=rawY=0;absoluteMouse=false;previousCursor=GetCursor();
 // SetWindowSubclass is only supported on the owning window thread.
 if(GetWindowThreadProcessId(w,nullptr)==GetCurrentThreadId()){
  subclassed=SetWindowSubclass(w,cursorProc,1,0)!=FALSE;
  if(subclassed){RAWINPUTDEVICE current={};bool found=false;
   if(mouseRegistration(current,found)){
    if(found)rawMouse=current.hwndTarget==w||current.hwndTarget==nullptr;
    else{RAWINPUTDEVICE add={1,2,0,w};ownRawMouse=RegisterRawInputDevices(&add,1,sizeof add)!=FALSE;rawMouse=ownRawMouse;}
   }
  }
 }

}
static bool updateCursor(HWND w,int vw,int vh){
 if(!visible||GetForegroundWindow()!=w||vw<1||vh<1){endCursor();return false;}
 if(cursorWindow!=w){endCursor();beginCursor(w,vw,vh);}
 cursor.bounds(vw,vh);
 RECT r={};POINT pt={};
 if(!GetClientRect(w,&r)||r.right<=0||r.bottom<=0)return false;
 const float sx=float(vw)/r.right,sy=float(vh)/r.bottom;
 if(rawMouse&&!absoluteMouse){cursor.move(rawX*sx,rawY*sy);rawX=rawY=0;}
 else if(GetCursorPos(&pt)&&ScreenToClient(w,&pt)){cursor.place(pt.x*sx,pt.y*sy);rawX=rawY=0;}
 if(subclassed)SetCursor(nullptr);
 return true;
}
static void input(HWND w,int vw,int vh){
 HWND foreground=GetForegroundWindow();DWORD foregroundPid=0;bool focus=foreground==w;bool hotkeyFocus=foreground&&GetWindowThreadProcessId(foreground,&foregroundPid)&&foregroundPid==GetCurrentProcessId();if(weather_hotkey_pressed(hotkeyFocus)){commit();visible=!visible;drag=0;}
 bool click=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;bool hit=click&&!oldMouse;oldMouse=click;
 if(!visible||!focus||vw<500||vh<450){drag=0;endCursor();return;}
 if(!updateCursor(w,vw,vh))return;
 int x=(int)cursor.x,y=(int)cursor.y;
 pw=clampi(pw,500,std::max(500,std::min(850,vw)));ph=clampi(ph,450,std::max(450,std::min(650,vh)));px=clampi(px,0,std::max(0,vw-pw));py=clampi(py,0,std::max(0,vh-(mini?36:ph)));
 int a=x-px,b=y-py;
 if(hit){if(in(a,b,pw-31,0,pw,34)){commit();visible=false;endCursor();return;}if(in(a,b,pw-63,0,pw-31,34)){commit();mini=!mini;dirty();return;}
 if(in(a,b,0,0,pw-63,34)){commit();drag=1;dx=x-px;dy=y-py;}
 else if(!mini&&in(a,b,pw-18,ph-18,pw,ph)){commit();drag=2;dx=pw-a;dy=ph-b;}
 else if(!mini){int found=-1;for(int i=0;i<rows();i++){int yy=rowY(i);if(b>=yy&&b<yy+rowH()){found=i;break;}}
 if(found>=0){int i=found;if(in(a,b,pw-84,rowY(i),pw-44,rowY(i)+rowH())){commit();editing=i;number=0;digits=0;for(int k='0';k<='9';k++)keys[k]=(GetAsyncKeyState(k)&0x8000)!=0;for(int k=VK_NUMPAD0;k<=VK_NUMPAD9;k++)keys[k]=(GetAsyncKeyState(k)&0x8000)!=0;}else{commit();if(a>=pw-120&&a<pw-88)change(i,val(i)-1);else if(a>=pw-40&&a<pw-8)change(i,val(i)+1);else if(a>=205&&a<pw-130){drag=10+i;}}}
 else{commit();if(b>=40&&b<67){if(a>=12&&a<132){tab=0;dirty();}else if(a>=138&&a<258){tab=1;dirty();}else if(a>=pw-95&&a<pw-12){lang=1-lang;dirty();}}else if(b>=73&&b<99){auto& s=selected();if(a>=12&&a<92){s.mode=0;dirty();}else if(a>=98&&a<178){s.mode=1;dirty();}else if(a>=184&&a<264){s.mode=2;dirty();}}}}
 }
 if(!click)drag=0;else if(drag==1){px=clampi(x-dx,0,std::max(0,vw-pw));py=clampi(y-dy,0,std::max(0,vh-(mini?36:ph)));dirty();}else if(drag==2){pw=clampi(a+dx,500,std::max(500,std::min(850,vw-px)));ph=clampi(b+dy,450,std::max(450,std::min(650,vh-py)));dirty();}else if(drag>=10){int i=drag-10;change(i,vmin(i)+clampi(a-205,0,pw-335)*(vmax(i)-vmin(i))/std::max(1,pw-335));}
 if(editing>=0){for(int n=0;n<10;n++){bool k1=edge('0'+n),k2=edge(VK_NUMPAD0+n);if((k1||k2)&&digits<3){number=number*10+n;digits++;}}if(edge(VK_BACK)&&digits){number/=10;digits--;}if(edge(VK_RETURN))commit();if(edge(VK_ESCAPE)){editing=-1;digits=0;}}
}
static void rect(HDC dc,int l,int t,int r,int b,COLORREF c){RECT rc={l,t,r,b};HBRUSH h=CreateSolidBrush(c);FillRect(dc,&rc,h);DeleteObject(h);}
static void txt(HDC dc,int x,int y,const wchar_t* text,COLORREF col=RGB(231,235,241)){SetTextColor(dc,col);TextOutW(dc,x,y,text,(int)wcslen(text));}
static void button(HDC dc,int l,int t,int r,int b,const wchar_t* label,bool on=false){rect(dc,l,t,r,b,on?RGB(39,111,149):RGB(55,62,75));RECT rc={l,t,r,b};SetTextColor(dc,RGB(245,245,245));DrawTextW(dc,label,-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);}
static void paint(HDC dc,int height){
 rect(dc,0,0,pw,height,RGB(24,29,38));rect(dc,0,0,pw,35,RGB(41,52,67));txt(dc,12,8,L"NFSC Weather Control 1.0");button(dc,pw-63,3,pw-34,31,mini?L"+":L"-");button(dc,pw-31,3,pw-3,31,L"×");if(mini)return;
 auto& s=selected();auto& cycle=cycles[tab];
 button(dc,12,40,132,67,lang?L"Rain":L"Дождь",tab==0);button(dc,138,40,258,67,lang?L"Fog":L"Туман",tab==1);button(dc,pw-95,40,pw-12,67,lang?L"EN / RU":L"RU / EN");
 button(dc,12,73,92,99,L"OFF",s.mode==0);button(dc,98,73,178,99,L"ON",s.mode==1);button(dc,184,73,264,99,L"AUTO",s.mode==2);
 wchar_t buf[160];
 const auto status=weatherStatus(tab==1,lang!=0,tab!=0||rainReady,cycle.value,cycle.target);
 txt(dc,12,102,status,RGB(134,204,237));
 for(int i=0;i<rows();i++){int y=rowY(i);const auto labels=tab==0?(lang?rainEn:rainRu):(lang?fogEn:fogRu);txt(dc,12,y+2,labels[i]);int l=205,r=pw-130;rect(dc,l,y+10,r,y+16,RGB(65,76,90));int mark=l+(val(i)-vmin(i))*(r-l)/std::max(1,vmax(i)-vmin(i));rect(dc,l,y+10,mark,y+16,RGB(48,151,188));rect(dc,mark-4,y+5,mark+4,y+std::min(21,rowH()),RGB(202,231,244));button(dc,pw-120,y,pw-88,y+rowH(),L"-");button(dc,pw-84,y,pw-44,y+rowH(),L"",editing==i);button(dc,pw-40,y,pw-8,y+rowH(),L"+");if(editing==i){if(digits)swprintf_s(buf,L"%d_",number);else wcscpy_s(buf,L"_");}else swprintf_s(buf,L"%d",val(i));RECT rc={pw-84,y,pw-44,y+rowH()};SetTextColor(dc,RGB(255,255,255));DrawTextW(dc,buf,-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
 wchar_t combination[HK_TEXT_CAP]={};
 for(int i=0;weather_hotkey.text[i];++i)combination[i]=(wchar_t)(unsigned char)weather_hotkey.text[i];
 swprintf_s(buf,lang?L"%ls — close":L"%ls — закрыть",combination);txt(dc,12,ph-38,buf,RGB(161,176,192));
 if(s.mode==2){swprintf_s(buf,lang?L"Next phase: %d:%02d":L"До смены фазы: %d:%02d",(int)cycle.remaining/60,(int)cycle.remaining%60);txt(dc,12,ph-20,buf,RGB(161,176,192));}txt(dc,pw-19,ph-21,L"◢");
}
struct V{float x,y,z,rhw,u,v;};
static void draw(IDirect3DDevice9* d,const D3DVIEWPORT9& vp){
 int h=mini?35:ph;BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=pw;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;void* bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);if(!bmp||!bits){if(bmp)DeleteObject(bmp);DeleteDC(dc);return;}HGDIOBJ old=SelectObject(dc,bmp);HFONT font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");HGDIOBJ of=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);paint(dc,h);GdiFlush();
 IDirect3DTexture9* tex=nullptr;unsigned tw=1,th=1;while(tw<(unsigned)pw)tw*=2;while(th<(unsigned)h)th*=2;
 if(SUCCEEDED(d->CreateTexture(tw,th,1,0,D3DFMT_X8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr))){D3DLOCKED_RECT lr;if(SUCCEEDED(tex->LockRect(0,&lr,nullptr,0))){for(int y=0;y<h;y++)memcpy((char*)lr.pBits+y*lr.Pitch,(char*)bits+y*pw*4,pw*4);tex->UnlockRect(0);IDirect3DStateBlock9* sb=nullptr;if(SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL,&sb))){if(SUCCEEDED(sb->Capture())){
 d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);d->SetTexture(0,tex);d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_DISABLE);d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE);d->SetRenderState(D3DRS_ZENABLE,FALSE);d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_FOGENABLE,FALSE);d->SetRenderState(D3DRS_LIGHTING,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);float x=(float)px+vp.X-.5f,y=(float)py+vp.Y-.5f,u=(float)pw/tw,v=(float)h/th;V q[]={{x,y,0,1,0,0},{x+pw,y,0,1,u,0},{x,y+h,0,1,0,v},{x+pw,y+h,0,1,u,v}};d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,q,sizeof(V));sb->Apply();}sb->Release();}}tex->Release();}
 SelectObject(dc,of);DeleteObject(font);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
struct CursorVertex {float x,y,z,rhw;DWORD color;};
static void drawCursor(IDirect3DDevice9* d,const D3DVIEWPORT9& vp){
 if(!cursorWindow||!visible||GetForegroundWindow()!=cursorWindow)return;
 IDirect3DStateBlock9* sb=nullptr;
 if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&sb)))return;
 if(FAILED(sb->Capture())){sb->Release();return;}
 d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
 d->SetTexture(0,nullptr);d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_DISABLE);d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
 d->SetRenderState(D3DRS_ZENABLE,FALSE);d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_FOGENABLE,FALSE);d->SetRenderState(D3DRS_LIGHTING,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);d->SetRenderState(D3DRS_CLIPPLANEENABLE,0);
 // Arrow silhouette and inset, hotspot = upper-left tip. No textures or OS cursor resources.
 const float x=cursor.x+vp.X-.5f,y=cursor.y+vp.Y-.5f;
 const float scale=std::max(1.f,std::min(2.f,float(vp.Height)/720.f));
 auto v=[&](float a,float b,DWORD c)->CursorVertex{return {x+a*scale,y+b*scale,0,1,c};};
 const DWORD border=0xff10151d,fill=0xfff4f7fa;
 CursorVertex outline[]={v(0,0,border),v(0,23,border),v(6,17,border),v(0,0,border),v(6,17,border),v(20,17,border),v(6,14,border),v(10,26,border),v(15,24,border),v(6,14,border),v(15,24,border),v(11,14,border)};
 CursorVertex inside[]={v(2,5,fill),v(2,19,fill),v(6,15,fill),v(2,5,fill),v(6,15,fill),v(15,15,fill),v(8,15,fill),v(11,23,fill),v(12.5f,22.5f,fill),v(8,15,fill),v(12.5f,22.5f,fill),v(9.5f,15,fill)};
 d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,4,outline,sizeof(CursorVertex));d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,4,inside,sizeof(CursorVertex));
 sb->Apply();sb->Release();
}
static HRESULT WINAPI frame(IDirect3DDevice9* d){
 ULONGLONG now=GetTickCount64();float dt=last?std::min(.25f,(float)(now-last)/1000):0;last=now;
 bool drive=*(volatile DWORD*)gameState==6;D3DVIEWPORT9 vp={};D3DDEVICE_CREATION_PARAMETERS cp={};if(SUCCEEDED(d->GetViewport(&vp))&&SUCCEEDED(d->GetCreationParameters(&cp))){input(cp.hFocusWindow,(int)vp.Width,(int)vp.Height);if(visible&&vp.Width>=500&&vp.Height>=450){draw(d,vp);drawCursor(d,vp);}}else endCursor();
 tickNativeRain(cycles[0],weather[0],dt,drive);cycles[1].tick(weather[1],dt,drive);wetGrip.tick(cycles[0].value,dt,drive&&rainReady,wetSeconds,drySeconds);gripScale=gripReady?wetGrip.scale(gripPct):1.f;longitudinalScale=gripReady?wetGrip.scale(longPct):1.f;rearScale=gripReady?wetGrip.scale(rearPct):1.f;surface.value=wetGrip.wet*100.f;setRain(cycles[0].value,surface.value,drive);setFog(cycles[1].value);if(saveAt&&now>=saveAt)save();return d->EndScene();
}
static bool bytes(uintptr_t a,const void* b,size_t n){return memcmp((void*)a,b,n)==0;}
static DWORD WINAPI init(void*){
 paths();if((uintptr_t)GetModuleHandleW(nullptr)!=0x400000){return 0;}
 const BYTE hook[]={0xff,0x91,0xa8,0,0,0};const BYTE f1[]={0xa1,0x64,0x4d,0xb7,0,0x33,0xdb};const BYTE f2[]={0xa1,0x64,0x4d,0xb7,0,0x85,0xc0,0x74,0x75};
 if(!bytes(0x7313ef,hook,sizeof hook)||!bytes(0x7a0a4c,f1,sizeof f1)||!bytes(0x7d2339,f2,sizeof f2)){return 0;}
 for(int i=0;i<5;i++)if(memcmp((void*)addresses[i],&original[i],4)!=0){return 0;}
 const BYTE r1[]={0xa1,0x20,0x4d,0xb7,0,0x85,0xc0,0x56,0x8b,0xf1,0x74,0x0d};
 const BYTE r2[]={0xa1,0x20,0x4d,0xb7,0,0x85,0xc0,0x74,0x07};
 const BYTE r3[]={0x39,0x1d,0x20,0x4d,0xb7,0,0x74,0x0e};
 rainReady=bytes(0x7b3b60,r1,sizeof r1)&&bytes(0x7d7b80,r2,sizeof r2)&&bytes(0x7d83c3,r3,sizeof r3)&&*(volatile DWORD*)rainFlag==0;
 for(int i=0;i<3;i++)if(!std::isfinite(*(volatile float*)rainAddresses[i])||*(volatile float*)rainAddresses[i]<0.f||*(volatile float*)rainAddresses[i]>4.f)rainReady=false;else rainBase[i]=*(volatile float*)rainAddresses[i];

 load();weather_hotkey_load(self,L"NFSC_WeatherControl.ini");HMODULE pinned=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)self,&pinned)){return 0;}cycles[0].rng=(uint32_t)GetTickCount()|1;cycles[1].rng=(cycles[0].rng^0x9e3779b9u)|1;DWORD p;BYTE patch[6]={0xe8,0,0,0,0,0x90};uint32_t rel=(uint32_t)(uintptr_t)frame-0x7313f4;memcpy(patch+1,&rel,4);if(!VirtualProtect((void*)0x7313ef,6,PAGE_EXECUTE_READWRITE,&p)){return 0;}memcpy((void*)0x7313ef,patch,6);FlushInstructionCache(GetCurrentProcess(),(void*)0x7313ef,6);DWORD old;VirtualProtect((void*)0x7313ef,6,p,&old);gripReady=rainReady&&installGrip();return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){self=h;DisableThreadLibraryCalls(h);HANDLE t=CreateThread(nullptr,0,init,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
