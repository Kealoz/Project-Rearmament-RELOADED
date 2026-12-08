#include "traits_editor.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "hellforge_mod.h"
#include "native_compat.h"
#include "tick_dispatch.h"
#include "menu_filter.h"
#include "assets.h"
#include "executioner_attachment_editor.h"
#include "executioner_generated.h"
#define N(a) (sizeof(a)/sizeof(*(a)))
static const HfApi* api;
static uint32_t projectile,damage,item;
static uint64_t entity;
static int pending,menu_ready,last_stage,side_verified;
static ULONGLONG began,next_tick;
static int private_feed(void){
 const char* names[]={"ProjectileWeaponComponentData","WeaponMagazineComponentData"};
 for(unsigned i=0;i<2;i++){
  uint32_t bytes=0,native_bytes=0;unsigned char before[8192],native[8192];
  uintptr_t row=api->component_record(names[i],entity,&bytes),donor=api->component_record(names[i],HF_ENTITY_BR14_ADJUDICATOR,&native_bytes);
  if(!row||row==donor||!donor||bytes!=native_bytes||bytes>sizeof before||api->read(row,before,bytes)||api->read(donor,native,bytes))return 0;
  RcFeedPatch patches[33];size_t count=0;
  for(unsigned j=0;j<(i?32u:1u);j++){
   unsigned off=i?(unsigned)offsetof(HfWeaponMagazine,pattern)+4*j:0;
   if(off+4>bytes)return 0;
   uint32_t current=0,stock=0;memcpy(&current,before+off,4);memcpy(&stock,native+off,4);
   if(current==projectile)continue;
   if(stock!=HF_PROJECTILE_BR14_ADJUDICATOR){if(current!=stock)return 0;continue;}
   if(current!=stock)return 0;
   patches[count++]=(RcFeedPatch){off,current,projectile};
  }
  if(count&&!rc_apply_private_feed(api,entity,names[i],patches,count))return 0;
 }
 return 1;
}
static void tick(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
 if(now-began>90000){pending=0;api->log(mod,"Executioner setup timeout at stage%d; retain logs",last_stage);return;}
 int stage=1;
 if(!flash_assets_ready(api,mod)||!private_feed())goto wait;
 stage=2;if(!rc_remap_model_records(api,entity,executioner_models,N(executioner_models)))goto wait;
 stage=3;if(!executioner_attachment_editor_ready())goto wait;
 if(!menu_ready){uint32_t removed=0;menu_ready=flash_filter_native_menu(api,mod,item,HF_ITEM_BR14_ADJUDICATOR,0x25eu,&removed);}if(!menu_ready)goto wait;
 side_verified=1;pending=0;api->log(mod,"XBR-18 Executioner verified: private Adjudicator projectile/damage/feed, supplied model/state machine, native optics/muzzles/underbarrels/paint and private F8 attachment fields; polling stopped");return;
wait:if(last_stage!=stage){last_stage=stage;api->log(mod,"Executioner waiting stage%d (feed,model,paint menu)",stage);}
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;pending=1;side_verified=0;menu_ready=0;last_stage=0;began=GetTickCount64();next_tick=0;}
int flash_executioner_init(const HfApi* hf,HfMod* mod){
 api=hf;
 HfDamage d={0};d.size=sizeof d;d.base=HF_DAMAGE_BR14_ADJUDICATOR;d.name="armscompanies/flash/executioner/damage";d.scale=1;damage=api->add_damage(mod,&d);if(!damage)return 1;
 HfProjectile p={0};p.size=sizeof p;p.base=HF_PROJECTILE_BR14_ADJUDICATOR;p.name="armscompanies/flash/executioner/projectile";p.damage=damage;projectile=api->add_projectile(mod,&p);if(!projectile)return 1;
 HfWeapon w={0};w.size=sizeof w;w.base=HF_ITEM_BR14_ADJUDICATOR;w.unit="armscompanies/flash/executioner/weapon";w.designation="XBR-18";w.name="Executioner";w.description="Manufacturer: Flash Industries\nAn experimental service rifle built around a reinforced Adjudicator action and a compact precision housing. Its modular sight rail and medium-penetrating ammunition turn disciplinary recommendations into immediate field decisions. All sentences are subject to ammunition availability.";w.sound_from=HF_ITEM_BR14_ADJUDICATOR;w.own_all=1;w.projectile=projectile;
 item=api->add_weapon(mod,&w);entity=api->weapon_entity(item);if(item!=EXEC_ITEM||entity!=EXEC_ENTITY)return 1;
 flash_traits_own(entity,item);
 HfField f=HF_FIELD(LoadoutPackage,package);HfValue v=HF_U64(api->resource_hash("trio/rearmed/flash/guns_dependencies"));if(api->set_field(mod,entity,&f,&v))return 1;
 static const uint32_t slots[]={2,1,4,3,6,9};
 for(unsigned i=0;i<10;i++){f=(HfField)HF_FIELD_AT(WeaponCustomization,slots,i);v=(HfValue)HF_U32(i<6?slots[i]:0);if(api->set_field(mod,entity,&f,&v))return 1;}
 if(executioner_attachment_editor_init(api,mod))return 1;
 return api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,tick,NULL);
}

int flash_side_executioner_ready(uint32_t candidate){return side_verified&&candidate==EXEC_ITEM;}
