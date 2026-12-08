#include "additions.h"
#include "native_compat.h"
#include "menu_filter.h"
#include "attachment_editor.h"
#include "traits_editor.h"
#include "verified_fields.h"
#include "tick_dispatch.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdio.h>

#define N(a) (sizeof(a)/sizeof *(a))
typedef struct AddGroup {unsigned kind,index;HfSet* sets;size_t count;} AddGroup;
typedef struct AddGun {const char* unit;const char* title;uint32_t base;uint64_t donor;uint32_t projectile_base,damage_base;} AddGun;
typedef struct AddRemap {uint64_t from,to;} AddRemap;
typedef struct AddRemaps {const AddRemap* rows;size_t count;} AddRemaps;
#include "additions_generated.h"
#include "additions_menu.h"
/* Temporarily disabled; retain source/assets and stable indexes for repair. */
static int addition_enabled(unsigned i){return i!=2;}
static int group_enabled(const AddGroup* g){return g->kind<3&&addition_enabled(g->index);}
static const HfApi* api;
static uint64_t asset_package;
static int pending,prepared,last_stage,package_state,side_verified;
static ULONGLONG began,next_check;
static const char* const descriptions[]={
 "Manufacturer: MarinKunzie Tactical Weaponry\nA reinforced two-round burst rifle built to place paired heavy-penetrating shots into the same target. Ammunition expenditure is limited by design; patriotic restraint remains the operator's responsibility.",
 "Manufacturer: MarinKunzie Tactical Weaponry\nA compact Dominator-pattern rifle with a five-round magazine. Each deliberate shot carries the authority required to resolve a disagreement with heavily equipped dissidents.",
 "Manufacturer: MarinKunzie Tactical Weaponry\nIssued to officers whose final warning must be brief and illuminating, the Rebuke delivers fifteen immediate plasma discharges without a charging cycle. Every glowing impact is a formally recorded objection on behalf of Super Earth.",
 "Manufacturer: MarinKunzie Tactical Weaponry\nA backpack-supplied anti-tank rifle firing armour-piercing fin-stabilised discarding-sabot ammunition. Its penetrator delivers direct impact damage without an explosive payload.",
 "Manufacturer: MarinKunzie Tactical Weaponry\nA backpack-fed heavy support weapon supplied with 550 rounds and a deliberate 400-round-per-minute firing cycle. Super Earth's official answer to a problem that refuses to stay suppressed."
};

/* HellForge grows a component table when many mods add records (run ff40a84f:
 * LoadoutEntry 386 -> 610 slots). It rebuilds only the index at the new slot count,
 * keeps every row number and the records after it unchanged, and writes the new
 * size in the header (table_growth.c RebuildTable at 806685d8). So the slot count
 * is read from the header: the vanilla count, or a larger one that fits exactly.
 * 0 (refuse) for anything else or past the 2048 slots the lookups can hold. */
static uint32_t rc_grown_slots(uint32_t extent,uint32_t slots,uint32_t tail){
    if(extent==slots*16u+tail)return slots;
    if(extent<tail||(extent-tail)%16u)return 0;
    uint32_t grown=(extent-tail)/16u;
    return grown>slots&&grown<=2048u?grown:0;
}
/* Unknown model-bound tables are read through a pinned, bounded lookup. Only
 * appended, unaliased records may be written; no native owner arrays are replaced. */
