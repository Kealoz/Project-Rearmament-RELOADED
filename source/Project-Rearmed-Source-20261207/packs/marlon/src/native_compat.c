#include "native_compat.h"
#include "traits_editor.h"
#include <string.h>
#include <stddef.h>
/* HellForge grows a component table when many mods add records (run ff40a84f:
 * LoadoutEntry 386 -> 610 slots). It rebuilds only the index at the new slot count,
 * keeps every row number and the records after it unchanged, and writes the new
 * size in the header (table_growth.c RebuildTable at 806685d8). So the slot count
 * is read from the header: the vanilla count, or a larger one that fits exactly.
 * 0 (refuse) for anything else or past the 2048 slots the lookups can hold. */
static uint32_t rc_grown_slots(uint32_t extent,uint32_t slots,uint32_t tail){
    if(extent==slots*16u+tail)return slots;
    if(extent<tail||(extent-tail)%16u)return 0;
    uint32_t grown=(extent-tail)/16u;
    return grown>slots&&grown<=2048u?grown:0;
}
static uintptr_t private_table_record_status(const HfApi* api,uint64_t entity,
    uint32_t index,uint32_t slots,uint32_t native_count,uint32_t stride,int* status)
{
    if(status)*status=-1;
    size_t image_size=0;
    uintptr_t game=api->module_base("game.dll",&image_size),world=0,table=0;
    unsigned char header[32],map[32768],probe[32];
    if(!game || image_size<0x346bfa0u || slots>2048 || stride<32 ||
       api->read(game+0x346bf98u,&world,8) || !world ||
       api->read(world+0xf12478u+8u*index,&table,8) || table<32 ||
       api->read(table-32,header,sizeof header)) return 0;
    uint32_t component=0,extent=0;
    memcpy(&component,header,4);memcpy(&extent,header+20,4);
    uint32_t footer=index==29?4u+4u*native_count:0;
    slots=rc_grown_slots(extent,slots,native_count*stride+footer);
    if(component!=index || memcmp(header+8,"LDLD",4) || !slots ||
       api->read(table,map,(size_t)slots*16)) return 0;
    uint32_t matches=0,row=0;
    for(uint32_t i=0;i<slots;i++) {
        uint64_t key=0;uint32_t candidate=0;
        memcpy(&key,map+16u*i,8);memcpy(&candidate,map+16u*i+8,4);
        if(key==entity){row=candidate;matches++;}
    }
    if(!matches){if(status)*status=0;return 0;}
    if(matches!=1 || row<native_count || row>=native_count+1024u) return 0;
    for(uint32_t i=0;i<slots;i++) {
        uint64_t key=0;uint32_t candidate=0;
        memcpy(&key,map+16u*i,8);memcpy(&candidate,map+16u*i+8,4);
        if(key && key!=entity && candidate==row) return 0;
    }
    uintptr_t address=table+(uintptr_t)slots*16+(uintptr_t)row*stride;
    if(api->read(address,probe,sizeof probe) ||
       api->read(address+stride-sizeof probe,probe,sizeof probe)) return 0;
    if(status)*status=1;
    return address;
}
static uintptr_t private_table_record(const HfApi* api,uint64_t entity,
    uint32_t index,uint32_t slots,uint32_t native_count,uint32_t stride)
{return private_table_record_status(api,entity,index,slots,native_count,stride,NULL);}

static int loadout_category(const HfApi* api,uint64_t entity,uint32_t item,uint32_t category){
    if(category!=1&&category!=3)return 0;
    uintptr_t row=private_table_record(api,entity,29,386,193,32);
    uint32_t before[8],after[8],check[8];
    if(!row||api->read(row,before,sizeof before)||before[0]!=item||(before[1]!=1&&before[1]!=3))return 0;
    if(before[1]==category)return 1;
    memcpy(after,before,sizeof after);after[1]=category;
    if(api->write(row,after,sizeof after)||api->read(row,check,sizeof check)||memcmp(after,check,sizeof after)){
        api->write(row,before,sizeof before);return 0;
    }
    return 1;
}
int rc_set_loadout_category(const HfApi* api,uint64_t entity,uint32_t item,uint32_t category){
 rc_traits_lock();int ok=loadout_category(api,entity,item,category);rc_traits_unlock();return ok;
}
/* The trait writers below change the pack's base of a weapon's trait slots;
 * the player's F8 picks (traits_editor.c) stay on top of it. */
