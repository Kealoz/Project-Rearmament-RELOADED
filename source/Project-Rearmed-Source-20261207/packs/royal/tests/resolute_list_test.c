#include <assert.h>
#include <stdio.h>
#include "../src/resolute_list.c"
#include "resolute_capture.h"
static unsigned char root[112],level[0x848],rewards[128][12],rows[48][88],saved[48][88],globals[48][88];
static uintptr_t ptr;static uint32_t count;static unsigned writes,fail_write;static int alias;
static uint8_t* mastery(uint32_t w){assert(w==0x654a79d5u);return root;}
static uint8_t* item(uint32_t id){for(unsigned i=0;i<48;i++){uint32_t v;memcpy(&v,globals[i]+8,4);if(v==id)return alias?rows[i]:globals[i];}return NULL;}
static int readmem(uintptr_t at,void* b,size_t n){memcpy(b,(void*)at,n);return 0;}
static int writemem(uintptr_t at,const void* b,size_t n){
 assert((at>=(uintptr_t)rows&&at+n<=(uintptr_t)rows+sizeof rows)||(at==(uintptr_t)&count&&n==4));writes++;
 if(fail_write){fail_write=0;return 1;}memcpy((void*)at,b,n);return 0;
}
static void quiet(HfMod* m,const char* fmt,...){(void)m;(void)fmt;}
static uint8_t next(uintptr_t manager,uintptr_t* p,uint32_t* n,uint32_t w,uint32_t st,uint32_t mask,uint8_t locked){assert(manager==99&&p==&ptr&&n==&count&&st==1&&mask==0x3e&&locked==1);assert(w==0x654a79d5u||w==0x12345678u);return 1;}
static void setup(void){
 memset(root,0,sizeof root);memset(level,0,sizeof level);memset(rewards,0,sizeof rewards);
 uintptr_t p=(uintptr_t)level;uint64_t n=1;memcpy(root+96,&p,8);memcpy(root+104,&n,8);
 p=(uintptr_t)rewards;n=sizeof captured_rewards/sizeof *captured_rewards;memcpy(level+0x828,&p,8);memcpy(level+0x830,&n,8);
 for(unsigned i=0;i<n;i++)memcpy(rewards[i]+4,&captured_rewards[i],4);
 memcpy(rows,captured_rows,sizeof rows);memcpy(saved,rows,sizeof rows);memcpy(globals,rows,sizeof rows);ptr=(uintptr_t)rows;count=48;writes=fail_write=0;alias=0;
}
int main(void){
 HfApi api={0};api.read=readmem;api.write=writemem;api.log=quiet;list_api=&api;list_mastery=mastery;list_item=item;list_next=next;
 setup();assert(resolute_list(99,&ptr,&count,0x654a79d5u,1,0x3e,1)&&count==32&&writes);assert(!memcmp(globals,captured_rows,sizeof globals));
 unsigned prior=writes;assert(resolute_rows(0x654a79d5u,(uintptr_t)&ptr,(uintptr_t)&count)==2&&writes==prior);
 /* An optional pack supplies the last four rewards. Removing it must update
  * the intersection instead of keeping a stale cached allowlist. */
 setup();uint64_t n=sizeof captured_rewards/sizeof *captured_rewards-4;memcpy(level+0x830,&n,8);assert(resolute_rows(0x654a79d5u,(uintptr_t)&ptr,(uintptr_t)&count)==1&&count==28);
 setup();assert(resolute_list(99,&ptr,&count,0x12345678u,1,0x3e,1)&&count==48&&!writes);
 setup();alias=1;assert(!resolute_rows(0x654a79d5u,(uintptr_t)&ptr,(uintptr_t)&count)&&count==48&&!writes);
 setup();fail_write=1;assert(!resolute_rows(0x654a79d5u,(uintptr_t)&ptr,(uintptr_t)&count)&&count==48&&!memcmp(saved,rows,sizeof rows));
 puts("PASS: captured Resolute48-to32 regression; optional pack removal28; caller-owned compaction and idempotence; other Royal guns untouched; global aliases refused, failed writes rolled back, original arguments preserved");return 0;
}
