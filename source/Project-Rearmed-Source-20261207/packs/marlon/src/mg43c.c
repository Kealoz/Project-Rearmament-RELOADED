#include "traits_editor.h"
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
} GunDef;
#include "generated_mg43c.h"
static const HfApi* api;
static unsigned char done[GUN_COUNT],last_stage[GUN_COUNT];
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
    (void)mod;(void)event;(void)user;memset(done,0,sizeof done);memset(last_stage,0,sizeof last_stage);
    pending=1;started=GetTickCount64();next_tick=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        uint64_t entity=api->weapon_entity(guns[i].item);
        if(entity&&feeds(&guns[i],entity))api->log(mod,"Marlon MG-43C: private ammunition feed ready before equipment spawn");
    }
}
static void startup(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;
    ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-started>90000){pending=0;api->log(mod,"Marlon MG-43C: startup verification timed out; save logs before armoury testing");return;}
    /* Ammo must be valid even if another gun's model never becomes resident. */
    uint64_t own=api->weapon_entity(guns[0].item);
    if(!own||!feeds(&guns[0],own))return;
    int attachments_ok=marlon_attachment_editor_ready();
    int menu_ok=marlon_menu_ready(api,mod,guns[0].item,own,guns[0].base_entity);
    int assets_ok=marlon_assets_ready(api,mod);
    if(!attachments_ok||!menu_ok)return;
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!matches(damage_ids[i],damages[i].sets,damages[i].count))return;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!matches(blast_ids[i],blasts[i].sets,blasts[i].count))return;
    for(unsigned i=0;i<GUN_COUNT;i++)if(!matches(projectile_ids[i],projectiles[i].sets,projectiles[i].count))return;
    unsigned count=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* gun=&guns[i];
        if(!done[i]){
            uint64_t entity=api->weapon_entity(gun->item);unsigned stage=1;
            if(entity&&marlon_menu_ready(api,mod,gun->item,entity,gun->base_entity)){stage=2;
                if(feeds(gun,entity)){stage=3;
                    if(rc_set_penetration_trait(api,entity,gun->item,gun->trait)){stage=4;
                        int valid=1;for(size_t j=0;j<gun->group_count;j++)valid&=matches(entity,gun->groups[j].sets,gun->groups[j].count);
                        if(valid){done[i]=1;api->log(mod,"Marlon MG-43C: %s %s fixed setup and captured stats verified",gun->designation,gun->name);}
                    }
                }
            }
            if(!done[i]&&last_stage[i]!=stage){last_stage[i]=(unsigned char)stage;api->log(mod,"Marlon MG-43C: %s waits at stage%u (mastery/feed/trait/field checks)",gun->designation,stage);}
        }
        count+=done[i]!=0;
    }
    if(count==GUN_COUNT&&assets_ok){pending=0;api->log(mod,"Marlon MG-43C: MG-43C and model residency verified; optic/paint/underbarrel menu verified; startup polling stopped");}
}
int marlon_mg43c_init(const HfApi* hf,HfMod* mod){
    if(!hf||hf->version<20||hf->size<sizeof(HfApi)||!hf->build_id||strcmp(hf->build_id(),"25480438")||
       !hf->add_weapon||!hf->add_damage||!hf->add_projectile||!hf->add_explosion||!hf->set_field||
       !hf->weapon_entity||!hf->resource_hash||!hf->component_record||!hf->damage_row||!hf->projectile_row||
       !hf->explosion_row||!hf->read||!hf->write||!hf->module_base||!hf->on||!hf->on_game_thread||!hf->log||!hf->load_package||!hf->function)return 1;
    api=hf;
    if(api->mods)for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;
        if(info.id&&(!strcmp(info.id,"arsenal.trio")||!strcmp(info.id,"trio.rearmed-clean"))){api->log(mod,"Marlon MG-43C: disable the original Rearmed and older clean-beta packs");return 1;}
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

    api->log(mod,"Marlon MG-43C transfer:1 gun, captured custom stats, fixed model parts; shared SDK underbarrels/optics/paints and editor bridge; no old runtime DLLs");
    return 0;
}