uintptr_t rc_loadout_row(const HfApi* api,uint64_t entity,uint32_t item){
 uintptr_t row=private_table_record(api,entity,29,386,193,32);uint32_t first=0;
 return row&&!api->read(row,&first,4)&&first==item?row:0;
}
static int trait_row_begin(const HfApi* api,uint64_t entity,uint32_t item,uintptr_t* row,uint32_t live[8],uint32_t base[8]){
 *row=private_table_record(api,entity,29,386,193,32);
 if(!*row||api->read(*row,live,32)||live[0]!=item)return 0;
 memcpy(base,live,32);rc_traits_base_view(entity,base);return 1;
}
static int trait_row_commit(const HfApi* api,uint64_t entity,uintptr_t row,const uint32_t live[8],const uint32_t base[8]){
 uint32_t out[8],check[8];rc_traits_overlay(entity,base,out);
 if(!memcmp(out,live,32))return 1;
 if(api->write(row,out,32)||api->read(row,check,32)||memcmp(check,out,32)){api->write(row,live,32);return 0;}
 return 1;
}
static int trait_add(const HfApi* api,uint64_t entity,uint32_t item,uint32_t trait){
 uintptr_t row;uint32_t live[8],after[8];
 if(!trait||!trait_row_begin(api,entity,item,&row,live,after))return 0;
 unsigned empty=8,present=0;
 for(unsigned i=3;i<8;i++){if(after[i]==trait)present=1;if(!after[i]&&empty==8)empty=i;}
 if(!present){if(empty==8)return 0;after[empty]=trait;}
 return trait_row_commit(api,entity,row,live,after);
}
static int trait_penetration(const HfApi* api,uint64_t entity,uint32_t item,uint32_t trait)
{
    uintptr_t row;uint32_t live[8],after[8];
    if(!trait_row_begin(api,entity,item,&row,live,after)) return 0;
    unsigned slot=8;
    for(unsigned i=3;i<8;i++) if(after[i]==300892437u ||
       after[i]==3085090887u || after[i]==658390125u) {
        if(slot==8){slot=i;after[i]=trait;}else after[i]=0;
    }
    if(slot==8) for(unsigned i=3;i<8;i++) if(!after[i]){
        slot=i;after[i]=trait;break;
    }
    if(slot==8) return 0;
    return trait_row_commit(api,entity,row,live,after);
}
int rc_set_penetration_trait(const HfApi* api,uint64_t entity,uint32_t item,
    uint32_t trait)
{
    rc_traits_lock();int ok=trait_penetration(api,entity,item,trait);rc_traits_unlock();return ok;
}

/* SDK20 rejects zero alternate rounds and some registered projectiles without
 * catalogue package mappings. Change only explicitly allowed own feed fields,
 * after their live projectile rows exist. No donor or global table writes. */
