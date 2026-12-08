#include "traits_editor.h"
#include "tick_dispatch.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "support.h"
#include "native_compat.h"
typedef struct SupportFields {HfSet* sets;size_t count;} SupportFields;
typedef struct SupportProfile {const SupportFields* groups;size_t count;} SupportProfile;
static const HfApi* api;
static uint32_t support_damage_ids[2],support_projectile_ids[2],chain_item,chain_call,lamp_call;
static uint64_t support_entities[5],support_backpack;
static const uint64_t bases[]={HF_ENTITY_M1000_MAXIGUN,0x73b63d637973c7a4ull,0xe5f64dcc3bfe9dd1ull,0xff9878576a4c543bull,HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT};
static const char* const identities[]={"trio/shoulder_chaingun/weapon","trio/shoulder_chaingun/pod","trio/exo49l/left_arm/entity","trio/exo49l/right_arm/entity","trio/exo49l/body/entity"};
static const char* const units[]={"trio/shoulder_chaingun/weapon",NULL,"trio/exo49l/left_arm","trio/exo49l/right_arm","trio/exo49l/body"};
#include "support_generated.h"
static int pending,linked,pose_ready;static ULONGLONG began,next_check;
static unsigned char scratch[65536];
static char last_wait[200];
static void waiting(HfMod* mod,const char* where){if(strcmp(last_wait,where)){snprintf(last_wait,sizeof last_wait,"%s",where);api->log(mod,"Royal support waiting: %s",where);}}
static int queue(HfMod* mod,uint64_t target,const SupportFields* group){
    for(size_t i=0;i<group->count;i++){
        const HfField* f=&group->sets[i].field;
        /* SDK20's package catalogue refuses custom ids in these feeds. The
         * bounded private-record assignment below handles just these fields. */
        if((!strcmp(f->component,"ProjectileWeaponComponentData")&&f->offset==offsetof(HfProjectileWeapon,projectile))||
           (!strcmp(f->component,"WeaponMagazineComponentData")&&f->offset==offsetof(HfWeaponMagazine,first_projectile)))continue;
        if(api->set_field(mod,target,f,&group->sets[i].value))return 0;
    }
    return 1;
}
static int feed_field(uint64_t entity,uint64_t base,const char* component,uint32_t expected_size,uint32_t offset,uint32_t old,uint32_t wanted){
    uint32_t size=0,native_size=0,current=0,type=0;uintptr_t projectile=api->projectile_row(wanted);
    if(!projectile||api->read(projectile,&type,4)||type!=wanted)return 0;
    uintptr_t dst=api->component_record(component,entity,&size),src=api->component_record(component,base,&native_size);
    if(!dst||dst==src||size!=expected_size||offset+4>size||api->read(dst+offset,&current,4))return 0;
    if(current!=old&&current!=wanted)return 0;
    if(current!=wanted&&api->write(dst+offset,&wanted,4))return 0;
    uint32_t check=0;if(api->read(dst+offset,&check,4)||check!=wanted)return 0;
    return 1;
}
static int feeds(void){
    int ok=1;
    for(unsigned i=0;i<5;i++)if(i==0||i==2||i==3){
        uint32_t wanted=support_projectile_ids[i==0?0:1],old=i==0?HF_PROJECTILE_M1000_MAXIGUN:261;
        ok&=feed_field(support_entities[i],bases[i],"ProjectileWeaponComponentData",sizeof(HfProjectileWeapon),offsetof(HfProjectileWeapon,projectile),old,wanted);
        /* The native walker magazine has no projectile override (0), NOT
         * the autocannon's 261. A refusal here previously skipped right arm. */
        if(i)ok&=feed_field(support_entities[i],bases[i],"WeaponMagazineComponentData",sizeof(HfWeaponMagazine),offsetof(HfWeaponMagazine,first_projectile),0,wanted);
    }
    return ok;
}
static int matches(uint64_t target,const SupportFields* group){
    const char* component=group->sets[0].field.component;uint32_t bytes=0;uintptr_t p=0;
    if(!strcmp(component,"DamageInfo")){p=api->damage_row((uint32_t)target);bytes=sizeof(HfDamageInfo);}
    else if(!strcmp(component,"ProjectileSettings")){p=api->projectile_row((uint32_t)target);bytes=sizeof(HfProjectileSettings);}
    else p=api->component_record(component,target,&bytes);
    if(!p||!bytes||bytes>sizeof scratch||api->read(p,scratch,bytes))return 0;
    for(size_t i=0;i<group->count;i++){
        HfSet* s=&group->sets[i];unsigned char value[8]={0};
        if(s->field.offset+s->field.size>bytes||s->field.size>8)return 0;
        switch(s->value.type){
            case HF_TYPE_U8:{uint8_t v=(uint8_t)s->value.number;memcpy(value,&v,1);break;}
            case HF_TYPE_U16:{uint16_t v=(uint16_t)s->value.number;memcpy(value,&v,2);break;}
            case HF_TYPE_U32:{uint32_t v=(uint32_t)s->value.number;memcpy(value,&v,4);break;}
            case HF_TYPE_I32:{int32_t v=(int32_t)s->value.number;memcpy(value,&v,4);break;}
            case HF_TYPE_F32:{float v=(float)s->value.number;memcpy(value,&v,4);break;}
            case HF_TYPE_U64:memcpy(value,&s->value.u64,8);break;
            default:return 0;
        }
        if(memcmp(value,scratch+s->field.offset,s->field.size))return 0;
    }
    return 1;
}
static int link_backpack(HfMod* mod){
    uint32_t n=0,source_n=0;HfDeposit old,now,check;uintptr_t dst=api->component_record("DepositComponentData",support_backpack,&n);
    uintptr_t src=api->component_record("DepositComponentData",HF_ENTITY_MAXIGUN_BACKPACK,&source_n);
    if(!dst||dst==src||n!=sizeof now||api->read(dst,&old,sizeof old))return 0;
    now=old;
    if(now.assisted_reload_weapon==HF_ENTITY_M1000_MAXIGUN)now.assisted_reload_weapon=support_entities[0];
    else if(now.assisted_reload_weapon&&now.assisted_reload_weapon!=support_entities[0])return 0;
    if(memcmp(&old,&now,sizeof old)&&api->write(dst,&now,sizeof now))return 0;
    if(api->read(dst,&check,sizeof check)||memcmp(&now,&check,sizeof now))return 0;
    api->log(mod,"Royal support: private Chaingun backpack deposit verified, capacity=%u start=%d feed=%016llx",now.capacity,now.start_amount,(unsigned long long)now.assisted_reload_weapon);
    return 1;
}
static void verify(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_check)return;next_check=now+250;
    if(now-began>90000){pending=0;api->log(mod,"Royal support ERROR: private support verification timed out; retain logs before mission testing");return;}
    if(!pose_ready){if(!rc_copy_equipment_pose(api,support_entities[0],HF_ENTITY_AC8_AUTOCANNON)||!rc_copy_autocannon_view_placement(api,support_entities[0],HF_ENTITY_AC8_AUTOCANNON)){waiting(mod,"private carry/view placement");return;}pose_ready=1;rc_capture_aim_setup(api,mod,support_entities[0]);api->log(mod,"Royal support: private Autocannon carry and confirmed first-person placement verified; native Wieldable unchanged");}
    if(!linked){if(!link_backpack(mod)){waiting(mod,"private backpack link");return;}linked=1;}
    if(!feeds()){waiting(mod,"private projectile feeds");return;}
    for(unsigned i=0;i<2;i++)if(!matches(support_damage_ids[i],&damage_fields[i])||!matches(support_projectile_ids[i],&projectile_fields[i])){waiting(mod,"private damage/projectile settings read-back");return;}
    for(unsigned i=0;i<5;i++)for(size_t j=0;j<support_profiles[i].count;j++)if(!matches(support_entities[i],&support_profiles[i].groups[j])){char why[200];snprintf(why,sizeof why,"%s: %s (saved editor overrides can differ from captured stats)",identities[i],support_profiles[i].groups[j].sets[0].field.component);waiting(mod,why);return;}
    if(!rc_set_penetration_trait(api,support_entities[0],chain_item,3085090887u))return;
    /* component_record rejects shared records. Explicit address separation is
     * checked too wherever a native record is available through this API. */
    const char* critical[]={"WeaponDataComponentData","ProjectileWeaponComponentData","EquipmentComponentData","UnitComponentData",NULL};
    for(unsigned i=0;i<5;i++)for(unsigned j=0;critical[j];j++){
        if((i==1||i==4)&&j!=3)continue;
        if(j==2)continue; /* pose helper separately validates the private Equipment row */
        uint32_t size=0,source_size=0;uintptr_t dst=api->component_record(critical[j],support_entities[i],&size),src=api->component_record(critical[j],bases[i],&source_size);
        if(!dst||dst==src)return;
    }
    HfStratagemSettings s;uintptr_t p=api->stratagem_row(chain_call);uint64_t payload[2];
    if(!p||api->read(p,&s,sizeof s)||s.type!=chain_call||s.payload_count!=2||!s.payload||api->read(s.payload,payload,sizeof payload)||payload[0]!=support_entities[1]||s.call_in_time<=0)return;
    p=api->stratagem_row(lamp_call);
    if(!p||api->read(p,&s,sizeof s)||s.type!=lamp_call||s.payload_count!=2||!s.payload||api->read(s.payload,payload,sizeof payload)||payload[0]!=support_entities[4])return;
    pending=0;api->log(mod,"Royal support: captured fields, private projectiles/damage, both arm mounts, private backpack/pod and calldown settings verified; polling stopped");
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;pending=1;linked=0;pose_ready=0;last_wait[0]=0;began=GetTickCount64();next_check=0;}
int royal_support_init(const HfApi* hf,HfMod* mod){
    api=hf;
    const uint32_t damage_bases[]={127,52},projectile_bases[]={306,25};
    const char* damage_names[]={"trio/shoulder_chaingun/damage","trio/exo49l/full_heat_damage"};
    const char* projectile_names[]={"trio/shoulder_chaingun/round","trio/exo49l/full_heat_bolt"};
    for(unsigned i=0;i<2;i++){
        HfDamage d={0};d.size=sizeof d;d.base=damage_bases[i];d.name=damage_names[i];d.scale=1;
        support_damage_ids[i]=hf->add_damage(mod,&d);if(!support_damage_ids[i])return 1;
        HfProjectile p={0};p.size=sizeof p;p.base=projectile_bases[i];p.name=projectile_names[i];p.damage=support_damage_ids[i];
        support_projectile_ids[i]=hf->add_projectile(mod,&p);if(!support_projectile_ids[i])return 1;
    }
    HfWeapon gun={0};gun.size=sizeof gun;gun.base=HF_ITEM_M1000_MAXIGUN;gun.unit=identities[0];gun.designation="M-100S";gun.name="Chaingun";gun.own_all=1;gun.projectile=support_projectile_ids[0];
    gun.description="Manufacturer: Trio's Royal Armoury\nBuilt to keep evacuation lanes open, the M-100S pairs a shoulder-mounted rotary assembly with a dedicated ammunition backpack. Sustained fire keeps the enemy occupied while fellow citizens make their orderly departure.";
    chain_item=hf->add_weapon(mod,&gun);if(!chain_item)return 1;support_entities[0]=hf->weapon_entity(chain_item);royal_traits_own(support_entities[0],chain_item);
    HfEntity pack={0};pack.size=sizeof pack;pack.base=HF_ENTITY_MAXIGUN_BACKPACK;pack.name="trio/shoulder_chaingun/backpack/entity";pack.unit="trio/shoulder_chaingun/backpack";pack.own_all=1;pack.title="Chaingun Ammunition Pack";
    support_backpack=hf->add_entity(mod,&pack);if(!support_backpack)return 1;
    for(unsigned i=1;i<5;i++){
        HfEntity e={0};e.size=sizeof e;e.base=bases[i];e.name=identities[i];e.unit=units[i];e.own_all=1;
        if(i==4){e.title="Lamplighter";e.designation="EXO-49L";e.description="Manufacturer: Trio's Royal Armoury\nAn Emancipator-derived exosuit fitted with paired high-output laser emitters. Sealed fuel cells provide 850 full-power shots per arm without a cooling cycle. Illuminate the battlefield in the approved colours of Managed Democracy.";}
        support_entities[i]=hf->add_entity(mod,&e);if(!support_entities[i])return 1;
    }
    support_bind();
    for(unsigned i=0;i<2;i++)if(!queue(mod,support_damage_ids[i],&damage_fields[i])||!queue(mod,support_projectile_ids[i],&projectile_fields[i]))return 1;
    for(unsigned i=0;i<5;i++)for(size_t j=0;j<support_profiles[i].count;j++)if(!queue(mod,support_entities[i],&support_profiles[i].groups[j]))return 1;
    static uint64_t chain_payload[2],lamp_payload[2];static HfEditorEntity chain_editor[4],lamp_editor[4];
    chain_payload[0]=support_entities[1];chain_payload[1]=0x73f8498bffdcf415ull;
    chain_editor[0]=(HfEditorEntity){support_entities[0],bases[0]};chain_editor[1]=(HfEditorEntity){support_backpack,HF_ENTITY_MAXIGUN_BACKPACK};
    chain_editor[2]=(HfEditorEntity){support_entities[1],bases[1]};
    HfStratagem call={0};call.size=sizeof call;call.base=HF_STRATAGEM_M1000_MAXIGUN;call.name="trio/shoulder_chaingun/stratagem";call.title="Chaingun";call.description=gun.description;call.icon="trio/arsenal/icons/stratagem/chaingun";call.code="DLURDLU";call.flags=HF_TRAIT_SUPPORT_WEAPON|HF_TRAIT_HELLPOD;call.payload=chain_payload;call.payload_count=2;call.package=0xb2c627b3ba7e0c0aull;call.loads_item=chain_item;call.editor_entities=chain_editor;
    chain_call=hf->add_stratagem(mod,&call);if(!chain_call)return 1;
    lamp_payload[0]=support_entities[4];lamp_payload[1]=HF_ENTITY_PELICAN_TRANSPORT;
    lamp_editor[0]=(HfEditorEntity){support_entities[4],bases[4]};lamp_editor[1]=(HfEditorEntity){support_entities[2],bases[2]};lamp_editor[2]=(HfEditorEntity){support_entities[3],bases[3]};
    memset(&call,0,sizeof call);call.size=sizeof call;call.base=HF_STRATAGEM_EXO49_EMANCIPATOR_EXOSUIT;call.name="trio/exo49l/lamplighter";call.title="Lamplighter";call.icon="trio/arsenal/icons/stratagem/lamplighter";call.description="Manufacturer: Trio's Royal Armoury\nAn armoured exosuit with paired high-output laser emitters and 850 shots per arm. Illuminate the enemies of Managed Democracy without waiting for a cooling cycle.";call.payload=lamp_payload;call.payload_count=2;call.flags=HF_TRAIT_ARMOR_PIERCING;call.package=0xe72d3e9b05c3db0bull;call.editor_entities=lamp_editor;
    lamp_call=hf->add_stratagem(mod,&call);if(!lamp_call)return 1;
    hf->log(mod,"Royal support registered: private Chaingun, backpack, pod, Lamplighter body/arms, two projectile/damage pairs; no vanilla gameplay writes or hot-path hooks");
    return hf->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(hf,mod,verify,NULL);
}
