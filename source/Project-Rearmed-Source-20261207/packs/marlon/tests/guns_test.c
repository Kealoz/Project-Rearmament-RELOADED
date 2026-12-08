#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/guns.c"
#ifdef NDEBUG
#error Assertions required
#endif
typedef struct Row {uint64_t id;const char* name;unsigned char data[8192];} Row;
static Row rows[320];static unsigned row_count,dc,bc,pc,wc,sc;
static uint32_t items[GUN_COUNT];static uint64_t entities[GUN_COUNT];
static Row* get(uint64_t id,const char* name){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].name,name))return &rows[i];return NULL;}
static Row* make(uint64_t id,const char* name){Row* r=get(id,name);if(r)return r;assert(row_count<320);r=&rows[row_count++];r->id=id;r->name=name;return r;}
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+i*8,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t tail=0;memcpy(&tail,b+(n/8)*8,n%8);if(n%8){h^=tail;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static const char* build(void){return "25480438";}
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static uint32_t damage(HfMod* mod,const HfDamage* d){(void)mod;assert(dc<DAMAGE_COUNT&&d->base==damages[dc].base&&d->scale==1);uint32_t id=3000+dc++;Row* r=make(id,"DamageInfo");memcpy(r->data,&id,4);return id;}
static uint32_t blast(HfMod* mod,const HfExplosion* b){(void)mod;assert(dc==DAMAGE_COUNT&&bc<BLAST_COUNT&&b->base==blasts[bc].base&&b->damage==damage_ids[blasts[bc].damage]);uint32_t id=600+bc++;Row* r=make(id,"ExplosionSettings");memcpy(r->data,&id,4);return id;}
static uint32_t projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(bc==BLAST_COUNT&&pc<GUN_COUNT&&p->base==projectiles[pc].base&&p->damage==damage_ids[projectiles[pc].damage]);assert(p->impact_explosion==(projectiles[pc].impact>=0?blast_ids[projectiles[pc].impact]:0));uint32_t id=5000+pc++;Row* r=make(id,"ProjectileSettings");memcpy(r->data,&id,4);return id;}
static uint32_t weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(pc==GUN_COUNT&&wc<GUN_COUNT&&w->own_all==1&&w->projectile==projectile_ids[wc]);uint64_t e=hash(w->unit);uint32_t id=(uint32_t)(e>>32);assert(id==guns[wc].item);entities[wc]=e;items[wc++]=id;return id;}
static uint64_t entity(uint32_t item){for(unsigned i=0;i<wc;i++)if(items[i]==item)return entities[i];return 0;}
static int set(HfMod* mod,HfRef target,const HfField* field,const HfValue* v){
 (void)mod;assert(field->layout==25480438&&field->offset+field->size<=8192&&field->size<=8&&field->type==v->type);Row* r=make(target,field->component);unsigned char* p=r->data+field->offset;
 switch(v->type){case HF_TYPE_U8:{uint8_t x=(uint8_t)v->number;memcpy(p,&x,1);break;}case HF_TYPE_U16:{uint16_t x=(uint16_t)v->number;memcpy(p,&x,2);break;}case HF_TYPE_U32:{uint32_t x=(uint32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_I32:{int32_t x=(int32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_F32:{float x=(float)v->number;memcpy(p,&x,4);break;}case HF_TYPE_U64:memcpy(p,&v->u64,8);break;default:assert(0);}
 sc++;return 0;
}
static int read_memory(uintptr_t at,void* out,size_t bytes){memcpy(out,(void*)at,bytes);return 0;}
static int refuse_write(uintptr_t at,const void* value,size_t bytes){(void)at;(void)value;(void)bytes;assert(!"Registration wrote raw game memory");return 1;}
static uintptr_t component(const char* name,uint64_t id,uint32_t* size){Row* r=get(id,name);*size=!strcmp(name,"WeaponCustomizationComponentData")?4872:!strcmp(name,"WeaponMagazineComponentData")?sizeof(HfWeaponMagazine):!strcmp(name,"WeaponRoundsComponentData")?sizeof(HfWeaponRounds):8192;return r?(uintptr_t)r->data:0;}
static uintptr_t damage_row(uint32_t id){Row* r=get(id,"DamageInfo");return r?(uintptr_t)r->data:0;}
static uintptr_t blast_row(uint32_t id){Row* r=get(id,"ExplosionSettings");return r?(uintptr_t)r->data:0;}
static uintptr_t projectile_row(uint32_t id){Row* r=get(id,"ProjectileSettings");return r?(uintptr_t)r->data:0;}
static uintptr_t module(const char* name,size_t* size){(void)name;*size=0;return 0;}
static int on(HfMod* mod,HfEvent event,HfEventCallback callback,void* user){(void)mod;(void)user;assert(event==HF_EVENT_ENTITIES_READY&&callback==ready);return 0;}
static int tick(HfMod* mod,HfTickCallback callback,void* user){(void)mod;(void)user;assert(callback!=NULL);return 1;}
static int mods(HfMod* mod,uint32_t i,HfModInfo* info){(void)mod;(void)i;(void)info;return 0;}
static int no_initial_package(HfMod* mod,uint64_t id){(void)mod;(void)id;assert(!"Package request made during registration rather than game-thread startup");return 0;}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;(void)name;return 0;}
static unsigned menu_writes;
static int write_menu(uintptr_t at,const void* value,size_t bytes){
 assert(bytes==4);int ours=0;
 for(unsigned i=0;i<GUN_COUNT;i++){
  Row* r=get(entities[i],"WeaponCustomizationComponentData");
  if(r&&at==(uintptr_t)r->data+0x12fc)ours=1;
 }
 assert(ours);memcpy((void*)at,value,bytes);menu_writes++;return 0;
}
static int resident_package(HfMod* mod,uint64_t id){(void)mod;(void)id;return HF_PACKAGE_RESIDENT;}
static uint8_t missing_model(uint64_t type,uint64_t name){(void)type;(void)name;return 0;}
static uintptr_t missing_function(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"CanGetResource"));return (uintptr_t)missing_model;}
static unsigned armory_builds,broken_build;
static unsigned char cached_armory[2][32];static uintptr_t cached_pointer=(uintptr_t)cached_armory;
static uintptr_t armory_global(HfMod* mod,const char* name){(void)mod;assert(!strcmp(name,"Armory"));return (uintptr_t)&cached_pointer;}
static uint8_t* cached_entry(uint32_t id){for(unsigned j=0;j<2;j++)if(id==guns[j+2].item)return cached_armory[j];return NULL;}
static void rebuild_armory(void* list){assert(list==cached_armory);armory_builds++;if(broken_build)return;for(unsigned j=0;j<2;j++){uint32_t t=3;memcpy(cached_armory[j],&guns[j+2].item,4);memcpy(cached_armory[j]+8,&entities[j+2],8);memcpy(cached_armory[j]+16,&t,4);}}
static uintptr_t armory_function(HfMod* mod,const char* name){(void)mod;if(!strcmp(name,"BuildArmoryList"))return (uintptr_t)rebuild_armory;assert(!strcmp(name,"ArmoryEntryOf"));return (uintptr_t)cached_entry;}
int main(void){
 HfApi hf={0};hf.size=sizeof hf;hf.version=20;hf.build_id=build;hf.log=quiet;hf.add_damage=damage;hf.add_explosion=blast;hf.add_projectile=projectile;hf.add_weapon=weapon;hf.resource_hash=hash;hf.weapon_entity=entity;hf.set_field=set;hf.read=read_memory;hf.write=refuse_write;hf.component_record=component;hf.damage_row=damage_row;hf.projectile_row=projectile_row;hf.explosion_row=blast_row;hf.module_base=module;hf.on=on;hf.on_game_thread=tick;hf.mods=mods;
 hf.load_package=no_initial_package;hf.function=function;
 /* add_attachment and hooks are NULL. Package loading is deferred to startup. */
 assert(hellforge_mod_init(&hf,NULL)==0);assert(wc==GUN_COUNT&&dc==DAMAGE_COUNT&&bc==BLAST_COUNT&&pc==GUN_COUNT&&sc==FIELD_COUNT);
 /* Actual regression: a correctly registered sidearm has a stale primary
  * entry because the original list was built before deferred fitting. */
 assert(!refresh_warden_armory(NULL));hf.global=armory_global;hf.function=armory_function;
 for(unsigned j=0;j<2;j++){uint32_t t=1;memcpy(cached_armory[j],&guns[j+2].item,4);memcpy(cached_armory[j]+8,&entities[j+2],8);memcpy(cached_armory[j]+16,&t,4);}
 assert(refresh_warden_armory(NULL)&&armory_builds==1);assert(refresh_warden_armory(NULL)&&armory_builds==1);
 uint32_t bad=1;memcpy(cached_armory[1]+16,&bad,4);broken_build=1;assert(!refresh_warden_armory(NULL)&&armory_builds==2);
 broken_build=0;assert(refresh_warden_armory(NULL)&&armory_builds==3);hf.function=function;hf.global=NULL;

 FILE* f=fopen("projects/rearmed-fixes-032/marlon/build/fields.tsv","wb");assert(f);
 for(unsigned kind=0;kind<4;kind++){
  unsigned count=kind==0?DAMAGE_COUNT:kind==1?BLAST_COUNT:GUN_COUNT;
  for(unsigned i=0;i<count;i++){
   HfRef id=kind==0?damage_ids[i]:kind==1?blast_ids[i]:kind==2?projectile_ids[i]:entities[i];
   fprintf(f,"ID|%u|%u|%llu\n",kind,i,(unsigned long long)id);
   unsigned group_count=kind==3?(unsigned)guns[i].group_count:1;
   for(unsigned gi=0;gi<group_count;gi++){
    HfSet* sets=kind==0?damages[i].sets:kind==1?blasts[i].sets:kind==2?projectiles[i].sets:guns[i].groups[gi].sets;
    size_t n=kind==0?damages[i].count:kind==1?blasts[i].count:kind==2?projectiles[i].count:guns[i].groups[gi].count;
    assert(matches(id,sets,n));
    for(size_t j=0;j<n;j++){
     HfField* field=&sets[j].field;Row* r=get(id,field->component);assert(r);
     fprintf(f,"FIELD|%u|%u|%s|%u|",kind,i,field->component,field->offset);
     for(unsigned k=0;k<field->size;k++)fprintf(f,"%02x",r->data[field->offset+k]);fputc('\n',f);
    }
   }
  }
 }
 for(unsigned i=0;i<GUN_COUNT;i++){
  Row* r=get(entities[i],"WeaponCustomizationComponentData");assert(r);
  for(size_t gi=0;gi<guns[i].group_count;gi++)assert(matches(entities[i],guns[i].groups[gi].sets,guns[i].groups[gi].count));
 }
 fclose(f);
 /* A missing model used to skip menu disabling on every otherwise valid gun. */
 for(unsigned i=0;i<GUN_COUNT;i++){
  Row* r=get(entities[i],"WeaponCustomizationComponentData");uint32_t mastery=123;
  memcpy(r->data+0x12fc,&mastery,4);
 }
 hf.write=write_menu;hf.load_package=resident_package;hf.function=missing_function;
 ready(NULL,HF_EVENT_ENTITIES_READY,NULL);startup(NULL,0,NULL);
 assert(menu_writes==2&&pending);
 for(unsigned i=0;i<GUN_COUNT;i++){
  uint32_t mastery=1;Row* r=get(entities[i],"WeaponCustomizationComponentData");
  memcpy(&mastery,r->data+0x12fc,4);assert((i==2||i==3)?!mastery:mastery==123);
 }
 puts("PASS:Marlon registration/read-back; missing models cannot skip private menu disabling; readiness still waits for models");return 0;
}

int rearmed_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}

int marlon_mg43c_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}


#include "../src/menus.c"
int marlon_attachment_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
int marlon_attachment_editor_ready(void){return 1;}
void marlon_menu_views_reset(void){}
int marlon_filter_native_menu(const HfApi* a,HfMod* m,uint32_t w,uint32_t d,uint32_t mask,const uint32_t* ids,size_t n,uint32_t* removed){(void)a;(void)m;const MarlonMenuPolicy* p=policy(w);assert(p&&d==p->donor&&mask==p->mask&&n==p->count&&ids==p->allowed);*removed=0;return 1;}

int marlon_support_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}

int marlon_weapon_animations_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}

int marlon_covenant_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
