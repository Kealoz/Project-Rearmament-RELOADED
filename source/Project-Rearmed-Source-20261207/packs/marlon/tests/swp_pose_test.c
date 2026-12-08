#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
static unsigned char memory[32+688*16+350*232],original[sizeof memory];
static uintptr_t game=0x10000000,world=0x20000000,table;
static unsigned writes,fail_write;
static uintptr_t module(const char* n,size_t* s){assert(!strcmp(n,"game.dll"));*s=0x4000000;return game;}
static int readmem(uintptr_t p,void* b,size_t n){
 if(p==game+0x346bf98u&&n==8){memcpy(b,&world,8);return 0;}
 if(p==world+0xf12478u+8u*233&&n==8){memcpy(b,&table,8);return 0;}
 uintptr_t base=(uintptr_t)memory;if(p<base||p>base+sizeof memory||n>base+sizeof memory-p)return 1;memcpy(b,(void*)p,n);return 0;
}
static int writemem(uintptr_t p,const void* b,size_t n){
 uintptr_t first=table+688*16+345*232,end=table+688*16+346*232;
 assert(p>=first&&p<=end&&n<=end-p);writes++;if(fail_write){fail_write=0;return 1;}memcpy((void*)p,b,n);return 0;
}
static unsigned char* row(unsigned i){return (unsigned char*)(table+688*16+i*232);}
static void setup(void){
 memset(memory,0,sizeof memory);table=(uintptr_t)memory+32;uint32_t tag=233,extent=688*16+345*232;
 memcpy(memory,&tag,4);memcpy(memory+8,"LDLD",4);memcpy(memory+20,&extent,4);
 uint64_t keys[]={123,HF_ENTITY_SMG32_REPRIMAND,HF_ENTITY_STA11_SMG};uint32_t indexes[]={345,3,4};
 for(unsigned i=0;i<3;i++){memcpy((void*)(table+i*16),&keys[i],8);memcpy((void*)(table+i*16+8),&indexes[i],4);}
 memset(row(345),0x5a,232);memset(row(3),0x37,232);memset(row(4),0x41,232);
 uint32_t grip=10;memcpy(row(3)+192,&grip,4);row(3)[196]=0;
 writes=fail_write=0;memcpy(original,memory,sizeof memory);
}
int main(void){
 HfApi api={0};api.read=readmem;api.write=writemem;api.module_base=module;setup();assert(rc_fit_swp_reload_pose(&api,123)&&writes==1);
 for(unsigned i=0;i<232;i++){
  unsigned char expected=(i>=88&&i<92)||(i>=192&&i<197)?row(3)[i]:(i>=112&&i<124)?row(4)[i]:original[(row(345)-memory)+i];assert(row(345)[i]==expected);
 }
 assert(!memcmp(memory,original,32+688*16+345*232));writes=0;assert(rc_fit_swp_reload_pose(&api,123)&&!writes);
 assert(!rc_fit_swp_reload_pose(&api,HF_ENTITY_SMG32_REPRIMAND)&&!writes);assert(!rc_fit_swp_reload_pose(&api,HF_ENTITY_STA11_SMG)&&!writes);
 setup();fail_write=1;assert(!rc_fit_swp_reload_pose(&api,123));assert(!memcmp(memory,original,sizeof memory));
 setup();uint32_t wrong=70;memcpy(row(3)+192,&wrong,4);assert(!rc_fit_swp_reload_pose(&api,123)&&!writes);
 puts("PASS: Reprimand character pose, source gun entry events, native isolation, idempotence, version guard and write rollback");return 0;
}
