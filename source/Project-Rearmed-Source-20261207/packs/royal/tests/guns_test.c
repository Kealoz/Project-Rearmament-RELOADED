#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/guns.c"
int royal_support_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
int royal_magazines_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
int rearmed_editor_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
#ifdef NDEBUG
#error Assertions required
#endif
typedef struct Row {uint64_t id;const char* name;unsigned char data[8192];} Row;
static Row rows[320];static unsigned row_count,dc,bc,pc,wc,sc,ec,ac;
static unsigned char menu_before[GUN_COUNT][120];
static uint32_t items[GUN_COUNT];static uint64_t entities[GUN_COUNT];
static const uint32_t native_menu[30]={[0]=5,[1]=0x73ca1b5e,[2]=2,[3]=841650739,[20]=5,[21]=1,[22]=4,[23]=2};
static Row* get(uint64_t id,const char* name){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].name,name))return &rows[i];return NULL;}
static Row* make(uint64_t id,const char* name){Row* r=get(id,name);if(r)return r;assert(row_count<320);r=&rows[row_count++];r->id=id;r->name=name;return r;}
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+i*8,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t tail=0;memcpy(&tail,b+(n/8)*8,n%8);if(n%8){h^=tail;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static const char* build(void){return "25480438";}
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static uint32_t damage(HfMod* mod,const HfDamage* d){(void)mod;assert(dc<DAMAGE_COUNT&&d->base==damages[dc].base&&d->scale==1);uint32_t id=3000+dc++;Row* r=make(id,"DamageInfo");memcpy(r->data,&id,4);return id;}
static uint32_t blast(HfMod* mod,const HfExplosion* b){(void)mod;assert(dc==DAMAGE_COUNT&&bc<BLAST_COUNT&&b->base==blasts[bc].base&&b->damage==damage_ids[blasts[bc].damage]);uint32_t id=600+bc++;Row* r=make(id,"ExplosionSettings");memcpy(r->data,&id,4);return id;}
static uint32_t projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(bc==BLAST_COUNT&&pc<PROJECTILE_COUNT&&p->base==projectiles[pc].base&&p->damage==damage_ids[projectiles[pc].damage]);assert(p->impact_explosion==(projectiles[pc].impact>=0?blast_ids[projectiles[pc].impact]:0));uint32_t id=5000+pc++;Row* r=make(id,"ProjectileSettings");memcpy(r->data,&id,4);return id;}
static uint32_t weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(pc==PROJECTILE_COUNT&&ec==1&&wc<GUN_COUNT&&w->own_all==1&&w->projectile==projectile_ids[wc]);uint64_t e=hash(w->unit);uint32_t id=(uint32_t)(e>>32);assert(id==guns[wc].item);entities[wc]=e;items[wc++]=id;Row* r=make(e,"WeaponCustomizationComponentData");memcpy(r->data,native_menu,sizeof native_menu);uint32_t mastery=123;memcpy(r->data+0x12fc,&mastery,4);return id;}
static uint64_t child(HfMod* mod,const HfEntity* e){(void)mod;assert(!ec&&e->own_all==1&&e->base==launcher_profile.base_entity&&!strcmp(e->name,launcher_profile.unit));assert(hash(e->name)==launcher_entity);ec++;return launcher_entity;}
static uint32_t scope(HfMod* mod,const HfAttachment* a){
 (void)mod;assert(wc==GUN_COUNT&&ac<2&&a->base==factory_scopes[ac].base&&a->unit==factory_scopes[ac].unit);
 assert(a->weapon_count==1&&a->weapons[0]==factory_scopes[ac].weapon&&!strcmp(a->name,factory_scopes[ac].name));
 return 0x78000000u+ac++;
}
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
 Row* child_row=get(launcher_entity,"WeaponCustomizationComponentData");
 if(child_row&&at==(uintptr_t)child_row->data+0x12fc)ours=1;
 assert(ours);memcpy((void*)at,value,bytes);menu_writes++;return 0;
}
static int resident_package(HfMod* mod,uint64_t id){(void)mod;(void)id;return HF_PACKAGE_RESIDENT;}
static uint8_t missing_model(uint64_t type,uint64_t name){(void)type;(void)name;return 0;}
static uintptr_t missing_function(HfMod* mod,const char* name){(void)mod;return !strcmp(name,"CanGetResource")?(uintptr_t)missing_model:0;}
int main(void){
 HfApi hf={0};hf.size=sizeof hf;hf.version=20;hf.build_id=build;hf.log=quiet;hf.add_damage=damage;hf.add_explosion=blast;hf.add_projectile=projectile;hf.add_weapon=weapon;hf.resource_hash=hash;hf.weapon_entity=entity;hf.set_field=set;hf.read=read_memory;hf.write=refuse_write;hf.component_record=component;hf.damage_row=damage_row;hf.projectile_row=projectile_row;hf.explosion_row=blast_row;hf.module_base=module;hf.on=on;hf.on_game_thread=tick;hf.mods=mods;
 hf.load_package=no_initial_package;hf.function=function;hf.add_entity=child;hf.add_attachment=scope;
 /* Two factory optics, no optional attachment-pack declarations or hooks. */
 assert(hellforge_mod_init(&hf,NULL)==0);assert(wc==GUN_COUNT&&ec==1&&dc==DAMAGE_COUNT&&bc==BLAST_COUNT&&pc==PROJECTILE_COUNT&&sc==FIELD_COUNT);
 FILE* f=fopen("projects/rearmed-fixes-032/trio/build/fields.tsv","wb");assert(f);
 assert(ac==2);for(unsigned i=0;i<2;i++)fprintf(f,"ID|5|%u|%u\n",i,factory_scope_ids[i]);
 for(unsigned kind=0;kind<5;kind++){
  unsigned count=kind==0?DAMAGE_COUNT:kind==1?BLAST_COUNT:kind==2?PROJECTILE_COUNT:kind==3?GUN_COUNT:1;
  for(unsigned i=0;i<count;i++){
   HfRef id=kind==0?damage_ids[i]:kind==1?blast_ids[i]:kind==2?projectile_ids[i]:kind==3?entities[i]:launcher_entity;
   fprintf(f,"ID|%u|%u|%llu\n",kind,i,(unsigned long long)id);
   unsigned group_count=kind==3?(unsigned)guns[i].group_count:kind==4?(unsigned)launcher_profile.group_count:1;
   for(unsigned gi=0;gi<group_count;gi++){
    HfSet* sets=kind==0?damages[i].sets:kind==1?blasts[i].sets:kind==2?projectiles[i].sets:kind==3?guns[i].groups[gi].sets:launcher_profile.groups[gi].sets;
    size_t n=kind==0?damages[i].count:kind==1?blasts[i].count:kind==2?projectiles[i].count:kind==3?guns[i].groups[gi].count:launcher_profile.groups[gi].count;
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
  memcpy(menu_before[i],r->data,120);
  uint32_t menu[30];memcpy(menu,r->data,sizeof menu);
  if(i==0){
   for(unsigned j=0;j<20;j+=2)assert(menu[j]!=5); /* fixed belt box */
   int muzzle=0;for(unsigned j=20;j<30;j++){assert(menu[j]==0||menu[j]==1||menu[j]==2||menu[j]==3||menu[j]==4);muzzle+=menu[j]==4;}assert(muzzle==1&&menu[23]==3&&menu[4]==3&&menu[5]==0x80fbe63du);
   uint64_t box=0;memcpy(&box,r->data+128,8);assert(box==0x3265dfd7e8f83d0bull);
  }else{
   int found=0;for(unsigned j=0;j<20;j+=2)if(menu[j]==2){assert(menu[j+1]==factory_scope_ids[i-1]);found++;}
   assert(found==1);
   if(i==2){
    for(unsigned j=0;j<20;j+=2)assert(menu[j]!=1); /* factory GL, no donor override */
    uint64_t launcher=0;memcpy(&launcher,r->data+192,8);assert(launcher==launcher_entity);
   }
  }
 }
 fclose(f);
 /* Native rifle defaults, slots and mastery survive even when models wait.
  * Only the hidden factory launcher child has its independent menu disabled. */
 uint32_t child_mastery=123;Row* child_row=get(launcher_entity,"WeaponCustomizationComponentData");
 assert(child_row);memcpy(child_row->data+0x12fc,&child_mastery,4);
 hf.write=write_menu;hf.load_package=resident_package;hf.function=missing_function;
 ready(NULL,HF_EVENT_ENTITIES_READY,NULL);startup(NULL,0,NULL);
 assert(menu_writes==1&&pending);
 memcpy(&child_mastery,child_row->data+0x12fc,4);assert(!child_mastery);
 for(unsigned i=0;i<GUN_COUNT;i++){
  uint32_t mastery=1;Row* r=get(entities[i],"WeaponCustomizationComponentData");
  memcpy(&mastery,r->data+0x12fc,4);assert(mastery==123);
  assert(!memcmp(r->data,menu_before[i],120));
 }
 puts("PASS:Royal stats/read-back; belt box fixed, donor GL override removed, two SDK factory scopes offered and defaulted; mastery retained; no optional add-ons/hooks");return 0;
}

int royal_attachment_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
int royal_attachment_editor_ready(void){return 1;}
uint32_t royal_attachment_editor_item(uint32_t w,uint32_t i){(void)w;return i;}

int init_brushcutter(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}




int royal_resolute_list_ready(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
