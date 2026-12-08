#include "menu_safety.h"
#include "additions.h"
#include "tick_dispatch.h"
#include "verified_fields.h"
#include "icons.h"
#include "fixes.h"
#include "attachment_editor.h"
#include "traits_editor.h"
#include "menu_filter.h"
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
#include "generated.h"
#include "menu_policies.h"
static const HfApi* api;
static unsigned char done[GUN_COUNT],last_stage[GUN_COUNT];
extern int marin_side_addition_ready(uint32_t);
HF_MOD_EXPORT int rearmed_side_host_ready_v1(uint32_t item){if(item!=0xcc610058u&&item!=0x58cf163eu&&item!=0xe9204e8fu&&item!=0x8c743a94u&&item!=0x086b94e6u&&item!=0x2bbafa8fu&&item!=0xe6e04ccfu&&item!=0xfb14480du&&item!=0x3555d546u&&item!=0x21dc68bbu&&item!=0x384e85bbu&&item!=0xc2d8d9e2u&&item!=0xca6c090fu&&item!=0xaddf5209u)return 0;for(unsigned i=0;i<GUN_COUNT;i++)if(guns[i].item==item)return done[i]!=0;return marin_side_addition_ready(item);}

static unsigned char menu_ready[GUN_COUNT],menu_wait_logged[GUN_COUNT];static int startup_reason=-1;
static int pending;static ULONGLONG started,next_tick;

static int queue(HfMod* mod,HfRef target,const HfSet* sets,size_t count){
    for(size_t i=0;i<count;i++)if(api->set_field(mod,target,&sets[i].field,&sets[i].value))return 0;
    return 1;
}
/* 0.3.2.03: a player's own edit (F8 live edit or the Local Stats file) is applied
 * after Marin's value and is intended. get_live's base excludes exactly those
 * edits, so a field whose base is still Marin's value counts as verified.
 * Any other mismatch (another mod, a value that never applied) still fails. */
static HfMod* self;
static int same_value(const HfValue* a,const HfValue* b){
    if(a->type!=b->type)return 0;
    if(a->type==HF_TYPE_U64)return a->u64==b->u64;
    if(a->type==HF_TYPE_F32)return (float)a->number==(float)b->number;
    return a->number==b->number;
}
static uint64_t edit_logged[64];static unsigned edit_logged_count;
static int user_edit_over_ours(HfRef target,const HfSet* s){
    if(!api->get_live||!self)return 0;
    HfLiveValue live;memset(&live,0,sizeof live);
    if(!api->get_live(self,target,&s->field,&live)||!same_value(&live.base,&s->value))return 0;
    uint64_t key=(uint64_t)target^((uint64_t)s->field.offset<<48)^(uint64_t)(uintptr_t)s->field.component;
    for(unsigned i=0;i<edit_logged_count;i++)if(edit_logged[i]==key)return 1;
    if(edit_logged_count<64){edit_logged[edit_logged_count++]=key;
        api->log(self,"Marin: %016llx %s+%u keeps the player's own edit (Marin's value is its base)",(unsigned long long)target,s->field.component,(unsigned)s->field.offset);}
    return 1;
}
static int matches(HfRef target,const HfSet* sets,size_t count){
    if(rc_verify_fields(api,target,sets,count,NULL))return 1;
    for(size_t i=0;i<count;i++)
        if(!rc_verify_fields(api,target,&sets[i],1,NULL)&&!user_edit_over_ours(target,&sets[i]))return 0;
    return 1;
}

