#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
static unsigned char data[32+386*16+200*32];
static uintptr_t game=0x10000000u,world=0x90000000u,table;
static unsigned writes;
static int fail_write_once;
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static int read_memory(uintptr_t at,void* out,size_t bytes){
 if(at==game+0x346bf98u&&bytes==8){memcpy(out,&world,8);return 0;}
 if(at==world+0xf12478u+8u*29&&bytes==8){memcpy(out,&table,8);return 0;}
 uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;
 memcpy(out,(void*)at,bytes);return 0;
}
static int write_memory(uintptr_t at,const void* value,size_t bytes){
 if(fail_write_once){fail_write_once=0;return 1;}
 uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;
 memcpy((void*)at,value,bytes);writes++;return 0;
}
static void setup(uint32_t row){
 memset(data,0,sizeof data);table=(uintptr_t)data+32;writes=0;
 uint32_t index=29,extent=386*16+193*32+4+4*193;uint64_t entity=123;
 memcpy(data,&index,4);memcpy(data+8,"LDLD",4);memcpy(data+20,&extent,4);
 memcpy((void*)table,&entity,8);memcpy((void*)(table+8),&row,4);
 uint32_t record[8]={456,1,77,300892437u,99,0,0,0};
 memcpy((void*)(table+386*16+row*32),record,32);
}
int main(void){
 HfApi api={0};api.module_base=module;api.read=read_memory;api.write=write_memory;
 setup(193);assert(rc_set_loadout_category(&api,123,456,3));assert(writes==1);
 uint32_t record[8];memcpy(record,(void*)(table+386*16+193*32),32);assert(record[0]==456&&record[1]==3&&record[2]==77&&record[3]==300892437u&&record[4]==99);
 writes=0;assert(rc_set_loadout_category(&api,123,456,3));assert(!writes);
 setup(192);assert(!rc_set_loadout_category(&api,123,456,3));assert(!writes);
 setup(193);uint64_t other=124;uint32_t row=193;memcpy((void*)(table+16),&other,8);memcpy((void*)(table+24),&row,4);assert(!rc_set_loadout_category(&api,123,456,3));assert(!writes);
 setup(193);assert(!rc_set_loadout_category(&api,123,457,3));assert(!writes);
 assert(!rc_set_loadout_category(&api,123,456,2));assert(!writes);

 setup(193);assert(rc_set_penetration_trait(&api,123,456,658390125u));unsigned previous=writes;assert(rc_set_suppressed_trait(&api,123,456));assert(writes==previous+1);previous=writes;assert(rc_set_suppressed_trait(&api,123,456)&&writes==previous);assert(!rc_set_suppressed_trait(&api,123,457)&&writes==previous);
 setup(192);assert(!rc_set_suppressed_trait(&api,123,456));
 setup(193);uint32_t kept[8];memcpy(kept,(void*)(table+386*16+193*32),32);fail_write_once=1;assert(!rc_set_suppressed_trait(&api,123,456));assert(!memcmp(kept,(void*)(table+386*16+193*32),32));assert(rc_set_suppressed_trait(&api,123,456));uint32_t tagged[8];memcpy(tagged,(void*)(table+386*16+193*32),32);assert(tagged[0]==kept[0]&&tagged[1]==kept[1]&&tagged[2]==kept[2]&&tagged[3]==kept[3]&&tagged[4]==kept[4]&&tagged[5]==1933041026u&&tagged[6]==kept[6]&&tagged[7]==kept[7]);
 puts("PASS: sidearm category changes only its own unique row; native, aliased and wrong-item rows refused; other fields preserved");return 0;
}
