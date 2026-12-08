#include "traits_editor.h"
#include "menu_safety.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
#include "tick_dispatch.h"
#include "verified_fields.h"
#include "native_compat.h"
#include "assets.h"
#include "factory_menu.h"
#include "menu_filter.h"
int royal_resolute_list_ready(const HfApi*,HfMod*);
#include "support.h"
#include "icons.h"
#include "legacy_visuals.h"
#include "attachment_editor.h"
#include "groundskeeper.h"

typedef struct FieldGroup {HfSet* sets;size_t count;} FieldGroup;
typedef struct DamageDef {uint32_t base;const char* name;HfSet* sets;size_t count;} DamageDef;
typedef struct BlastDef {uint32_t base;const char* name;uint32_t damage;HfSet* sets;size_t count;} BlastDef;
typedef struct ProjectileDef {uint32_t base;const char* name;uint32_t damage;int impact,expiry;HfSet* sets;size_t count;} ProjectileDef;
typedef struct FactoryScopeDef {uint32_t base,weapon;uint64_t unit;const char* name;} FactoryScopeDef;
typedef struct GunDef {
    const char *unit,*designation,*name,*description;
    uint32_t base,sound,item;uint64_t base_entity;uint32_t projectile,trait;
    const FieldGroup* groups;size_t group_count;
    const RcModelRemap* remaps;size_t remap_count;uint32_t category;
} GunDef;
#include "generated.h"
static const HfApi* api;
static unsigned char done[GUN_COUNT],last_stage[GUN_COUNT];

HF_MOD_EXPORT int rearmed_side_host_ready_v1(uint32_t item){if(item!=0x7e98e706u&&item!=0x5acc800cu)return 0;for(unsigned i=0;i<GUN_COUNT;i++)if(guns[i].item==item)return done[i]!=0;return 0;}

static int pending,menus_reported,paint_reported;
static int last_wait;
static void startup_wait(HfMod* mod,int gate){if(last_wait!=gate){last_wait=gate;api->log(mod,"Royal verification waits at gate%d (1=models/menu, 100+damage, 200+explosion, 300+projectile, 400=launcher projectile, 401=launcher feed, 500+launcher group)",gate);}}
static int resolute_menu_done,resolute_menu_wait_logged;
static unsigned char scope_menu_done[2],scope_menu_wait_logged[2],scope_model_done[2],scope_model_wait_logged[2];
static ULONGLONG started,next_tick;

