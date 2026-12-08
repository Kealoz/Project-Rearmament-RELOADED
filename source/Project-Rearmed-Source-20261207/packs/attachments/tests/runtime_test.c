#include <assert.h>
#include <stdio.h>
#include "../src/main.c"
int pack_label_ready(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
static unsigned registrations,sets,requests,writes;static int resident,models,effects,delta_ok,menu_ok,behavior_ok,alias;
static unsigned char own[2][2][616],native[2][616];
static const char* build(void){return "25480438";}
static uint32_t add_d(HfMod* m,const HfDamage* d){(void)m;assert(d->size==sizeof *d&&d->scale==1);uint32_t id=strstr(d->name,"direct_damage")?1000:1001;assert(d->base==(id==1000?225:340));registrations++;return id;}
static uint32_t add_x(HfMod* m,const HfExplosion* e){(void)m;assert(e->base==69&&e->damage==1001);registrations++;return 1200;}
static uint32_t add_p(HfMod* m,const HfProjectile* p){(void)m;assert(p->base==263);registrations++;if(strstr(p->name,"incendiary")){assert(p->damage==1000&&p->impact_explosion==1200&&p->expiry_explosion==1200);return 701;}assert(!p->damage&&!p->impact_explosion);return 700;}
static uint64_t add_e(HfMod* m,const HfEntity* e){(void)m;assert(e->base==0x02cd7321cd8445f5ull&&e->own_all==1&&!strcmp(e->unit,"trio/rearmed/attachments/gp31/model"));assert(e->parts&&!strcmp(e->parts[0].component,"#76")&&e->parts[0].from==HF_ENTITY_GP31_GRENADE_PISTOL&&!e->parts[1].component);assert(!strcmp(e->description,strstr(e->name,"incendiary")?"40mm WP":"40mm HE"));registrations++;return strstr(e->name,"incendiary")?GP_WP_ENTITY:GP_ENTITY;}
static int set(HfMod* m,HfRef target,const HfField* f,const HfValue* v){(void)m;assert(target==GP_ENTITY||target==GP_WP_ENTITY);assert(v->type==HF_TYPE_U32&&v->number==(target==GP_ENTITY?700:701));assert((!strcmp(f->component,"ProjectileWeaponComponentData")&&f->offset==0)||(!strcmp(f->component,"WeaponRoundsComponentData")&&f->offset==64));sets++;return 0;}
static uintptr_t record(const char* name,uint64_t entity,uint32_t* n){unsigned kind=!strcmp(name,"WeaponRoundsComponentData");assert(kind||!strcmp(name,"ProjectileWeaponComponentData"));*n=kind?sizeof(HfWeaponRounds):sizeof(HfProjectileWeapon);if(entity==0x02cd7321cd8445f5ull)return(uintptr_t)native[kind];assert(entity==GP_ENTITY||entity==GP_WP_ENTITY);unsigned variant=entity==GP_WP_ENTITY;return(uintptr_t)((alias==1||(alias==2&&variant))?native[kind]:own[variant][kind]);}
static int rd(uintptr_t p,void* out,size_t n){assert(p);memcpy(out,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* in,size_t n){int valid=0;for(unsigned a=0;a<2;a++)for(unsigned k=0;k<2;k++)valid|=p==(uintptr_t)own[a][k]+(k?64:0);assert(valid&&n==4);memcpy((void*)p,in,n);writes++;return 0;}
static int package(HfMod* m,uint64_t id){(void)m;assert(id==ASSET_PACKAGE);requests++;return resident?HF_PACKAGE_RESIDENT:HF_PACKAGE_LOADING;}
static uint8_t get(uint64_t type,uint64_t id){unsigned found=0,is_effect=0;for(unsigned i=0;i<sizeof required_models/sizeof *required_models;i++)found|=type==0xe0a48d0be9a7453full&&id==required_models[i];for(unsigned i=0;i<sizeof required_effects/sizeof *required_effects;i++)is_effect|=type==required_effects[i].type&&id==required_effects[i].key;found|=is_effect;assert(found);return is_effect?effects:models;}
static uintptr_t function(HfMod* m,const char* name){(void)m;assert(!strcmp(name,"CanGetResource"));return(uintptr_t)get;}
static int on(HfMod* m,HfEvent event,HfEventCallback cb,void* user){(void)m;(void)user;assert(event==HF_EVENT_ENTITIES_READY&&cb==ready);return 0;}
static int thread(HfMod* m,HfTickCallback cb,void* user){(void)m;(void)cb;(void)user;return 1;}
static void quiet(HfMod* m,const char* text,...){(void)m;(void)text;}
int pack_behavior_ready(const HfApi* a,HfMod* m){(void)a;(void)m;return behavior_ok;}
int pack_preview_ready(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
int pack_delta_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
int pack_delta_ready(void){return delta_ok;}
int pack_menu_init(const HfApi* a,HfMod* m){(void)a;(void)m;return menu_ok;}
void pack_menu_reset(void){}
unsigned pack_choices(uint32_t w,uint32_t mask,uint32_t* ids,unsigned cap){(void)mask;if(w!=123||cap<1)return 0;ids[0]=456;return 1;}
int rearmed_editor_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 0;}
int rearmed_tick_add(const HfApi* a,HfMod* m,HfTickCallback cb,void* u){(void)a;(void)m;(void)u;assert(cb==tick);return 1;}
int rearmed_tick_start(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
int main(void){HfApi hf={0};hf.size=sizeof hf;hf.version=20;hf.build_id=build;hf.add_attachment=(void*)1;hf.add_damage=add_d;hf.add_explosion=add_x;hf.add_entity=add_e;hf.add_projectile=add_p;hf.set_field=set;hf.on=on;hf.on_game_thread=thread;hf.load_package=package;hf.function=function;hf.read=rd;hf.write=wr;hf.component_record=record;hf.log=quiet;
 assert(!hellforge_mod_init(&hf,NULL)&&registrations==7&&sets==4&&!requests);uint32_t source=263;for(unsigned a=0;a<2;a++)for(unsigned k=0;k<2;k++)memcpy(own[a][k]+(k?64:0),&source,4);memcpy(native[0],&source,4);memcpy(native[1]+64,&source,4);uint32_t ids[4];assert(!rearmed_attachment_choices_v1(123,0x3feu,ids,4));
 ready(NULL,HF_EVENT_ENTITIES_READY,NULL);alias=1;tick(NULL,0,NULL);assert(!writes&&!requests);alias=2;next_tick=0;tick(NULL,0,NULL);assert(!writes&&!requests);alias=0;next_tick=0;tick(NULL,0,NULL);assert(writes==4&&requests==1&&!pack_published());assert(!memcmp(native[0],&source,4)&&!memcmp(native[1]+64,&source,4));
 for(unsigned a=0;a<2;a++)for(unsigned k=0;k<2;k++){uint32_t p=0;memcpy(&p,own[a][k]+(k?64:0),4);assert(p==700+a);}
 resident=1;next_tick=0;tick(NULL,0,NULL);assert(!pack_published());models=1;next_tick=0;tick(NULL,0,NULL);assert(!pack_published());effects=1;next_tick=0;tick(NULL,0,NULL);assert(!pack_published());delta_ok=1;next_tick=0;tick(NULL,0,NULL);assert(!pack_published());menu_ok=1;next_tick=0;tick(NULL,0,NULL);assert(!pack_published());behavior_ok=1;next_tick=0;tick(NULL,0,NULL);assert(pack_published()&&!pending);assert(rearmed_attachment_choices_v1(123,0x3feu,ids,4)==1);assert(!rearmed_attachment_choices_v1(123,0x3feu,ids,65));unsigned before=requests;tick(NULL,0,NULL);assert(requests==before);
 ready(NULL,HF_EVENT_ENTITIES_READY,NULL);began=GetTickCount64()-90001;tick(NULL,0,NULL);assert(!pending&&!pack_published());puts("PASS: two private launcher entities/projectiles, private incendiary damage/blast; four feed references, cross-variant alias refusal, gated publication, reload/timeout and stopped polling");return 0;}

int pack_child_guard_ready(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
int pack_flashlight_guard_ready(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
