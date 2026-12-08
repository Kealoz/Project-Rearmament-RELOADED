#include <assert.h>
#include <stdio.h>
#include "../src/support.c"
typedef struct Row {uint64_t id;const char* component;uint32_t size;unsigned char bytes[65536];int native;} Row;
static Row rows[128];static unsigned row_count,dc,pc,ec,wc,sc,copies,sets;
static uint64_t owned[6];static HfStratagemSettings calls[2];
static Row* find(uint64_t id,const char* name){for(unsigned i=0;i<row_count;i++)if(rows[i].id==id&&!strcmp(rows[i].component,name))return &rows[i];return NULL;}
static Row* make(uint64_t id,const char* name,int native){Row* r=find(id,name);if(r)return r;assert(row_count<128);r=&rows[row_count++];r->id=id;r->component=name;r->size=!strcmp(name,"ProjectileWeaponComponentData")?sizeof(HfProjectileWeapon):!strcmp(name,"WeaponMagazineComponentData")?sizeof(HfWeaponMagazine):65536;r->native=native;return r;}
static uint64_t hash(const char* s){const unsigned char* b=(const unsigned char*)s;size_t n=strlen(s);uint64_t m=0xc6a4a7935bd1e995ull,h=n*m;for(size_t i=0;i<n/8;i++){uint64_t k;memcpy(&k,b+i*8,8);k*=m;k^=k>>47;k*=m;h^=k;h*=m;}uint64_t t=0;memcpy(&t,b+(n/8)*8,n%8);if(n%8){h^=t;h*=m;}h^=h>>47;h*=m;return h^(h>>47);}
static int private_id(uint64_t id){for(unsigned i=0;i<6;i++)if(id==owned[i]&&id)return 1;for(unsigned i=0;i<2;i++)if(id==support_damage_ids[i]||id==support_projectile_ids[i])return 1;return 0;}
static int set(HfMod* mod,HfRef target,const HfField* field,const HfValue* v){
    (void)mod;assert(private_id(target)&&field->offset+field->size<=65536&&field->size<=8);Row* r=make(target,field->component,0);unsigned char* p=r->bytes+field->offset;
    switch(v->type){case HF_TYPE_U8:{uint8_t x=(uint8_t)v->number;memcpy(p,&x,1);break;}case HF_TYPE_U16:{uint16_t x=(uint16_t)v->number;memcpy(p,&x,2);break;}case HF_TYPE_U32:{uint32_t x=(uint32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_I32:{int32_t x=(int32_t)v->number;memcpy(p,&x,4);break;}case HF_TYPE_F32:{float x=(float)v->number;memcpy(p,&x,4);break;}case HF_TYPE_U64:memcpy(p,&v->u64,8);break;default:assert(0);}
    sets++;return 0;
}
static uint32_t damage(HfMod* mod,const HfDamage* d){(void)mod;assert(dc<2&&d->scale==1&&d->base==(dc?52:127));uint32_t id=3000+dc++;Row* r=make(id,"DamageInfo",0);memcpy(r->bytes,&id,4);return id;}
static uint32_t projectile(HfMod* mod,const HfProjectile* p){(void)mod;assert(pc<2&&p->damage==support_damage_ids[pc]&&p->base==(pc?25:306));uint32_t id=5000+pc++;Row* r=make(id,"ProjectileSettings",0);memcpy(r->bytes,&id,4);return id;}
static uint32_t weapon(HfMod* mod,const HfWeapon* w){(void)mod;assert(!wc&&w->own_all&&w->projectile==support_projectile_ids[0]&&w->base==HF_ITEM_M1000_MAXIGUN);wc++;owned[0]=hash(w->unit);Row* r=make(owned[0],"ProjectileWeaponComponentData",0);memcpy(r->bytes,&w->projectile,4);return (uint32_t)(owned[0]>>32);}
static uint64_t weapon_entity(uint32_t item){assert(item==(uint32_t)(owned[0]>>32));return owned[0];}
static uint64_t entity(HfMod* mod,const HfEntity* e){(void)mod;assert(ec<5&&e->own_all==1);uint64_t id=hash(e->name);owned[ec+1]=id;
    if(ec==0){assert(e->base==HF_ENTITY_MAXIGUN_BACKPACK&&e->unit);Row* r=make(id,"DepositComponentData",0);r->size=sizeof(HfDeposit);HfDeposit* d=(HfDeposit*)r->bytes;d->capacity=1000;d->start_amount=1000;d->refill_amount=500;d->assisted_reload_weapon=HF_ENTITY_M1000_MAXIGUN;}
    if(ec==2||ec==3){uint32_t native_type=261;Row* r=make(id,"ProjectileWeaponComponentData",0);memcpy(r->bytes,&native_type,4);r=make(id,"WeaponMagazineComponentData",0);native_type=0;memcpy(r->bytes+offsetof(HfWeaponMagazine,first_projectile),&native_type,4);}
    ec++;return id;
}
static uint32_t stratagem(HfMod* mod,const HfStratagem* s){(void)mod;assert(sc<2&&s->payload_count==2&&s->editor_entities);
    if(!sc){assert(s->loads_item==chain_item&&s->payload[0]==support_entities[1]);}
    else assert(!s->loads_item&&s->payload[0]==support_entities[4]);
    uint32_t id=600+sc;calls[sc].type=id;calls[sc].payload_count=2;calls[sc].payload=(uintptr_t)s->payload;calls[sc].call_in_time=5;sc++;return id;
}
/* Reproduce the live SDK's omitted Equipment table. Registration must never
 * call this unavailable operation or abort before registering stratagems. */
static int copy(HfMod* mod,HfRef target,HfRef source,const HfField* f){(void)mod;(void)target;(void)source;(void)f;assert(0);return 1;}
int rc_copy_equipment_pose(const HfApi* hf,uint64_t target,uint64_t source){(void)hf;assert(pending&&target==owned[0]&&source==HF_ENTITY_AC8_AUTOCANNON);make(target,"EquipmentComponentData",0);copies++;return 1;}
int rc_copy_autocannon_ads(const HfApi* hf,uint64_t target,uint64_t source){(void)hf;assert(pending&&target==owned[0]&&source==HF_ENTITY_AC8_AUTOCANNON);return 1;}
void rc_capture_aim_setup(const HfApi* a,HfMod* m,uint64_t id){(void)a;(void)m;assert(id==owned[0]);}
int rc_copy_autocannon_view_placement(const HfApi* a,uint64_t id,uint64_t donor){(void)a;assert(id==owned[0]&&donor==HF_ENTITY_AC8_AUTOCANNON);return 1;}
static uintptr_t component(const char* name,uint64_t id,uint32_t* size){Row* r=find(id,name);if(!r&&private_id(id))r=make(id,name,0);if(!r)return 0;*size=r->size;return (uintptr_t)r->bytes;}
static uintptr_t damage_row(uint32_t id){Row* r=find(id,"DamageInfo");return r?(uintptr_t)r->bytes:0;}
static uintptr_t projectile_row(uint32_t id){Row* r=find(id,"ProjectileSettings");return r?(uintptr_t)r->bytes:0;}
static uintptr_t stratagem_row(uint32_t id){return id>=600&&id<602?(uintptr_t)&calls[id-600]:0;}
static int read_memory(uintptr_t address,void* out,size_t size){memcpy(out,(void*)address,size);return 0;}
static int write_memory(uintptr_t address,const void* data,size_t size){for(unsigned i=0;i<row_count;i++)if(address>=(uintptr_t)rows[i].bytes&&address+size<=(uintptr_t)rows[i].bytes+rows[i].size){assert(!rows[i].native);memcpy((void*)address,data,size);return 0;}assert(0);return 1;}
static int on(HfMod* mod,HfEvent e,HfEventCallback cb,void* user){(void)mod;(void)user;assert(e==HF_EVENT_ENTITIES_READY&&cb==ready);return 0;}
static int ticking(HfMod* mod,HfTickCallback cb,void* user){(void)mod;(void)user;assert(cb==verify);return 1;}
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
int rc_set_penetration_trait(const HfApi* hf,uint64_t entity,uint32_t item,uint32_t trait){(void)hf;assert(entity==owned[0]&&item==chain_item&&trait==3085090887u);return 1;}
int main(void){
    HfApi hf={0};hf.add_damage=damage;hf.add_projectile=projectile;hf.add_weapon=weapon;hf.weapon_entity=weapon_entity;hf.add_entity=entity;hf.add_stratagem=stratagem;hf.set_field=set;hf.copy_field=copy;hf.component_record=component;hf.damage_row=damage_row;hf.projectile_row=projectile_row;hf.stratagem_row=stratagem_row;hf.read=read_memory;hf.write=write_memory;hf.on=on;hf.on_game_thread=ticking;hf.log=quiet;
    assert(!royal_support_init(&hf,NULL));assert(dc==2&&pc==2&&ec==5&&wc==1&&sc==2&&sets==2603&&copies==0);
    assert(support_entities[0]==hash(identities[0]));for(unsigned i=1;i<5;i++)assert(support_entities[i]==hash(identities[i]));
    Row* native=make(HF_ENTITY_MAXIGUN_BACKPACK,"DepositComponentData",1);native->size=sizeof(HfDeposit);((HfDeposit*)native->bytes)->assisted_reload_weapon=HF_ENTITY_M1000_MAXIGUN;
    unsigned char before[sizeof(HfDeposit)];memcpy(before,native->bytes,sizeof before);
    ready(NULL,HF_EVENT_ENTITIES_READY,NULL);verify(NULL,0,NULL);assert(!pending&&linked&&copies==1&&!memcmp(before,native->bytes,sizeof before));
    HfHellpodRack* pod=(HfHellpodRack*)find(support_entities[1],"HellpodRackComponentData")->bytes;assert(pod->slot0_item==support_entities[0]&&pod->slot1_item==support_backpack&&pod->spawn_count==2);
    HfMount* mounts=(HfMount*)find(support_entities[4],"MountComponentData")->bytes;assert(mounts->slot0_entity==support_entities[2]&&mounts->slot1_entity==support_entities[3]);
    FILE* f=fopen("projects/rearmed-fixes-032/trio/build/support-fields.tsv","wb");assert(f);
    for(unsigned kind=0;kind<3;kind++)for(unsigned i=0;i<(kind==2?5:2);i++){
        uint64_t id=kind==0?support_damage_ids[i]:kind==1?support_projectile_ids[i]:support_entities[i];const SupportFields* groups=kind==0?&damage_fields[i]:kind==1?&projectile_fields[i]:support_profiles[i].groups;size_t n=kind==2?support_profiles[i].count:1;
        fprintf(f,"ID|%u|%u|%llu\n",kind,i,(unsigned long long)id);
        for(size_t j=0;j<n;j++)for(size_t k=0;k<groups[j].count;k++){HfSet* s=&groups[j].sets[k];Row* r=find(id,s->field.component);assert(r&&!r->native);fprintf(f,"FIELD|%u|%u|%s|%u|",kind,i,s->field.component,s->field.offset);for(unsigned b=0;b<s->field.size;b++)fprintf(f,"%02x",r->bytes[s->field.offset+b]);fputc('\n',f);}
    }
    fclose(f);puts("PASS: 2608 support fields, private backpack/pod/arm graph, two private projectile/damage pairs, custom loads_item/editor links, native deposit unchanged and verification stops");
}