static int clear_mastery(uint64_t entity){
    uint32_t size=0,previous=0,check=1,zero=0;
    uintptr_t row=api->component_record("WeaponCustomizationComponentData",entity,&size);
    if(!row||size!=4872||api->read(row+0x12fc,&previous,4))return 0;
    uint64_t donor=0;for(unsigned i=0;i<GUN_COUNT;i++)if(entity==api->weapon_entity(guns[i].item)){donor=guns[i].base_entity;break;}
    if(!donor&&entity!=launcher_entity)return 0;
    uint32_t native_size=0;uintptr_t native=donor?api->component_record("WeaponCustomizationComponentData",donor,&native_size):0;
    if(native&&native==row)return 0;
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
        RcFeedPatch patches[33];size_t n=0;
        for(size_t i=0;i<group->count;i++){
            const HfSet* s=&group->sets[i];uint32_t offset=s->field.offset;
            int feed=rounds?(offset==offsetof(HfWeaponRounds,primary_projectile)||offset==offsetof(HfWeaponRounds,alternate_projectile)):
                ((offset>=offsetof(HfWeaponMagazine,pattern)&&offset<offsetof(HfWeaponMagazine,pattern)+128)||offset==offsetof(HfWeaponMagazine,first_projectile));
            if(!feed)continue;
            uint32_t current=0,wanted=(uint32_t)s->value.number,donor=0;memcpy(&current,before+offset,4);
            if(current==wanted)continue;
            if(native_ok)memcpy(&donor,native+offset,4);
            if(n>=33||(current&&(!native_ok||current!=donor)))return 0;
            patches[n++]=(RcFeedPatch){offset,current,wanted};
        }
        if(n&&!rc_apply_private_feed(api,entity,name,patches,n))return 0;
    }
    return 1;
}
static void ready(HfMod* mod,HfEvent event,void* user){
    (void)mod;(void)event;(void)user;memset(done,0,sizeof done);memset(last_stage,0,sizeof last_stage);marin_fixes_reset();marin_menu_views_reset();memset(menu_ready,0,sizeof menu_ready);memset(menu_wait_logged,0,sizeof menu_wait_logged);startup_reason=-1;
    pending=1;started=GetTickCount64();next_tick=0;
}
static int wait_at(HfMod* mod,int reason){if(startup_reason!=reason){startup_reason=reason;api->log(mod,"Marin startup waits at %d (10=child feed,100+child group,200+menu,300=attachment definitions)",reason);}return 0;}
static int child_ready(HfMod* mod){
 /* A cloned child can still carry its donor's feed after deferred setup.
  * Use the SDK's immediate, identity-based private live writer and verify. */
 for(size_t g=0;g<launcher_profile.group_count;g++){
  const FieldGroup* group=&launcher_profile.groups[g];
  for(size_t j=0;j<group->count;j++)if(!matches(launcher_entity,&group->sets[j],1)){
   const HfSet* set=&group->sets[j];
   if(api->set_live&&api->set_live(mod,launcher_entity,&set->field,&set->value,0)&&matches(launcher_entity,set,1))continue;
   int repaired=0;
   if(!strcmp(set->field.component,"ProjectileWeaponComponentData")&&set->field.offset==0)
    repaired=rc_restore_private_projectile(api,launcher_entity,launcher_profile.base_entity,(uint32_t)set->value.number);
   else if(!strcmp(set->field.component,"WeaponRoundsComponentData")&&(set->field.offset==64||set->field.offset==68)){
    uint32_t n=0,before=0;uintptr_t row=api->component_record(set->field.component,launcher_entity,&n);
    if(row&&n==sizeof(HfWeaponRounds)&&!api->read(row+set->field.offset,&before,4)){
     RcFeedPatch patch={set->field.offset,before,(uint32_t)set->value.number};repaired=rc_apply_private_feed(api,launcher_entity,set->field.component,&patch,1);
    }
   }
   if(!repaired||!matches(launcher_entity,set,1))return wait_at(mod,100+(int)g);
  }
 }
 return 1;
}
static void prepare_menu_fields(void){
 for(unsigned i=0;i<GUN_COUNT;i++)for(size_t g=0;g<guns[i].group_count;g++)for(size_t n=0;n<guns[i].groups[g].count;n++){
  HfSet* f=&guns[i].groups[g].sets[n];if(strcmp(f->field.component,"WeaponCustomizationComponentData"))continue;
  if(f->field.offset<80)f->value.number=menu_policies[i].defaults[f->field.offset/4];
  else if(f->field.offset<120)f->value.number=menu_policies[i].slots[(f->field.offset-80)/4];
 }
}
static void startup(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;
    ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-started>90000){pending=0;api->log(mod,"Marin: startup verification timed out; save logs before armoury testing");return;}
    /* Readiness checks are independent: an unavailable model/menu/child must
     * never prevent the other weapons receiving their own ammo and traits. */
    int assets_ok=marin_assets_ready(api,mod),fixes_ok=marin_fixes_ready(api,mod);
    int child_ok=child_ready(mod)&&clear_mastery(launcher_entity)&&feeds(&launcher_profile,launcher_entity);
    for(size_t i=0;i<launcher_profile.group_count;i++)if(!matches(launcher_entity,launcher_profile.groups[i].sets,launcher_profile.groups[i].count))child_ok=0;
    int settings_ok=1;
    for(unsigned i=0;i<DAMAGE_COUNT;i++)settings_ok&=matches(damage_ids[i],damages[i].sets,damages[i].count);
    for(unsigned i=0;i<BLAST_COUNT;i++)settings_ok&=matches(blast_ids[i],blasts[i].sets,blasts[i].count);
    for(unsigned i=0;i<PROJECTILE_COUNT;i++)settings_ok&=matches(projectile_ids[i],projectiles[i].sets,projectiles[i].count);
    unsigned count=0;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* gun=&guns[i];
        if(!done[i]){
            uint64_t entity=api->weapon_entity(gun->item);unsigned stage=1;
            if(entity){stage=2;
                if(feeds(gun,entity)){stage=3;
                    if(rc_set_penetration_trait(api,entity,gun->item,gun->trait)){stage=4;
                        int valid=1;for(size_t j=0;j<gun->group_count;j++)valid&=matches(entity,gun->groups[j].sets,gun->groups[j].count);
                        if(valid){done[i]=1;api->log(mod,"Marin: %s %s fixed setup and captured stats verified",gun->designation,gun->name);}
                    }
                }
            }
            if(!done[i]&&last_stage[i]!=stage){last_stage[i]=(unsigned char)stage;api->log(mod,"Marin: %s waits at stage%u (mastery/feed/trait/field checks)",gun->designation,stage);}
        }
        count+=done[i]!=0;
    }
    if(!marin_attachment_editor_ready()){wait_at(mod,300);return;}
    for(unsigned i=0;i<GUN_COUNT;i++)if(!menu_ready[i]){uint32_t removed=0;const MarinMenuPolicy* p=&menu_policies[i];if(!p->mask||!p->count){if(clear_mastery(api->weapon_entity(p->weapon))){menu_ready[i]=1;api->log(mod,"Marin %s: private mastery disabled; fixed native defaults retained",guns[i].designation);}continue;}menu_ready[i]=(unsigned char)marin_filter_native_menu(api,mod,p->weapon,p->donor,p->mask,p->allowed,p->count,&removed);if(!menu_ready[i]){if(!menu_wait_logged[i]){menu_wait_logged[i]=1;api->log(mod,"Marin menu %s waits for reviewed query/list views",guns[i].designation);}continue;}api->log(mod,"Marin menu %s: mask=%03x, menu view ready (diagnostic=%u)",guns[i].designation,p->mask,removed);}
    unsigned menu_count=0;for(unsigned i=0;i<GUN_COUNT;i++)menu_count+=menu_ready[i]!=0;
    if(count==GUN_COUNT&&menu_count==GUN_COUNT&&assets_ok&&fixes_ok&&child_ok&&settings_ok){pending=0;api->log(mod,"Marin: all24 guns and the private Insinuator launcher and model residency verified; customization and private attachments verified; startup polling stopped");}
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
    if(!hf||hf->version<20||hf->size<sizeof(HfApi)||!hf->build_id||strcmp(hf->build_id(),"25480438")||
       !hf->add_weapon||!hf->add_damage||!hf->add_projectile||!hf->add_explosion||!hf->set_field||
       !hf->weapon_entity||!hf->resource_hash||!hf->component_record||!hf->damage_row||!hf->projectile_row||
       !hf->explosion_row||!hf->read||!hf->write||!hf->module_base||!hf->on||!hf->on_game_thread||!hf->log||!hf->load_package||!hf->function)return 1;
    api=hf;self=mod;
    if(!rearmed_menu_safety_init(hf,mod))return 1;
    if(api->mods)for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;
        if(info.id&&(!strcmp(info.id,"arsenal.trio")||!strcmp(info.id,"trio.rearmed-clean"))){api->log(mod,"Marin: disable the original Rearmed and older clean-beta packs");return 1;}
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
    HfEntity child={0};child.size=sizeof child;child.base=launcher_profile.base_entity;child.name=launcher_profile.unit;child.unit=child.name;child.title="HE";child.own_all=1;
    if(!api->add_entity||api->add_entity(mod,&child)!=launcher_entity)return 1;
    for(unsigned i=0;i<GUN_COUNT;i++){
        const GunDef* g=&guns[i];
        if((uint32_t)(api->resource_hash(g->unit)>>32)!=g->item)return 1;
        HfWeapon w={0};w.size=sizeof w;w.base=g->base;w.unit=g->unit;w.designation=g->designation;w.name=g->name;
        w.description=g->description;w.sound_from=g->sound;w.projectile=projectile_ids[g->projectile];w.own_all=1;
        if(api->add_weapon(mod,&w)!=g->item)return 1;
        uint64_t entity=api->weapon_entity(g->item);if(entity!=api->resource_hash(g->unit))return 1;
        marin_traits_own(entity,g->item);
    }
    if(marin_additions_init(api,mod)||marin_attachment_editor_init(api,mod)||marin_traits_editor_init(api,mod))return 1;
    bind_ids();prepare_menu_fields();
    for(unsigned i=0;i<DAMAGE_COUNT;i++)if(!queue(mod,damage_ids[i],damages[i].sets,damages[i].count))return 1;
    for(unsigned i=0;i<BLAST_COUNT;i++)if(!queue(mod,blast_ids[i],blasts[i].sets,blasts[i].count))return 1;
    for(unsigned i=0;i<GUN_COUNT;i++){if(!queue(mod,projectile_ids[i],projectiles[i].sets,projectiles[i].count))return 1;uint64_t entity=api->weapon_entity(guns[i].item);for(size_t j=0;j<guns[i].group_count;j++)if(!queue(mod,entity,guns[i].groups[j].sets,guns[i].groups[j].count))return 1;}
    for(size_t i=0;i<launcher_profile.group_count;i++)if(!queue(mod,launcher_entity,launcher_profile.groups[i].sets,launcher_profile.groups[i].count))return 1;
    if(!queue(mod,projectile_ids[PROJECTILE_COUNT-1],projectiles[PROJECTILE_COUNT-1].sets,projectiles[PROJECTILE_COUNT-1].count))return 1;
    if(api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(api,mod,startup,NULL))return 1;
    if(rearmed_editor_init(api,mod)||!rearmed_tick_start(api,mod))return 1;
    api->log(mod,"Marin:24 guns, private launcher,reviewed private native attachment deltas and restored valid customization; no old runtime DLLs");
    return 0;
}


