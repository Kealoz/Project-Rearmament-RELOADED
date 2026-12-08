#include <assert.h>
#include <stdio.h>
#include "../src/new_weapons.c"
typedef struct Row {uint64_t id;const char* component;uint32_t size;unsigned char data[65536];} Row;
static Row rows[64];static unsigned row_count,damage_count,projectile_count,weapon_count,entity_count,call_count,writes,reload_sets;
static void put(uint64_t id,const char* name,const void* data,unsigned size){assert(row_count<64&&size<=65536);Row* r=&rows[row_count++];r->id=id;r->component=name;r->size=size;memcpy(r->data,data,size);}
#include "new_weapon_fixtures.h"
static Row* get(uint64_t id,const char* name){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].component,name))return &rows[i];return NULL;}
static int read_mem(uintptr_t p,void* out,size_t n){assert(p);memcpy(out,(void*)p,n);return 0;}
static int write_mem(uintptr_t p,const void* v,size_t n){int own=0;for(unsigned i=0;i<row_count;i++)if(p>=(uintptr_t)rows[i].data&&p+n<=(uintptr_t)rows[i].data+rows[i].size)own=1;assert(own);memcpy((void*)p,v,n);writes++;return 0;}
static uintptr_t record(const char* name,uint64_t id,uint32_t* size){if(!strcmp(name,"LoadoutEntryComponentData"))return 0;Row* r=get(id,name);if(!r)return 0;*size=r->size;return(uintptr_t)r->data;}
static uintptr_t damage_row(uint32_t id){Row* r=get(id,"DamageInfo");return r?(uintptr_t)r->data:0;}
static uintptr_t projectile_row(uint32_t id){Row* r=get(id,"ProjectileSettings");return r?(uintptr_t)r->data:0;}
static uint64_t hash(const char* s){return !strcmp(s,units[0])?NEW_PISTOL_ENTITY:!strcmp(s,units[1])?NEW_AMR_ENTITY:0xb32a1cff21ee0fa7ull;}
static uint64_t weapon_entity(uint32_t id){return id==(uint32_t)(NEW_PISTOL_ENTITY>>32)?NEW_PISTOL_ENTITY:id==(uint32_t)(NEW_AMR_ENTITY>>32)?NEW_AMR_ENTITY:0;}
static uint32_t add_damage(HfMod* mod,const HfDamage* d){(void)mod;assert(d->size==sizeof *d&&d->scale==1&&d->base==(damage_count?206u:99u));uint32_t id=1000+damage_count++;put(id,"DamageInfo",d->base==99?fixture_damage_99:fixture_damage_206,76);memcpy(get(id,"DamageInfo")->data,&id,4);return id;}
static uint32_t add_projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(p->size==sizeof *p&&p->base==(projectile_count?226u:15u)&&p->damage==1000+projectile_count&&!p->impact_explosion&&!p->expiry_explosion);uint32_t id=1200+projectile_count++;unsigned char b[272]={0};memcpy(b,&id,4);memcpy(b+60,&p->damage,4);put(id,"ProjectileSettings",b,sizeof b);return id;}
static uint32_t add_weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(w->size==sizeof *w&&w->base==(weapon_count?HF_ITEM_APW1_ANTIMATERIEL_RIFLE:HF_ITEM_P113_VERDICT)&&w->own_all==1&&w->projectile==1200+weapon_count&&!strcmp(w->designation," "));uint64_t id=hash(w->unit);seed(id,weapon_count++);uint32_t item=(uint32_t)(id>>32);memcpy(get(id,"LoadoutEntryComponentData")->data,&item,4);return item;}
static uint64_t add_entity(HfMod* mod,const HfEntity* e){(void)mod;assert(!entity_count++&&e->size==sizeof *e&&e->base==0x891ada7d553b69dbull&&e->own_all==1);seed(NEW_RACK_ENTITY,2);return NEW_RACK_ENTITY;}
static HfStratagemSettings call_settings;
static uint32_t add_call(HfMod* mod,const HfStratagem* s){(void)mod;assert(!call_count++&&s->size==sizeof *s&&s->base==HF_STRATAGEM_APW1_ANTIMATERIEL_RIFLE&&s->payload_count==2&&s->payload[0]==NEW_RACK_ENTITY&&s->payload[1]==0x73f8498bffdcf415ull&&s->loads_item==(uint32_t)(NEW_AMR_ENTITY>>32)&&s->package==package&&s->editor_entities[0].entity==NEW_AMR_ENTITY&&s->editor_entities[1].entity==NEW_RACK_ENTITY&&!s->editor_entities[2].entity);call_settings.type=350;call_settings.call_in_time=3;call_settings.payload=(uint64_t)(uintptr_t)s->payload;call_settings.payload_count=2;return 350;}
static uintptr_t stratagem_row(uint32_t id){return id==350?(uintptr_t)&call_settings:0;}
static int set(HfMod* mod,HfRef id,const HfField* f,const HfValue* v){(void)mod;assert(strcmp(f->component,"LoadoutEntryComponentData"));assert(strcmp(f->component,"WeaponReloadComponentData"));reload_sets+=!strcmp(f->component,"WeaponReloadComponentData");Row* r=get(id,f->component);assert(r&&f->offset+f->size<=r->size);unsigned char b[8]={0};switch(v->type){case HF_TYPE_U8:{uint8_t n=(uint8_t)v->number;memcpy(b,&n,1);break;}case HF_TYPE_U32:{uint32_t n=(uint32_t)v->number;memcpy(b,&n,4);break;}case HF_TYPE_I32:{int32_t n=(int32_t)v->number;memcpy(b,&n,4);break;}case HF_TYPE_F32:{float n=(float)v->number;memcpy(b,&n,4);break;}case HF_TYPE_U64:memcpy(b,&v->u64,8);break;default:assert(0);}memcpy(r->data+f->offset,b,f->size);return 0;}
static int on(HfMod* mod,HfEvent ev,HfEventCallback cb,void* u){(void)mod;(void)u;assert(ev==HF_EVENT_ENTITIES_READY&&cb==ready);return 0;}
int rearmed_tick_add(const HfApi* hf,HfMod* mod,HfTickCallback cb,void* u){(void)hf;(void)mod;(void)u;assert(cb==tick);return 1;}
static void quiet(HfMod* mod,const char* s,...){(void)mod;(void)s;}
static int missing_icon;
static uint8_t can_icon(uint64_t type,uint64_t key){assert((type==0xeac0b497876adedfull||type==0xcd4238c6a0c69e32ull)&&key==0x1fb1e6d830360da4ull);return !missing_icon;}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"CanGetResource"));return(uintptr_t)can_icon;}
int rc_remap_model_records(const HfApi* hf,uint64_t e,const RcModelRemap* m,size_t n){(void)hf;assert((e==NEW_PISTOL_ENTITY&&m==pistol_models&&n==N(pistol_models))||(e==NEW_AMR_ENTITY&&m==amr_models&&n==N(amr_models)));return 1;}
int rc_set_penetration_trait(const HfApi* hf,uint64_t e,uint32_t item,uint32_t trait){(void)hf;assert(item==e>>32&&trait==658390125u);Row* r=get(e,"LoadoutEntryComponentData");memcpy(r->data+12,&trait,4);return 1;}
int rc_set_suppressed_trait(const HfApi* hf,uint64_t e,uint32_t item){(void)hf;assert(e==NEW_AMR_ENTITY&&item==e>>32);uint32_t tag=1933041026u;memcpy(get(e,"LoadoutEntryComponentData")->data+16,&tag,4);return 1;}
int main(void){
 HfApi hf={0};hf.add_entity=add_entity;hf.add_stratagem=add_call;hf.stratagem_row=stratagem_row;hf.resource_hash=hash;hf.add_damage=add_damage;hf.add_projectile=add_projectile;hf.add_weapon=add_weapon;hf.weapon_entity=weapon_entity;hf.set_field=set;hf.component_record=record;hf.damage_row=damage_row;hf.projectile_row=projectile_row;hf.read=read_mem;hf.write=write_mem;hf.on=on;hf.log=quiet;
 assert(!flash_new_weapons_init(&hf,NULL));assert(weapon_count==2&&damage_count==2&&projectile_count==2&&entity_count==1&&call_count==1&&!reload_sets);
 assert(!memcmp(get(NEW_PISTOL_ENTITY,"WeaponReloadComponentData")->data,fixture_verdict_WeaponReloadComponentData,80));assert(!memcmp(get(NEW_AMR_ENTITY,"WeaponReloadComponentData")->data,fixture_amr_WeaponReloadComponentData,80));
 assert(!memcmp(get(1000,"DamageInfo")->data+4,"\xa5\0\0\0\x41\0\0\0",8));assert(!memcmp(get(1001,"DamageInfo")->data+4,"\x52\x01\0\0\xa9\0\0\0",8));
 uint32_t capacity=0;memcpy(&capacity,get(NEW_PISTOL_ENTITY,"WeaponMagazineComponentData")->data+136,4);assert(capacity==7&&get(NEW_PISTOL_ENTITY,"WeaponMagazineComponentData")->data[156]==1);
 hf.function=function;missing_icon=1;ready(NULL,HF_EVENT_ENTITIES_READY,NULL);tick(NULL,0,NULL);assert(pending&&last_wait==5);missing_icon=0;next_tick=0;tick(NULL,0,NULL);assert(!pending);assert(get(NEW_AMR_ENTITY,"ProjectileWeaponComponentData")->data[556]==1&&get(NEW_AMR_ENTITY,"WeaponDataComponentData")->data[112]==1);
 uint64_t delivered=0;memcpy(&delivered,get(NEW_RACK_ENTITY,"HellpodRackComponentData")->data,8);assert(delivered==NEW_AMR_ENTITY);
 /* A foreign projectile is never overwritten by feed repair. */
 uint32_t foreign=999;memcpy(get(NEW_AMR_ENTITY,"ProjectileWeaponComponentData")->data,&foreign,4);unsigned before=writes;assert(!feed(1)&&writes==before);
 puts("PASS: two private weapon/projectile/damage registrations,165/65 and338/169,AP4 bases,7+1 chamber,quiet paths,native reload bytes,private AMR rack/call-in/editor mapping,foreign-feed refusal and bounded setup");
}
