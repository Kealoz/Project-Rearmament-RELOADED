#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
static unsigned char data[32+730*16+367*11232];static uintptr_t game=0x10000000u,world=0x90000000u,table;static unsigned writes;
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static uintptr_t component(const char* name,uint64_t id,uint32_t* bytes){(void)id;(void)bytes;assert(!strcmp(name,"EquipmentComponentData"));return 0;}
static int read_memory(uintptr_t at,void* out,size_t bytes){
    if(at==game+0x346bf98u&&bytes==8){memcpy(out,&world,8);return 0;}
    if(at==world+0xf12478u+8u*236&&bytes==8){memcpy(out,&table,8);return 0;}
    uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;memcpy(out,(void*)at,bytes);return 0;
}
static int write_memory(uintptr_t at,const void* value,size_t bytes){uintptr_t base=(uintptr_t)data;if(at<base||at>base+sizeof data||bytes>base+sizeof data-at)return 1;memcpy((void*)at,value,bytes);writes++;return 0;}
static void setup(uint32_t row){memset(data,0,sizeof data);table=(uintptr_t)data+32;writes=0;uint32_t index=236,extent=730*16+366*1232;uint64_t entity=123,source=456;memcpy(data,&index,4);memcpy(data+8,"LDLD",4);memcpy(data+20,&extent,4);memcpy((void*)table,&entity,8);memcpy((void*)(table+8),&row,4);uint32_t native=1;memcpy((void*)(table+16),&source,8);memcpy((void*)(table+24),&native,4);memset((void*)(table+730*16+1232),0x42,1232);}
int main(void){HfApi hf={0};hf.module_base=module;hf.component_record=component;hf.read=read_memory;hf.write=write_memory;
    static const unsigned char wanted[8]={0xae,0x47,0xe1,0x3d,0xae,0x47,0xe1,0x3d};
    static const unsigned char original[8]={0x71,0x3d,0x8a,0xbe,0x66,0x66,0xe6,0xbe};
    setup(366);unsigned char* source=(unsigned char*)(table+730*16+1232);unsigned char* dst=(unsigned char*)(table+730*16+366*1232);
    memcpy(source+328,wanted,8);memset(dst,0x15,1232);memcpy(dst+328,original,8);
    unsigned char native[1232],expected[1232];memcpy(native,source,1232);memcpy(expected,dst,1232);memcpy(expected+328,wanted,8);
    assert(rc_copy_autocannon_view_placement(&hf,123,456)&&writes==1);assert(!memcmp(dst,expected,1232));assert(!memcmp(source,native,1232));
    assert(rc_copy_autocannon_view_placement(&hf,123,456)&&writes==1);
    setup(365);assert(!rc_copy_autocannon_view_placement(&hf,123,456)&&!writes);
    setup(366);uint64_t other=124;uint32_t rownum=366;memcpy((void*)(table+32),&other,8);memcpy((void*)(table+40),&rownum,4);assert(!rc_copy_autocannon_view_placement(&hf,123,456)&&!writes);
    setup(366);assert(!rc_copy_autocannon_view_placement(&hf,123,456)&&!writes); /* native settings fail reviewed pair */
    setup(366);memcpy(source+328,wanted,8);assert(!rc_copy_autocannon_view_placement(&hf,123,456)&&!writes); /* unrelated target settings refused */
    puts("PASS: confirmed ADS placement copies only eight bytes; full native/other private data preserved; idempotent; alias/native/unexpected layouts and values refused");
}
