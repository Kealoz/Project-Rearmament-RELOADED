#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/support.c"
typedef struct Row {uint64_t id;const char* component;unsigned char bytes[8192];unsigned size;} Row;
static Row rows[96];static unsigned row_count,damage_count,projectile_count,weapon_count,entity_count,call_count;
static HfStratagemSettings call_rows[2];static unsigned writes,native_writes,packages;
static HfEventCallback callback;
static unsigned csize(const char* n){
 if(!strcmp(n,"DamageInfo"))return sizeof(HfDamageInfo);if(!strcmp(n,"ProjectileSettings"))return sizeof(HfProjectileSettings);
 if(!strcmp(n,"ProjectileWeaponComponentData"))return sizeof(HfProjectileWeapon);if(!strcmp(n,"WeaponMagazineComponentData"))return sizeof(HfWeaponMagazine);
 if(!strcmp(n,"WeaponDataComponentData"))return sizeof(HfWeaponData);if(!strcmp(n,"WeaponReloadComponentData"))return sizeof(HfWeaponReload);
 if(!strcmp(n,"WeaponWindUpComponentData"))return sizeof(HfWeaponWindUp);if(!strcmp(n,"UnitComponentData"))return sizeof(HfUnit);
 if(!strcmp(n,"WeaponCustomizationComponentData"))return sizeof(HfWeaponCustomization);if(!strcmp(n,"HellpodRackComponentData"))return sizeof(HfHellpodRack);
 if(!strcmp(n,"DepositComponentData"))return sizeof(HfDeposit);if(!strcmp(n,"LoadoutPackageComponentData"))return sizeof(HfLoadoutPackage);assert(0);return 0;
}
static Row* get(uint64_t id,const char* n){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].component,n))return &rows[i];return NULL;}
static Row* make(uint64_t id,const char* n){Row* r=get(id,n);if(r)return r;assert(row_count<N(rows));r=&rows[row_count++];r->id=id;r->component=n;r->size=csize(n);return r;}
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+i*8,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t tail=0;memcpy(&tail,b+n/8*8,n%8);if(n%8){h^=tail;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static void logmsg(HfMod* m,const char* fmt,...){(void)m;(void)fmt;}
static uint32_t damage(HfMod* m,const HfDamage* d){(void)m;assert(d->base==(damage_count?205u:118u)&&d->scale==1);uint32_t id=9000+damage_count++;memcpy(make(id,"DamageInfo")->bytes,&id,4);return id;}
static uint32_t projectile(HfMod* m,const HfProjectile* p){(void)m;assert(p->base==275&&p->damage==support_damage_ids[projectile_count]);uint32_t id=10000+projectile_count++;memcpy(make(id,"ProjectileSettings")->bytes,&id,4);return id;}
static void native_feed(uint64_t entity,int mag){uint32_t old=275;memcpy(make(entity,"ProjectileWeaponComponentData")->bytes,&old,4);if(mag){Row* r=make(entity,"WeaponMagazineComponentData");HfWeaponMagazine m={0};m.magazine_type=1;m.pattern[0]=275;m.first_projectile=275;m.capacity=75;m.chambered=1;memcpy(r->bytes,&m,sizeof m);}}
static uint32_t weapon(HfMod* m,const HfWeapon* w){(void)m;assert(w->own_all==1&&weapon_count<2);unsigned i=weapon_count++;assert(w->projectile==support_projectile_ids[i]&&w->base==(i?HF_ITEM_M1000_MAXIGUN:HF_ITEM_MG206_HEAVY_MACHINE_GUN));uint64_t id=hash(w->unit);native_feed(id,!i);native_feed(donors[i],!i);make(id,"WeaponCustomizationComponentData");return (uint32_t)(id>>32);}
static uint64_t weapon_entity(uint32_t id){for(unsigned i=0;i<2;i++){uint64_t v=hash(names[i]);if((uint32_t)(v>>32)==id)return v;}return 0;}
static uint64_t entity(HfMod* m,const HfEntity* e){(void)m;assert(e->own_all==1&&entity_count<3);unsigned i=2+entity_count++;assert(e->base==donors[i]);if(i==2)assert(!strcmp(e->title,"M-82 Ammo Pack")&&e->unit&&!strcmp(e->unit,e->name));return hash(e->name);}
static int set(HfMod* m,HfRef id,const HfField* f,const HfValue* v){(void)m;for(unsigned i=0;i<5;i++)assert(id!=donors[i]);Row* r=make(id,f->component);assert(f->offset+f->size<=r->size&&f->type==v->type);unsigned char* p=r->bytes+f->offset;
 switch(v->type){case HF_TYPE_U8:{uint8_t x=(uint8_t)v->number;memcpy(p,&x,1);break;}case HF_TYPE_U16:{uint16_t x=(uint16_t)v->number;memcpy(p,&x,2);break;}case HF_TYPE_U32:{uint32_t x=(uint32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_I32:{int32_t x=(int32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_F32:{float x=(float)v->number;memcpy(p,&x,4);break;}case HF_TYPE_U64:memcpy(p,&v->u64,8);break;default:assert(0);}return 0;
}
static uintptr_t component(const char* n,uint64_t id,uint32_t* size){Row* r=get(id,n);*size=r?r->size:0;return r?(uintptr_t)r->bytes:0;}
static uintptr_t drow(uint32_t id){Row* r=get(id,"DamageInfo");return r?(uintptr_t)r->bytes:0;}
static uintptr_t prow(uint32_t id){Row* r=get(id,"ProjectileSettings");return r?(uintptr_t)r->bytes:0;}
static int readmem(uintptr_t at,void* p,size_t n){if(!at)return 1;memcpy(p,(void*)at,n);return 0;}
static int writemem(uintptr_t at,const void* p,size_t n){int found=0;for(unsigned i=0;i<row_count;i++){if(at>=(uintptr_t)rows[i].bytes&&at+n<=(uintptr_t)rows[i].bytes+rows[i].size){found=1;for(unsigned j=0;j<5;j++)if(rows[i].id==donors[j])native_writes++;}}assert(found&&!native_writes);memcpy((void*)at,p,n);writes++;return 0;}
static uint32_t stratagem(HfMod* m,const HfStratagem* s){(void)m;assert(call_count<2);unsigned i=call_count++;if(i)assert(!(s->flags&HF_TRAIT_ARMOR_PIERCING));assert(s->base==(i?HF_STRATAGEM_M1000_MAXIGUN:HF_STRATAGEM_MG206_HEAVY_MACHINE_GUN));assert(s->payload_count==2&&s->payload[0]==support_entities[i?4:3]&&s->loads_item==items[i]&&s->package==package);assert(s->editor_entities[0].entity==support_entities[i]&&s->editor_entities[1].entity==support_entities[i?4:3]);assert((s->flags&HF_TRAIT_BACKPACK)==(i?HF_TRAIT_BACKPACK:0));call_rows[i].type=200+i;call_rows[i].payload=(uint64_t)(uintptr_t)s->payload;call_rows[i].payload_count=2;call_rows[i].call_in_time=4;return 200+i;}
static uintptr_t srow(uint32_t id){return id>=200&&id<202?(uintptr_t)&call_rows[id-200]:0;}
static int event(HfMod* m,HfEvent e,HfEventCallback cb,void* u){(void)m;(void)u;assert(e==HF_EVENT_ENTITIES_READY);callback=cb;return 0;}
static int onthread(HfMod* m,HfTickCallback cb,void* u){(void)m;(void)cb;(void)u;return 1;}
static uintptr_t module(const char* n,size_t* s){(void)n;*s=0;return 0;}
static int no_package(HfMod* m,uint64_t id){(void)m;(void)id;packages++;return 0;}
int main(void){
 HfApi hf={0};hf.size=sizeof hf;hf.version=20;hf.add_damage=damage;hf.add_projectile=projectile;hf.add_weapon=weapon;hf.weapon_entity=weapon_entity;hf.add_entity=entity;hf.add_stratagem=stratagem;hf.resource_hash=hash;hf.set_field=set;hf.component_record=component;hf.damage_row=drow;hf.projectile_row=prow;hf.stratagem_row=srow;hf.read=readmem;hf.write=writemem;hf.log=logmsg;hf.on=event;hf.on_game_thread=onthread;hf.module_base=module;hf.load_package=no_package;
 assert(marlon_support_init(&hf,NULL)==0);assert(weapon_count==2&&entity_count==3&&call_count==2&&damage_count==2&&projectile_count==2&&!writes&&!packages);
 unsigned char native_before[sizeof(HfWeaponMagazine)];memcpy(native_before,get(donors[0],"WeaponMagazineComponentData")->bytes,sizeof native_before);
 callback(NULL,HF_EVENT_ENTITIES_READY,NULL);assert(writes&&feeds());assert(!memcmp(native_before,get(donors[0],"WeaponMagazineComponentData")->bytes,sizeof native_before));
 for(unsigned i=0;i<2;i++){assert(rc_verify_fields(api,support_damage_ids[i],damage_fields[i].sets,damage_fields[i].count,NULL));assert(rc_verify_fields(api,support_projectile_ids[i],projectile_fields[i].sets,projectile_fields[i].count,NULL));}
 for(unsigned i=0;i<5;i++)for(size_t j=0;j<support_profiles[i].count;j++)assert(rc_verify_fields(api,support_entities[i],support_profiles[i].groups[j].sets,support_profiles[i].groups[j].count,NULL));
 HfDamageInfo cd,pd;memcpy(&cd,(void*)drow(support_damage_ids[0]),sizeof cd);memcpy(&pd,(void*)drow(support_damage_ids[1]),sizeof pd);assert(cd.standard_damage==110&&cd.durable_damage==28&&cd.armor_penetration[0]==3&&cd.status_1_type==5&&cd.status_1_strength==2);assert(pd.standard_damage==150&&pd.armor_penetration[0]==4);
 HfDeposit pack;memcpy(&pack,get(support_entities[2],"DepositComponentData")->bytes,sizeof pack);assert(pack.capacity==500&&pack.start_amount==500&&pack.assisted_reload_weapon==0);HfWeaponMagazine mag;memcpy(&mag,get(support_entities[0],"WeaponMagazineComponentData")->bytes,sizeof mag);unsigned count=0;while(count<32&&mag.pattern[count])count++;assert(mag.capacity==100&&mag.magazine_type==0&&count==0&&mag.first_projectile==0);uint32_t direct=0;memcpy(&direct,get(support_entities[0],"ProjectileWeaponComponentData")->bytes,4);assert(direct==support_projectile_ids[0]);
 unsigned saved_writes=writes;assert(feeds()&&writes==saved_writes);verify(NULL,0,NULL);assert(feeds()&&!packages&&!native_writes);
 puts("PASS: Cinder/Pacesetter private registration, original stats/fire/heavy penetration, early feeds before all models,100/500 ammo, owned backpack/racks, co-op payload identity and native immutability; no registration asset requests");return 0;
}