static uintptr_t table_row(uint64_t entity,unsigned index,unsigned slots,unsigned count,unsigned stride,int own){
 size_t image=0;uintptr_t game=api->module_base("game.dll",&image),world=0,table=0;
 unsigned char head[32],map[32768];unsigned component=0,extent=0;
 if(!game||image<0x346bfa0u||slots>2048||api->read(game+0x346bf98,&world,8)||!world||
    api->read(world+0xf12478+8u*index,&table,8)||table<32||api->read(table-32,head,32))return 0;
 memcpy(&component,head,4);memcpy(&extent,head+20,4);
 if(component!=index||memcmp(head+8,"LDLD",4)||!(slots=rc_grown_slots(extent,slots,count*stride))||api->read(table,map,slots*16))return 0;
 unsigned found=0,row=0;
 for(unsigned i=0;i<slots;i++){uint64_t key=0;unsigned r=0;memcpy(&key,map+16*i,8);memcpy(&r,map+16*i+8,4);if(key==entity){row=r;found++;}}
 if(found!=1||row>=count+1024||(own&&row<count))return 0;
 if(own)for(unsigned i=0;i<slots;i++){uint64_t key=0;unsigned r=0;memcpy(&key,map+16*i,8);memcpy(&r,map+16*i+8,4);if(key&&key!=entity&&r==row)return 0;}
 return table+(uintptr_t)slots*16+(uintptr_t)row*stride;
}
typedef struct ModelPart {const char* name;unsigned size,index,slots,count;} ModelPart;
static const ModelPart model_parts[]={
 {"UnitComponentData",136,0,0,0}, {"WeaponCustomizationComponentData",4872,0,0,0},
 {"WeaponReloadComponentData",80,0,0,0}, {"WeaponMagazineComponentData",160,0,0,0},
 {"LoadoutPackageComponentData",32,0,0,0}, {"MaterialSwapComponentData",1888,89,96,48},
 {"AnimationComponentData",112,158,1520,760}
};
static uintptr_t model_row(uint64_t entity,const ModelPart* part,int own){
 uint32_t size=0;uintptr_t p=api->component_record(part->name,entity,&size);
 if(p&&size==part->size)return p;
 return part->index?table_row(entity,part->index,part->slots,part->count,part->size,own):0;
}
static int replace_record(uintptr_t dst,const unsigned char* bytes,size_t n){
 unsigned char before[4872],check[4872];if(!dst||n>sizeof before||api->read(dst,before,n))return 0;
 if(!memcmp(before,bytes,n))return 1;
 if(api->write(dst,bytes,n)||api->read(dst,check,n)||memcmp(bytes,check,n)){api->write(dst,before,n);return 0;}return 1;
}
static int models(void){
 unsigned char bytes[4872];
 /* The Talon supplies its own rig/reload/model records. Verdict supplies the
  * ordinary magazine-driven firing system, so there is no charging component. */
 for(unsigned pass=0;pass<4;pass++)for(unsigned j=0;j<N(model_parts);j++){
  unsigned i=pass==4?5:pass;
  if(!addition_enabled(i))continue;
  const ModelPart* p=&model_parts[j];uintptr_t dst=model_row(entities[i],p,1),base=model_row(entity_bases[i],p,0);
  if(!dst){if(!base)continue;return 0;}
  if(dst==base)return 0;
  int talon=i==2&&j!=3&&j!=4;
  uintptr_t src=talon?model_row(HF_ENTITY_LAS58_TALON,p,0):dst;
  if(!src){if(!base)continue;return 0;}
  if(api->read(src,bytes,p->size))return 0;
  const AddRemaps* map=&model_remaps[i==5?3:i];
  for(size_t at=0;at+8<=p->size;at+=4){uint64_t v=0;memcpy(&v,bytes+at,8);for(size_t k=0;k<map->count;k++)if(v==map->rows[k].from){memcpy(bytes+at,&map->rows[k].to,8);break;}}
  if(j==0)memcpy(bytes,&entities[i],8);
  if(!replace_record(dst,bytes,p->size))return 0;
 }
 return 1;
}
static HfRef target(const AddGroup* g){return g->kind==0?entities[g->index]:g->kind==1?damage_ids[g->index]:g->kind==2?projectile_ids[g->index]:g->kind==3?plasma_damage:plasma_blast;}
static int feed(const HfSet* s){return (!strcmp(s->field.component,"ProjectileWeaponComponentData")&&(s->field.offset==0||s->field.offset==offsetof(HfProjectileWeapon,weapon_function_projectile_type)))||
 (!strcmp(s->field.component,"WeaponMagazineComponentData")&&s->field.offset==offsetof(HfWeaponMagazine,first_projectile))||
 (!strcmp(s->field.component,"WeaponRoundsComponentData")&&(s->field.offset==64||s->field.offset==68));}