int rc_apply_private_feed(const HfApi* api,uint64_t entity,const char* component,
    const RcFeedPatch* patches,size_t count)
{
    uint32_t size=0,expected=0;int rounds=!strcmp(component,"WeaponRoundsComponentData");
    if(rounds)expected=sizeof(HfWeaponRounds);
    else if(!strcmp(component,"WeaponMagazineComponentData"))expected=sizeof(HfWeaponMagazine);
    else return 0;
    unsigned char before[sizeof(HfWeaponMagazine)+sizeof(HfWeaponRounds)],after[sizeof before],check[sizeof before];
    if(!entity||!count||count>32)return 0;
    uintptr_t row=api->component_record(component,entity,&size);
    /* component_record refuses shared entity records in SDK20. */
    if(!row||size!=expected||size>sizeof before||api->read(row,before,size))return 0;
    memcpy(after,before,size);
    for(size_t i=0;i<count;i++){
        uint32_t offset=patches[i].offset,current=0;
        int allowed=rounds?(offset==offsetof(HfWeaponRounds,primary_projectile)||offset==offsetof(HfWeaponRounds,alternate_projectile)):
            (offset>=offsetof(HfWeaponMagazine,pattern)&&offset<offsetof(HfWeaponMagazine,pattern)+sizeof(((HfWeaponMagazine*)0)->pattern)&&!(offset%4));
        if(!allowed||offset+4>size)return 0;
        for(size_t j=0;j<i;j++)if(patches[j].offset==offset)return 0;
        if(patches[i].after){
            uintptr_t projectile=api->projectile_row(patches[i].after);uint32_t type=0;
            if(!projectile||api->read(projectile,&type,4)||type!=patches[i].after)return 0;
        }else if(!rounds||offset!=offsetof(HfWeaponRounds,alternate_projectile))return 0;
        memcpy(&current,after+offset,4);
        if(current!=patches[i].before&&current!=patches[i].after)return 0;
        memcpy(after+offset,&patches[i].after,4);
    }
    if(!memcmp(before,after,size))return 1;
    if(api->write(row,after,size)||api->read(row,check,size)||memcmp(after,check,size)){
        api->write(row,before,size);return 0;
    }
    return 1;
}

static const char* failure;
const char* rc_model_binding_failure(void){return failure?failure:"none";}
int rc_remap_model_records(const HfApi* api,uint64_t entity,
    const RcModelRemap* remaps,size_t count)
{
    failure=NULL;
    if(!count)return 1; /* These weapons retain their native animation/material bindings. */
    static const struct {const char* name;uint32_t size,index,slots,native_count;} records[]={
        {"UnitComponentData",136,0,0,0},
        {"WeaponCustomizationComponentData",4872,0,0,0},
        {"WeaponReloadComponentData",80,0,0,0},
        {"WeaponMagazineComponentData",160,0,0,0},
        {"LoadoutPackageComponentData",32,0,0,0},
        {"MaterialSwapComponentData",1888,89,96,48},
        {"AnimationComponentData",112,158,1520,760}
    };
    unsigned char before[4872],after[4872],check[4872];
    for(size_t i=0;i<sizeof records/sizeof *records;i++) {
        uint32_t size=0;
        uintptr_t row=api->component_record(records[i].name,entity,&size);
        if((!row || size!=records[i].size) && records[i].index) {
            int status=-1;
            row=private_table_record_status(api,entity,records[i].index,
                records[i].slots,records[i].native_count,records[i].size,&status);
            /* own_all copies components present on the donor; an optional
             * component absent from a validated table needs no remapping.
             * An unreadable or unexpected table still refuses the operation. */
            if(!row && status==0)continue;
            size=records[i].size;
        }
        if(!row || size!=records[i].size || api->read(row,before,size)){
            failure=records[i].name;return 0;
        }
        memcpy(after,before,size);
        for(size_t at=0;at+8<=size;at+=4) {
            uint64_t value=0;memcpy(&value,after+at,8);
            for(size_t j=0;j<count;j++) if(value==remaps[j].from) {
                memcpy(after+at,&remaps[j].to,8);break;
            }
        }
        if(!memcmp(before,after,size)) continue;
        if(api->write(row,after,size) || api->read(row,check,size) ||
           memcmp(check,after,size)) {
            api->write(row,before,size);
            failure=records[i].name;
            return 0;
        }
    }
    return 1;
}


