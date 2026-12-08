#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "traits_editor.h"
#include "covenant.h"
#include "menus.h"
#include "native_compat.h"
#include "tick_dispatch.h"
#include "verified_fields.h"
static const HfApi* cov_api;
static uint32_t cov_damage,cov_projectile;
static unsigned cov_pending,cov_side_verified;static ULONGLONG cov_began,cov_next;
static HfFn_CanGetResource cov_can_get;
static HfSet cov_damage_fields[]={
 {HF_FIELD(DamageInfo,standard_damage),HF_I32(110)},
 {HF_FIELD_AT(DamageInfo,armor_penetration,0),HF_U32(2)},
 {HF_FIELD_AT(DamageInfo,armor_penetration,1),HF_U32(2)},
 {HF_FIELD_AT(DamageInfo,armor_penetration,2),HF_U32(2)},
 {HF_FIELD_AT(DamageInfo,armor_penetration,3),HF_U32(0)}};
static HfSet cov_projectile_fields[]={{HF_FIELD(ProjectileSettings,damage),HF_U32(0)}};
static HfSet cov_weapon_fields[]={
 {HF_FIELD(ProjectileWeapon,projectile),HF_U32(0)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,0),HF_F32(550)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,1),HF_F32(550)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,2),HF_F32(550)},
 {HF_FIELD_AT(WeaponData,fire_modes,2),HF_U32(0)},
 {HF_FIELD(Unit,unit),HF_U64(COVENANT_ENTITY)},
 {HF_FIELD(LoadoutPackage,package),HF_U64(0x92886bce7fd77d08ull)},
 {HF_FIELD(WeaponCustomization,optics_unit),HF_U64(COVENANT_SCOPE_2X)},
 {HF_FIELD(WeaponCustomization,magazine_unit),HF_U64(COVENANT_STANDARD_MAGAZINE)},
 {HF_FIELD(WeaponReload,wielder_event_0),HF_U32(0x96106b35u)},
 {HF_FIELD(WeaponReload,wielder_event_1),HF_U32(0xa465de63u)}};
