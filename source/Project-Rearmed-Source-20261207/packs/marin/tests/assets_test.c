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
 if(id==0x2a5298e1c2f70c82ull){socom_calls++;if(socom_calls==1)return HF_PACKAGE_LOADING;socom_resident=1;}
 return HF_PACKAGE_RESIDENT;
}
static uint8_t available(uint64_t type,uint64_t name){
 assert(type==0xe0a48d0be9a7453full);probes++;
 if(force_missing)return 0;
 if(name==0x32f9dc505cb3bdf0ull)return (uint8_t)socom_resident;
 return 1;
}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"CanGetResource"));return (uintptr_t)available;}
int main(void){
 HfApi api={0};api.load_package=load;api.function=function;api.log=quiet;
 assert(!marin_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT&&socom_calls==1&&probes==MODEL_COUNT);
 assert(marin_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT+1&&socom_calls==2);
 unsigned before=calls;assert(marin_assets_ready(&api,NULL));assert(calls==before);
 force_missing=1;assert(!marin_assets_ready(&api,NULL));assert(calls==before);
 puts("PASS: missing P-23U blocks readiness until SOCOM loads; resident packages are not requested again; absent models cannot pass on stat/package status alone");return 0;
}