int rc_set_hud_sprite(const HfApi* api,uint64_t entity,uint64_t sprite){
    uint32_t size=0;uintptr_t row=api->component_record("EncyclopediaComponentData",entity,&size);
    if(!row||size!=56){int status=-1;row=private_table_record_status(api,entity,76,1330,665,56,&status);}
    if(!row||!sprite)return 0;
    uint64_t old=0,check=0;if(api->read(row+48,&old,8))return 0;
    if(old==sprite)return 1;
    if(api->write(row+48,&sprite,8)||api->read(row+48,&check,8)||check!=sprite){api->write(row+48,&old,8);return 0;}
    return 1;
}

static uintptr_t native_record(const HfApi* api,uint64_t entity,uint32_t index,uint32_t slots,uint32_t native_count,uint32_t stride){
 size_t image=0;uintptr_t game=api->module_base("game.dll",&image),world=0,table=0;unsigned char header[32],map[32768];
 if(!game||image<0x346bfa0u||slots>2048||api->read(game+0x346bf98u,&world,8)||!world||
    api->read(world+0xf12478u+8u*index,&table,8)||table<32||api->read(table-32,header,32))return 0;
 uint32_t tag=0,extent=0;memcpy(&tag,header,4);memcpy(&extent,header+20,4);
 if(tag!=index||memcmp(header+8,"LDLD",4)||!(slots=rc_grown_slots(extent,slots,native_count*stride))||api->read(table,map,(size_t)slots*16))return 0;
 uintptr_t found=0;
 for(unsigned i=0;i<slots;i++){
  uint64_t key=0;uint32_t row=0;memcpy(&key,map+16u*i,8);if(key!=entity)continue;memcpy(&row,map+16u*i+8,4);
  if(found||row>=native_count)return 0;found=table+(uintptr_t)slots*16+(uintptr_t)row*stride;
 }
 return found;
}

/* Equipment+128 is the armory's weapon class, not LoadoutEntry's primary/
 * secondary type. Preserve every carry/animation/holster field around it. */
int rc_set_weapon_class(const HfApi* api,uint64_t entity,uint64_t donor,uint32_t category){
 uintptr_t own=private_table_record(api,entity,233,688,345,232);
 uintptr_t source=native_record(api,donor,233,688,345,232);
 uint32_t expected=0,before=0,check=0;
 if(!own||!source||own==source||api->read(source+128,&expected,4)||expected!=category||
    api->read(own+128,&before,4))return 0;
 if(before==category)return 1;
 if(api->write(own+128,&category,4)||api->read(own+128,&check,4)||check!=category){api->write(own+128,&before,4);return 0;}
 return 1;
}

/* Copy the native machine-pistol's sidearm carry/drop policy only. Never copy
 * its firing, recoil, feed or reload records onto the custom Wardens. */
int rc_fit_warden_sidearm(const HfApi* api,uint64_t entity){
 uintptr_t own=private_table_record(api,entity,233,688,345,232);
 uintptr_t donor=native_record(api,HF_ENTITY_P19_REDEEMER,233,688,345,232);
 unsigned char before[232],after[232],source[232],check[232];uint32_t drop=1;
 if(!own||!donor||own==donor||api->read(own,before,232)||api->read(donor,source,232))return 0;
 memcpy(&drop,source+136,4);if(drop)return 0;
 memcpy(after,before,232);memcpy(after+28,source+28,28);
 const unsigned offsets[]={72,80,128,136,184,188};
 for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++)memcpy(after+offsets[i],source+offsets[i],4);
 after[198]=0;
 if(!memcmp(before,after,232))return 1;
 if(api->write(own,after,232)||api->read(own,check,232)||memcmp(after,check,232)){api->write(own,before,232);return 0;}
 return 1;
}
int rc_add_explosive_trait(const HfApi* api,uint64_t entity,uint32_t item){
 rc_traits_lock();int ok=trait_add(api,entity,item,1325312028u);rc_traits_unlock();return ok;
}

int rc_set_incendiary_trait(const HfApi* api,uint64_t entity,uint32_t item){
 rc_traits_lock();int ok=trait_add(api,entity,item,2097258772u);rc_traits_unlock();return ok;
}

