#include "traits_editor.h"
#include "nightly_compat.h"
#include "tick_dispatch.h"
#include "verified_fields.h"
#include "icons.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
#include "native_compat.h"
#include "assets.h"
#include "menu_filter.h"
#include "crusher_attachments.h"
#include "flash_extras.h"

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
int flash_new_weapons_init(const HfApi*,HfMod*);
int flash_executioner_init(const HfApi*,HfMod*);
static const HfApi* api;
static unsigned char done[GUN_COUNT],last_stage[GUN_COUNT],menu_ready[GUN_COUNT];
extern int flash_side_executioner_ready(uint32_t);
HF_MOD_EXPORT int rearmed_side_host_ready_v1(uint32_t item){if(item!=0x703760d5u&&item!=0x4ba32610u&&item!=0x66931737u&&item!=0x6cd42552u&&item!=0x8fef7bd4u)return 0;for(unsigned i=0;i<GUN_COUNT;i++)if(guns[i].item==item)return done[i]!=0;return flash_side_executioner_ready(item);}

static uint32_t base_menu_mask(uint32_t item){return item==0x703760d5u||item==0x4ba32610u?0x3eu:item==0x8fef7bd4u?0x1cu:flash_menu_host_bit(item)?0x1eu:0;}
static unsigned base_menu_slot(uint32_t item,unsigned index){static const unsigned crusher[]={2,1,4,3},guard[]={2,4,3},rifle[]={2,1,4,5,3};if(item==0x703760d5u||item==0x4ba32610u)return index<5?rifle[index]:0;if(item==0x8fef7bd4u)return index<3?guard[index]:0;return flash_menu_host_bit(item)&&index<4?crusher[index]:0;}
static int side_rifle(uint32_t item){return item==0x703760d5u||item==0x4ba32610u||item==0x6cd42552u||item==0x8fef7bd4u;}
static uint32_t menu_mask(uint32_t item){return base_menu_mask(item)|(side_rifle(item)?0x240u:0u);}
static unsigned menu_slot(uint32_t item,unsigned index){unsigned slots[10];for(unsigned i=0;i<10;i++)slots[i]=base_menu_slot(item,i);if(side_rifle(item)){for(unsigned s=6;s<=9;s+=3){unsigned i=0;for(;i<10&&slots[i]!=s;i++){}if(i==10)for(i=0;i<10;i++)if(!slots[i]){slots[i]=s;break;}}}return index<10?slots[index]:0;}
static void normalize_customization(HfRef target,const HfSet* set,unsigned char expected[8]){const HfField* f=&set->field;uint32_t item=(uint32_t)(target>>32);if(menu_mask(item)&&!strcmp(f->component,"WeaponCustomizationComponentData")&&f->offset>=80&&f->offset<120&&f->size==4){uint32_t value=menu_slot(item,(f->offset-80)/4);memcpy(expected,&value,4);}}
static int pending;static ULONGLONG started,next_tick;

static int queue(HfMod* mod,HfRef target,const HfSet* sets,size_t count){
    for(size_t i=0;i<count;i++){
        const HfField* f=&sets[i].field;HfValue value=sets[i].value;uint32_t item=(uint32_t)(target>>32);
        if(menu_mask(item)&&!strcmp(f->component,"WeaponCustomizationComponentData")&&f->offset>=80&&f->offset<120&&f->size==4)value.number=menu_slot(item,(f->offset-80)/4);
        if(api->set_field(mod,target,f,&value))return 0;
    }
    return 1;
}
static int matches(HfRef target,const HfSet* sets,size_t count){return rc_verify_fields(api,target,sets,count,normalize_customization);}

