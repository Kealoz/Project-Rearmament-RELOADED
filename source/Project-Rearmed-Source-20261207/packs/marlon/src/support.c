#include "traits_editor.h"
#include "support.h"
#include "native_compat.h"
#include "verified_fields.h"
#include "tick_dispatch.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#define N(a) (sizeof(a)/sizeof(*(a)))
typedef struct SupportFields {HfSet* sets;size_t count;} SupportFields;
typedef struct SupportProfile {const SupportFields* groups;size_t count;} SupportProfile;
static const HfApi* api;
static uint64_t support_entities[5];
static uint32_t support_damage_ids[2],support_projectile_ids[2],items[2],calls[2];
static uint64_t package;
static const char* names[]={"trio/mg207_cinder/weapon","trio/kinetic_trials/minigun/weapon","trio/kinetic_trials/minigun/backpack","trio/mg207_cinder/rack","trio/kinetic_trials/minigun/rack"};
static const uint64_t donors[]={HF_ENTITY_MG206_HEAVY_MACHINE_GUN,HF_ENTITY_M1000_MAXIGUN,HF_ENTITY_MAXIGUN_BACKPACK,0x0fd8b759412815ddull,0x73b63d637973c7a4ull};
static const char* titles[]={"MG-207 Cinder","M-82 Pacesetter"};
static const char* descriptions[]={
 "Manufacturer: MarlonBRVP Arms Company\nA compact heavy machine gun issued to colonial garrisons. Its 100-round incendiary belts are designed to hold corridors and perimeter gates with sustained fire.",
 "Manufacturer: MarlonBRVP Arms Company\nA belt-fed rotary support gun chambered for the MG-206's 12.5x100 mm cartridge. Its operator plants their feet before firing from a 500-round ammunition pack. Sustained fire establishes the pace; compliance is expected to follow."};
#include "support_generated.h"
static int pending,package_state,last_wait;static ULONGLONG began,next_check;
static int is_feed(const HfField* f){
 return (!strcmp(f->component,"ProjectileWeaponComponentData")&&f->offset==offsetof(HfProjectileWeapon,projectile))||
 (!strcmp(f->component,"WeaponMagazineComponentData")&&((f->offset>=4&&f->offset<132)||f->offset==132));
}
static int queue(HfMod* mod,HfRef target,const SupportFields* g){
 for(size_t i=0;i<g->count;i++)if(!is_feed(&g->sets[i].field)&&api->set_field(mod,target,&g->sets[i].field,&g->sets[i].value))return 0;
 return 1;
}
/* Install valid feeds on entity-ready BEFORE equipment spawn. Never gate ammo
 * repair on another weapon's textures, model residency or editor/menu setup. */
