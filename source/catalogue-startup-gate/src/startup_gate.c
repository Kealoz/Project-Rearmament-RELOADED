#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "pins.h"

/* Standalone timing experiment, NOT a second catalogue implementation.
 * HellForge itself performs StateMoves and publishes its layout to the backend.
 * Start an early, finite installer while other mod initializers still run.
 * If caught, state constructors wait at ENTRY, before allocation-size constants
 * are loaded. Never hold at the allocator itself with an old size in RDX.
 * Both native entry detours preserve registers/flags/stack arguments and tail
 * jump through SDK-managed chains. No allocation-size or catalogue writes.
 * GAME_LOADED is emitted after all mod initializers and HellForge StateMoves.
 * It is not a promise that every other mod's GAME_LOADED callback has finished.
 */
#define STATE_RVA 0x3326340u
#ifndef WAIT_MS
#define WAIT_MS 20000u
#endif
#ifndef PROBE_MS
#define PROBE_MS 60000u
#endif
static const HfApi* gate_api;
static HfMod* gate_mod;
static HANDLE gate_release;
static PVOID volatile gate_game;
static volatile LONG gate_loaded,gate_closing,gate_disabled,gate_hits,gate_timeouts,gate_armed;
__attribute__((used)) static void* gate_original_main;
__attribute__((used)) static void* gate_original_alt;

static LONG current(volatile LONG* value){return InterlockedCompareExchange(value,0,0);}
static unsigned layout_capacity(void){
 uint32_t n=0;unsigned char op=0;uintptr_t game=(uintptr_t)InterlockedCompareExchangePointer(&gate_game,NULL,NULL);
 if(!game||gate_api->read(game+0x107ea50u,&op,1)||op!=0xb8||gate_api->read(game+0x107ea51u,&n,4))return 0;
 return n;
}
__attribute__((used,noinline)) static void gate_wait(void){
 DWORD error=GetLastError();
 if(!current(&gate_loaded)&&!current(&gate_closing)&&!current(&gate_disabled)){
  LONG hit=InterlockedIncrement(&gate_hits);ULONGLONG before=GetTickCount64();
  if(hit==1)gate_api->log(gate_mod,"Startup gate ENTERED: holding native state creation at entry, up to %u ms; waiting for HellForge GAME_LOADED after mod initialization and StateMoves",WAIT_MS);
  DWORD result=WaitForSingleObject(gate_release,WAIT_MS);
  if(result!=WAIT_OBJECT_0){InterlockedIncrement(&gate_timeouts);InterlockedExchange(&gate_disabled,1);SetEvent(gate_release);gate_api->log(gate_mod,"Startup gate TIMEOUT/WAIT FAILURE (%u) after %llu ms; continuing normal startup without a fix. Keep the menu guard and retain logs",(unsigned)result,(unsigned long long)(GetTickCount64()-before));}
  else if(hit==1)gate_api->log(gate_mod,"Startup gate RELEASED after %llu ms: GAME_LOADED=%d, native capacity=%u, closing=%d, disabled=%d; no size or catalogue edits made",(unsigned long long)(GetTickCount64()-before),(int)current(&gate_loaded),layout_capacity(),(int)current(&gate_closing),(int)current(&gate_disabled));
 }
 SetLastError(error);
}

/* At function entry RSP%16==8. pushfq + sub224 provides aligned shadow space.
 * Restore flags LAST (add changes them), then leave the caller's stack intact.
 * Preserve the native entry contract rather than guessing its C parameters. */
#define GATE_ASM(next) \
 "pushfq\nsub $224,%rsp\n" \
 "mov %rax,32(%rsp)\nmov %rcx,40(%rsp)\nmov %rdx,48(%rsp)\nmov %r8,56(%rsp)\nmov %r9,64(%rsp)\nmov %r10,72(%rsp)\nmov %r11,80(%rsp)\n" \
 "movdqu %xmm0,96(%rsp)\nmovdqu %xmm1,112(%rsp)\nmovdqu %xmm2,128(%rsp)\nmovdqu %xmm3,144(%rsp)\nmovdqu %xmm4,160(%rsp)\nmovdqu %xmm5,176(%rsp)\n" \
 "call gate_wait\n" \
 "movdqu 96(%rsp),%xmm0\nmovdqu 112(%rsp),%xmm1\nmovdqu 128(%rsp),%xmm2\nmovdqu 144(%rsp),%xmm3\nmovdqu 160(%rsp),%xmm4\nmovdqu 176(%rsp),%xmm5\n" \
 "mov 32(%rsp),%rax\nmov 40(%rsp),%rcx\nmov 48(%rsp),%rdx\nmov 56(%rsp),%r8\nmov 64(%rsp),%r9\nmov 72(%rsp),%r10\nmov 80(%rsp),%r11\n" \
 "add $224,%rsp\npopfq\njmp *" next "(%rip)\n"
