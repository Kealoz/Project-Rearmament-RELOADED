#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
static unsigned char data[32+1330*16+666*56];static uintptr_t game=0x10000000u,world=0x90000000u,table;static unsigned writes;
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static uintptr_t component(const char* name,uint64_t id,uint32_t* bytes){(void)id;(void)bytes;assert(!strcmp(name,"EncyclopediaComponentData"));return 0;}
static int read_memory(uintptr_t at,void* out,size_t bytes){
    if(at==game+0x346bf98u&&bytes==8){memcpy(out,&world,8);return 0;}
    if(at==world+0xf12478u+8u*76&&bytes==8){memcpy(out,&table,8);return 0;}
    uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;memcpy(out,(void*)at,bytes);return 0;
}
static int write_memory(uintptr_t at,const void* value,size_t bytes){uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;memcpy((void*)at,value,bytes);writes++;return 0;}
static void setup(uint32_t row){memset(data,0,sizeof data);table=(uintptr_t)data+32;writes=0;uint32_t index=76,extent=1330*16+665*56;uint64_t entity=123;memcpy(data,&index,4);memcpy(data+8,"LDLD",4);memcpy(data+20,&extent,4);memcpy((void*)table,&entity,8);memcpy((void*)(table+8),&row,4);}
int main(void){HfApi hf={0};hf.module_base=module;hf.component_record=component;hf.read=read_memory;hf.write=write_memory;
    setup(665);assert(rc_set_hud_sprite(&hf,123,456)&&writes==1);uint64_t sprite=0;memcpy(&sprite,(void*)(table+1330*16+665*56+48),8);assert(sprite==456);assert(rc_set_hud_sprite(&hf,123,456)&&writes==1);
    setup(664);assert(!rc_set_hud_sprite(&hf,123,456)&&!writes);
    setup(665);uint64_t other=124;uint32_t row=665;memcpy((void*)(table+16),&other,8);memcpy((void*)(table+24),&row,4);assert(!rc_set_hud_sprite(&hf,123,456)&&!writes);
    puts("PASS: private HUD sprite write/read-back, idempotence, native-row and alias rejection");
}
