#include "traits_editor.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "native_compat.h"
#include "verified_fields.h"
#include "tick_dispatch.h"
#define N(a) (sizeof(a)/sizeof(*(a)))
#include "new_weapons_generated.h"
static const HfApi* api;
static uint32_t damage_ids[2],projectile_ids[2],items[2],call;
static uint64_t entities[2],rack,package;
static int pending,last_wait;static ULONGLONG began,next_tick;
static const char* const units[]={"armscompanies/flash/pistol/weapon","armscompanies/flash/amr/weapon"};
static const char* const titles[]={"P-1911 Old Faithful","APW-2 Veil"};
static const char* const descriptions[]={
 "Manufacturer: Flash Industries\nA seven-round service pistol built for disputes that outlast a regulation warning. Its reinforced action feeds heavy-penetrating ammunition from a detachable magazine, with room for one final argument in the chamber. Approved for officers, boarding parties and citizens whose paperwork is in order.",
 "Manufacturer: Flash Industries\nAn integrally suppressed anti-materiel rifle for observation teams whose reports require supporting evidence. Reduced-power heavy-penetrating ammunition trades impact damage for quieter firing, a concealed muzzle signature and steadier follow-up shots. The Ministry recommends keeping correspondence brief."};
static int queue(HfMod* mod,HfRef target,const HfSet* sets,size_t count){for(size_t i=0;i<count;i++)if(api->set_field(mod,target,&sets[i].field,&sets[i].value))return 0;return 1;}
static int fixed(uint64_t entity){
 uint32_t bytes=0,zero=0,before=0,check=1;uintptr_t row=api->component_record("WeaponCustomizationComponentData",entity,&bytes);
 if(!row||bytes!=4872||api->read(row+0x12fc,&before,4))return 0;
 if(!before)return 1;
 if(api->write(row+0x12fc,&zero,4)||api->read(row+0x12fc,&check,4)||check){api->write(row+0x12fc,&before,4);return 0;}return 1;
}
static int feed(unsigned i){
 uint32_t bytes=0,old=0,check=0;uintptr_t row=api->component_record("ProjectileWeaponComponentData",entities[i],&bytes);
 if(!row||bytes!=sizeof(HfProjectileWeapon)||api->read(row,&old,4))return 0;
 if(old==projectile_ids[i])return 1;
 if(old!=0&&old!=(i?HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE:HF_PROJECTILE_P113_VERDICT))return 0;
 uint32_t type=0;uintptr_t p=api->projectile_row(projectile_ids[i]);if(!p||api->read(p,&type,4)||type!=projectile_ids[i])return 0;
 if(api->write(row,&projectile_ids[i],4)||api->read(row,&check,4)||check!=projectile_ids[i]){api->write(row,&old,4);return 0;}return 1;
}
static void tick(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
 if(now-began>90000){pending=0;api->log(mod,"Flash additions: verification timed out at stage%d; retain logs",last_wait);return;}
 int stage=1;
 if(!feed(0)||!feed(1))goto waiting;
 stage=2;
 if(!rc_remap_model_records(api,entities[0],pistol_models,N(pistol_models))||!rc_remap_model_records(api,entities[1],amr_models,N(amr_models)))goto waiting;
 stage=3;
 if(!fixed(entities[0])||!fixed(entities[1])||!rc_set_penetration_trait(api,entities[0],items[0],658390125u)||!rc_set_penetration_trait(api,entities[1],items[1],658390125u)||!rc_set_suppressed_trait(api,entities[1],items[1]))goto waiting;
 stage=4;
 if(!rc_verify_fields(api,damage_ids[0],pistol_damage,N(pistol_damage),NULL)||!rc_verify_fields(api,damage_ids[1],amr_damage,N(amr_damage),NULL)||!rc_verify_fields(api,entities[0],pistol_stats,N(pistol_stats),NULL)||!rc_verify_fields(api,entities[1],amr_stats,N(amr_stats),NULL))goto waiting;
 stage=5;
 HfFn_CanGetResource can=(HfFn_CanGetResource)api->function(mod,"CanGetResource");
 const uint64_t icon=0x1fb1e6d830360da4ull;
 if(!can||!can(0xeac0b497876adedfull,icon)||!can(0xcd4238c6a0c69e32ull,icon))goto waiting;
 HfStratagemSettings settings;uintptr_t row=api->stratagem_row(call);uint64_t payload[2];
 if(!row||api->read(row,&settings,sizeof settings)||settings.type!=call||settings.payload_count!=2||!settings.payload||settings.call_in_time<=0||api->read(settings.payload,payload,sizeof payload)||payload[0]!=rack)goto waiting;
 pending=0;api->log(mod,"Flash additions verified: P-1911 165/65 damage AP4,7+1 rounds; APW-2 338/169 damage AP4,suppressed; native reload timing and private call-in retained; polling stopped");return;
waiting:if(last_wait!=stage){last_wait=stage;api->log(mod,"Flash additions waiting at stage%d (feed,model,mastery/tag,stats,call-in)",stage);}
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;pending=1;last_wait=0;began=GetTickCount64();next_tick=0;feed(0);feed(1);}
int flash_new_weapons_init(const HfApi* hf,HfMod* mod){
 api=hf;if(!api->add_entity||!api->add_stratagem||!api->stratagem_row)return 1;package=api->resource_hash("trio/rearmed/flash/guns_dependencies");
 const uint32_t db[]={HF_DAMAGE_P4_SENATOR,HF_DAMAGE_APW1_ANTIMATERIEL_RIFLE},pb[]={HF_PROJECTILE_P113_VERDICT,HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE},wb[]={HF_ITEM_P113_VERDICT,HF_ITEM_APW1_ANTIMATERIEL_RIFLE};
 for(unsigned i=0;i<2;i++){
  const char* dn=i?"armscompanies/flash/amr/damage":"armscompanies/flash/pistol/damage";const char* pn=i?"armscompanies/flash/amr/projectile":"armscompanies/flash/pistol/projectile";
  HfDamage d={0};d.size=sizeof d;d.base=db[i];d.name=dn;d.scale=1;damage_ids[i]=api->add_damage(mod,&d);if(!damage_ids[i])return 1;
  HfProjectile p={0};p.size=sizeof p;p.base=pb[i];p.name=pn;p.damage=damage_ids[i];projectile_ids[i]=api->add_projectile(mod,&p);if(!projectile_ids[i])return 1;
  HfWeapon w={0};w.size=sizeof w;w.base=wb[i];w.unit=units[i];w.name=titles[i];w.designation=" ";w.description=descriptions[i];w.own_all=1;w.projectile=projectile_ids[i];items[i]=api->add_weapon(mod,&w);entities[i]=api->weapon_entity(items[i]);if(!items[i]||entities[i]!=api->resource_hash(units[i]))return 1;
  flash_traits_own(entities[i],items[i]);
  if(!queue(mod,entities[i],fixed_menu,N(fixed_menu)))return 1;
  HfField f=HF_FIELD(LoadoutPackage,package);HfValue v=HF_U64(package);if(api->set_field(mod,entities[i],&f,&v))return 1;
 }
 if(!queue(mod,entities[0],pistol_defaults,N(pistol_defaults)))return 1;
 if(!queue(mod,damage_ids[0],pistol_damage,N(pistol_damage))||!queue(mod,damage_ids[1],amr_damage,N(amr_damage))||!queue(mod,entities[0],pistol_stats,N(pistol_stats))||!queue(mod,entities[1],amr_stats,N(amr_stats)))return 1;
 HfEntity e={0};e.size=sizeof e;e.base=0x891ada7d553b69dbull;e.name="armscompanies/flash/amr/rack";e.own_all=1;rack=api->add_entity(mod,&e);if(rack!=NEW_RACK_ENTITY)return 1;
 HfSet rack_fields[]={{HF_FIELD(HellpodRack,slot0_item),HF_U64(entities[1])},{HF_FIELD(HellpodRack,slot1_item),HF_U64(entities[1])},{HF_FIELD(LoadoutPackage,package),HF_U64(package)}};
 if(!queue(mod,rack,rack_fields,N(rack_fields)))return 1;
 static uint64_t payload[2];payload[0]=rack;payload[1]=0x73f8498bffdcf415ull;static HfEditorEntity editor[3];editor[0]=(HfEditorEntity){entities[1],HF_ENTITY_APW1_ANTIMATERIEL_RIFLE};editor[1]=(HfEditorEntity){rack,0x891ada7d553b69dbull};
 HfStratagem s={0};s.size=sizeof s;s.base=HF_STRATAGEM_APW1_ANTIMATERIEL_RIFLE;s.name="armscompanies/flash/amr/stratagem";s.title=titles[1];s.description=descriptions[1];s.package=package;s.loads_item=items[1];s.payload=payload;s.payload_count=2;s.editor_entities=editor;s.icon="armscompanies/flash/amr/call_icon";s.flags=HF_TRAIT_SUPPORT_WEAPON|HF_TRAIT_HELLPOD;call=api->add_stratagem(mod,&s);if(!call)return 1;
 return api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,tick,NULL);
}