static int feeds(void){
 int all=1;
 for(unsigned i=0;i<2;i++)for(size_t j=0;j<support_profiles[i].count;j++){
  const SupportFields* g=&support_profiles[i].groups[j];const char* component=g->sets[0].field.component;
  if(strcmp(component,"ProjectileWeaponComponentData")&&strcmp(component,"WeaponMagazineComponentData"))continue;
  uint32_t size=0,ns=0;unsigned char before[sizeof(HfProjectileWeapon)],after[sizeof before],native[sizeof before],check[sizeof before];
  uintptr_t dst=api->component_record(component,support_entities[i],&size),src=api->component_record(component,donors[i],&ns);
  if(!dst||dst==src||size>sizeof before||api->read(dst,before,size)){all=0;continue;}
  int has_native=src&&size==ns&&!api->read(src,native,size);memcpy(after,before,size);int valid=1;
  for(size_t k=0;k<g->count;k++){
   const HfSet* f=&g->sets[k];if(!is_feed(&f->field))continue;uint32_t off=f->field.offset,wanted=(uint32_t)f->value.number,current=0,old=0;
   if(off+4>size){valid=0;break;}memcpy(&current,before+off,4);if(has_native)memcpy(&old,native+off,4);
   if(current!=wanted&&current&&(!has_native||current!=old)){valid=0;break;}
   if(wanted){uint32_t type=0;uintptr_t row=api->projectile_row(wanted);if(!row||api->read(row,&type,4)||type!=wanted){valid=0;break;}}
   memcpy(after+off,&wanted,4);
  }
  if(!strcmp(component,"WeaponMagazineComponentData")){uint32_t mode=0,first=0;memcpy(&mode,after,4);memcpy(&first,after+4,4);if(mode==1&&!first)valid=0;}
  if(!valid){all=0;continue;}
  if(memcmp(before,after,size)&&(api->write(dst,after,size)||api->read(dst,check,size)||memcmp(check,after,size))){api->write(dst,before,size);all=0;}
 }
 return all;
}
static int fixed_menu(unsigned i){
 uint32_t n=0,nn=0,before=0,zero=0,check=1;uintptr_t row=api->component_record("WeaponCustomizationComponentData",support_entities[i],&n),src=api->component_record("WeaponCustomizationComponentData",donors[i],&nn);
 if(!row||row==src||n!=4872||api->read(row+0x12fc,&before,4))return 0;
 if(!before)return 1;
 if(api->write(row+0x12fc,&zero,4)||api->read(row+0x12fc,&check,4)||check){api->write(row+0x12fc,&before,4);return 0;}return 1;
}
static void wait(HfMod* mod,int stage){if(last_wait!=stage){last_wait=stage;api->log(mod,"Marlon support waits at stage%d (1 feeds,2 private fields,3 fixed menus/traits,4 assets/call-in)",stage);}}
static void verify(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_check)return;next_check=now+250;
 if(now-began>90000){pending=0;api->log(mod,"Marlon support: verification timed out at stage%d; retain logs",last_wait);return;}
 if(!feeds()){wait(mod,1);return;}
 for(unsigned i=0;i<2;i++)if(!rc_verify_fields(api,support_damage_ids[i],damage_fields[i].sets,damage_fields[i].count,NULL)||!rc_verify_fields(api,support_projectile_ids[i],projectile_fields[i].sets,projectile_fields[i].count,NULL)){wait(mod,2);return;}
 for(unsigned i=0;i<5;i++)for(size_t j=0;j<support_profiles[i].count;j++)if(!rc_verify_fields(api,support_entities[i],support_profiles[i].groups[j].sets,support_profiles[i].groups[j].count,NULL)){wait(mod,2);return;}
 if(!rc_clear_designation(api,support_entities[0])||!rc_clear_designation(api,support_entities[1])||!rc_clear_designation(api,support_entities[2])||!fixed_menu(0)||!fixed_menu(1)||!rc_set_penetration_trait(api,support_entities[0],items[0],3085090887u)||!rc_set_penetration_trait(api,support_entities[1],items[1],658390125u)||!rc_set_incendiary_trait(api,support_entities[0],items[0])){wait(mod,3);return;}
 if(package_state!=HF_PACKAGE_RESIDENT){package_state=api->load_package(mod,package);if(package_state<=0){pending=0;api->log(mod,"Marlon support: declared asset package refused; no repeated request");return;}if(package_state!=HF_PACKAGE_RESIDENT){wait(mod,4);return;}}
 HfFn_CanGetResource can=(HfFn_CanGetResource)api->function(mod,"CanGetResource");if(!can){wait(mod,4);return;}
 for(unsigned i=0;i<3;i++)if(!can(0xe0a48d0be9a7453full,support_entities[i])){wait(mod,4);return;}
 for(unsigned i=0;i<2;i++){
  HfStratagemSettings s;uintptr_t row=api->stratagem_row(calls[i]);uint64_t payload[2];
  if(!row||api->read(row,&s,sizeof s)||s.type!=calls[i]||s.payload_count!=2||s.call_in_time<=0||!s.payload||api->read(s.payload,payload,sizeof payload)||payload[0]!=support_entities[i?4:3]){wait(mod,4);return;}
 }
 pending=0;api->log(mod,"Marlon support verified: Cinder110/AP3/incendiary/100 rounds; Pacesetter150/AP4/500-round private ammo pack/600-1000 RPM; private payloads and call-in verified; polling stopped");
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)event;(void)user;pending=1;last_wait=0;package_state=0;began=GetTickCount64();next_check=0;if(feeds())api->log(mod,"Marlon support: private feeds verified before equipment spawn");}
int marlon_support_init(const HfApi* hf,HfMod* mod){
 api=hf;if(!api->add_entity||!api->add_stratagem||!api->stratagem_row)return 1;package=api->resource_hash("trio/rearmed/marlon/guns_dependencies");
 const uint32_t db[]={118,205},pb[]={275,275};const char* dn[]={"trio/mg207_cinder/incendiary_damage","trio/kinetic_trials/minigun/damage"},*pn[]={"trio/mg207_cinder/incendiary_round","trio/kinetic_trials/minigun/round"};
 for(unsigned i=0;i<2;i++){
  HfDamage d={0};d.size=sizeof d;d.base=db[i];d.name=dn[i];d.scale=1;support_damage_ids[i]=api->add_damage(mod,&d);if(!support_damage_ids[i])return 1;
  HfProjectile p={0};p.size=sizeof p;p.base=pb[i];p.name=pn[i];p.damage=support_damage_ids[i];if(i)p.visual_from=HF_PROJECTILE_M1000_MAXIGUN;support_projectile_ids[i]=api->add_projectile(mod,&p);if(!support_projectile_ids[i])return 1;
  HfWeapon w={0};w.size=sizeof w;w.base=i?HF_ITEM_M1000_MAXIGUN:HF_ITEM_MG206_HEAVY_MACHINE_GUN;w.unit=names[i];w.name=titles[i];w.designation=" ";w.description=descriptions[i];w.projectile=support_projectile_ids[i];w.own_all=1;items[i]=api->add_weapon(mod,&w);support_entities[i]=api->weapon_entity(items[i]);if(!items[i]||support_entities[i]!=api->resource_hash(names[i]))return 1;
  marlon_traits_own(support_entities[i],items[i]);
 }
 for(unsigned i=2;i<5;i++){HfEntity e={0};e.size=sizeof e;e.base=donors[i];e.name=names[i];e.own_all=1;if(i==2){e.unit=names[i];e.title="M-82 Ammo Pack";e.designation=" ";}support_entities[i]=api->add_entity(mod,&e);if(support_entities[i]!=api->resource_hash(names[i]))return 1;}
 support_bind();
 for(unsigned i=0;i<2;i++)if(!queue(mod,support_damage_ids[i],&damage_fields[i])||!queue(mod,support_projectile_ids[i],&projectile_fields[i]))return 1;
 for(unsigned i=0;i<5;i++)for(size_t j=0;j<support_profiles[i].count;j++)if(!queue(mod,support_entities[i],&support_profiles[i].groups[j]))return 1;
 for(unsigned i=0;i<5;i++){HfField f=HF_FIELD(LoadoutPackage,package);HfValue v=HF_U64(package);if(api->set_field(mod,support_entities[i],&f,&v))return 1;}
 static uint64_t payload[2][2];static HfEditorEntity editor[2][4];
 for(unsigned i=0;i<2;i++){
  payload[i][0]=support_entities[i?4:3];payload[i][1]=0x73f8498bffdcf415ull;editor[i][0]=(HfEditorEntity){support_entities[i],donors[i]};editor[i][1]=(HfEditorEntity){support_entities[i?4:3],donors[i?4:3]};if(i)editor[i][2]=(HfEditorEntity){support_entities[2],donors[2]};
  HfStratagem s={0};s.size=sizeof s;s.base=i?HF_STRATAGEM_M1000_MAXIGUN:HF_STRATAGEM_MG206_HEAVY_MACHINE_GUN;s.name=i?"trio/kinetic_trials/minigun/stratagem":"trio/mg207_cinder/stratagem";s.title=titles[i];s.description=descriptions[i];s.icon=i?"trio/arsenal/icons/stratagem/pacesetter":"trio/arsenal/icons/stratagem/cinder";s.code=i?"DRURDL":"DLUDR";s.payload=payload[i];s.payload_count=2;s.package=package;s.loads_item=items[i];s.editor_entities=editor[i];s.flags=HF_TRAIT_SUPPORT_WEAPON|HF_TRAIT_HELLPOD|(i?(HF_TRAIT_BACKPACK|HF_TRAIT_CROWD_CONTROL):HF_TRAIT_FIRE);
  calls[i]=api->add_stratagem(mod,&s);if(!calls[i])return 1;
 }
 return api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,verify,NULL);
}
