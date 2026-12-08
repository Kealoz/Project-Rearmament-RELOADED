#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
static int provider_present=1,alias=0;
static unsigned filters,writes;
static HfWeaponCustomization own,native;
static uint64_t own_entity;
static unsigned defaults(uint32_t weapon,uint32_t* out,unsigned cap){assert((weapon==0xdd643a42u||weapon==0x6e3e3751u)&&cap==2);out[0]=100;out[1]=103;return 2;}
static HMODULE fake_module(LPCWSTR name){assert(!wcscmp(name,L"rearmed_attachments.dll"));return provider_present?(HMODULE)1:NULL;}
static FARPROC fake_proc(HMODULE module,LPCSTR name){assert(module==(HMODULE)1&&!strcmp(name,"rearmed_side_defaults_v1"));return(FARPROC)(void*)defaults;}
#define GetModuleHandleW fake_module
#define GetProcAddress fake_proc
#include "../src/menus.c"
#undef GetModuleHandleW
#undef GetProcAddress
static uintptr_t record(const char* name,uint64_t entity,uint32_t* size){assert(!strcmp(name,"WeaponCustomizationComponentData"));*size=sizeof own;return(uintptr_t)(entity==own_entity&&!alias?&own:&native);}
static int get(uintptr_t at,void* out,size_t n){memcpy(out,(void*)at,n);return 0;}
static int put(uintptr_t at,const void* in,size_t n){writes++;memcpy((void*)at,in,n);return 0;}
int marlon_attachment_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
void marlon_menu_views_reset(void){}
int marlon_filter_native_menu(const HfApi* a,HfMod* m,uint32_t weapon,uint32_t donor,uint32_t mask,const uint32_t* items,size_t n,uint32_t* removed){(void)a;(void)m;assert((weapon==0xdd643a42u||weapon==0x6e3e3751u)&&donor==0xa8283f4cu&&mask==0x240&&n==2&&items[0]==100&&items[1]==103);*removed=0;filters++;return 1;}
int main(void){
 HfApi api={0};api.component_record=record;api.read=get;api.write=put;
 const uint32_t items[]={0xdd643a42u,0x6e3e3751u};const uint64_t entities[]={0xdd643a424bec3015ull,0x6e3e3751861f09abull};
 for(unsigned i=0;i<2;i++){
  memset(&own,0,sizeof own);own_entity=entities[i];uint32_t mastery=12345;memcpy((unsigned char*)&own+0x12fc,&mastery,4);HfWeaponCustomization before=own;
  provider_present=1;assert(marlon_menu_ready(&api,(HfMod*)1,items[i],own_entity,0x1111));assert(!memcmp(&own,&before,sizeof own)&&!writes);
  alias=1;assert(!marlon_menu_ready(&api,(HfMod*)1,items[i],own_entity,0x1111)&&!writes);alias=0;
 }
 assert(filters==2);provider_present=0;assert(marlon_menu_ready(&api,(HfMod*)1,items[1],own_entity,0x1111));uint32_t mastery=1;memcpy(&mastery,(unsigned char*)&own+0x12fc,4);assert(!mastery&&writes==1);
 puts("PASS: both Warden side-only menus preserve SDK mastery and all fields, reject aliased rows, and retain the original fixed menu without the optional pack");return 0;
}
