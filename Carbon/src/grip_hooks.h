#pragma once
// Carbon x86 wheel solver. All three groups install together or none.
static volatile float gripScale=1.f, longitudinalScale=1.f, rearScale=1.f;
static bool gripReady=false;
static void __declspec(naked) gripLimit(){
 __asm {
  fmul dword ptr [esi+0e8h]
  pushfd
  cmp dword ptr [gripScale],03f800000h
  je done
  fmul dword ptr [gripScale]
 done:
  popfd
  ret
 }
}
static void __declspec(naked) longDemand(){
 __asm {
  pushfd
  cmp dword ptr [longitudinalScale],03f800000h
  je done
  fld dword ptr [esi+0d8h]
  fdiv dword ptr [longitudinalScale]
  fstp dword ptr [esi+0d8h]
 done:
  popfd
  mov al,byte ptr [esi+124h]
  ret
 }
}
static void __declspec(naked) longForce(){
 __asm {
  fmul dword ptr [esi+0d8h]
  pushfd
  cmp dword ptr [longitudinalScale],03f800000h
  je done
  fmul dword ptr [longitudinalScale]
 done:
  popfd
  ret
 }
}
static void __declspec(naked) rearForce(){
 __asm {
  fmul dword ptr [esi+0d4h]
  pushfd
  cmp dword ptr [rearScale],03f800000h
  je done
  cmp dword ptr [esi+108h],1
  jne done
  fmul dword ptr [rearScale]
 done:
  popfd
  ret
 }
}
struct GripSite {uintptr_t address;void(*hook)();BYTE stock[6];};
static const GripSite gripSites[]={
 {0x6eebb9,gripLimit,{0xd8,0x8e,0xe8,0,0,0}},
 {0x6eedcc,gripLimit,{0xd8,0x8e,0xe8,0,0,0}},
 {0x6eefa3,gripLimit,{0xd8,0x8e,0xe8,0,0,0}},
 {0x6eedba,longDemand,{0x8a,0x86,0x24,0x01,0,0}},
 {0x6eef79,rearForce,{0xd8,0x8e,0xd4,0,0,0}},
 {0x6ef141,rearForce,{0xd8,0x8e,0xd4,0,0,0}},
 {0x6eef8b,longForce,{0xd8,0x8e,0xd8,0,0,0}},
 {0x6ef153,longForce,{0xd8,0x8e,0xd8,0,0,0}}
};
static bool installGrip(){
 const BYTE axle[]={0xd1,0xf9,0x89,0x86,0x10,0x01,0,0};
 const BYTE index[]={0x89,0x8e,0x08,0x01,0,0};
 if(memcmp((void*)0x6ee8ab,axle,sizeof axle)||memcmp((void*)0x6ee8de,index,sizeof index))return false;
 for(auto& s:gripSites)if(memcmp((void*)s.address,s.stock,6))return false;
 // Ensure both solver branches match; operand matches alone are insufficient.
 const BYTE branch[]={0x84,0xc0,0x0f,0x84,0xd4,0x01,0,0};
 const BYTE lateral[]={0xd9,0x81,0xf0,0,0,0};
 const BYTE longitudinal[]={0xd9,0x81,0xec,0,0,0};
 if(memcmp((void*)0x6eedc0,branch,sizeof branch))return false;
 for(auto a:{0x6eef73u,0x6ef13bu})if(memcmp((void*)a,lateral,6))return false;
 for(auto a:{0x6eef85u,0x6ef14du})if(memcmp((void*)a,longitudinal,6))return false;
 DWORD old[2],unused; // sites cross exactly two 4KiB pages
 if(!VirtualProtect((void*)0x6ee000,0x1000,PAGE_EXECUTE_READWRITE,&old[0]))return false;
 if(!VirtualProtect((void*)0x6ef000,0x1000,PAGE_EXECUTE_READWRITE,&old[1])){VirtualProtect((void*)0x6ee000,0x1000,old[0],&unused);return false;}
 for(auto& s:gripSites){BYTE patch[6]={0xe8,0,0,0,0,0x90};uint32_t rel=(uint32_t)(uintptr_t)s.hook-(uint32_t)s.address-5;memcpy(patch+1,&rel,4);memcpy((void*)s.address,patch,6);}
 bool ok=FlushInstructionCache(GetCurrentProcess(),(void*)0x6ee000,0x2000)!=FALSE;
 if(!ok){for(auto& s:gripSites)memcpy((void*)s.address,s.stock,6);FlushInstructionCache(GetCurrentProcess(),(void*)0x6ee000,0x2000);}
 VirtualProtect((void*)0x6ee000,0x1000,old[0],&unused);VirtualProtect((void*)0x6ef000,0x1000,old[1],&unused);return ok;
}