__attribute__((naked,noinline,used)) static void gate_main(void){__asm__ volatile(GATE_ASM("gate_original_main"));}
__attribute__((naked,noinline,used)) static void gate_alt(void){__asm__ volatile(GATE_ASM("gate_original_alt"));}

/* 1 installed, 0 not decoded yet, -1 missed/declined. No raw writes. */
static int try_arm(uintptr_t game){
 uintptr_t state=0;unsigned char bytes[sizeof gate_main_pin];
 if(!game)return 0;
 if(gate_api->read_code(game+0x4ee160u,bytes,sizeof gate_main_pin)||memcmp(bytes,gate_main_pin,sizeof gate_main_pin)||
    gate_api->read_code(game+0x4efe30u,bytes,sizeof gate_alt_pin)||memcmp(bytes,gate_alt_pin,sizeof gate_alt_pin))return 0;
 if(gate_api->read(game+STATE_RVA,&state,8))return 0;
 if(state){gate_api->log(gate_mod,"Startup gate MISSED: native state already allocated; no hooks or recovery attempted");return -1;}
 InterlockedExchangePointer(&gate_game,(void*)game);
 if(gate_api->hook_ex(gate_mod,game+0x4ee160u,(void*)gate_main,&gate_original_main,1000)||!gate_original_main){gate_api->log(gate_mod,"Startup gate DECLINED: first reviewed entry hook unavailable; normal startup retained");return -1;}
 InterlockedExchange(&gate_armed,1);
 if(gate_api->hook_ex(gate_mod,game+0x4efe30u,(void*)gate_alt,&gate_original_alt,1000)||!gate_original_alt){
  InterlockedExchange(&gate_disabled,1);SetEvent(gate_release);gate_api->log(gate_mod,"Startup gate DECLINED: alternate entry unavailable; any partial entry hook is pass-through only");return -1;
 }
 InterlockedExchange(&gate_armed,2);
 gate_api->log(gate_mod,"Startup gate ARMED: two reviewed state-constructor entries; no content, field, package or frame hooks; waiting for actual entry/result");return 1;
}
static DWORD WINAPI installer(void* unused){
 (void)unused;ULONGLONG began=GetTickCount64();
 while(!current(&gate_loaded)&&!current(&gate_closing)&&GetTickCount64()-began<PROBE_MS){
  HMODULE module=GetModuleHandleW(L"game.dll");
  if(module){int result=try_arm((uintptr_t)module);if(result)return 0;}
  if(WaitForSingleObject(gate_release,1)==WAIT_OBJECT_0)break;
 }
 gate_api->log(gate_mod,"Startup gate installer ended: armed=%d, entered=%d, GAME_LOADED=%d. A non-entered gate is NOT evidence of a fix",(int)current(&gate_armed),(int)current(&gate_hits),(int)current(&gate_loaded));return 0;
}
static void game_loaded(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)user;if(event!=HF_EVENT_GAME_LOADED)return;
 InterlockedExchange(&gate_loaded,1);SetEvent(gate_release);
 gate_api->log(gate_mod,"Startup gate milestone: all mod initializers completed, HellForge GAME_LOADED delivered; armed=%d, intercepted=%d, native capacity=%u. Verify loader StateMoves and backend admission logs",(int)current(&gate_armed),(int)current(&gate_hits),layout_capacity());
}
static void session_end(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;InterlockedExchange(&gate_closing,1);SetEvent(gate_release);}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod){
 if(!api||api->version<20||api->size<sizeof(HfApi)||!api->build_id||strcmp(api->build_id(),"25480438")||!api->read||!api->read_code||!api->hook_ex||!api->on||!api->log)return 1;
 gate_api=api;gate_mod=mod;gate_release=CreateEventW(NULL,TRUE,FALSE,NULL);if(!gate_release)return 1;
 if(api->on(mod,HF_EVENT_GAME_LOADED,game_loaded,NULL)){CloseHandle(gate_release);gate_release=NULL;return 1;}
 if(api->on(mod,HF_EVENT_SESSION_END,session_end,NULL))api->log(mod,"Startup gate: session-end listener unavailable; finite waits still apply");
 HANDLE thread=CreateThread(NULL,0,installer,NULL,0,NULL);
 if(!thread){CloseHandle(gate_release);gate_release=NULL;return 1;}CloseHandle(thread);
 api->log(mod,"Experimental startup gate initialized EARLY; no game function resolved through SDK before GAME_LOADED. This prototype can miss an already-running constructor; keep four-pack safety protection enabled");return 0;
}
