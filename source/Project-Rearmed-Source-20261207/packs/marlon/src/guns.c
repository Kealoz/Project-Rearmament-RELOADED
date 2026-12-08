#include "traits_editor.h"
#include "secondary_policy.h"
#include "menu_safety.h"
#include "mg43c.h"
#include "covenant.h"
#include "weapon_animations.h"
#include "support.h"
#include "tick_dispatch.h"
#include "verified_fields.h"
#include "icons.h"
#include "menus.h"
#include "attachment_editor.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
#include "native_compat.h"
#include "assets.h"

typedef struct FieldGroup {HfSet* sets;size_t count;} FieldGroup;
typedef struct DamageDef {uint32_t base;const char* name;HfSet* sets;size_t count;} DamageDef;
typedef struct BlastDef {uint32_t base;const char* name;uint32_t damage;HfSet* sets;size_t count;} BlastDef;
typedef struct ProjectileDef {uint32_t base;const char* name;uint32_t damage;int impact,expiry;HfSet* sets;size_t count;} ProjectileDef;
typedef struct GunDef {
    const char *unit,*designation,*name,*description;
    uint32_t base,sound,item;uint64_t base_entity;uint32_t projectile,trait;
    const FieldGroup* groups;size_t group_count;
    const RcModelRemap* remaps;size_t remap_count;uint32_t category;
} GunDef;
#include "generated.h"
static const HfApi* api;
static unsigned char done[GUN_COUNT],last_stage[GUN_COUNT];
/* Optional shared side modules publish only after the host's unchanged
 * captured setup has passed this manufacturer's normal verification. */
HF_MOD_EXPORT int rearmed_side_host_ready_v1(uint32_t item){
    if(item!=0x34d3d6e1u&&item!=0xffa15058u&&item!=0x61ff5d97u&&item!=0x42805ecbu&&item!=0x96af27bcu&&item!=0x94560608u&&item!=0xd34c1be9u&&item!=0x8a64ef8du&&item!=0xdd643a42u&&item!=0x6e3e3751u&&item!=0xe4f61bafu)return 0;
    for(unsigned i=0;i<GUN_COUNT;i++)if(guns[i].item==item)return done[i]!=0;
    return item==COVENANT_ITEM?marlon_covenant_side_ready():0;
}
static int warden_armory_ready;
static int pending;static ULONGLONG started,next_tick;

static int queue(HfMod* mod,HfRef target,const HfSet* sets,size_t count){
    for(size_t i=0;i<count;i++)if(api->set_field(mod,target,&sets[i].field,&sets[i].value))return 0;
    return 1;
}
static int matches(HfRef target,const HfSet* sets,size_t count){return rc_verify_fields(api,target,sets,count,NULL);}

static int feeds(const GunDef* gun,uint64_t entity){
    for(size_t gi=0;gi<gun->group_count;gi++){
        const FieldGroup* group=&gun->groups[gi];const char* name=group->sets[0].field.component;
        int rounds=!strcmp(name,"WeaponRoundsComponentData"),magazine=!strcmp(name,"WeaponMagazineComponentData");
        if(!rounds&&!magazine)continue;
        uint32_t size=0,native_size=0;unsigned char before[256],native[256];
        uintptr_t row=api->component_record(name,entity,&size);
        uintptr_t source=api->component_record(name,gun->base_entity,&native_size);
        if(!row||row==source||size>sizeof before||api->read(row,before,size))return 0;
        int native_ok=source&&native_size==size&&!api->read(source,native,size);
        RcFeedPatch patches[32];size_t n=0;
        for(size_t i=0;i<group->count;i++){
            const HfSet* s=&group->sets[i];uint32_t offset=s->field.offset;
            int feed=rounds?(offset==offsetof(HfWeaponRounds,primary_projectile)||offset==offsetof(HfWeaponRounds,alternate_projectile)):
                (offset>=offsetof(HfWeaponMagazine,pattern)&&offset<offsetof(HfWeaponMagazine,pattern)+128);
            if(!feed)continue;
            uint32_t current=0,wanted=(uint32_t)s->value.number,donor=0;memcpy(&current,before+offset,4);
            if(current==wanted)continue;
            if(native_ok)memcpy(&donor,native+offset,4);
            if(n>=32||(current&&(!native_ok||current!=donor)))return 0;
            patches[n++]=(RcFeedPatch){offset,current,wanted};
        }
        if(n&&!rc_apply_private_feed(api,entity,name,patches,n))return 0;
    }
    return 1;
}
static void ready(HfMod* mod,HfEvent event,void* user){
    (void)mod;(void)event;(void)user;memset(done,0,sizeof done);memset(last_stage,0,sizeof last_stage);marlon_menus_reset();
    warden_armory_ready=0;pending=1;started=GetTickCount64();next_tick=0;
}
/* Loadout rows and the armoury's cached type ranges are separate. Rebuild
 * through the documented SDK function after both Wardens have their own
 * secondary rows; never edit cached entries or native owning allocations. */