static int queue_group(HfMod* mod,const AddGroup* g){if(!group_enabled(g))return 1;for(size_t i=0;i<g->count;i++)if(!feed(&g->sets[i])&&api->set_field(mod,target(g),&g->sets[i].field,&g->sets[i].value))return 0;return 1;}
static int patch_feeds(HfMod* mod){
 for(unsigned gi=0;gi<N(field_groups);gi++){
  const AddGroup* g=&field_groups[gi];if(g->kind||!group_enabled(g))continue;
  for(size_t i=0;i<g->count;i++){
   const HfSet* s=&g->sets[i];if(!feed(s))continue;
   uint32_t size=0,ns=0,current=0,native=0,wanted=(uint32_t)s->value.number,check=0;
   uintptr_t dst=api->component_record(s->field.component,entities[g->index],&size),src=api->component_record(s->field.component,entity_bases[g->index],&ns);
   if(!dst||dst==src||size<s->field.offset+4||api->read(dst+s->field.offset,&current,4))return 0;
   if(current==wanted)continue;
   if(src&&ns==size&&api->read(src+s->field.offset,&native,4))return 0;
   if(current&&current!=native)return 0;
   if(wanted){uint32_t id=0;uintptr_t p=api->projectile_row(wanted);if(!p||api->read(p,&id,4)||id!=wanted)return 0;}
   if(api->set_live)api->set_live(mod,entities[g->index],&s->field,&s->value,0);
   if(api->read(dst+s->field.offset,&check,4))return 0;
   if(check!=wanted&&(api->write(dst+s->field.offset,&wanted,4)||api->read(dst+s->field.offset,&check,4)||check!=wanted)){api->write(dst+s->field.offset,&current,4);return 0;}
  }
 }
 return 1;
}
static int fixed_menu(unsigned i){
 uint32_t size=0,nsize=0;uintptr_t dst=api->component_record("WeaponCustomizationComponentData",entities[i],&size),base=api->component_record("WeaponCustomizationComponentData",entity_bases[i],&nsize);
 if(!dst){return i>=3;}
 if(dst==base||size!=4872)return 0;
 uint32_t zero=0,check=1;
 if(api->write(dst+0x12fc,&zero,4)||api->read(dst+0x12fc,&check,4)||check)return 0;
 return 1;
}
/* Keep Talon barrel/ejection animation events, but drive ammunition with
 * the ordinary magazine reload ability. No WeaponHeat is installed. */
