#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/menu_filter.c"
#include "company_choices.h"
static unsigned char root[112],donor_root[112],level[0x848],rewards[128][12],catalogue[256][88],group[16];
static uint32_t slots[256],rows_n,active,absent;
static uintptr_t game=0x10000000u;static unsigned hooks;static int bad_pin;
uint32_t flash_attachment_editor_base(uint32_t id){for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][2]==id)return fixture_clones[i][1];return id;}
uint32_t flash_attachment_editor_item(uint32_t w,uint32_t id){for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][0]==w&&fixture_clones[i][1]==id)return fixture_clones[i][2];return id;}
static uint8_t* lookup(uint32_t id){if(id==absent)return NULL;for(unsigned i=0;i<rows_n;i++){uint32_t v;memcpy(&v,catalogue[i]+8,4);if(v==id)return catalogue[i];}return NULL;}
static uint8_t* package(uint32_t w){return w==active?root:w==0xaa035309u?donor_root:NULL;}
static uintptr_t fn(HfMod* m,const char* n){(void)m;return !strcmp(n,"MasteryPackageOf")?game+MASTERY_RVA:!strcmp(n,"AttachmentItemById")?(uintptr_t)lookup:0;}
static uintptr_t module(const char* n,size_t* z){assert(!strcmp(n,"game.dll"));*z=0x5000000;return game;}
static int read_mem(uintptr_t p,void* o,size_t z){
 if(p==game+0x348da98u){uint32_t n=1;assert(z==4);memcpy(o,&n,4);return 0;}
 if(p==game+0x37c5b50u){uintptr_t g=(uintptr_t)group;assert(z==8);memcpy(o,&g,8);return 0;}
 assert(p);memcpy(o,(void*)p,z);return 0;
}
static int forbid_write(uintptr_t p,const void* v,size_t n){(void)p;(void)v;(void)n;assert(!"Borrowed mastery must not write engine memory");return 1;}
static uint8_t list_stub(uintptr_t a,uintptr_t* b,uint32_t* c,uint32_t d,uint32_t e,uint32_t f,uint8_t g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return 1;}
static int code(uintptr_t p,void* o,size_t z){if(p==game+MASTERY_RVA){assert(z==sizeof mastery_pin);memcpy(o,mastery_pin,z);if(bad_pin)((unsigned char*)o)[0]^=1;}else{assert(p==game+LIST_RVA&&z==sizeof list_pin);memcpy(o,list_pin,z);}return 0;}
static int hook(HfMod* m,uintptr_t p,void* d,void** out,int32_t pr){(void)m;(void)d;assert(!pr);*out=p==game+MASTERY_RVA?(void*)package:(void*)list_stub;hooks++;return 0;}
static void add(uint32_t id,uint32_t slot){if(lookup(id))return;assert(rows_n<256);uint32_t i=rows_n++;slots[i]=slot;memcpy(catalogue[i]+8,&id,4);uintptr_t p=(uintptr_t)&slots[i];uint64_t one=1;memcpy(catalogue[i]+48,&p,8);memcpy(catalogue[i]+56,&one,8);}
static void reward(unsigned i,uint32_t id){uint32_t r[3]={1,mixed(id,active),1};memcpy(rewards[i],r,12);}
int main(void){
 HfApi hf={0};hf.function=fn;hf.module_base=module;hf.read=read_mem;hf.write=forbid_write;hf.hook_ex=hook;hf.read_code=code;
 bad_pin=1;assert(!install_view_hook(&hf,NULL)&&hooks==0);bad_pin=0;assert(install_view_hook(&hf,NULL)&&hooks==2);assert(install_view_hook(&hf,NULL)&&hooks==2);
 for(unsigned i=0;i<FIXTURE_COUNT;i++){add(fixture_clones[i][1],fixture_clones[i][3]);add(fixture_clones[i][2],fixture_clones[i][3]);}
 add(0xe5242973u,5); /* Retired saved choice remains registered, never offered. */
 add(0xfeed1234u,2);uintptr_t c=(uintptr_t)catalogue;memcpy(group,&c,8);memcpy(group+8,&rows_n,4);
 const uint32_t hosts[]={0xe8cf84e9u,0x703760d5u,0x4ba32610u,0x8fef7bd4u,0x66931737u};
 active=0xe8cf84e9u;assert(menu_package(active)==NULL);assert(menu_package(0xaa035309u)==donor_root);
 for(unsigned w=0;w<5;w++){
  active=hosts[w];memset(root,0,sizeof root);memset(level,0,sizeof level);memset(rewards,0,sizeof rewards);
  unsigned n=0;uint32_t mask=0,first=0;for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][0]==active){if(!n)first=fixture_clones[i][2];reward(n++,fixture_clones[i][2]);mask|=1u<<fixture_clones[i][3];}
  unsigned expected=n;reward(n++,0xdeadbeefu);reward(n++,first);
  uintptr_t p=(uintptr_t)level;uint64_t one=1,count=n;memcpy(root+96,&p,8);memcpy(root+104,&one,8);p=(uintptr_t)rewards;memcpy(level+0x828,&p,8);memcpy(level+0x830,&count,8);
  unsigned char before_root[112],before_level[0x848],before_rewards[sizeof rewards];memcpy(before_root,root,sizeof root);memcpy(before_level,level,sizeof level);memcpy(before_rewards,rewards,sizeof rewards);
  uint32_t removed=0;
  for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][0]==active&&fixture_clones[i][1]!=fixture_clones[i][2]){absent=fixture_clones[i][2];break;}
  assert(absent);assert(!flash_filter_native_menu(&hf,NULL,active,0xaa035309u,mask,&removed));assert(menu_package(active)==NULL);absent=0;
  unsigned reward_index=0;for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][0]==active){if(fixture_clones[i][1]!=fixture_clones[i][2])memset(rewards[reward_index]+4,0,4);reward_index++;}
  memcpy(before_rewards,rewards,sizeof rewards);

  assert(flash_filter_native_menu(&hf,NULL,active,0xaa035309u,mask,&removed));unsigned ri=0;while(ri<rule_count&&rules[ri].weapon!=active)ri++;assert(ri<rule_count);
  /* The extra same-slot entry is not in this weapon's mastery and stays out. */
  for(unsigned i=0;i<rules[ri].count;i++){assert(rules[ri].accepted[i]!=mixed(0xfeed1234u,active));if(active==0x4ba32610u)assert(rules[ri].accepted[i]!=mixed(0xe5242973u,active)&&rules[ri].accepted[i]!=mixed(0x71fbef8cu,active));}
  assert(rules[ri].count==expected);
  uintptr_t view=(uintptr_t)menu_package(active);assert(view!=(uintptr_t)root);uintptr_t lp=0,rp=0;uint64_t rn=0;memcpy(&lp,(void*)(view+96),8);memcpy(&rp,(void*)(lp+0x828),8);memcpy(&rn,(void*)(lp+0x830),8);assert(rn==rules[ri].count);
  for(unsigned i=0;i<rn;i++){uint32_t id;memcpy(&id,(void*)(rp+12*i+4),4);unsigned j=0;while(j<rules[ri].count&&rules[ri].accepted[j]!=id)j++;assert(j<rules[ri].count);}
  assert(!memcmp(root,before_root,sizeof root)&&!memcmp(level,before_level,sizeof level)&&!memcmp(rewards,before_rewards,sizeof rewards));
  assert(flash_filter_native_menu(&hf,NULL,active,0xaa035309u,mask,&removed)==2);flash_menu_views_reset();assert(menu_package(active)==NULL);assert(flash_filter_native_menu(&hf,NULL,active,0xaa035309u,mask,&removed));assert(menu_package(active)!=NULL);
  /* SDK admission failure refuses readiness instead of publishing half a menu. */
  for(unsigned i=0;i<FIXTURE_COUNT;i++)if(fixture_clones[i][0]==active){absent=fixture_clones[i][2];break;}
  assert(!flash_filter_native_menu(&hf,NULL,active,0xaa035309u,mask,&removed));absent=0;
 }
 for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++)if(flash_extras[i].base==0xbf35eff8u||flash_extras[i].base==0xd9a3531eu)assert(!flash_extra_applies(i,0x8fef7bd4u)&&flash_extra_applies(i,0x703760d5u)&&flash_extra_applies(i,0x4ba32610u));assert(!flash_filter_native_menu(&hf,NULL,123,456,0,NULL));assert(!flash_menu_host_bit(0x6cd42552u)&&!flash_menu_host_bit(0xd182a8aau));
 puts("PASS: all four Flash attachment hosts, excluded Hunter/Enforcer, native choices plus SDK additions with absent mastery rewards; fail-closed startup, unrelated donor passthrough; bounded pinned hooks, no owning writes, foreign same-slot exclusion, reward/list agreement, reset/idempotence and missing-copy refusal");
}

