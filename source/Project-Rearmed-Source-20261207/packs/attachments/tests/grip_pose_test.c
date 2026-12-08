#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "../src/grip_pose.h"
typedef struct Row {uint64_t key,model;uint32_t kind,hand,sentinel[3];} Row;
static Row native[3],owned[6];static unsigned writes;static int alias_native,fail_write,fail_readback;
static const uint64_t models[]={0x1ccc1838cf7137c4ull,0xce5a33e0063824f1ull,0x177863efec0c9807ull};
static const uint32_t source[]={0x8b6a1c60u,0x33963a49u,0xc6e64aa7u},wanted[]={0xf37e786du,0xe4899bbbu,0xe4899bbbu};
static uintptr_t find(const uint64_t* t,uint64_t key,unsigned c,unsigned off,unsigned size){
 (void)t;if(c!=271)return 0;Row* row=NULL;
 for(unsigned i=0;i<3;i++)if(native[i].key==key)row=&native[i];
 for(unsigned i=0;i<6;i++)if(owned[i].key==key)row=alias_native?&native[i%3]:&owned[i];
 if(!row)return 0;
 return off==192&&size==8?(uintptr_t)&row->model:off==4852&&size==4?(uintptr_t)&row->kind:off==4856&&size==4?(uintptr_t)&row->hand:0;
}
static int rd(uintptr_t at,void* out,size_t n){
 if(fail_readback==2){fail_readback=0;return 1;}memcpy(out,(void*)at,n);return 0;
}
static int wr(uintptr_t at,const void* in,size_t n){
 int own=0;for(unsigned i=0;i<6;i++)if(at==(uintptr_t)&owned[i].hand)own=1;
 assert(own&&n==4);++writes;if(fail_write){fail_write=0;return 1;}
 memcpy((void*)at,in,n);if(fail_readback==1)fail_readback=2;return 0;
}
int main(void){
 HfApi hf={0};hf.read=rd;hf.write=wr;uint64_t t[10]={0};
 for(unsigned i=0;i<3;i++)native[i]=(Row){models[i],models[i],2,source[i],{0x11111111,0x22222222,0x33333333}};
 for(unsigned i=0;i<6;i++)owned[i]=(Row){0xabc0000ull+i,models[i%3],2,source[i%3],{0x44444444,0x55555555,0x66666666}};
 Row native_before[3],before[6];memcpy(native_before,native,sizeof native);memcpy(before,owned,sizeof owned);
 for(unsigned i=0;i<6;i++){
  assert(rc_grip_pose(&hf,t,3,owned[i].key,models[i%3],models[i%3],find));
  assert(owned[i].hand==wanted[i%3]);before[i].hand=wanted[i%3];assert(!memcmp(&before[i],&owned[i],sizeof(Row)));
 }
 assert(writes==6&&!memcmp(native,native_before,sizeof native));
 for(unsigned i=0;i<6;i++)assert(rc_grip_pose(&hf,t,3,owned[i].key,models[i%3],models[i%3],find));assert(writes==6);
 unsigned prior=writes;alias_native=1;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find));alias_native=0;assert(writes==prior);
 assert(rc_grip_pose(&hf,t,1,0,0,0,find)&&rc_grip_pose(&hf,t,3,0,0,123,find)&&writes==prior);
 assert(!rc_grip_pose(&hf,t,3,models[0],models[0],models[0],find)&&writes==prior);
 owned[0].hand=0xdeadbeef;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&writes==prior);
 owned[0].hand=source[0];native[0].hand=0;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&writes==prior);native[0].hand=source[0];
 owned[0].kind=0;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&writes==prior);owned[0].kind=2;
 owned[0].model=999;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&writes==prior);owned[0].model=models[0];
 fail_write=1;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&owned[0].hand==source[0]);
 fail_readback=1;assert(!rc_grip_pose(&hf,t,3,owned[0].key,models[0],models[0],find)&&owned[0].hand==source[0]);
 assert(!memcmp(native,native_before,sizeof native));
 puts("PASS: all three grip poses in both rollout groups; only private four-byte selector changes; native/model/kind/sentinels retained; repeat, foreign, alias and failure rollback checks");
}
