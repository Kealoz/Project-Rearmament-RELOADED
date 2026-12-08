#include "traits_editor.h"
#include "hellforge_mod.h"
#include "tick_dispatch.h"
#include "native_compat.h"
#include "hellforge_components.h"
#include <windows.h>

static const HfApi* host;
static uint64_t stock_packages;
static uint64_t brushcutter_entity;
static uint32_t brushcutter_damage,brushcutter_item;
static int damage_configured;

#include "checked_records.h"
static int equipment_configured;
static int stamina_configured;
static void configure_damage(void) {
    if(damage_configured||!brushcutter_damage)return;
    const uintptr_t at=host->damage_row(brushcutter_damage);HfDamageInfo row;
    if(!at||host->read(at,&row,sizeof row)||row.id!=brushcutter_damage)return;
    row.standard_damage=100;row.durable_damage=86;
    for(unsigned i=0;i<3;++i)row.armor_penetration[i]=4;
    row.armor_penetration[3]=0;row.stagger=40;row.push_force=35;
    if(!host->write(at,&row,sizeof row))damage_configured=1;
}
static void melee_damage_ready(HfMod* mod,HfEvent event,void* user) {
    (void)mod;(void)event;(void)user;damage_configured=0;configure_damage();
}
static void configure_stamina(HfMod* mod) {
    configure_damage();
    if(!damage_configured)return;
    if(stamina_configured)return;
    if(!rc_set_penetration_trait(host,brushcutter_entity,brushcutter_item,658390125u))return;
    const uintptr_t own=checked_table_record(host,"MeleeWeaponComponentData",268,22,11,sizeof(HfMeleeWeapon),brushcutter_entity,1);
    const uintptr_t saber=host->component_record("MeleeWeaponComponentData",HF_ENTITY_CQC2,NULL);
    float before=0,check=0;uint32_t previous_damage=0,check_damage=0;const float cost=.04f;
    if(!own||own==saber||host->read(own+8,&before,4)||before<0||before>1)return;
    /* player_weapon_authoring's Saber damage.type is the u32 at +12. */
    if(host->read(own+12,&previous_damage,4)||(previous_damage!=HF_DAMAGE_CQC2_SABER_MELEE&&previous_damage!=brushcutter_damage))return;
    if(host->write(own+8,&cost,4)||host->write(own+12,&brushcutter_damage,4)||
       host->read(own+8,&check,4)||check!=cost||host->read(own+12,&check_damage,4)||check_damage!=brushcutter_damage)return;
    stamina_configured=1;
    host->log(mod,"Foreclosure combat verified: private damage %u, 100/86 damage, AP4, stamina 4 percent",brushcutter_damage);
}
static void configure_equipment(HfMod* mod) {
    configure_stamina(mod);
    if(equipment_configured)return;
    const uintptr_t target=checked_table_record(host,"EquipmentComponentData",233,688,345,sizeof(HfEquipment),brushcutter_entity,1);
    const uintptr_t saber=checked_table_record(host,"EquipmentComponentData",233,688,345,sizeof(HfEquipment),HF_ENTITY_CQC2,0);
    const uintptr_t defoliator=checked_table_record(host,"EquipmentComponentData",233,688,345,sizeof(HfEquipment),HF_ENTITY_CQC9_DEFOLIATION_TOOL,0);
    HfEquipment own,base,sound,check;
    if(!target||!saber||!defoliator||host->read(target,&own,sizeof own)||host->read(saber,&base,sizeof base)||host->read(defoliator,&sound,sizeof sound))return;
    if(own.equipment_type!=base.equipment_type || own.wield_node!=base.wield_node ||
       (own.holster_unit!=base.holster_unit && own.holster_unit!=0))return;
    own.holster_unit=0;own.wwise_index=base.wwise_index;
    if(host->write(target,&own,sizeof own)||host->read(target,&check,sizeof check)||check.holster_unit || check.wwise_index!=base.wwise_index)return;
    equipment_configured=1;
    host->log(mod,"Foreclosure equipment verified: private row %p, sheath disabled, native melee switch %u",(void*)target,check.wwise_index);
}
static void equipment_ready(HfMod* mod,HfEvent event,void* user){
    (void)event;(void)user;equipment_configured=0;stamina_configured=0;configure_equipment(mod);
}

/* Post a finite stock chainsaw event through the supported ability wrapper.
 * The actual melee ability always runs unchanged. Sound is queued to the game
 * thread, rather than recursively starting abilities from inside their hook. */
