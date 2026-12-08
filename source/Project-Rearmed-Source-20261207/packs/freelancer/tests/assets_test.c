#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/assets.c"
#ifdef NDEBUG
#error Assertions required
#endif
static unsigned calls,first_calls,probes;
static int first_resident,force_missing;
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static int load(HfMod* mod,uint64_t id){
 (void)mod;calls++;
 if(id==required_packages[0]){
  first_calls++;if(first_calls==1)return HF_PACKAGE_LOADING;first_resident=1;
 }
 return HF_PACKAGE_RESIDENT;
}
static uint8_t available(uint64_t type,uint64_t name){
 assert(type==0xe0a48d0be9a7453full);probes++;
 if(force_missing)return 0;
 return name==required_models[0].unit?(uint8_t)first_resident:1;
}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"CanGetResource"));return (uintptr_t)available;}
int main(void){
 HfApi api={0};api.load_package=load;api.function=function;api.log=quiet;
 assert(!freelancer_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT&&first_calls==1&&probes==MODEL_COUNT);
 assert(freelancer_assets_ready(&api,NULL));assert(calls==PACKAGE_COUNT+1&&first_calls==2);
 unsigned before=calls;assert(freelancer_assets_ready(&api,NULL));assert(calls==before);
 force_missing=1;assert(!freelancer_assets_ready(&api,NULL));assert(calls==before);
 puts("PASS: pending packages and unavailable models block readiness; resident packages are not re-requested");return 0;
}
