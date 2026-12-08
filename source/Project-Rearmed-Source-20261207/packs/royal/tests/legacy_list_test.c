#include <assert.h>
#include <stdio.h>
#include "../src/resolute_list.c"
#include "legacy_capture.h"
static unsigned char root[112],level[0x848],rewards[128][12],rows[80][88],globals[80][88],saved[80][88];
static uint32_t current_weapon,count;static uintptr_t ptr;static unsigned fail_at,writes;static int alias;
static uint8_t* mastery(uint32_t w){assert(w==current_weapon);return root;}
static uint8_t* item(uint32_t id){for(unsigned i=0;i<80;i++){uint32_t v;memcpy(&v,globals[i]+8,4);if(v==id)return alias?rows[i]:globals[i];}return NULL;}
static int rd(uintptr_t p,void* b,size_t n){assert(p);memcpy(b,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* b,size_t n){assert((p>=(uintptr_t)rows&&p+n<=(uintptr_t)rows+sizeof rows)||(p==(uintptr_t)&count&&n==4));writes++;if(fail_at==writes)return 1;memcpy((void*)p,b,n);return 0;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static uint8_t next(uintptr_t manager,uintptr_t* p,uint32_t* n,uint32_t w,uint32_t st,uint32_t mask,uint8_t locked){assert(manager==99&&p==&ptr&&n==&count&&w==current_weapon&&st==1&&mask==0x3e&&locked==1);return 1;}
static void setup(const struct Fixture* f){
 current_weapon=f->weapon;count=f->bytes/88;ptr=(uintptr_t)rows;writes=fail_at=0;alias=0;assert(count<=80&&f->nr<=128);
 memset(root,0,sizeof root);memset(level,0,sizeof level);memset(rewards,0,sizeof rewards);memset(rows,0,sizeof rows);memset(globals,0,sizeof globals);
 uintptr_t lp=(uintptr_t)level,rp=(uintptr_t)rewards;uint64_t one=1,n=f->nr;memcpy(root+96,&lp,8);memcpy(root+104,&one,8);memcpy(level+0x828,&rp,8);memcpy(level+0x830,&n,8);
 for(unsigned i=0;i<f->nr;i++)memcpy(rewards[i]+4,&f->rewards[i],4);
 memcpy(rows,f->rows,f->bytes);memcpy(globals,rows,sizeof rows);memcpy(saved,rows,sizeof rows);
}
int main(void){
 HfApi api={0};api.read=rd;api.write=wr;api.log=quiet;list_api=&api;list_mastery=mastery;list_item=item;list_next=next;
 for(unsigned c=0;c<sizeof fixtures/sizeof *fixtures;c++){
  const struct Fixture* f=&fixtures[c];setup(f);unsigned char original_root[112],original_level[0x848],original_rewards[sizeof rewards];memcpy(original_root,root,sizeof root);memcpy(original_level,level,sizeof level);memcpy(original_rewards,rewards,sizeof rewards);
  assert(resolute_list(99,&ptr,&count,current_weapon,1,0x3e,1)&&count==f->expected);
  unsigned k=0;for(unsigned i=0;i<f->bytes/88;i++){uint32_t id;memcpy(&id,f->rows+88*i+8,4);uint32_t child=child_id(id,current_weapon);unsigned j=0;for(;j<f->nr&&f->rewards[j]!=child;j++){}if(j<f->nr){assert(!memcmp(rows[k++],f->rows+88*i,88));}}
  assert(k==count&&!memcmp(globals,saved,sizeof globals)&&!memcmp(root,original_root,sizeof root)&&!memcmp(level,original_level,sizeof level)&&!memcmp(rewards,original_rewards,sizeof rewards));
  unsigned before=writes;assert(resolute_rows(current_weapon,(uintptr_t)&ptr,(uintptr_t)&count)==2&&writes==before);
  for(unsigned fail=1;fail<=f->expected+1;fail++){setup(f);fail_at=fail;assert(!resolute_rows(current_weapon,(uintptr_t)&ptr,(uintptr_t)&count)&&count==f->bytes/88&&!memcmp(rows,saved,sizeof rows));}
  setup(f);alias=1;assert(!resolute_rows(current_weapon,(uintptr_t)&ptr,(uintptr_t)&count)&&!writes);
  setup(f);current_weapon=0x12345678u;assert(resolute_list(99,&ptr,&count,current_weapon,1,0x3e,1)&&count==f->bytes/88&&!writes);
 }
 puts("PASS: captured Grenadier29-to24 and standardLegacy57-to38, exact retained choices, current mastery/owning data unchanged, all write-failure rollback stages, alias rejection, idempotence, foreign-host exclusion and argument forwarding");return 0;
}