int rc_clear_designation(const HfApi* api,uint64_t entity){
 int status=-1;uintptr_t row=private_table_record_status(api,entity,76,1330,665,56,&status);uint32_t before=0,zero=0,check=1;
 /* Some backpack bases have no encyclopedia row; there is no prefix to clear. */
 if(!row)return status==0;if(api->read(row+36,&before,4))return 0;if(!before)return 1;
 if(api->write(row+36,&zero,4)||api->read(row+36,&check,4)||check){api->write(row+36,&before,4);return 0;}return 1;
}


/* Pair the SWP character pose with its Reprimand reload ability/events.
 * Gun magazine curves are privately retargeted to the same native motion. */
int rc_fit_swp_reload_pose(const HfApi* api,uint64_t entity){
 uintptr_t dst=private_table_record(api,entity,233,688,345,232),src=native_record(api,HF_ENTITY_SMG32_REPRIMAND,233,688,345,232);
 uintptr_t gun_src=native_record(api,HF_ENTITY_STA11_SMG,233,688,345,232);
 unsigned char before[232],after[232],native[232],gun[232],check[232];
 if(!dst||!src||!gun_src||dst==src||dst==gun_src||api->read(dst,before,232)||api->read(src,native,232)||api->read(gun_src,gun,232))return 0;
 uint32_t grip=0;memcpy(&grip,native+192,4);if(grip!=10)return 0;
 memcpy(after,before,232);
 
 const HfField pose[]={HF_FIELD(Equipment,ammocheck_animation),HF_FIELD(Equipment,grip_type),HF_FIELD(Equipment,one_handed)};
 for(size_t i=0;i<sizeof pose/sizeof *pose;i++){
  if(pose[i].offset+pose[i].size>232)return 0;
  memcpy(after+pose[i].offset,native+pose[i].offset,pose[i].size);
 }
 /* These events drive the source gun graph, not the character reload.
  * Keep its supported StA11 draw/sheath transitions; only the character pose
  * and WeaponReload ability/events use Reprimand. */
 const HfField entry[]={HF_FIELD(Equipment,wield_animation_self),HF_FIELD(Equipment,pickup_animation_self),HF_FIELD(Equipment,holster_animation_self)};
 for(size_t i=0;i<sizeof entry/sizeof *entry;i++){
  if(entry[i].offset+entry[i].size>232)return 0;
  memcpy(after+entry[i].offset,gun+entry[i].offset,entry[i].size);
 }
 if(!memcmp(before,after,232))return 1;
 if(api->write(dst,after,232)||api->read(dst,check,232)||memcmp(check,after,232)){api->write(dst,before,232);return 0;}return 1;
}

int rc_fit_liberator_fps(const HfApi* api,uint64_t entity){
 uintptr_t dst[2]={private_table_record(api,entity,233,688,345,232),private_table_record(api,entity,236,730,366,1232)};
 uintptr_t src[2]={native_record(api,HF_ENTITY_AR23_LIBERATOR,233,688,345,232),native_record(api,HF_ENTITY_AR23_LIBERATOR,236,730,366,1232)};
 const unsigned offset[2]={192,328},length[2]={4,8};unsigned char before[2][8],native[2][8],check[8];
 for(unsigned i=0;i<2;i++)if(!dst[i]||!src[i]||dst[i]==src[i]||api->read(dst[i]+offset[i],before[i],length[i])||api->read(src[i]+offset[i],native[i],length[i]))return 0;
 uint32_t grip=0;memcpy(&grip,native[0],4);if(grip!=90)return 0;
 for(unsigned i=0;i<2;i++)if(memcmp(before[i],native[i],length[i])){
  if(api->write(dst[i]+offset[i],native[i],length[i])||api->read(dst[i]+offset[i],check,length[i])||memcmp(check,native[i],length[i])){
   for(unsigned j=0;j<=i;j++)api->write(dst[j]+offset[j],before[j],length[j]);return 0;
  }
 }
 return 1;
}
