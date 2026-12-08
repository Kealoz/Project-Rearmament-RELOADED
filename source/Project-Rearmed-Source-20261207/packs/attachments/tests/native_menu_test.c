#include <assert.h>
#include <stdio.h>
#include "../src/menu.c"
#include "native_menu_fixtures.h"
static unsigned char test_root[112],test_level[0x848],test_rewards[128*12];
static uint32_t test_weapon;static int writes,fail_at,owned,alias;
static uintptr_t global_row;
int pack_published(void){return 0;}
unsigned pack_choices(uint32_t w,uint32_t m,uint32_t* ids,unsigned cap){(void)w;(void)m;(void)ids;(void)cap;return 0;}
static int rd(uintptr_t p,void* b,size_t n){if(!p)return 1;memcpy(b,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* b,size_t n){writes++;if(writes==fail_at)return 1;memcpy((void*)p,b,n);return 0;}
static uint8_t* original(uint32_t w){return w==test_weapon?test_root:NULL;}
static uint8_t* definition(uint32_t id){(void)id;return alias?(uint8_t*)global_row:NULL;}
static uint64_t entity(uint32_t w){(void)w;return owned?123:0;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static uint8_t forward(uintptr_t manager,uintptr_t* rows,uint32_t* n,uint32_t w,uint32_t subtype,uint32_t mask,uint8_t locked){assert(manager==123&&rows&&n&&w==test_weapon&&subtype==1&&mask==0x3e&&locked==1);return 1;}
static void setup(const struct Fixture* f,unsigned char* rows,uint32_t* n){
 test_weapon=f->weapon;owned=alias=fail_at=writes=0;memset(test_root,0,sizeof test_root);memset(test_level,0,sizeof test_level);memset(test_rewards,0,sizeof test_rewards);
 uintptr_t lp=(uintptr_t)test_level,rp=(uintptr_t)test_rewards;uint64_t one=1,nr=f->nr;assert(nr<=128);
 memcpy(test_root+96,&lp,8);memcpy(test_root+104,&one,8);memcpy(test_level+0x828,&rp,8);memcpy(test_level+0x830,&nr,8);
 for(unsigned i=0;i<f->nr;i++)memcpy(test_rewards+12*i+4,&f->rewards[i],4);
 memcpy(rows,f->rows,f->bytes);*n=f->bytes/88;
}
int main(void){
 HfApi hf={0};hf.read=rd;hf.write=wr;hf.log=quiet;hf.weapon_entity=entity;api=&hf;next_package=original;catalogue_item=definition;next_list=forward;
 unsigned char rows[512*88],saved[512*88],root_copy[112],level_copy[0x848],reward_copy[sizeof test_rewards];
 for(unsigned c=0;c<sizeof fixtures/sizeof *fixtures;c++){
  const struct Fixture* f=&fixtures[c];uint32_t n;setup(f,rows,&n);uintptr_t ptr=(uintptr_t)rows;
  memcpy(root_copy,test_root,sizeof test_root);memcpy(level_copy,test_level,sizeof test_level);memcpy(reward_copy,test_rewards,sizeof test_rewards);
  assert(attachment_list(123,&ptr,&n,test_weapon,1,0x3e,1)==1&&n==f->expected&&ptr==(uintptr_t)rows);
  unsigned k=0;for(unsigned j=0;j<f->bytes/88;j++){uint32_t id;memcpy(&id,f->rows+88*j+8,4);int found=0;for(unsigned r=0;r<f->nr;r++)found|=mixed(id,test_weapon)==f->rewards[r];if(found){assert(!memcmp(rows+88*k,f->rows+88*j,88));k++;}}
  assert(k==n&&!memcmp(test_root,root_copy,sizeof test_root)&&!memcmp(test_level,level_copy,sizeof test_level)&&!memcmp(test_rewards,reward_copy,sizeof test_rewards));
  writes=0;assert(native_rows(test_weapon,(uintptr_t)&ptr,(uintptr_t)&n)==2&&writes==0);
  setup(f,rows,&n);memcpy(saved,rows,f->bytes);owned=1;assert(attachment_list(123,&ptr,&n,test_weapon,1,0x3e,1)==1&&n==f->bytes/88&&writes==0&&!memcmp(saved,rows,f->bytes));
  setup(f,rows,&n);alias=1;global_row=(uintptr_t)rows+88;assert(!native_rows(test_weapon,(uintptr_t)&ptr,(uintptr_t)&n)&&writes==0);
  for(unsigned failure=1;failure<=f->expected+1;failure++){
   setup(f,rows,&n);memcpy(saved,rows,f->bytes);fail_at=(int)failure;assert(!native_rows(test_weapon,(uintptr_t)&ptr,(uintptr_t)&n));assert(n==f->bytes/88&&!memcmp(rows,saved,f->bytes));
  }
 }
 uint32_t n;setup(&fixtures[0],rows,&n);uintptr_t ptr=(uintptr_t)rows;uint64_t huge=129;memcpy(test_level+0x830,&huge,8);assert(!native_rows(test_weapon,(uintptr_t)&ptr,(uintptr_t)&n)&&writes==0);
 setup(&fixtures[0],rows,&n);n=513;assert(!native_rows(test_weapon,(uintptr_t)&ptr,(uintptr_t)&n)&&writes==0);
 puts("PASS: 15 captured native menus; exact retained descriptors, native mastery ownership, mod-host exclusion, idempotence, alias rejection, bounds, every row/count write-failure rollback and argument forwarding");return 0;
}
