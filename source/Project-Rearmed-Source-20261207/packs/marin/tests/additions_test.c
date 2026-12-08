#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include "../src/additions.c"
#ifdef NDEBUG
#error Assertions must remain enabled
#endif
typedef struct TestRow {uint64_t id;char component[80];size_t bytes;int native;unsigned char data[32768],snapshot[32768];} TestRow;
static TestRow rows[512];static unsigned nr,damage_count,projectile_count,weapon_count,entity_count,call_count,writes,loads,events;
static HfEventCallback on_ready;static HfTickCallback on_tick;
static uint64_t item_entities[5];static uint32_t item_ids[5];
static TestRow* row(uint64_t id,const char* name){for(unsigned i=0;i<nr;i++)if(rows[i].id==id&&!strcmp(rows[i].component,name))return &rows[i];return NULL;}
static TestRow* make_row(uint64_t id,const char* name,size_t bytes,int native){TestRow* r=row(id,name);if(r)return r;assert(nr<N(rows)&&bytes<=32768);r=&rows[nr++];r->id=id;r->bytes=bytes;r->native=native;snprintf(r->component,sizeof r->component,"%s",name);return r;}
static void fixture(uint64_t id,const char* name,size_t n,const char* hex){TestRow* r=make_row(id,name,n,1);assert(strlen(hex)==2*n);for(size_t i=0;i<n;i++){unsigned v=0;assert(sscanf(hex+2*i,"%2x",&v)==1);r->data[i]=(unsigned char)v;}memcpy(r->snapshot,r->data,n);}
#include "additions_fixture.h"
#include "declared_packages.h"
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+8*i,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t tail=0;memcpy(&tail,b+n/8*8,n%8);if(n%8){h^=tail;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static uintptr_t record(const char* name,uint64_t id,uint32_t* size){TestRow* r=row(id,name);*size=r?(uint32_t)r->bytes:0;return r?(uintptr_t)r->data:0;}
static uintptr_t setting(const char* name,uint32_t id){TestRow* r=row(id,name);return r?(uintptr_t)r->data:0;}
static uintptr_t damage_row(uint32_t id){return setting("DamageInfo",id);}
static uintptr_t projectile_row(uint32_t id){return setting("ProjectileSettings",id);}
static uintptr_t explosion_row(uint32_t id){return setting("ExplosionSettings",id);}
static int read_memory(uintptr_t at,void* out,size_t n){assert(at&&n);memcpy(out,(const void*)at,n);return 0;}
static int write_memory(uintptr_t at,const void* bytes,size_t n){int owned=0;for(unsigned i=0;i<nr;i++)if(at>=(uintptr_t)rows[i].data&&at+n<=(uintptr_t)rows[i].data+rows[i].bytes){assert(!rows[i].native);owned=1;break;}assert(owned);memcpy((void*)at,bytes,n);writes++;return 0;}
static int set(HfMod* mod,HfRef target,const HfField* f,const HfValue* value){(void)mod;TestRow* r=row(target,f->component);assert(r&&!r->native&&f->offset+f->size<=r->bytes&&f->layout==25480438&&f->type==value->type);unsigned char bytes[8]={0};switch(value->type){case HF_TYPE_U8:{uint8_t v=(uint8_t)value->number;memcpy(bytes,&v,1);break;}case HF_TYPE_U16:{uint16_t v=(uint16_t)value->number;memcpy(bytes,&v,2);break;}case HF_TYPE_U32:{uint32_t v=(uint32_t)value->number;memcpy(bytes,&v,4);break;}case HF_TYPE_I32:{int32_t v=(int32_t)value->number;memcpy(bytes,&v,4);break;}case HF_TYPE_F32:{float v=(float)value->number;memcpy(bytes,&v,4);break;}case HF_TYPE_U64:memcpy(bytes,&value->u64,8);break;default:assert(0);}memcpy(r->data+f->offset,bytes,f->size);return 0;}
static int live(HfMod* m,HfRef t,const HfField* f,const HfValue* v,uint32_t flags){assert(!flags);set(m,t,f,v);return HF_APPLIES_RESPAWN;}
static void clone(uint64_t base,uint64_t id){unsigned count=nr;for(unsigned i=0;i<count;i++)if(rows[i].id==base){TestRow* r=make_row(id,rows[i].component,rows[i].bytes,0);memcpy(r->data,rows[i].data,r->bytes);}}
static uint32_t add_damage(HfMod* m,const HfDamage* d){(void)m;assert(d->scale==1);uint32_t id=1000+damage_count++;TestRow* r=make_row(id,"DamageInfo",sizeof(HfDamageInfo),0),*base=row(d->base,"DamageInfo");if(base)memcpy(r->data,base->data,r->bytes);memcpy(r->data,&id,4);return id;}
static uint32_t add_projectile(HfMod* m,const HfProjectile* p){(void)m;uint32_t id=2000+projectile_count++;TestRow* r=make_row(id,"ProjectileSettings",sizeof(HfProjectileSettings),0),*base=row(p->base,"ProjectileSettings");if(base)memcpy(r->data,base->data,r->bytes);memcpy(r->data,&id,4);memcpy(r->data+60,&p->damage,4);if(p->impact_explosion)memcpy(r->data+144,&p->impact_explosion,4);return id;}
static uint32_t add_blast(HfMod* m,const HfExplosion* e){(void)m;assert(e->base==197&&e->damage==1005);TestRow* r=make_row(3000,"ExplosionSettings",152,0);memcpy(r->data,row(197,"ExplosionSettings")->data,152);memcpy(r->data+4,&e->damage,4);return 3000;}
static uint32_t add_weapon(HfMod* m,const HfWeapon* w){(void)m;unsigned i=weapon_count++;if(i>=2)i++;assert(i<5&&w->own_all&&w->base==add_guns[i].base&&w->projectile==2000+i&&!strcmp(w->designation," "));uint64_t id=hash(w->unit);clone(add_guns[i].donor,id);item_entities[i]=id;item_ids[i]=(uint32_t)(id>>32);memcpy(row(id,"UnitComponentData")->data,&id,8);memcpy(row(id,"LoadoutEntryComponentData")->data,&item_ids[i],4);memcpy(row(id,"ProjectileWeaponComponentData")->data,&w->projectile,4);return item_ids[i];}
static uint64_t entity(uint32_t item){for(unsigned i=0;i<5;i++)if(item_ids[i]==item)return item_entities[i];return 0;}
static uint64_t add_entity(HfMod* m,const HfEntity* e){(void)m;assert(e->own_all);if(e->base==HF_ENTITY_MAXIGUN_BACKPACK)assert(!strcmp(e->title,"M431 Ammo Pack"));if(e->base==HF_ENTITY_AUTOCANNON_BACKPACK)assert(!e->unit);entity_count++;uint64_t id=hash(e->name);clone(e->base,id);if(e->unit)memcpy(row(id,"UnitComponentData")->data,&id,8);return id;}
static uint32_t stratagem(HfMod* m,const HfStratagem* s){(void)m;assert(s->payload_count==2&&s->payload[0]==entities[call_count?8:6]&&s->loads_item==items[call_count?4:3]&&s->package==asset_package&&s->editor_entities[1].entity==entities[call_count?7:5]);return 4000+call_count++;}
static int load(HfMod* m,uint64_t p){(void)m;int known=0;for(unsigned i=0;i<N(declared_packages);i++)known|=p==declared_packages[i];assert(known&&"a raw patch filename is not a registered SDK package");loads++;return HF_PACKAGE_RESIDENT;}
static uint8_t can_get(uint64_t type,uint64_t name){assert(type==0xe0a48d0be9a7453full&&name);return 1;}
static uintptr_t function(HfMod* m,const char* name){(void)m;assert(!strcmp(name,"CanGetResource"));return (uintptr_t)can_get;}
static uintptr_t module(const char* n,size_t* size){(void)n;*size=0;return 0;}
static int on(HfMod* m,HfEvent e,HfEventCallback cb,void* u){(void)m;(void)u;assert(e==HF_EVENT_ENTITIES_READY);on_ready=cb;events++;return 0;}
static void log_message(HfMod* m,const char* format,...){(void)m;va_list args;va_start(args,format);vprintf(format,args);putchar('\n');va_end(args);}
int rearmed_tick_add(const HfApi* a,HfMod* m,HfTickCallback cb,void* u){(void)a;(void)m;(void)u;on_tick=cb;return 1;}
int rc_set_penetration_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(entity(item)==e&&(trait==658390125u||trait==3085090887u));return 1;}
int rc_remove_weapon_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(e==entities[3]&&item==items[3]&&(trait==1325312028u||trait==658390125u));return 1;}
int rc_add_weapon_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(e==entities[3]&&item==items[3]&&trait==3591930318u);return 1;}
int marin_filter_native_menu(const HfApi* a,HfMod* m,uint32_t w,uint32_t d,uint32_t mask,const uint32_t* choices,size_t n,uint32_t* removed){(void)a;(void)m;assert((w==items[0]&&d==add_guns[0].base&&mask==62&&n==28&&choices==br_choices)||(w==items[1]&&d==add_guns[1].base&&mask==12&&n==14&&choices==jar_choices));*removed=0;return 1;}
static uint32_t u32(uint64_t id,const char* c,unsigned offset){uint32_t v=0;TestRow* r=row(id,c);if(!r)fprintf(stderr,"MISSING fixture row %llu %s offset%u\n",(unsigned long long)id,c,offset);assert(r);memcpy(&v,r->data+offset,4);return v;}
int main(void){
 native_fixture();HfApi hf={0};hf.add_weapon=add_weapon;hf.add_entity=add_entity;hf.add_damage=add_damage;hf.add_projectile=add_projectile;hf.add_explosion=add_blast;hf.add_stratagem=stratagem;hf.weapon_entity=entity;hf.resource_hash=hash;hf.set_field=set;hf.set_live=live;hf.component_record=record;hf.projectile_row=projectile_row;hf.damage_row=damage_row;hf.explosion_row=explosion_row;hf.read=read_memory;hf.write=write_memory;hf.load_package=load;hf.function=function;hf.log=log_message;hf.on=on;hf.module_base=module;
 assert(!marin_additions_init(&hf,NULL));assert(weapon_count==4&&entity_count==4&&call_count==2&&damage_count==6&&projectile_count==5&&events==1&&loads==0);
 on_ready(NULL,HF_EVENT_ENTITIES_READY,NULL);on_tick(NULL,0,NULL);assert(!pending&&prepared&&loads==1);
 assert(u32(entities[0],"WeaponDataComponentData",140)==2&&u32(entities[0],"WeaponDataComponentData",144)==3);
 assert(u32(entities[1],"WeaponMagazineComponentData",136)==5&&entities[2]==0&&items[2]==0);
 assert(!row(entities[2],"WeaponChargeComponentData")&&!row(entities[2],"WeaponHeatComponentData"));
 assert(!u32(entities[3],"ProjectileWeaponComponentData",offsetof(HfProjectileWeapon,weapon_function_projectile_type)));
 assert(u32(damage_ids[3],"DamageInfo",4)==500&&u32(damage_ids[3],"DamageInfo",12)==6&&!u32(projectile_ids[3],"ProjectileSettings",144)&&!u32(projectile_ids[3],"ProjectileSettings",156));
 assert(u32(entities[7],"DepositComponentData",0)==550&&u32(entities[7],"DepositComponentData",4)==550);float rpm=0;memcpy(&rpm,row(entities[4],"ProjectileWeaponComponentData")->data+4,4);assert(rpm==400);
 for(unsigned i=0;i<5;i++){if(!addition_enabled(i))continue;assert((i<2)==!!u32(entities[i],"WeaponCustomizationComponentData",0x12fc));assert(!u32(entities[i],"EncyclopediaComponentData",36));assert(u32(entities[i],"ProjectileWeaponComponentData",0)==projectile_ids[i]);}
 uint64_t model=0;memcpy(&model,row(entities[5],"UnitComponentData")->data,8);assert(model==HF_ENTITY_AUTOCANNON_BACKPACK);
 assert(u32(entities[0],"WeaponMagazineComponentData",136)==20&&u32(damage_ids[0],"DamageInfo",4)==60);
 assert(u32(entities[1],"WeaponDataComponentData",152)==1);
 assert(u32(entities[1],"WeaponCustomizationComponentData",0)==2&&u32(entities[1],"WeaponCustomizationComponentData",80)==2&&u32(entities[1],"WeaponCustomizationComponentData",84)==3&&u32(entities[1],"WeaponCustomizationComponentData",8)==3&&u32(entities[1],"WeaponCustomizationComponentData",12)==0x80fbe63du);
 float recoil=0;memcpy(&recoil,row(entities[0],"WeaponDataComponentData")->data+offsetof(HfWeaponData,recoil_climb_vertical),4);assert(recoil==39);
 unsigned previous_writes=writes;on_tick(NULL,0,NULL);assert(writes==previous_writes&&loads==1);
 for(unsigned i=0;i<nr;i++)if(rows[i].native)assert(!memcmp(rows[i].data,rows[i].snapshot,rows[i].bytes));
 puts("PASS: four new/restored registrations; Rebuke not registered; private feeds/models/backpacks; AP6 kinetic500; Deuce550/400; native snapshots unchanged; completed startup stops polling");return 0;
}



uint32_t marin_attachment_editor_item(uint32_t weapon,uint32_t original){if(weapon==944670139u&&original==362157u)return 342915749u;if(weapon==944670139u&&original==841650739u)return 1385040905u;if(weapon==944670139u&&original==1485903299u)return 1889523468u;if(weapon==3268991458u&&original==1485903299u)return 1889523468u;if(weapon==944670139u&&original==2414856036u)return 4277965997u;if(weapon==944670139u&&original==2934027845u)return 1158902884u;if(weapon==944670139u&&original==3207983096u)return 2358057864u;if(weapon==944670139u&&original==3432499358u)return 3198102266u;if(weapon==944670139u&&original==3441477456u)return 3879743244u;if(weapon==944670139u&&original==3651359518u)return 391742492u;if(weapon==944670139u&&original==3905063732u)return 3556822862u;if(weapon==3268991458u&&original==3905063732u)return 3556822862u;if(weapon==944670139u&&original==3991914513u)return 1801807388u;return original;}