static int copy_plasma_reload(void){
 uint32_t size=0,ns=0;unsigned char bytes[80];
 uintptr_t dst=api->component_record("WeaponReloadComponentData",entities[2],&size),src=api->component_record("WeaponReloadComponentData",HF_ENTITY_LAS58_TALON,&ns);
 if(!dst||!src||dst==src||size!=80||ns!=80||api->read(src,bytes,80))return 0;
 uint32_t ability=2799;float duration=4.583333492279053f;memcpy(bytes+4,&ability,4);memcpy(bytes+56,&duration,4);return replace_record(dst,bytes,80);
}
static int presentation(void){
 /* Empty designation strings make the SDK retain the donor designation.
  * Clear only the owned encyclopedia field; full authored names stay intact. */
 for(unsigned pass=0;pass<7;pass++){
  unsigned i=pass<5?pass:pass==5?5:7;
  if(!addition_enabled(i))continue;
  uint32_t n=0,nn=0,zero=0,check=1;
  uintptr_t row=api->component_record("EncyclopediaComponentData",entities[i],&n),native=api->component_record("EncyclopediaComponentData",entity_bases[i],&nn);
  if(!row||n!=56)row=table_row(entities[i],76,1330,665,56,1);
  if(!row||row==native||api->write(row+36,&zero,4)||api->read(row+36,&check,4)||check)return 0;
 }
 if(!addition_enabled(2))return 1;
 uint32_t n=0,nn=0,category=0,check=0;
 uintptr_t row=api->component_record("EquipmentComponentData",entities[2],&n),source=api->component_record("EquipmentComponentData",HF_ENTITY_PLAS15_LOYALIST,&nn);
 if(!row||n!=232)row=table_row(entities[2],233,688,345,232,1);
 if(!source||nn!=232)source=table_row(HF_ENTITY_PLAS15_LOYALIST,233,688,345,232,0);
 if(!row||!source||row==source||api->read(source+128,&category,4)||category!=31||api->write(row+128,&category,4)||api->read(row+128,&check,4)||check!=category)return 0;
 return 1;
}
static int prepare_models(HfMod* mod){
 if(!models()||(addition_enabled(2)&&!copy_plasma_reload()))return 0;
 /* Copying a model's opaque binding prefix must not reintroduce donor defaults. */
 for(unsigned gi=0;gi<N(field_groups);gi++){
  const AddGroup* g=&field_groups[gi];if(g->kind||g->index!=2||!group_enabled(g))continue;
  if(strcmp(g->sets[0].field.component,"WeaponCustomizationComponentData")&&strcmp(g->sets[0].field.component,"WeaponReloadComponentData"))continue;
  for(size_t i=0;i<g->count;i++)if(!api->set_live||api->set_live(mod,entities[2],&g->sets[i].field,&g->sets[i].value,0)<0)return 0;
 }
 for(unsigned i=0;i<5;i++)if(addition_enabled(i)&&i!=0&&i!=1&&!fixed_menu(i))return 0;
 return 1;
}
static void wait_stage(HfMod* mod,int stage){if(last_stage!=stage){last_stage=stage;api->log(mod,"Marin additions waiting at stage %d (1 assets,2 model bindings,3 feeds,4 fields,5 traits,6 names/category,7 native menus)",stage);}}
static void verify(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_check)return;next_check=now+250;
 if(now-began>90000){pending=0;api->log(mod,"Marin additions ERROR: startup verification timed out at stage %d; retain logs",last_stage);return;}
 if(package_state!=HF_PACKAGE_RESIDENT){package_state=api->load_package(mod,asset_package);if(package_state<=0){pending=0;api->log(mod,"Marin additions ERROR: asset package refused; no repeated package requests");return;}if(package_state!=HF_PACKAGE_RESIDENT){wait_stage(mod,1);return;}}
 HfFn_CanGetResource can=(HfFn_CanGetResource)api->function(mod,"CanGetResource");if(!can)return;
 for(unsigned i=0;i<9;i++)if(addition_enabled(i)&&i!=6&&i!=8&&!can(0xe0a48d0be9a7453full,i==5?HF_ENTITY_AUTOCANNON_BACKPACK:entities[i])){wait_stage(mod,1);return;}
 if(!prepared){if(!prepare_models(mod)){wait_stage(mod,2);return;}prepared=1;}
 if(!patch_feeds(mod)){wait_stage(mod,3);return;}
 for(unsigned i=0;i<N(field_groups);i++)if(group_enabled(&field_groups[i])&&!rc_verify_fields(api,target(&field_groups[i]),field_groups[i].sets,field_groups[i].count,NULL)){wait_stage(mod,4);return;}
 const uint32_t traits[]={658390125u,3085090887u,3085090887u,658390125u,658390125u};
 for(unsigned i=0;i<5;i++)if(addition_enabled(i)&&!rc_set_penetration_trait(api,entities[i],items[i],traits[i])){wait_stage(mod,5);return;}
 /* APFSDS is a kinetic round; an inherited explosive label would be misleading. */
 if(!rc_remove_weapon_trait(api,entities[3],items[3],1325312028u)){wait_stage(mod,5);return;}
 if(!rc_remove_weapon_trait(api,entities[3],items[3],658390125u)||!rc_add_weapon_trait(api,entities[3],items[3],3591930318u)){wait_stage(mod,5);return;}
 if(!presentation()) {wait_stage(mod,6);return;}
 uint32_t removed=0;if(!marin_filter_native_menu(api,mod,items[0],add_guns[0].base,638,br_choices,N(br_choices),&removed)){wait_stage(mod,7);return;}
 if(!marin_filter_native_menu(api,mod,items[1],add_guns[1].base,588,jar_choices,N(jar_choices),&removed)){wait_stage(mod,7);return;}
 uint32_t charge_bytes=0;if(addition_enabled(2)&&api->component_record("WeaponChargeComponentData",entities[2],&charge_bytes)){api->log(mod,"Marin additions ERROR: Talon unexpectedly owns a charge component");pending=0;return;}
 side_verified=1;pending=0;api->log(mod,"Marin additions verified: BR62H AP4/two-shot burst, JAR5C five, Rebuke disabled, ATR18 500/AP6/no blasts and private backpack; Deuce 550 rounds/400 RPM; startup polling stopped");
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;pending=1;side_verified=0;prepared=0;last_stage=0;package_state=0;began=GetTickCount64();next_check=0;}
static void prepare_added_attachment_fields(void){
 for(unsigned gi=0;gi<N(field_groups);gi++){
  const AddGroup* g=&field_groups[gi];if(g->kind||g->index>1)continue;
  for(size_t i=0;i<g->count;i++){HfSet* f=&g->sets[i];if(!strcmp(f->field.component,"WeaponCustomizationComponentData")&&f->field.offset<80&&f->field.offset%8==4)f->value.number=marin_attachment_editor_item(items[g->index],(uint32_t)f->value.number);}
 }
}
int marin_additions_init(const HfApi* hf,HfMod* mod){
 api=hf;if(!api->add_entity||!api->add_stratagem||!api->set_live)return 1;
 asset_package=api->resource_hash("trio/rearmed/marin/additions_0112/dependencies");
 for(unsigned i=0;i<5;i++){
  char name[160];snprintf(name,sizeof name,"%s/damage",add_guns[i].unit);
  HfDamage d={0};d.size=sizeof d;d.base=add_guns[i].damage_base;d.name=name;d.scale=1;damage_ids[i]=api->add_damage(mod,&d);if(!damage_ids[i])return 1;
 }
 HfDamage d={0};d.size=sizeof d;d.base=PLASMA_DAMAGE_BASE;d.name="trio/rearmed/marin/plasma_talon/blast_damage";d.scale=1;plasma_damage=api->add_damage(mod,&d);if(!plasma_damage)return 1;
 HfExplosion e={0};e.size=sizeof e;e.base=197;e.name="trio/rearmed/marin/plasma_talon/blast";e.damage=plasma_damage;plasma_blast=api->add_explosion(mod,&e);if(!plasma_blast)return 1;
 for(unsigned i=0;i<5;i++){
  char name[160];snprintf(name,sizeof name,"%s/round",add_guns[i].unit);
  HfProjectile p={0};p.size=sizeof p;p.base=add_guns[i].projectile_base;p.name=name;p.damage=damage_ids[i];if(i==2)p.impact_explosion=plasma_blast;
  projectile_ids[i]=api->add_projectile(mod,&p);if(!projectile_ids[i])return 1;
  if(!addition_enabled(i))continue;
  HfWeapon w={0};w.size=sizeof w;w.base=add_guns[i].base;w.unit=add_guns[i].unit;w.name=add_guns[i].title;w.designation=" ";w.description=descriptions[i];w.own_all=1;w.projectile=projectile_ids[i];if(i==2)w.sound_from=HF_ITEM_PLAS1_SCORCHER;
  items[i]=api->add_weapon(mod,&w);entities[i]=api->weapon_entity(items[i]);if(!items[i]||entities[i]!=api->resource_hash(entity_names[i]))return 1;
  marin_traits_own(entities[i],items[i]);
 }
 for(unsigned i=5;i<9;i++){
  HfEntity part={0};part.size=sizeof part;part.name=entity_names[i];part.base=entity_bases[i];part.own_all=1;part.title=i==7?"M431 Ammo Pack":i==5?"ATR-18 Ammunition Backpack":NULL;part.designation=" ";if(i==7)part.unit=entity_names[i];entities[i]=api->add_entity(mod,&part);if(entities[i]!=api->resource_hash(entity_names[i]))return 1;
 }
 prepare_added_attachment_fields();bind_fields();for(unsigned i=0;i<N(field_groups);i++)if(!queue_group(mod,&field_groups[i]))return 1;
 /* Load only the supplied models and selected dependency package, not entire
  * donor packages. Audio and native fixed parts are in the additive data recipe. */
 for(unsigned i=0;i<9;i++){
  if(!addition_enabled(i))continue;
  HfField f=HF_FIELD(LoadoutPackage,package);HfValue v=HF_U64(asset_package);
  if(api->set_field(mod,entities[i],&f,&v))return 1;
  if(i<5){HfField audio=HF_FIELD(LoadoutPackage,audio_resource);HfValue bank=HF_U64(firing_audio[i]);if(api->set_field(mod,entities[i],&audio,&bank))return 1;}
 }
 static uint64_t payload[2][2];static HfEditorEntity editor[2][4];
 for(unsigned i=0;i<2;i++){
  unsigned gun=i?4:3,pack=i?7:5,pod=i?8:6;payload[i][0]=entities[pod];payload[i][1]=0x73f8498bffdcf415ull;
  editor[i][0]=(HfEditorEntity){entities[gun],entity_bases[gun]};editor[i][1]=(HfEditorEntity){entities[pack],entity_bases[pack]};editor[i][2]=(HfEditorEntity){entities[pod],entity_bases[pod]};
  HfStratagem s={0};s.size=sizeof s;s.base=i?HF_STRATAGEM_M1000_MAXIGUN:HF_STRATAGEM_AC8_AUTOCANNON;s.name=i?"trio/m431_eviscerator/stratagem":"trio/rearmed/marin/atr18/stratagem";s.title=i?"M431 The Deuce":"ATR-18";s.description=descriptions[gun];s.payload=payload[i];s.payload_count=2;s.loads_item=items[gun];s.package=asset_package;s.flags=HF_TRAIT_SUPPORT_WEAPON|HF_TRAIT_HELLPOD|HF_TRAIT_ARMOR_PIERCING;s.editor_entities=editor[i];s.icon=i?"trio/arsenal/icons/stratagem/deuce":"trio/rearmed/marin/atr18/icon";
  calls[i]=api->add_stratagem(mod,&s);if(!calls[i])return 1;
 }
 api->log(mod,"Marin additions registered: three new weapons and Deuce; Rebuke temporarily disabled; native balance and existing24 weapon definitions unchanged");
 return api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,verify,NULL);
}





int marin_side_addition_ready(uint32_t item){return side_verified&&(item==items[0]||item==items[1]);}
