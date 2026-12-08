#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/assets.c"
#ifdef NDEBUG
#error Assertions required
#endif
static unsigned calls,socom_calls,probes;
static int socom_resident,force_missing;
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static int load(HfMod* mod,uint64_t id){
 (void)mod;calls++;
 if(id==0x047c26f2f11d253eull){socom_calls++;if(socom_calls==1)return HF_PACKAGE_LOADING;socom_resident=1;}
 return HF_PACKAGE_RESIDENT;
}
static uint8_t available(uint64_t type,uint64_t name){
 assert(type==0xe0a48d0be9a7453full);probes++;
 if(force_missing)return 0;
 if(name==0x6859e655370317aaull||name==0x21ad53f2869b31c7ull||name==0x94809db64d7ce205ull||name==0xaf4c0eea3f0148ceull)return 0; /* removed Stillpoint must never gate this pack */
 if(name==0x34d3d6e1cecf1bddull)return (uint8_t)socom_resident;
 return 1;
}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"CanGetResource"));return (uintptr_t)available;}
int main(void){
 HfApi api={0};api.load_package=load;api.function=function;api.log=quiet;
 assert(!marlon_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT&&socom_calls==1&&probes==MODEL_COUNT);
 assert(marlon_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT+1&&socom_calls==2);
 unsigned before=calls;assert(marlon_assets_ready(&api,NULL));assert(calls==before);
 force_missing=1;assert(!marlon_assets_ready(&api,NULL));assert(calls==before);
 puts("PASS: missing retained Muster model blocks readiness while its dependency is loading; resident packages are not requested again; absent models cannot pass on stat/package status alone");return 0;
}
