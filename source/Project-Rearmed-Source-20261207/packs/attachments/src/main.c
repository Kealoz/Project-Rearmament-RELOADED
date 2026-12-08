#include "side_module.h"
#include "menu_safety.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "pack.h"
#include "icons.h"
#include "tick_dispatch.h"
static const HfApi* api;static uint32_t projectile,wp_projectile;
#include "models.h"
static HfFn_CanGetResource can_get;
static volatile LONG published;static int pending,package_ready;static ULONGLONG began,next_tick;
#define GP_ENTITY 0x219c835d6ab0ca92ull
#define GP_WP_ENTITY 0x776c8ab4b7e7f0d4ull
#define ASSET_PACKAGE 0x351dab1210161424ull
int pack_published(void){return InterlockedCompareExchange(&published,0,0)!=0;}
HF_MOD_EXPORT uint32_t rearmed_attachment_choices_v1(uint32_t weapon,uint32_t mask,uint32_t* items,uint32_t capacity){
 if(!pack_published()||!items||!capacity||capacity>64)return 0;
 return pack_choices(weapon,mask,items,capacity);
}
static void ready(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)event;(void)user;InterlockedExchange(&published,0);pack_menu_reset();pending=1;package_ready=0;began=GetTickCount64();next_tick=0;
}
static int feed(void){
 const char* names[]={"ProjectileWeaponComponentData","WeaponRoundsComponentData"};
 const unsigned offsets[]={0,64},sizes[]={sizeof(HfProjectileWeapon),sizeof(HfWeaponRounds)};
 const uint64_t targets[]={GP_ENTITY,GP_WP_ENTITY};const uint32_t rounds[]={projectile,wp_projectile};
 uintptr_t rows[4];uint32_t before[4],check=0;
 for(unsigned a=0;a<2;a++)for(unsigned i=0;i<2;i++){
  unsigned j=2*a+i;uint32_t n=0,z=0;uintptr_t native=api->component_record(names[i],0x02cd7321cd8445f5ull,&z);
  rows[j]=api->component_record(names[i],targets[a],&n);
  if(!rows[j]||rows[j]==native||n!=sizes[i]||api->read(rows[j]+offsets[i],&before[j],4)||(before[j]!=263&&before[j]!=rounds[a]))return 0;
 }
 for(unsigned j=0;j<4;j++)if(before[j]!=rounds[j/2]){
  uint32_t wanted=rounds[j/2];if(api->write(rows[j]+offsets[j%2],&wanted,4)||api->read(rows[j]+offsets[j%2],&check,4)||check!=wanted){for(unsigned k=0;k<=j;k++)api->write(rows[k]+offsets[k%2],&before[k],4);return 0;}
 }
 return 1;
}
static void tick(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
 if(now-began>90000){pending=0;api->log(mod,"Attachments: setup incomplete; optional choices withheld, retain logs");return;}
 if(!feed())return;
 if(!package_ready){int state=api->load_package(mod,ASSET_PACKAGE);if(state!=HF_PACKAGE_RESIDENT)return;package_ready=1;}
 if(!can_get)can_get=(HfFn_CanGetResource)api->function(mod,"CanGetResource");
 if(!can_get)return;for(unsigned i=0;i<sizeof required_models/sizeof *required_models;i++)if(!can_get(0xe0a48d0be9a7453full,required_models[i]))return;
 for(unsigned i=0;i<sizeof required_effects/sizeof *required_effects;i++)if(!can_get(required_effects[i].type,required_effects[i].key))return;
 if(!pack_delta_ready())return;
 if(!pack_behavior_ready(api,mod)||!pack_preview_ready(api,mod)||!pack_child_guard_ready(api,mod)||
    !pack_flashlight_guard_ready(api,mod)||!pack_menu_init(api,mod))return;
 if(!pack_label_ready(api,mod))api->log(mod,"Attachments: HE/WP display labels unavailable; existing menu, preview and child safeguards remain active");
 InterlockedExchange(&published,1);pending=0;api->log(mod,"Rearmed Attachments ready: SDK private deltas/models verified; optional menus enabled; startup polling stopped");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
 if(!hf||hf->size<sizeof(HfApi)||hf->version<20||!hf->build_id||strcmp(hf->build_id(),"25480438")||!hf->add_damage||!hf->add_explosion||!hf->add_attachment||!hf->add_entity||!hf->add_projectile||!hf->set_field||!hf->on||!hf->on_game_thread||!hf->load_package||!hf->function||!hf->read||!hf->write)return 1;
 api=hf;
    if(!rearmed_menu_safety_init(hf,mod))return 1;
 HfProjectile p={0};p.size=sizeof p;p.base=263;p.name="trio/rearmed/attachments/gp31/projectile";
 projectile=api->add_projectile(mod,&p);if(!projectile)return 1;
 HfDamage direct={0};direct.size=sizeof direct;direct.base=225;direct.name="trio/rearmed/attachments/gp31/incendiary/direct_damage";direct.scale=1;
 uint32_t direct_id=api->add_damage(mod,&direct);if(!direct_id)return 1;
 HfDamage burn={0};burn.size=sizeof burn;burn.base=HF_DAMAGE_G13_INCENDIARY_IMPACT_DETONATION;burn.name="trio/rearmed/attachments/gp31/incendiary/blast_damage";burn.scale=1;
 uint32_t burn_id=api->add_damage(mod,&burn);if(!burn_id)return 1;
 HfExplosion fire={0};fire.size=sizeof fire;fire.base=HF_EXPLOSION_G13_INCENDIARY_IMPACT_DETONATION;fire.name="trio/rearmed/attachments/gp31/incendiary/explosion";fire.damage=burn_id;
 uint32_t fire_id=api->add_explosion(mod,&fire);if(!fire_id)return 1;
 HfProjectile wp={0};wp.size=sizeof wp;wp.base=263;wp.name="trio/rearmed/attachments/gp31/incendiary/projectile";wp.damage=direct_id;wp.impact_explosion=fire_id;wp.expiry_explosion=fire_id;
 wp_projectile=api->add_projectile(mod,&wp);if(!wp_projectile)return 1;
 const uint64_t entities[]={GP_ENTITY,GP_WP_ENTITY};const uint32_t rounds[]={projectile,wp_projectile};
 const char* names[]={"trio/rearmed/attachments/gp31/weapon","trio/rearmed/attachments/gp31/incendiary/weapon"};
 for(unsigned i=0;i<2;i++){
  HfEntity e={0};e.size=sizeof e;e.base=0x02cd7321cd8445f5ull;e.name=names[i];e.unit="trio/rearmed/attachments/gp31/model";e.own_all=1;e.title=i?"GP-31 Incendiary Launcher":"GP-31 Underbarrel Launcher";
  /* The underbarrel entity lacks EncyclopediaEntry. Supply only its text
   * component from the native GP31 pistol through SDK parts, then own it.
   * No handling, reload, model or projectile record is taken from the pistol. */
  /* SDK PartComponent accepts #76; this engine component has no SDK name. */
  const HfEntityPart text_parts[]={{"#76",HF_ENTITY_GP31_GRENADE_PISTOL},{NULL,0}};
  e.parts=text_parts;e.description=i?"40mm WP":"40mm HE";
  if(api->add_entity(mod,&e)!=entities[i])return 1;
  HfSet fields[]={{HF_FIELD(ProjectileWeapon,projectile),HF_U32(rounds[i])},{HF_FIELD(WeaponRounds,primary_projectile),HF_U32(rounds[i])}};
  for(unsigned j=0;j<2;j++)if(api->set_field(mod,entities[i],&fields[j].field,&fields[j].value))return 1;
 }
 if(!pack_side_init(api,mod)||pack_delta_init(api,mod)||rearmed_editor_init(api,mod)||api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,tick,NULL)||!rearmed_tick_start(api,mod))return 1;
 api->log(mod,"Optional Rearmed attachments: private SDK magazines/suppressors/GP31; compatible registered hosts only; no vanilla hosts or weapon-stat edits");return 0;
}

HF_MOD_EXPORT unsigned rearmed_side_defaults_v1(uint32_t weapon,uint32_t* out,unsigned cap){return pack_side_defaults(weapon,out,cap);}
