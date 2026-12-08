#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/menu_filter.c"
#include "../src/menu_policies.h"
static unsigned char roots[2][112],levels[2][64][0x848],rewards[2][64][128][12],unlocks[2][64][128][48];
static unsigned char before_levels[2][64][0x848],before_rewards[2][64][128][12],before_unlocks[2][64][128][48],before_roots[2][112];
static uint32_t active_weapon,active_donor;static uint64_t level_count;static unsigned hook_count;static int bad_pin;
static void set_level(unsigned l,uint64_t r,uint64_t u){for(unsigned k=0;k<2;k++){uintptr_t p=(uintptr_t)rewards[k][l];memcpy(levels[k][l]+0x828,&p,8);memcpy(levels[k][l]+0x830,&r,8);p=(uintptr_t)unlocks[k][l];memcpy(levels[k][l]+0x838,&p,8);memcpy(levels[k][l]+0x840,&u,8);}}
static void set_reward(unsigned l,unsigned i,uint32_t type,uint32_t own,uint32_t amount,uint32_t native){memcpy(rewards[0][l][i],&type,4);memcpy(rewards[0][l][i]+4,&own,4);memcpy(rewards[0][l][i]+8,&amount,4);memcpy(rewards[1][l][i],rewards[0][l][i],12);memcpy(rewards[1][l][i]+4,&native,4);}
static void set_unlock(unsigned l,unsigned i,uint32_t own,uint32_t native){memcpy(unlocks[0][l][i],&own,4);memcpy(unlocks[1][l][i],&native,4);for(unsigned k=0;k<2;k++){uint32_t marker=0x12340000+l*128+i;memcpy(unlocks[k][l][i]+40,&marker,4);}}
#include "all_menu_fixtures.h"
static unsigned char items[sizeof(fixture_ids)/sizeof(*fixture_ids)][88];
static uint8_t* package(uint32_t id){return !level_count?NULL:id==active_weapon?roots[0]:id==active_donor?roots[1]:NULL;}
static uint8_t* item(uint32_t id){for(unsigned i=0;i<sizeof(fixture_ids)/sizeof(*fixture_ids);i++)if(id==fixture_ids[i])return items[i];return NULL;}
static uintptr_t fn(HfMod* m,const char* n){(void)m;return !strcmp(n,"MasteryPackageOf")?0x10000000u+MASTERY_RVA:!strcmp(n,"AttachmentItemById")?(uintptr_t)item:0;}
static uintptr_t module(const char* n,size_t* size){(void)n;*size=0x5000000;return 0x10000000u;}
static int rd(uintptr_t p,void* out,size_t n){assert(p);memcpy(out,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* in,size_t n){(void)p;(void)in;(void)n;assert(!"menu view must never write any engine-owned data");return 1;}
static uint8_t dummy_list(uintptr_t m,uintptr_t* r,uint32_t* c,uint32_t w,uint32_t st,uint32_t ma,uint8_t l){(void)m;(void)r;(void)c;(void)w;(void)st;(void)ma;(void)l;return 1;}
static int code(uintptr_t p,void* out,size_t n){
 if(p==0x10000000u+MASTERY_RVA){assert(n==sizeof mastery_pin);memcpy(out,mastery_pin,n);if(bad_pin)((unsigned char*)out)[0]^=1;}
 else{assert(p==0x10000000u+LIST_RVA&&n==sizeof list_pin);memcpy(out,list_pin,n);}return 0;
}
static int hook(HfMod* m,uintptr_t target,void* detour,void** next,int32_t priority){(void)m;assert(priority==0);
 if(target==0x10000000u+MASTERY_RVA){assert(detour==(void*)menu_package);*next=(void*)package;}
 else{assert(target==0x10000000u+LIST_RVA&&detour==(void*)menu_list);*next=(void*)dummy_list;}hook_count++;return 0;
}
static int has(uintptr_t root,uint32_t id){uintptr_t lp=0;uint64_t count=0;memcpy(&lp,(void*)(root+96),8);memcpy(&count,(void*)(root+104),8);for(unsigned l=0;l<count;l++)for(unsigned k=0;k<2;k++){uintptr_t p;uint64_t n;memcpy(&p,(void*)(lp+0x848*l+(k?0x838:0x828)),8);memcpy(&n,(void*)(lp+0x848*l+(k?0x840:0x830)),8);for(unsigned i=0;i<n;i++){uint32_t v;memcpy(&v,(void*)(p+(k?48:12)*i+(k?0:4)),4);if(v==id)return 1;}}return 0;}
/* Replay the native builder's match/count contract: it increments the count
 * even on an unmatched child, then sorts pointers without a null guard. */
static unsigned unmatched_children(uintptr_t root,const MenuRule* rule){
 uintptr_t lp=0;uint64_t count=0;unsigned missing=0;
 memcpy(&lp,(void*)(root+96),8);memcpy(&count,(void*)(root+104),8);
 for(unsigned l=0;l<count;l++)for(unsigned k=0;k<2;k++){
  uintptr_t p;uint64_t n;memcpy(&p,(void*)(lp+0x848*l+(k?0x838:0x828)),8);memcpy(&n,(void*)(lp+0x848*l+(k?0x840:0x830)),8);
  for(unsigned i=0;i<n;i++){
   uint32_t id;memcpy(&id,(void*)(p+(k?48:12)*i+(k?0:4)),4);unsigned j=0;
   for(;j<rule->count;j++)if(id==rule->accepted[j])break;
   missing+=j==rule->count;
  }
 }
 return missing;
}
int main(void){
 HfApi hf={0};hf.function=fn;hf.read=rd;hf.write=wr;hf.module_base=module;hf.read_code=code;hf.hook_ex=hook;
 bad_pin=1;assert(!install_view_hook(&hf,NULL)&&!hook_count);bad_pin=0;assert(install_view_hook(&hf,NULL)&&hook_count==2);assert(install_view_hook(&hf,NULL)&&hook_count==2);
 for(unsigned i=0;i<sizeof(fixture_ids)/sizeof(*fixture_ids);i++){uintptr_t p=(uintptr_t)&fixture_slots[i];uint64_t one=1;memcpy(items[i]+48,&p,8);memcpy(items[i]+56,&one,8);}
 unsigned grows=0;
 for(unsigned wi=0;wi<24&&wi<sizeof(menu_policies)/sizeof(*menu_policies);wi++){
  memset(roots,0,sizeof roots);memset(levels,0,sizeof levels);memset(rewards,0,sizeof rewards);memset(unlocks,0,sizeof unlocks);populate(wi);
  for(unsigned k=0;k<2;k++){uintptr_t p=(uintptr_t)levels[k];memcpy(roots[k]+96,&p,8);memcpy(roots[k]+104,&level_count,8);}
  memcpy(before_roots,roots,sizeof roots);memcpy(before_levels,levels,sizeof levels);memcpy(before_rewards,rewards,sizeof rewards);memcpy(before_unlocks,unlocks,sizeof unlocks);
  const MarinMenuPolicy* policy=&menu_policies[wi];uint32_t removed=0;
  if(!policy->mask||!policy->count||!policy->allowed[0])continue; /* Accepted fixed/no-customization weapons. */
  int result=marin_filter_native_menu(&hf,NULL,active_weapon,active_donor,policy->mask,policy->allowed,policy->count,&removed);assert(result); unsigned ri=0;for(;ri<rule_count&&rules[ri].weapon!=active_weapon;ri++){}assert(ri<rule_count);
  uintptr_t view=(uintptr_t)menu_package(active_weapon);
  unsigned choices=0,capacity=0;
  if(level_count){
   assert(view&&(void*)view!=(void*)roots[0]);
   if(wi==4||wi==10||wi==12)assert(unmatched_children((uintptr_t)roots[0],&rules[ri])>0); /* three reported crashes reproduced */
   assert(!unmatched_children(view,&rules[ri])); /* no null sorter entries */
   for(size_t j=0;j<policy->count;j++){uint32_t id=policy->allowed[j];for(unsigned f=0;f<sizeof(fixture_ids)/sizeof(*fixture_ids);f++)if(fixture_ids[f]==id&&policy->mask&(1u<<fixture_slots[f])){assert(has(view,mixed(id,active_weapon)));choices++;}}
   for(unsigned l=0;l<level_count;l++){uint64_t n=0;memcpy(&n,levels[0][l]+0x830,8);capacity+=(unsigned)n;memcpy(&n,levels[0][l]+0x840,8);capacity+=(unsigned)n;}
   grows+=choices>capacity;
   assert((uintptr_t)menu_package(active_donor)==(uintptr_t)roots[1]);
  }else assert(!view);
  assert(!memcmp(before_roots,roots,sizeof roots)&&!memcmp(before_levels,levels,sizeof levels)&&!memcmp(before_rewards,rewards,sizeof rewards)&&!memcmp(before_unlocks,unlocks,sizeof unlocks));
  assert(marin_filter_native_menu(&hf,NULL,active_weapon,active_donor,policy->mask,policy->allowed,policy->count,&removed)==2);
  if(level_count){assert((uintptr_t)menu_package(active_weapon)==view);marin_menu_views_reset();uintptr_t updated=(uintptr_t)menu_package(active_weapon);assert(updated&&updated!=view);for(size_t j=0;j<policy->count;j++){uint32_t id=policy->allowed[j];for(unsigned f=0;f<sizeof(fixture_ids)/sizeof(*fixture_ids);f++)if(fixture_ids[f]==id&&policy->mask&(1u<<fixture_slots[f]))assert(has(view,mixed(id,active_weapon)));}}
  printf("PASS menu%u/24 choices=%u native-capacity=%u; originals unchanged\n",wi+1,choices,capacity);
 }
 (void)grows;assert(hook_count==2);puts("PASS: Beezle-style query views for24 weapons, real captured slot metadata, accepted attachment choices, no native writes, hook signature refusal/chaining, cache/reset and borrowed lifetime");
}