static int clear_mastery(uint64_t entity){
    uint32_t size=0,previous=0,check=1,zero=0;
    uintptr_t row=api->component_record("WeaponCustomizationComponentData",entity,&size);
    if(!row||size!=4872||api->read(row+0x12fc,&previous,4))return 0;
    if(!previous)return 1;
    if(api->write(row+0x12fc,&zero,4)||api->read(row+0x12fc,&check,4)||check){api->write(row+0x12fc,&previous,4);return 0;}
    return 1;
}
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
    memset(menu_ready,0,sizeof menu_ready);flash_menu_views_reset();pending=1;started=GetTickCount64();next_tick=0;
}
static void startup(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;
    ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-started>90000){pending=0;api->log(mod,"Flash: startup verification timed out; save logs before armoury testing");return;}
    /* Enable only the edited Crusher host policy; keep other Flash guns fixed. */
    unsigned menus_safe=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        if(!menu_ready[i]){
            uint32_t mask=menu_mask(guns[i].item),removed=0;
            menu_ready[i]=(unsigned char)(mask?flash_filter_native_menu(api,mod,guns[i].item,guns[i].base,mask,&removed):clear_mastery(api->weapon_entity(guns[i].item)));
        }
        menus_safe+=menu_ready[i]!=0;
    }
    if(!flash_assets_ready(api,mod)||menus_safe!=GUN_COUNT)return;
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!matches(damage_ids[i],damages[i].sets,damages[i].count))return;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!matches(blast_ids[i],blasts[i].sets,blasts[i].count))return;
    for(unsigned i=0;i<GUN_COUNT;i++)if(!matches(projectile_ids[i],projectiles[i].sets,projectiles[i].count))return;
    unsigned count=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* gun=&guns[i];
        if(!done[i]){
            uint64_t entity=api->weapon_entity(gun->item);unsigned stage=1;
            if(entity&&rc_remap_model_records(api,entity,gun->remaps,gun->remap_count)&&menu_ready[i]){stage=2;
                if(feeds(gun,entity)){stage=3;
                    if(rc_set_loadout_category(api,entity,gun->item,gun->category)&&rc_set_penetration_trait(api,entity,gun->item,gun->trait)){stage=4;
                        int valid=1;for(size_t j=0;j<gun->group_count;j++)valid&=matches(entity,gun->groups[j].sets,gun->groups[j].count);
                        if(valid){done[i]=1;api->log(mod,"Flash: %s %s fixed setup and captured stats verified",gun->designation,gun->name);}
                    }
                }
            }
            if(!done[i]&&last_stage[i]!=stage){last_stage[i]=(unsigned char)stage;api->log(mod,"Flash: %s waits at stage%u (model/mastery, feed, trait, fields), model record=%s",gun->designation,stage,rc_model_binding_failure());}
        }
        count+=done[i]!=0;
    }
    if(count==GUN_COUNT){rc_nightly_note(api,mod);pending=0;api->log(mod,"Flash: all6 guns and model residency verified; Crusher/Justice/Shredder/Guard mount menus verified; Hunter/Enforcer fixed; startup polling stopped");}
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
    if(!hf||hf->version<20||hf->size<sizeof(HfApi)||!hf->build_id||strcmp(hf->build_id(),"25480438")||
       !hf->add_attachment||!hf->add_weapon||!hf->add_damage||!hf->add_projectile||!hf->add_explosion||!hf->set_field||
       !hf->weapon_entity||!hf->resource_hash||!hf->component_record||!hf->damage_row||!hf->projectile_row||
       !hf->explosion_row||!hf->read||!hf->write||!hf->module_base||!hf->on||!hf->on_game_thread||!hf->log||!hf->load_package||!hf->function)return 1;
    api=hf;
    if(api->mods)for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;
        if(info.id&&(!strcmp(info.id,"arsenal.trio")||!strcmp(info.id,"trio.rearmed-clean")||!strcmp(info.id,"trio.kinetic-model-trials")||!strcmp(info.id,"trio.rearmed.flash"))){api->log(mod,"Flash: disable original Rearmed, Kinetic and older clean-beta packs");return 1;}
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
        flash_traits_own(entity,g->item);
        for(size_t j=0;j<g->group_count;j++)if(!queue(mod,entity,g->groups[j].sets,g->groups[j].count))return 1;
    }
    for(unsigned i=0;i<2;i++){
        uint32_t host=0xe8cf84e9u;HfAttachment a={0};a.size=sizeof a;
        a.base=crusher_attachments[i].base;a.name=crusher_attachments[i].name;
        a.weapons=&host;a.weapon_count=1;
        if(api->add_attachment(mod,&a)!=crusher_attachments[i].id)return 1;
    }
    for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++){
        HfAttachment a={0};a.size=sizeof a;a.base=flash_extras[i].base;a.name=flash_extras[i].name;a.weapons=flash_extras[i].weapons;a.weapon_count=flash_extras[i].count;a.unit=flash_extras[i].unit;
        if(api->add_attachment(mod,&a)!=flash_extras[i].id)return 1;
    }
    if(flash_new_weapons_init(api,mod)||flash_executioner_init(api,mod)||flash_traits_editor_init(api,mod))return 1;
    if(api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,startup,NULL))return 1;
    if(rearmed_editor_init(api,mod)||!rearmed_tick_start(api,mod))return 1;
    api->log(mod,"Flash manufacturer test:6 guns, captured custom stats, fixed model parts; Crusher/Justice/Shredder/Guard attachment test; Hunter/Enforcer fixed; Justice/Shredder native magazines and paints enabled");
    return 0;
}
