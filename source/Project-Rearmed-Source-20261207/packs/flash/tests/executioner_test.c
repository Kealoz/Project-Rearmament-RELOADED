#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/executioner.c"
#ifdef NDEBUG
#error Assertions required
#endif
static HfProjectileWeapon donor_pw,own_pw;
static HfWeaponMagazine donor_mag,own_mag;
static HfWeaponCustomization donor_menu,own_menu;
static unsigned writes,registrations,queued;
static uint64_t hash(const char* s){
 if(!strcmp(s,"trio/rearmed/flash/guns_dependencies"))return 0xb32a1cff21ee0fa7ull;
 assert(!strcmp(s,"armscompanies/flash/executioner/weapon"));return EXEC_ENTITY;
}
static uint32_t add_damage(HfMod* mod,const HfDamage* d){(void)mod;assert(d->base==134&&d->scale==1&&!strcmp(d->name,"armscompanies/flash/executioner/damage"));registrations++;return 777;}
static uint32_t add_projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(p->base==135&&p->damage==777&&!strcmp(p->name,"armscompanies/flash/executioner/projectile"));registrations++;return 888;}
static uint32_t add_weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(w->base==HF_ITEM_BR14_ADJUDICATOR&&w->sound_from==HF_ITEM_BR14_ADJUDICATOR&&w->own_all&&w->projectile==888);assert(!strcmp(w->name,"Executioner")&&!strcmp(w->designation,"XBR-18"));registrations++;return EXEC_ITEM;}
static uint64_t get_entity(uint32_t id){assert(id==EXEC_ITEM);return EXEC_ENTITY;}
static int set(HfMod* mod,HfRef target,const HfField* f,const HfValue* v){(void)mod;assert(target==EXEC_ENTITY);if(!strcmp(f->component,"LoadoutPackageComponentData"))assert(v->u64==0xb32a1cff21ee0fa7ull);else{assert(!strcmp(f->component,"WeaponCustomizationComponentData"));assert(f->offset>=80&&f->offset<120);assert(v->number==((f->offset-80)/4<6?(uint32_t[]){2,1,4,3,6,9}[(f->offset-80)/4]:0));}queued++;return 0;}
static uintptr_t record(const char* name,uint64_t id,uint32_t* bytes){
 assert(id==EXEC_ENTITY||id==HF_ENTITY_BR14_ADJUDICATOR);int own=id==EXEC_ENTITY;
 if(!strcmp(name,"ProjectileWeaponComponentData")){*bytes=sizeof own_pw;return(uintptr_t)(own?&own_pw:&donor_pw);}
 if(!strcmp(name,"WeaponMagazineComponentData")){*bytes=sizeof own_mag;return(uintptr_t)(own?&own_mag:&donor_mag);}
 if(!strcmp(name,"WeaponCustomizationComponentData")){*bytes=sizeof own_menu;return(uintptr_t)(own?&own_menu:&donor_menu);}
 assert(0);return 0;
}
static int readmem(uintptr_t at,void* data,size_t n){memcpy(data,(void*)at,n);return 0;}
static int writemem(uintptr_t at,const void* data,size_t n){assert(at==(uintptr_t)&own_menu);memcpy((void*)at,data,n);writes++;return 0;}
static int on(HfMod* mod,HfEvent e,HfEventCallback fn,void* user){(void)mod;(void)fn;(void)user;assert(e==HF_EVENT_ENTITIES_READY);return 0;}
int rearmed_tick_add(const HfApi* hf,HfMod* mod,HfTickCallback fn,void* user){(void)hf;(void)mod;(void)fn;(void)user;return 1;}
int rc_apply_private_feed(const HfApi* hf,uint64_t e,const char* name,const RcFeedPatch* p,size_t n){(void)hf;assert(e==EXEC_ENTITY);uint32_t bytes;unsigned char* data=(unsigned char*)record(name,e,&bytes);for(size_t i=0;i<n;i++){uint32_t old;assert(p[i].offset+4<=bytes);memcpy(&old,data+p[i].offset,4);assert(old==p[i].before&&p[i].after==888);memcpy(data+p[i].offset,&p[i].after,4);}return 1;}
int rc_remap_model_records(const HfApi* hf,uint64_t e,const RcModelRemap* maps,size_t n){(void)hf;assert(e==EXEC_ENTITY&&maps==executioner_models&&n>3);return 1;}
int flash_filter_native_menu(const HfApi* hf,HfMod* mod,uint32_t w,uint32_t base,uint32_t mask,uint32_t* removed){(void)hf;(void)mod;(void)removed;assert(w==EXEC_ITEM&&base==HF_ITEM_BR14_ADJUDICATOR&&mask==0x25eu);return 1;}
int flash_assets_ready(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 1;}
int executioner_attachment_editor_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
int executioner_attachment_editor_ready(void){return 1;}
int main(void){
 HfApi hf={0};hf.add_damage=add_damage;hf.add_projectile=add_projectile;hf.add_weapon=add_weapon;hf.weapon_entity=get_entity;hf.resource_hash=hash;hf.set_field=set;hf.component_record=record;hf.read=readmem;hf.write=writemem;hf.on=on;
 assert(!flash_executioner_init(&hf,(HfMod*)1)&&registrations==3&&queued==11);
 memcpy(&donor_pw,&(uint32_t){135},4);own_pw=donor_pw;
 for(unsigned i=0;i<32;i++)donor_mag.pattern[i]=i%2?135:0;own_mag=donor_mag;
 HfProjectileWeapon before_pw=donor_pw;HfWeaponMagazine before_mag=donor_mag;
 assert(private_feed());assert(*(uint32_t*)&own_pw==888);for(unsigned i=0;i<32;i++)assert(own_mag.pattern[i]==(i%2?888u:0u));assert(private_feed());
 assert(!memcmp(&donor_pw,&before_pw,sizeof donor_pw)&&!memcmp(&donor_mag,&before_mag,sizeof donor_mag));
 own_mag.pattern[1]=999;assert(!private_feed());own_mag.pattern[1]=888;
 puts("PASS Executioner registration, donor isolation, feed ownership, foreign-feed rejection and modular slot policy");return 0;
}

