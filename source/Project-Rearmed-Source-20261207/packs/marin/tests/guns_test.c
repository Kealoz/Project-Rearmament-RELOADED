#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/guns.c"
#ifdef NDEBUG
#error Assertions required
#endif
typedef struct Row {uint64_t id;const char* name;unsigned char data[8192];} Row;
static Row rows[320];static unsigned row_count,dc,bc,pc,wc,sc,ec,live_calls;
static uint32_t items[GUN_COUNT];static uint64_t entities[GUN_COUNT];
static Row* get(uint64_t id,const char* name){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].name,name))return &rows[i];return NULL;}
static Row* make(uint64_t id,const char* name){Row* r=get(id,name);if(r)return r;assert(row_count<320);r=&rows[row_count++];r->id=id;r->name=name;return r;}
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+i*8,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t tail=0;memcpy(&tail,b+(n/8)*8,n%8);if(n%8){h^=tail;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static const char* build(void){return "25480438";}
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static uint32_t damage(HfMod* mod,const HfDamage* d){(void)mod;assert(dc<DAMAGE_COUNT&&d->base==damages[dc].base&&d->scale==1);uint32_t id=3000+dc++;Row* r=make(id,"DamageInfo");memcpy(r->data,&id,4);return id;}
static uint32_t blast(HfMod* mod,const HfExplosion* b){(void)mod;assert(dc==DAMAGE_COUNT&&bc<BLAST_COUNT&&b->base==blasts[bc].base&&b->damage==damage_ids[blasts[bc].damage]);uint32_t id=600+bc++;Row* r=make(id,"ExplosionSettings");memcpy(r->data,&id,4);return id;}
static uint32_t projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(bc==BLAST_COUNT&&pc<PROJECTILE_COUNT&&p->base==projectiles[pc].base&&p->damage==damage_ids[projectiles[pc].damage]);assert(p->impact_explosion==(projectiles[pc].impact>=0?blast_ids[projectiles[pc].impact]:0));uint32_t id=5000+pc++;Row* r=make(id,"ProjectileSettings");memcpy(r->data,&id,4);return id;}
static uint64_t child(HfMod* m,const HfEntity* e){(void)m;assert(!ec&&e->own_all==1&&e->base==launcher_profile.base_entity&&!strcmp(e->name,launcher_profile.unit));assert(hash(e->name)==launcher_entity);ec++;return launcher_entity;}
static uint32_t weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(pc==PROJECTILE_COUNT&&wc<GUN_COUNT&&w->own_all==1&&w->projectile==projectile_ids[wc]);uint64_t e=hash(w->unit);uint32_t id=(uint32_t)(e>>32);assert(id==guns[wc].item);entities[wc]=e;items[wc++]=id;return id;}
static uint64_t entity(uint32_t item){for(unsigned i=0;i<wc;i++)if(items[i]==item)return entities[i];return 0;}
static int set(HfMod* mod,HfRef target,const HfField* field,const HfValue* v){
 (void)mod;assert(field->layout==25480438&&field->offset+field->size<=8192&&field->size<=8&&field->type==v->type);Row* r=make(target,field->component);unsigned char* p=r->data+field->offset;
 switch(v->type){case HF_TYPE_U8:{uint8_t x=(uint8_t)v->number;memcpy(p,&x,1);break;}case HF_TYPE_U16:{uint16_t x=(uint16_t)v->number;memcpy(p,&x,2);break;}case HF_TYPE_U32:{uint32_t x=(uint32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_I32:{int32_t x=(int32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_F32:{float x=(float)v->number;memcpy(p,&x,4);break;}case HF_TYPE_U64:memcpy(p,&v->u64,8);break;default:assert(0);}
 sc++;return 0;
}
static int live_set(HfMod* m,HfRef ref,const HfField* f,const HfValue* v,uint32_t flags){assert(ref==launcher_entity&&!flags);live_calls++;return set(m,ref,f,v)?0:HF_APPLIES_RESPAWN;}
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
int main(void){
 HfApi hf={0};hf.size=sizeof hf;hf.version=20;hf.build_id=build;hf.log=quiet;hf.add_damage=damage;hf.add_explosion=blast;hf.add_projectile=projectile;hf.add_weapon=weapon;hf.add_entity=child;hf.resource_hash=hash;hf.weapon_entity=entity;hf.set_field=set;hf.read=read_memory;hf.write=refuse_write;hf.component_record=component;hf.damage_row=damage_row;hf.projectile_row=projectile_row;hf.explosion_row=blast_row;hf.module_base=module;hf.on=on;hf.on_game_thread=tick;hf.mods=mods;
 hf.set_live=live_set;hf.load_package=no_initial_package;hf.function=function;
 /* add_attachment and hooks are NULL. Package loading is deferred to startup. */
 assert(hellforge_mod_init(&hf,NULL)==0);assert(wc==GUN_COUNT&&dc==DAMAGE_COUNT&&bc==BLAST_COUNT&&pc==PROJECTILE_COUNT&&sc==FIELD_COUNT&&ec==1);
 Row* child_fire=get(launcher_entity,"ProjectileWeaponComponentData");Row* child_ammo=get(launcher_entity,"WeaponRoundsComponentData");uint32_t native=263;memcpy(child_fire->data,&native,4);memcpy(child_ammo->data+64,&native,4);memcpy(child_ammo->data+68,&native,4);assert(child_ready(NULL)&&live_calls==3);
 FILE* f=fopen("projects/rearmed-fixes-032/marin/build/fields.tsv","wb");assert(f);
 for(unsigned kind=0;kind<4;kind++){
  unsigned count=kind==0?DAMAGE_COUNT:kind==1?BLAST_COUNT:kind==2?PROJECTILE_COUNT:GUN_COUNT;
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
  assert(!memcmp(r->data,menu_policies[i].defaults,80)&&!memcmp(r->data+80,menu_policies[i].slots,40));
  assert(!!menu_policies[i].mask==!!menu_policies[i].count);
 }
 for(size_t i=0;i<launcher_profile.group_count;i++)assert(matches(launcher_entity,launcher_profile.groups[i].sets,launcher_profile.groups[i].count));
 assert(launcher_entity==0x2e5df05510a30c81ull);
 for(unsigned i=0;i<GUN_COUNT;i++)assert(strcmp(guns[i].unit,"trio/compact_mmg/weapon"));
 fclose(f);puts("PASS:24 guns,29 private damages,4 private blasts, registered launcher, private references and restored defaults verified");return 0;
}

int rearmed_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}

int marin_attachment_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
int marin_attachment_editor_ready(void){return 1;}
int marin_filter_native_menu(const HfApi* a,HfMod* m,uint32_t w,uint32_t d,uint32_t mask,const uint32_t* ids,size_t n,uint32_t* removed){(void)a;(void)m;(void)w;(void)d;(void)mask;(void)ids;(void)n;(void)removed;return 1;}

void marin_menu_views_reset(void){}

int marin_additions_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