static HfFn_StartAbility next_ability;
static HfMod* sound_owner;
static uint32_t sound_ability;
static SRWLOCK sound_lock=SRWLOCK_INIT;
static uint32_t held_avatar,held_entity,pending_sound;
static int brushcutter_held;
static ULONGLONG last_sound;
static void held_changed(HfMod* mod,const HfWeaponEvent* event,void* user) {
    (void)mod;(void)user;
    AcquireSRWLockExclusive(&sound_lock);
    held_avatar=event->avatar;held_entity=event->entity;
    brushcutter_held=event->resource==brushcutter_entity;
    pending_sound=0;
    ReleaseSRWLockExclusive(&sound_lock);
}
static uint64_t attack_ability(void* abilities,uint32_t entity,uint32_t ability,uint32_t mode,float speed,uint64_t s6,uint64_t s7) {
    const uint64_t result=next_ability(abilities,entity,ability,mode,speed,s6,s7);
    if(ability>=1 && ability<=6) {
        AcquireSRWLockExclusive(&sound_lock);
        if(brushcutter_held && (entity==held_avatar || entity==held_entity))pending_sound=entity;
        ReleaseSRWLockExclusive(&sound_lock);
    }
    return result;
}
static void play_attack_sound(void) {
    uint32_t entity;
    AcquireSRWLockExclusive(&sound_lock);
    entity=pending_sound;pending_sound=0;
    ReleaseSRWLockExclusive(&sound_lock);
    if(!entity || !sound_ability)return;
    const ULONGLONG now=GetTickCount64();
    if(last_sound && now-last_sound<150)return;
    HfFn_StartAbility start=hf_fn_StartAbility(sound_owner);
    HfAbilityManager* manager=hf_global_AbilityManager(sound_owner);
    if(!start || !manager)return;
    last_sound=now;
    start(manager,entity,sound_ability,1,1.f,0,0);
}

static int icon_configured;
static void configure_icon(void){
    if(icon_configured)return;
    uintptr_t dst=checked_table_record(host,"EncyclopediaComponentData",76,1330,665,56,brushcutter_entity,1);
    uintptr_t src=checked_table_record(host,"EncyclopediaComponentData",76,1330,665,56,HF_ENTITY_CQC9_DEFOLIATION_TOOL,0);
    uint64_t sprite=0,before=0,check=0;
    if(!dst||!src||dst==src||host->read(src+48,&sprite,8)||!sprite||host->read(dst+48,&before,8))return;
    if(before!=sprite&&(host->write(dst+48,&sprite,8)||host->read(dst+48,&check,8)||check!=sprite)){host->write(dst+48,&before,8);return;}
    icon_configured=1;
}

static void load_stock_assets(HfMod* mod, float dt, void* user)
{
    play_attack_sound();
    (void)dt;
    (void)user;
    static float elapsed;
    elapsed+=dt;
    if(elapsed>=1.f){elapsed=0;configure_equipment(mod);configure_icon();}
    static int previous = -1;
    if(previous == HF_PACKAGE_RESIDENT) return;
    const int status = host->load_package(mod, stock_packages);
    if(status != previous)
        host->log(mod, "Defoliator: stock asset package status %d", status);
    previous = status;
}

int init_brushcutter(const HfApi* api, HfMod* mod)
{
    if(!api || api->version<17 || api->size<sizeof(HfApi)) return 1;
    host = api;
    HfDamage damage={0};damage.size=sizeof damage;damage.base=HF_DAMAGE_CQC2_SABER_MELEE;
    damage.name="trio/defoliator/one_handed/damage";damage.scale=1;
    brushcutter_damage=api->add_damage(mod,&damage);
    if(!brushcutter_damage)return 1;
    stock_packages = api->resource_hash("packages/generated/loadout/melee_chainsaw_greatsword");
    HfWeapon weapon = {0};
    weapon.size = sizeof weapon;
    weapon.base = HF_ITEM_CQC2;
    weapon.unit = "trio/defoliator/one_handed";
    weapon.designation = "CS-9";
    weapon.name = "Foreclosure";
    weapon.description = "Manufacturer: Trio Royal Armoury\nA compact powered blade issued to settle disputed ownership of fortified positions. Its reinforced teeth ensure that all outstanding resistance is collected in full.";
    weapon.own_all = 1;
    const uint32_t item = brushcutter_item = api->add_weapon(mod, &weapon);
    if(!item || !(brushcutter_entity = api->weapon_entity(item))) return 1;
    royal_traits_own(brushcutter_entity,item);
    api->log(mod,"Foreclosure registered: item %08x, entity %016llx, Saber donor %08x",item,(unsigned long long)brushcutter_entity,weapon.base);
    sound_owner=mod;
    HfAbility sound={0};sound.size=sizeof sound;sound.hold_seconds=.01f;
    sound.start_event=0xcf81f13bu;sound.package=stock_packages;
    sound_ability=api->add_ability(mod,&sound);
    if(!sound_ability || hf_on_weapon(mod,held_changed,NULL,0) ||
       hf_hook_StartAbility(mod,attack_ability,&next_ability,0))return 1;
    api->log(mod,"Foreclosure finite chainsaw event cf81f13b registered as sound ability %u",sound_ability);
    if(api->on(mod,HF_EVENT_PROJECTILES_READY,melee_damage_ready,NULL)||api->on(mod,HF_EVENT_ENTITIES_READY,equipment_ready,NULL)) return 1;
    return rearmed_tick_add(api,mod, load_stock_assets, 0) ? 0 : 1;
}
