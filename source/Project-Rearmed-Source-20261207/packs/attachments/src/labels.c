#include <string.h>
#include "pack.h"
#include "native_compat.h"
#include "hellforge_functions.h"
/* The R-menu reads TYPE metadata. Follow only the SDK's local held-weapon
 * event; remote assembly must never flip the local player's HE/WP label.
 * No extra tick/frame hook. No native weapon type or firing fields written. */
static const HfApi* label_api;
static HfFn_EntityDescriptor label_descriptor;
static uintptr_t label_game;
static uint32_t local_held,label_ids[2];
static uint64_t label_hosts[256];
static unsigned label_count;
static int label_subscribed;
static void label_write(uint64_t resource,unsigned variant){
 unsigned h=0;for(;h<label_count&&label_hosts[h]!=resource;h++){}if(h==label_count||variant>1)return;
 uint32_t size=0,before=0,check=0,wanted=label_ids[variant];uintptr_t row=label_api->component_record("WeaponDataComponentData",resource,&size);
 if(!wanted||!row||size!=sizeof(HfWeaponData)||label_api->read(row+180,&before,4)||before==wanted)return;
 if(before&&before!=0x049e6efcu&&before!=label_ids[0]&&before!=label_ids[1])return;
 if(label_api->write(row+180,&wanted,4)||label_api->read(row+180,&check,4)||check!=wanted)label_api->write(row+180,&before,4);
}
void pack_label_assembled(uint32_t entity,uint64_t resource,unsigned variant){
 if(!label_api||!local_held||entity!=local_held||!label_descriptor||variant>1)return;
 uintptr_t p=(uintptr_t)label_descriptor(entity);uint64_t key=0;uint32_t id=0;
 if(!p||label_api->read(p,&key,8)||label_api->read(p+8,&id,4)||id!=entity||key!=resource)return;
 label_write(resource,variant);
}
static int label_index(uintptr_t map,uint32_t key,uint32_t* index){
 uintptr_t entries=0;uint32_t slots,empty,mult;
 if(label_api->read(map,&entries,8)||label_api->read(map+8,&slots,4)||label_api->read(map+12,&empty,4)||label_api->read(map+16,&mult,4)||!entries||!slots||(slots&(slots-1))||slots>1048576||key==empty)return 0;
 for(unsigned i=0;i<64&&i<slots;i++){uint32_t pair[2];if(label_api->read(entries+8ull*((key*mult+i)&(slots-1)),pair,8)||pair[0]==empty)return 0;if(pair[0]==key){if(pair[1]>=1048576)return 0;*index=pair[1];return 1;}}
 return 0;
}
void pack_label_refresh(uint32_t entity){
 if(!label_api||!local_held||entity!=local_held||!label_descriptor)return;
 uintptr_t descriptor=(uintptr_t)label_descriptor(entity);uint64_t resource=0;uint32_t got=0;
 if(!descriptor||label_api->read(descriptor,&resource,8)||label_api->read(descriptor+8,&got,4)||got!=entity)return;
 unsigned h=0;for(;h<label_count&&label_hosts[h]!=resource;h++){}if(h==label_count)return;
 uintptr_t manager=0,rows=0;uint32_t index=0,child=0;
 if(label_api->read(label_game+0x3326a38,&manager,8)||!manager||!label_index(manager+0x278,entity,&index)||label_api->read(manager+0x2a0,&rows,8)||!rows||label_api->read(rows+128ull*index+0x64,&child,4)||!child||child==UINT32_MAX||child==entity)return;
 uintptr_t cd=(uintptr_t)label_descriptor(child);uint64_t cr=0;uint32_t ci=0;
 if(!cd||label_api->read(cd,&cr,8)||label_api->read(cd+8,&ci,4)||ci!=child)return;
 unsigned variant;if(cr==0x219c835d6ab0ca92ull)variant=0;else if(cr==0x776c8ab4b7e7f0d4ull)variant=1;else return;
 label_write(resource,variant);
}
static void held(HfMod* mod,const HfEventInfo* info,void* user){
 (void)mod;(void)user;if(!info||info->kind!=HF_ON_WEAPON||info->size<sizeof(HfWeaponEvent))return;
 const HfWeaponEvent* e=(const HfWeaponEvent*)info;local_held=e->entity;pack_label_refresh(local_held);
}
int pack_label_ready(const HfApi* api,HfMod* mod){
 if(label_subscribed)return 1;if(!api->subscribe)return 0;
 label_api=api;size_t size=0;label_game=api->module_base("game.dll",&size);if(!label_game||size<0x346bfa0)return 0;
 label_descriptor=(HfFn_EntityDescriptor)api->function(mod,"EntityDescriptor");if(!label_descriptor)return 0;
 label_ids[0]=rc_private_description(api,0x219c835d6ab0ca92ull);label_ids[1]=rc_private_description(api,0x776c8ab4b7e7f0d4ull);if(!label_ids[0]||!label_ids[1]||label_ids[0]==label_ids[1])return 0;
 RearmedEffectHost effects[1024];unsigned n=pack_effect_hosts(effects,1024);label_count=0;
 for(unsigned i=0;i<n;i++)if(effects[i].slot==1){uint64_t entity=api->weapon_entity(effects[i].item);if(!entity)continue;unsigned j=0;for(;j<label_count&&label_hosts[j]!=entity;j++){}if(j==label_count){if(label_count==256)return 0;label_hosts[label_count++]=entity;}}
 if(!label_count||!api->subscribe(mod,HF_ON_WEAPON,held,NULL,0))return 0;label_subscribed=1;return 1;
}