static int refresh_warden_armory(HfMod* mod){
    if(!api->global)return 0;
    HfFn_BuildArmoryList build=(HfFn_BuildArmoryList)api->function(mod,"BuildArmoryList");
    HfFn_ArmoryEntryOf entry=(HfFn_ArmoryEntryOf)api->function(mod,"ArmoryEntryOf");
    uintptr_t cell=api->global(mod,"Armory"),list=0;
    if(!build||!entry||!cell||api->read(cell,&list,8)||!list)return 0;
    int correct=1;
    for(unsigned i=2;i<=3;i++){
        uintptr_t row=(uintptr_t)entry(guns[i].item);uint32_t id=0,type=0;uint64_t owner=0;
        if(!row||api->read(row,&id,4)||api->read(row+8,&owner,8)||api->read(row+16,&type,4)||
           id!=guns[i].item||owner!=api->weapon_entity(id)||type!=3)correct=0;
    }
    if(correct)return 1;
    build((void*)list);
    for(unsigned i=2;i<=3;i++){
        uintptr_t row=(uintptr_t)entry(guns[i].item);uint32_t id=0,type=0;uint64_t owner=0;
        if(!row||api->read(row,&id,4)||api->read(row+8,&owner,8)||api->read(row+16,&type,4)||
           id!=guns[i].item||owner!=api->weapon_entity(id)||type!=3)return 0;
    }
    api->log(mod,"Marlon: armoury rebuilt; MP-9 and MP-9S verified in secondary range");return 1;
}
static void startup(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;rearmed_secondary_tick(mod);if(!pending)return;
    ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-started>90000){pending=0;api->log(mod,"Marlon: startup verification timed out; save logs before armoury testing");return;}
    int attachments_ok=marlon_attachment_editor_ready();
    unsigned menus_safe=0;
    for(unsigned i=0;i<GUN_COUNT;i++)menus_safe+=marlon_menu_ready(api,mod,guns[i].item,api->weapon_entity(guns[i].item),guns[i].base_entity);
    int assets_ok=marlon_assets_ready(api,mod);
    (void)menus_safe;
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!matches(damage_ids[i],damages[i].sets,damages[i].count))return;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!matches(blast_ids[i],blasts[i].sets,blasts[i].count))return;
    for(unsigned i=0;i<GUN_COUNT;i++)if(!matches(projectile_ids[i],projectiles[i].sets,projectiles[i].count))return;
    unsigned count=0;
    /* Each gun finalizes independently; unrelated model loading cannot block it. */
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* gun=&guns[i];
        if(!done[i]){
            uint64_t entity=api->weapon_entity(gun->item);unsigned stage=1;
            if(entity&&rc_remap_model_records(api,entity,gun->remaps,gun->remap_count)&&marlon_menu_ready(api,mod,gun->item,entity,gun->base_entity)){stage=2;
                if(feeds(gun,entity)){stage=3;
                    if(rc_set_loadout_category(api,entity,gun->item,gun->category)&&rc_set_penetration_trait(api,entity,gun->item,gun->trait)&&((i!=2&&i!=3)||rc_fit_warden_sidearm(api,entity))&&(i!=12||rc_set_weapon_class(api,entity,HF_ENTITY_AR23_LIBERATOR,1))&&(i!=9||rc_add_explosive_trait(api,entity,gun->item))&&((i!=1&&i!=9&&i!=11)||rc_set_weapon_class(api,entity,HF_ENTITY_APW1_ANTIMATERIEL_RIFLE,3))){stage=4;
                        int valid=1;for(size_t j=0;j<gun->group_count;j++)valid&=matches(entity,gun->groups[j].sets,gun->groups[j].count);
                        if(valid){done[i]=1;api->log(mod,"Marlon: %s %s fixed setup and captured stats verified",gun->designation,gun->name);}
                    }
                }
            }
            if(!done[i]&&last_stage[i]!=stage){last_stage[i]=(unsigned char)stage;api->log(mod,"Marlon: %s waits at stage%u (model/mastery, feed, trait, fields), model record=%s",gun->designation,stage,rc_model_binding_failure());}
        }
        count+=done[i]!=0;
    }
    if(!warden_armory_ready&&done[2]&&done[3])warden_armory_ready=refresh_warden_armory(mod);
    if(count==GUN_COUNT&&assets_ok&&attachments_ok&&warden_armory_ready){pending=0;api->log(mod,"Marlon: all16 core guns and model residency verified; original vanilla attachment menus verified; startup polling stopped");}
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
    if(!hf||hf->version<20||hf->size<sizeof(HfApi)||!hf->build_id||strcmp(hf->build_id(),"25480438")||
       !hf->add_weapon||!hf->add_damage||!hf->add_projectile||!hf->add_explosion||!hf->set_field||
       !hf->weapon_entity||!hf->resource_hash||!hf->component_record||!hf->damage_row||!hf->projectile_row||
       !hf->explosion_row||!hf->read||!hf->write||!hf->module_base||!hf->on||!hf->on_game_thread||!hf->log||!hf->load_package||!hf->function)return 1;
    api=hf;
    if(!rearmed_secondary_init(hf,mod))return 1;
    if(!rearmed_menu_safety_init(hf,mod))return 1;
    if(api->mods)for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;
        if(info.id&&(!strcmp(info.id,"arsenal.trio")||!strcmp(info.id,"trio.rearmed-clean")||!strcmp(info.id,"trio.kinetic-model-trials")||!strcmp(info.id,"trio.rearmed.marlon"))){api->log(mod,"Marlon: disable original Rearmed, Kinetic and older clean-beta packs");return 1;}
    }
    for(unsigned i=0;i<DAMAGE_COUNT;i++){
        HfDamage d={0};d.size=sizeof d;d.base=damages[i].base;d.name=damages[i].name;d.scale=1;
        damage_ids[i]=api->add_damage(mod,&d);if(!damage_ids[i])return 1;
    }
    for(unsigned i=0;i<BLAST_COUNT;i++){
        HfExplosion e={0};e.size=sizeof e;e.base=blasts[i].base;e.name=blasts[i].name;e.damage=damage_ids[blasts[i].damage];
        blast_ids[i]=api->add_explosion(mod,&e);if(!blast_ids[i])return 1;
    }
    for(unsigned i=0;i<GUN_COUNT;i++){
        const ProjectileDef* d=&projectiles[i];HfProjectile p={0};p.size=sizeof p;p.base=d->base;p.name=d->name;
        p.damage=damage_ids[d->damage];p.impact_explosion=d->impact>=0?blast_ids[d->impact]:0;p.expiry_explosion=d->expiry>=0?blast_ids[d->expiry]:0;
        projectile_ids[i]=api->add_projectile(mod,&p);if(!projectile_ids[i])return 1;
    }
    bind_ids();
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!queue(mod,damage_ids[i],damages[i].sets,damages[i].count))return 1;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!queue(mod,blast_ids[i],blasts[i].sets,blasts[i].count))return 1;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* g=&guns[i];
        if(!queue(mod,projectile_ids[i],projectiles[i].sets,projectiles[i].count))return 1;
        if((uint32_t)(api->resource_hash(g->unit)>>32)!=g->item)return 1;
        HfWeapon w={0};w.size=sizeof w;w.base=g->base;w.unit=g->unit;w.designation=g->designation;w.name=g->name;
        w.description=g->description;w.sound_from=g->sound;w.projectile=projectile_ids[g->projectile];w.own_all=1;
        if(api->add_weapon(mod,&w)!=g->item)return 1;
        uint64_t entity=api->weapon_entity(g->item);if(entity!=api->resource_hash(g->unit))return 1;
        marlon_traits_own(entity,g->item);
        for(size_t j=0;j<g->group_count;j++){marlon_menus_prepare(g->item,g->groups[j].sets,g->groups[j].count);if(!queue(mod,entity,g->groups[j].sets,g->groups[j].count))return 1;}
    }
    if(api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,startup,NULL))return 1;
    if(marlon_covenant_init(api,mod)||marlon_weapon_animations_init(api,mod)||marlon_mg43c_init(api,mod)||marlon_support_init(api,mod)||marlon_menus_init(api,mod)||marlon_traits_editor_init(api,mod))return 1;
    if(rearmed_editor_init(api,mod)||!rearmed_tick_start(api,mod))return 1;
    api->log(mod,"Marlon manufacturer test:16 core guns, captured custom stats, original vanilla attachment options with private F8 delta controls, shared editor bridge; no old runtime DLLs");
    return 0;
}