static int queue(HfMod* mod,HfRef target,const HfSet* sets,size_t count){
    for(size_t i=0;i<count;i++)if(api->set_field(mod,target,&sets[i].field,&sets[i].value))return 0;
    return 1;
}
static void normalize_expected(HfRef target,const HfSet* s,unsigned char expected[8]){
    if(!strcmp(s->field.component,"WeaponCustomizationComponentData")&&s->field.offset<80&&s->field.offset%8==4&&s->field.size==4){
        uint32_t item=0;memcpy(&item,expected,4);item=royal_attachment_editor_item((uint32_t)(target>>32),item);memcpy(expected,&item,4);
    }
}
static int matches(HfRef target,const HfSet* sets,size_t count){return rc_verify_fields(api,target,sets,count,normalize_expected);}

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
    pending=1;menus_reported=0;paint_reported=0;last_wait=-1;
    resolute_menu_done=0;resolute_menu_wait_logged=0;
    memset(scope_menu_done,0,sizeof scope_menu_done);memset(scope_menu_wait_logged,0,sizeof scope_menu_wait_logged);
    memset(scope_model_done,0,sizeof scope_model_done);memset(scope_model_wait_logged,0,sizeof scope_model_wait_logged);
    started=GetTickCount64();next_tick=0;
}
static void startup(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;
    ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-started>90000){pending=0;api->log(mod,"Royal: startup verification timed out; save logs before armoury testing");return;}
    if(!resolute_menu_done){
        uint32_t removed=0;int result=royal_filter_native_menu(api,mod,guns[0].item,guns[0].base,(1u<<1)|(1u<<2)|(1u<<3)|(1u<<4),&removed);
        if(result){resolute_menu_done=1;api->log(mod,"Royal Resolute menu: optics/underbarrels/paint/muzzles verified; %u unsupported reward/upgrade rows removed",removed);}
        else if(!resolute_menu_wait_logged){resolute_menu_wait_logged=1;api->log(mod,"Royal Resolute menu: waits for validated private mastery and attachment definitions");}
    }
    for(unsigned i=0;i<2;i++)if(!scope_menu_done[i]){
        const FactoryScopeDef* f=&factory_scopes[i];uint32_t donor=0;
        for(unsigned j=0;j<GUN_COUNT;j++)if(guns[j].item==f->weapon)donor=guns[j].base;
        int result=royal_factory_scope_menu(api,mod,i,f->weapon,donor,factory_scope_ids[i],f->base);
        if(result){scope_menu_done[i]=1;api->log(mod,"Royal factory optic menu: %08x on %08x %s",factory_scope_ids[i],f->weapon,result==1?"linked factory optic through private menu":"reward already present");}
        else if(!scope_menu_wait_logged[i]){scope_menu_wait_logged[i]=1;api->log(mod,"Royal factory optic menu: %08x waits for a valid private package and original 2x reward",f->weapon);}
    }
    for(unsigned i=0;i<2;i++)if(!scope_model_done[i]){
        const FactoryScopeDef* f=&factory_scopes[i];int result=royal_factory_scope_model(api,mod,factory_scope_ids[i],f->base,f->unit);
        if(result){scope_model_done[i]=1;api->log(mod,"Royal factory optic model: %08x -> %016llx %s",factory_scope_ids[i],(unsigned long long)f->unit,result==1?"corrected private SDK effect":"already correct");}
        else if(!scope_model_wait_logged[i]){scope_model_wait_logged[i]=1;api->log(mod,"Royal factory optic model: %08x waits for a valid private effect",factory_scope_ids[i]);}
    }
    if(scope_menu_done[0]&&scope_menu_done[1]&&scope_model_done[0]&&scope_model_done[1]&&resolute_menu_done&&!royal_attachment_editor_ready())return;
    if(!royal_resolute_list_ready(api,mod))return;
    if(!paint_reported){
        uint64_t targets[]={guns[2].item?api->weapon_entity(guns[2].item):0,launcher_entity};
        for(unsigned i=0;i<2;i++){
            unsigned char bytes[1888];int state=rc_read_material_swap(api,targets[i],bytes);
            api->log(mod,"Royal paint binding: %016llx MaterialSwap state=%d",(unsigned long long)targets[i],state);
            if(state==1)for(unsigned at=0;at<sizeof bytes;at+=32){
                char hex[65];unsigned n=(unsigned)sizeof bytes-at;if(n>32)n=32;
                static const char digits[]="0123456789abcdef";
                for(unsigned j=0;j<n;j++){hex[2*j]=digits[bytes[at+j]>>4];hex[2*j+1]=digits[bytes[at+j]&15];}hex[2*n]=0;
                api->log(mod,"Royal paint record: %016llx +%04x %s",(unsigned long long)targets[i],at,hex);
            }
        }
        paint_reported=1;
    }
    /* Preserve the SDK's native defaults, slot lists and mastery links on
     * armoury rifles. Only the hidden launcher child has no independent menu. */
    if(!menus_reported){
        unsigned reported=0;
        for(unsigned i=0;i<GUN_COUNT;i++){
            uint32_t size=0,menu[30],mastery=0;uint64_t entity=api->weapon_entity(guns[i].item);
            uintptr_t row=api->component_record("WeaponCustomizationComponentData",entity,&size);
            if(!row||size!=4872||api->read(row,menu,sizeof menu)||api->read(row+0x12fc,&mastery,4))continue;
            unsigned mask=0,defaults=0;
            for(unsigned j=20;j<30;j++)if(menu[j]>=1&&menu[j]<=9)mask|=1u<<menu[j];
            for(unsigned j=0;j<20;j+=2)defaults+=menu[j]!=0&&menu[j+1]!=0;
            api->log(mod,"Royal native menu: %s slot mask=%03x, %u default items, mastery=%08x; authored factory-part policy, SDK mastery retained",guns[i].designation,mask,defaults,mastery);
            reported++;
        }
        menus_reported=reported==GUN_COUNT;
    }
    int child_menu_safe=clear_mastery(launcher_entity);
    if(!royal_assets_ready(api,mod)||!child_menu_safe||!resolute_menu_done||!scope_menu_done[0]||!scope_menu_done[1]||!scope_model_done[0]||!scope_model_done[1]){startup_wait(mod,1);return;}
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!matches(damage_ids[i],damages[i].sets,damages[i].count)){startup_wait(mod,100+(int)i);return;}
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!matches(blast_ids[i],blasts[i].sets,blasts[i].count)){startup_wait(mod,200+(int)i);return;}
    for(unsigned i=0;i<PROJECTILE_COUNT;i++)if(!matches(projectile_ids[i],projectiles[i].sets,projectiles[i].count)){startup_wait(mod,300+(int)i);return;}
    if(!rc_restore_private_projectile(api,launcher_entity,launcher_profile.base_entity,(uint32_t)launcher_ProjectileWeapon[0].value.number)){startup_wait(mod,400);return;}
    if(!feeds(&launcher_profile,launcher_entity)){startup_wait(mod,401);return;}
    for(size_t i=0;i<launcher_profile.group_count;i++)if(!matches(launcher_entity,launcher_profile.groups[i].sets,launcher_profile.groups[i].count)){startup_wait(mod,500+(int)i);return;}
    unsigned count=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* gun=&guns[i];
        if(!done[i]){
            uint64_t entity=api->weapon_entity(gun->item);unsigned stage=1;
            if(entity&&rc_remap_model_records(api,entity,gun->remaps,gun->remap_count)){stage=2;
                if(feeds(gun,entity)){stage=3;
                    if(rc_set_loadout_category(api,entity,gun->item,gun->category)&&rc_set_penetration_trait(api,entity,gun->item,gun->trait)){stage=4;
                        int valid=1;for(size_t j=0;j<gun->group_count;j++)valid&=matches(entity,gun->groups[j].sets,gun->groups[j].count);
                        if(valid){done[i]=1;api->log(mod,"Royal: %s %s fixed setup and captured stats verified",gun->designation,gun->name);}
                    }
                }
            }
            if(!done[i]&&last_stage[i]!=stage){last_stage[i]=(unsigned char)stage;api->log(mod,"Royal: %s waits at stage%u (model/mastery, feed, trait, fields), model record=%s",gun->designation,stage,rc_model_binding_failure());}
        }
        count+=done[i]!=0;
    }
    if(count==GUN_COUNT){pending=0;api->log(mod,"Royal: all3 guns, integrated launcher and model residency verified; native donor customization retained; startup polling stopped");}
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
    if(!hf||hf->version<20||hf->size<sizeof(HfApi)||!hf->build_id||strcmp(hf->build_id(),"25480438")||
       !hf->add_weapon||!hf->add_entity||!hf->add_attachment||!hf->add_damage||!hf->add_projectile||!hf->add_explosion||!hf->set_field||
       !hf->weapon_entity||!hf->resource_hash||!hf->component_record||!hf->damage_row||!hf->projectile_row||
       !hf->explosion_row||!hf->read||!hf->write||!hf->module_base||!hf->on||!hf->on_game_thread||!hf->log||!hf->load_package||!hf->function)return 1;
    api=hf;
    if(!rearmed_menu_safety_init(hf,mod))return 1;
    if(api->mods)for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;
        if(info.id&&(!strcmp(info.id,"arsenal.trio")||!strcmp(info.id,"trio.rearmed-clean")||!strcmp(info.id,"trio.kinetic-model-trials"))){api->log(mod,"Royal: disable original Rearmed, Kinetic and older clean-beta packs");return 1;}
    }
    for(unsigned i=0;i<DAMAGE_COUNT;i++){
        HfDamage d={0};d.size=sizeof d;d.base=damages[i].base;d.name=damages[i].name;d.scale=1;
        damage_ids[i]=api->add_damage(mod,&d);if(!damage_ids[i])return 1;
    }
    for(unsigned i=0;i<BLAST_COUNT;i++){
        HfExplosion e={0};e.size=sizeof e;e.base=blasts[i].base;e.name=blasts[i].name;e.damage=damage_ids[blasts[i].damage];
        blast_ids[i]=api->add_explosion(mod,&e);if(!blast_ids[i])return 1;
    }
    for(unsigned i=0;i<PROJECTILE_COUNT;i++){
        const ProjectileDef* d=&projectiles[i];HfProjectile p={0};p.size=sizeof p;p.base=d->base;p.name=d->name;
        p.damage=damage_ids[d->damage];p.impact_explosion=d->impact>=0?blast_ids[d->impact]:0;p.expiry_explosion=d->expiry>=0?blast_ids[d->expiry]:0;
        projectile_ids[i]=api->add_projectile(mod,&p);if(!projectile_ids[i])return 1;
    }
    HfEntity child={0};child.size=sizeof child;child.base=launcher_profile.base_entity;
    child.name=launcher_profile.unit;child.unit=child.name;child.own_all=1;
    if(api->add_entity(mod,&child)!=launcher_entity)return 1;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* g=&guns[i];
        if((uint32_t)(api->resource_hash(g->unit)>>32)!=g->item)return 1;
        HfWeapon w={0};w.size=sizeof w;w.base=g->base;w.unit=g->unit;w.designation=g->designation;w.name=g->name;
        w.description=g->description;w.sound_from=g->sound;w.projectile=projectile_ids[g->projectile];w.own_all=1;
        if(api->add_weapon(mod,&w)!=g->item)return 1;
        uint64_t entity=api->weapon_entity(g->item);if(entity!=api->resource_hash(g->unit))return 1;
        royal_traits_own(entity,g->item);
    }
    for(unsigned i=0;i<2;i++){
        const FactoryScopeDef* f=&factory_scopes[i];HfAttachment a={0};a.size=sizeof a;
        a.base=f->base;a.name=f->name;a.unit=f->unit;a.name_text="Legacy 2x Scope";
        a.description="The original two-power service optic fitted to the Liberator Legacy.";
        a.weapons=&f->weapon;a.weapon_count=1;
        factory_scope_ids[i]=api->add_attachment(mod,&a);if(!factory_scope_ids[i])return 1;
    }
    bind_ids();
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!queue(mod,damage_ids[i],damages[i].sets,damages[i].count))return 1;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!queue(mod,blast_ids[i],blasts[i].sets,blasts[i].count))return 1;
    for(unsigned i=0;i<PROJECTILE_COUNT;i++)if(!queue(mod,projectile_ids[i],projectiles[i].sets,projectiles[i].count))return 1;
    for(size_t i=0;i<launcher_profile.group_count;i++)if(!queue(mod,launcher_entity,launcher_profile.groups[i].sets,launcher_profile.groups[i].count))return 1;
    for(unsigned i=0;i<GUN_COUNT;i++){
        uint64_t entity=api->weapon_entity(guns[i].item);
        for(size_t j=0;j<guns[i].group_count;j++)if(!queue(mod,entity,guns[i].groups[j].sets,guns[i].groups[j].count))return 1;
    }
    if(royal_attachment_editor_init(hf,mod)||royal_support_init(hf,mod)||royal_magazines_init(hf,mod)||init_brushcutter(hf,mod)||royal_traits_editor_init(hf,mod)||rearmed_editor_init(hf,mod)||api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,startup,NULL))return 1;
    if(!rearmed_tick_start(api,mod))return 1;
    api->log(mod,"Royal manufacturer test: 4 weapons and 2 stratagems, captured private gameplay, factory customization and HUD/editor icons; optional attachment pack separate; one shared editor-file bridge");
    return 0;
}