#include "covenant_menu.h"
static int cov_queue(HfMod* mod,HfRef ref,HfSet* rows,size_t count){
 for(size_t i=0;i<count;i++)if(cov_api->set_field(mod,ref,&rows[i].field,&rows[i].value))return 0;
 return 1;
}
static void cov_ready(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)event;(void)user;cov_pending=1;cov_side_verified=0;cov_began=GetTickCount64();cov_next=0;
}
static int cov_feed(uint64_t entity){
 uint32_t size=0;uintptr_t row=cov_api->component_record("WeaponMagazineComponentData",entity,&size);
 if(!row||size!=sizeof(HfWeaponMagazine))return 0;
 HfWeaponMagazine magazine;if(cov_api->read(row,&magazine,sizeof magazine))return 0;
 RcFeedPatch patches[32];size_t n=0;
 for(unsigned i=0;i<32;i++)if(magazine.pattern[i]&&magazine.pattern[i]!=cov_projectile){
  if(magazine.pattern[i]!=HF_PROJECTILE_AR23_LIBERATOR)return 0;
  patches[n++]=(RcFeedPatch){(uint32_t)offsetof(HfWeaponMagazine,pattern)+4*i,magazine.pattern[i],cov_projectile};
 }
 return !n||rc_apply_private_feed(cov_api,entity,"WeaponMagazineComponentData",patches,n);
}
static void cov_tick(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!cov_pending)return;ULONGLONG now=GetTickCount64();if(now<cov_next)return;cov_next=now+250;
 if(now-cov_began>90000){cov_pending=0;cov_api->log(mod,"Covenant setup incomplete; save logs before testing");return;}
 uint64_t entity=cov_api->weapon_entity(COVENANT_ITEM);if(entity!=COVENANT_ENTITY)return;
 if(!cov_feed(entity))return; /* before any asset/menu wait */
 if(!cov_can_get)cov_can_get=(HfFn_CanGetResource)cov_api->function(mod,"CanGetResource");
 if(!cov_can_get)return;
 const uint64_t required[]={COVENANT_ENTITY,COVENANT_SHORT_MAGAZINE,COVENANT_STANDARD_MAGAZINE,COVENANT_DRUM_MAGAZINE,COVENANT_SCOPE_2X};
 for(unsigned i=0;i<sizeof required/sizeof *required;i++)if(!cov_can_get(0xe0a48d0be9a7453full,required[i]))return;
 if(!marlon_menu_ready(cov_api,mod,COVENANT_ITEM,entity,HF_ENTITY_AR23_LIBERATOR))return;
 if(!rc_set_loadout_category(cov_api,entity,COVENANT_ITEM,1)||!rc_set_penetration_trait(cov_api,entity,COVENANT_ITEM,300892437u))return;
 if(!rc_verify_fields(cov_api,cov_damage,cov_damage_fields,sizeof cov_damage_fields/sizeof *cov_damage_fields,NULL)||
    !rc_verify_fields(cov_api,cov_projectile,cov_projectile_fields,1,NULL)||
    !rc_verify_fields(cov_api,entity,cov_weapon_fields,sizeof cov_weapon_fields/sizeof *cov_weapon_fields,NULL))return;
 cov_side_verified=1;cov_pending=0;cov_api->log(mod,"AR16 Covenant ready:110 damage/AP2 light,550RPM, ARGL21 audio, private Legacy gun/hand animations,31 original vanilla choices; all private readbacks verified");
}
int marlon_covenant_init(const HfApi* api,HfMod* mod){
 cov_api=api;
 HfDamage d={0};d.size=sizeof d;d.base=HF_DAMAGE_AR23_LIBERATOR_AND_3_OTHERS;d.name=COVENANT_UNIT "/damage";d.scale=1;
 cov_damage=api->add_damage(mod,&d);if(!cov_damage)return 1;
 HfProjectile p={0};p.size=sizeof p;p.base=HF_PROJECTILE_AR23_LIBERATOR;p.name=COVENANT_UNIT "/projectile";p.damage=cov_damage;
 cov_projectile=api->add_projectile(mod,&p);if(!cov_projectile)return 1;
 HfWeapon w={0};w.size=sizeof w;w.base=HF_ITEM_AR23_LIBERATOR;w.unit=COVENANT_UNIT;w.designation="AR-16";w.name="Covenant";
 w.description="Manufacturer: MarlonBRVP Arms Company\nIssued under a standing contract with frontier garrisons, the Covenant trades cyclic speed for decisive, controlled fire. Its modular service chassis accepts familiar field attachments, ensuring that every promise made to the enemy can be kept.";
 w.projectile=cov_projectile;w.sound_from=HF_ITEM_ARGL21_ONETWO;w.own_all=1;
 if(api->add_weapon(mod,&w)!=COVENANT_ITEM||api->weapon_entity(COVENANT_ITEM)!=COVENANT_ENTITY)return 1;
 marlon_traits_own(COVENANT_ENTITY,COVENANT_ITEM);
 /* Native Helldiver was displayed by our borrowed menu but its new-weapon
  * child was absent from inventory on reload. Register the same service
  * finish as an SDK pattern scoped to this weapon; no texture swaps, native
  * ownership edits or profile writes. All other paint choices stay native. */
 static const uint32_t paint_weapons[]={COVENANT_ITEM};
 HfPattern finish={0};finish.size=sizeof finish;finish.base=0xbd04ca8cu;
 finish.name="trio/rearmed/marlon/covenant/paint/helldiver";finish.name_text="Helldiver";
 finish.weapons=paint_weapons;finish.weapon_count=1;
 if(!api->add_pattern||api->add_pattern(mod,&finish)!=COVENANT_HELLDIVER_PAINT)return 1;
 cov_projectile_fields[0].value.number=cov_damage;cov_weapon_fields[0].value.number=cov_projectile;
 if(!cov_queue(mod,cov_damage,cov_damage_fields,sizeof cov_damage_fields/sizeof *cov_damage_fields)||
    !cov_queue(mod,cov_projectile,cov_projectile_fields,1)||!cov_queue(mod,COVENANT_ENTITY,cov_menu_fields,sizeof cov_menu_fields/sizeof *cov_menu_fields)||!cov_queue(mod,COVENANT_ENTITY,cov_weapon_fields,sizeof cov_weapon_fields/sizeof *cov_weapon_fields))return 1;
 return api->on(mod,HF_EVENT_ENTITIES_READY,cov_ready,NULL)||!rearmed_tick_add(api,mod,cov_tick,NULL);
}

int marlon_covenant_side_ready(void){return cov_side_verified!=0;}
