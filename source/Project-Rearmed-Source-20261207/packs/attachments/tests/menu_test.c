#include <assert.h>
#include <stdio.h>
#include "../src/menu.c"
static unsigned char root[112],levels[0x848],rewards[12],before_root[112],before_levels[0x848],before_rewards[12];static unsigned supplied=1,on=1;
int pack_published(void){return on;}
unsigned pack_choices(uint32_t w,uint32_t m,uint32_t* ids,unsigned cap){(void)m;assert(cap>=1);if(w!=123&&w!=0x34d3d6e1u)return 0;ids[0]=555;return supplied;}
static int rd(uintptr_t p,void* b,size_t n){if(!p)return 1;memcpy(b,(void*)p,n);return 0;}
static uint8_t* original(uint32_t w){return w==123||w==0x34d3d6e1u?root:NULL;}
static const char* cap_folder(HfMod* m){(void)m;return "work/nightly-migration-20261123/attachments-capability-fixture";}
static unsigned missing_lines;static void quiet(HfMod* m,const char* text,...){(void)m;if(strstr(text,"MISSING"))missing_lines++;}
int main(void){HfApi hf={0};hf.read=rd;hf.log=quiet;api=&hf;next_package=original;uintptr_t lp=(uintptr_t)levels,rp=(uintptr_t)rewards;uint64_t n=1;memcpy(root+96,&lp,8);memcpy(root+104,&n,8);memcpy(levels+0x828,&rp,8);memcpy(levels+0x830,&n,8);uint32_t row[3]={1,777,1};memcpy(rewards,row,12);memcpy(before_root,root,112);memcpy(before_levels,levels,sizeof levels);memcpy(before_rewards,rewards,12);
 uint8_t* v=package(123);assert(v&&v!=root);assert(package(123)==v);uintptr_t copy=0;uint64_t count=0;memcpy(&copy,v+96,8);memcpy(&count,v+104,8);assert(count==2);uintptr_t rr=0;memcpy(&rr,(void*)(copy+0x848+0x828),8);uint32_t child=0;memcpy(&child,(void*)(rr+4),4);assert(child==mixed(555,123));assert(!memcmp(root,before_root,112)&&!memcmp(levels,before_levels,sizeof levels)&&!memcmp(rewards,before_rewards,12));
 pack_menu_reset();assert(package(123)!=v);on=0;assert(package(123)==root);on=1;assert(!package(999));
 // Already-present attachment rewards are not duplicated.
 memcpy(rewards+4,&child,4);pack_menu_reset();assert(package(123)==root);
 // Overfull menus are left alone rather than overrunning the game's 64 cards.
 n=65;memcpy(levels+0x830,&n,8);pack_menu_reset();assert(package(123)==root);
 // Trace the exact null-sort precursor without writing any source row.
 n=1;memcpy(levels+0x830,&n,8);memcpy(rewards,before_rewards,12);pack_menu_reset();
 unsigned char descriptors[88]={0};uint32_t id=555,used=1;memcpy(descriptors+8,&id,4);uintptr_t list=(uintptr_t)descriptors;
 trace_list(0x34d3d6e1u,1,0x3e,1,(uintptr_t)&list,(uintptr_t)&used);
 assert(missing_lines==1&&used==1&&!memcmp(rewards,before_rewards,12));
 assert(!memcmp(root,before_root,112)&&!memcmp(descriptors+8,&id,4));
 unsigned before=trace_queries;trace_list(123,1,0x3e,1,(uintptr_t)&list,(uintptr_t)&used);assert(trace_queries==before);
 trace_queries=24;trace_list(0x34d3d6e1u,1,0x3e,1,(uintptr_t)&list,(uintptr_t)&used);assert(trace_queries==24);
 // Real capability declaration allows66cards; absence kept the earlier65-card test rejected.
 FILE* cf=fopen("work/nightly-migration-20261123/attachments-capability-fixture/registered-items.json","wb");assert(cf);fputs("{\"customizeCards\":127}",cf);fclose(cf);
 hf.size=sizeof hf;hf.logs_folder=cap_folder;Sleep(1100);assert(rc_customization_limit(&hf,NULL)==127);
 unsigned char many[127*12];for(unsigned i=0;i<127;i++){uint32_t reward[3]={1,777,1};memcpy(many+12*i,reward,12);}
 uintptr_t many_ptr=(uintptr_t)many;memcpy(levels+0x828,&many_ptr,8);n=65;memcpy(levels+0x830,&n,8);pack_menu_reset();
 uint8_t* bigger=package(123);assert(bigger&&bigger!=root);uint64_t count2=0;memcpy(&count2,bigger+104,8);assert(count2==2);
 n=127;memcpy(levels+0x830,&n,8);pack_menu_reset();assert(package(123)==root); // 127+1wouldoverflow displaycapacity.
 assert(!remove("work/nightly-migration-20261123/attachments-capability-fixture/registered-items.json"));
 puts("PASS: adaptive64/127cardbounds,66-cardacceptanceand128-cardrefusal;  read-only mismatch trace, host/log bounds;  optional mastery union, original/reward ownership unchanged, cache/reset, absent provider/weapon, duplicate suppression and 64-card bound");    unsigned char candidates[2*88]={0};
    unsigned char test_level[0x848]={0};
    uint32_t test_rewards[3][3]={{1,0,1},{1,0,1},{1,0,1}};
    uint32_t item_a=0x85745dc4u,item_b=0x0c895347u;
    memcpy(candidates+8,&item_a,4);
    memcpy(candidates+88+8,&item_b,4);
    test_rewards[0][1]=mixed(item_a,0xcc610058u);
    test_rewards[1][1]=mixed(item_a,0xcc610058u);
    test_rewards[2][1]=mixed(item_b,0xcc610058u)^1u;
    uintptr_t source_rewards=(uintptr_t)test_rewards;
    uint64_t reward_count=3;
    memcpy(test_level+0x828,&source_rewards,8);
    memcpy(test_level+0x830,&reward_count,8);
    ReclaimerBuild view={.source_levels=(uintptr_t)test_level,.level_count=1};
    assert(reconcile_reclaimer(&view,(uintptr_t)candidates,2));
    uint64_t kept=0;
    memcpy(&kept,view.copy+0x830,8);
    assert(kept==1 && test_rewards[1][1]==test_rewards[0][1]);
    free(view.copy);
    return 0;}
