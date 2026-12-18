#ifndef WEATHER_HOTKEY_WIN_H
#define WEATHER_HOTKEY_WIN_H
#include "weather_hotkey.h"
/* Read the actual file next to the loaded ASI, independent of CWD or
   Windows profile API encoding / caching. */
#if defined(_MSC_VER) || defined(__cplusplus)
typedef wchar_t HKWide;
#else
typedef unsigned short HKWide;
extern DWORD STDCALL GetModuleFileNameW(HINSTANCE, HKWide *, DWORD);
extern HANDLE STDCALL CreateFileW(const HKWide *,DWORD,DWORD,void *,DWORD,DWORD,HANDLE);
extern BOOL STDCALL ReadFile(HANDLE,void *,DWORD,DWORD *,void *);
extern DWORD STDCALL GetPrivateProfileIntW(const HKWide *,const HKWide *,int,const HKWide *);
#endif
static WeatherHotkey weather_hotkey={0x71,HK_CTRL,"Ctrl + F2"};
static int hotkey_previous;
static void weather_hotkey_load(HINSTANCE module,const HKWide *filename) {
    HKWide path[1024];
    unsigned char data[16384];
    DWORD n=GetModuleFileNameW(module,path,1024),i,got=0;
    HANDLE f;
    hk_load_value("Ctrl + F2",&weather_hotkey);
    hotkey_previous=0;
    if(!n||n>=1024)return;
    while(n&&path[n-1]!='\\'&&path[n-1]!='/')--n;
    if(!n)return;
    for(i=0;filename[i];++i){if(n+i>=1019)return;path[n+i]=filename[i];}
    n+=i;path[n]=0;
    f=CreateFileW(path,0x80000000u,7,0,3,0x80,0);
    if(f!=(HANDLE)(-1)){
        if(ReadFile(f,data,sizeof(data),&got,0)&&got<sizeof(data)){
            (void)hk_parse_ini(data,(unsigned)got,&weather_hotkey);
        }
        CloseHandle(f);
    }
}
static int weather_hotkey_down(int key){return ((unsigned short)GetAsyncKeyState(key)&0x8000u)!=0;}
static int weather_hotkey_pressed(int focus){
    int mods=((weather_hotkey_down(0x11)||weather_hotkey_down(0xa2)||weather_hotkey_down(0xa3))?HK_CTRL:0)|((weather_hotkey_down(0x10)||weather_hotkey_down(0xa0)||weather_hotkey_down(0xa1))?HK_SHIFT:0)|((weather_hotkey_down(0x12)||weather_hotkey_down(0xa4)||weather_hotkey_down(0xa5))?HK_ALT:0);
    return hk_edge(&weather_hotkey,weather_hotkey_down(weather_hotkey.key),mods,focus,&hotkey_previous);
}
#endif
