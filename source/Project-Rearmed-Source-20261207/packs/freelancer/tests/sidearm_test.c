#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
static unsigned char data[32+688*16+350*232];
static uintptr_t game=0x10000000u,world=0x90000000u,table;
static unsigned writes;
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static int read_memory(uintptr_t at,void* out,size_t bytes){
 if(at==game+0x346bf98u&&bytes==8){memcpy(out,&world,8);return 0;}
 if(at==world+0xf12478u+8u*233&&bytes==8){memcpy(out,&table,8);return 0;}
 uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;
 memcpy(out,(void*)at,bytes);return 0;
}
static int write_memory(uintptr_t at,const void* value,size_t bytes){
 assert(at==table+688*16+345*232&&bytes==232);
 memcpy((void*)at,value,bytes);writes++;return 0;
}
static void setup(void){
 memset(data,0,sizeof data);table=(uintptr_t)data+32;writes=0;
 uint32_t index=233,extent=688*16+345*232,row=345,native=1;uint64_t entity=123,donor=HF_ENTITY_SG22_BUSHWHACKER;
 memcpy(data,&index,4);memcpy(data+8,"LDLD",4);memcpy(data+20,&extent,4);
 memcpy((void*)table,&entity,8);memcpy((void*)(table+8),&row,4);
 memcpy((void*)(table+16),&donor,8);memcpy((void*)(table+24),&native,4);
 unsigned char* src=(unsigned char*)(table+688*16+232);
 unsigned char* dst=(unsigned char*)(table+688*16+345*232);
 memset(src,0x11,232);memset(dst,0x22,232);memset(src+136,0,4);
}
int main(void){
 HfApi api={0};api.module_base=module;api.read=read_memory;api.write=write_memory;
 setup();unsigned char source[232],old[232];uintptr_t at=table+688*16+345*232;
 memcpy(source,(void*)(table+688*16+232),232);memcpy(old,(void*)at,232);
 assert(rc_fit_breacher_sidearm(&api,123)&&writes==1);
 assert(!memcmp(source,(void*)(table+688*16+232),232));
 unsigned char* dst=(unsigned char*)at;assert(!memcmp(dst+28,source+28,28)&&dst[198]==0);
 assert(!memcmp(dst+192,old+192,4)); /* Pump grip remains original. */
 const unsigned fields[]={72,80,128,136,184,188};
 for(unsigned i=0;i<sizeof fields/sizeof *fields;i++)assert(!memcmp(dst+fields[i],source+fields[i],4));
 assert(rc_fit_breacher_sidearm(&api,123)&&writes==1);
 setup();uint64_t alias=124;uint32_t row=345;memcpy((void*)(table+32),&alias,8);memcpy((void*)(table+40),&row,4);
 assert(!rc_fit_breacher_sidearm(&api,123)&&writes==0);
 puts("PASS: Breacher sidearm holster/drop metadata copied privately; pump grip and native source preserved; duplicate row rejected");return 0;
}
