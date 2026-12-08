#include <assert.h>
#include <stdio.h>
#include "../src/legacy_visuals.c"
static unsigned calls,writes;static uint64_t preview_result=1;
static int read_memory(uintptr_t at,void* out,size_t n){if(at<4096)return 1;memcpy(out,(void*)at,n);return 0;}
static int write_memory(uintptr_t at,const void* data,size_t n){assert(n==8);memcpy((void*)at,data,n);writes++;return 0;}
static uint64_t native_preview(const void* list,uint64_t base,void* out){(void)list;(void)base;(void)out;calls++;return preview_result;}
static uint64_t native_apply(void* manager,const void* ref,const void* delta){(void)manager;(void)ref;(void)delta;calls++;return 1234;}
static void fill(unsigned char* b){memset(b,0x5a,RECORD_BYTES);for(unsigned i=0;i<3;i++)memcpy(b+model_offsets[i],&native_magazines[i],8);}
static void verify_only_models(const unsigned char* before,const unsigned char* after){unsigned char expected[RECORD_BYTES];memcpy(expected,before,sizeof expected);for(unsigned i=0;i<3;i++)memcpy(expected+model_offsets[i],&units[i],8);assert(!memcmp(expected,after,sizeof expected));}
int main(void){
    HfApi hf={0};hf.read=read_memory;hf.write=write_memory;api=&hf;rifle=0x7e98e706c3042017ull;
    units[0]=0xc8ff0d5d43697836ull;units[1]=0x7f819c278853771bull;units[2]=0x9c08622fe67c54d1ull;
    next_apply=native_apply;next_preview=native_preview;
    unsigned char b[RECORD_BYTES],before[RECORD_BYTES];fill(b);memcpy(before,b,sizeof b);armed=0;
    assert(preview(NULL,rifle,b)==1&&!writes&&!memcmp(before,b,sizeof b));armed=1;
    preview(NULL,0x5acc800c4bf09dd2ull,b);assert(!writes&&!memcmp(before,b,sizeof b)); /* GL unchanged */
    preview(NULL,0x968211c0033dce64ull,b);assert(!writes); /* vanilla unchanged */
    preview_result=0;preview(NULL,rifle,b);assert(!writes);preview_result=1;
    preview(NULL,rifle,b);assert(writes==3);verify_only_models(before,b);preview(NULL,rifle,b);assert(writes==3);
    unsigned char manager[0x310]={0},record[RECORD_BYTES],ref[16]={0};uint32_t buckets[8][2];
    for(unsigned i=0;i<8;i++){buckets[i][0]=UINT32_MAX;buckets[i][1]=UINT32_MAX;}
    uint32_t entity=9,capacity=8,empty=UINT32_MAX,multiplier=1,count=1;
    buckets[1][0]=entity;buckets[1][1]=0;uintptr_t slots=(uintptr_t)buckets,records=(uintptr_t)record;
    memcpy(manager+0x2b8,&slots,8);memcpy(manager+0x2c0,&capacity,4);memcpy(manager+0x2c4,&empty,4);memcpy(manager+0x2c8,&multiplier,4);memcpy(manager+0x2f0,&count,4);memcpy(manager+0x2f8,&records,8);
    fill(record);memcpy(ref,&rifle,8);memcpy(ref+8,&entity,4);
    assert(apply(manager,ref,NULL)==1234&&writes==6);verify_only_models(before,record);
    fill(record);uint64_t other=0x5acc800c4bf09dd2ull;memcpy(ref,&other,8);apply(manager,ref,NULL);assert(writes==6&&!memcmp(before,record,sizeof record));
    memcpy(ref,&rifle,8);capacity=7;memcpy(manager+0x2c0,&capacity,4);apply(manager,ref,NULL);assert(writes==6);
    assert(calls==9);
    puts("PASS: Legacy standard/extended/drum preview and live visuals; only 24 model-reference bytes change; stats/reload data, GL and vanilla untouched; idempotence and map guards");
}
