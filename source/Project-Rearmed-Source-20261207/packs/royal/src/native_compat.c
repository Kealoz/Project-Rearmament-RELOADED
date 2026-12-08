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
/* A table's slot count from its own header (index, vanilla slots, bytes after
 * the index); 0 when the header is not that table's. */
static uint32_t table_slots(const HfApi* api,uintptr_t table,uint32_t index,uint32_t slots,uint32_t tail){
    unsigned char header[32];uint32_t component=0,extent=0;
    if(table<32||api->read(table-32,header,32))return 0;
    memcpy(&component,header,4);memcpy(&extent,header+20,4);
    if(component!=index||memcmp(header+8,"LDLD",4))return 0;
    return rc_grown_slots(extent,slots,tail);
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
int rc_copy_equipment_pose(const HfApi* api,uint64_t entity,uint64_t source)
{
    /* SDK20's session plan can omit Equipment. Read the reviewed LDLD table
     * directly, requiring the destination to be a unique added record. */
    uintptr_t dst=private_table_record(api,entity,233,688,345,232);
    if(!dst)return 0;
    size_t image=0;uintptr_t game=api->module_base("game.dll",&image),world=0,table=0;
    unsigned char map[2048*16];uint32_t row=0,hits=0,slots=0;
    if(!game||api->read(game+0x346bf98u,&world,8)||!world||
       api->read(world+0xf12478u+8u*233,&table,8)||!(slots=table_slots(api,table,233,688,345u*232u))||api->read(table,map,(size_t)slots*16))return 0;
    for(unsigned i=0;i<slots;i++){uint64_t key=0;uint32_t candidate=0;memcpy(&key,map+16*i,8);memcpy(&candidate,map+16*i+8,4);if(key==source){hits++;row=candidate;}}
    if(hits!=1||row>=345)return 0;
    uintptr_t src=table+(uintptr_t)slots*16+(uintptr_t)row*232;if(src==dst)return 0;
    unsigned char before[232],after[232],native[232],check[232];
    if(api->read(src,native,sizeof native)||api->read(dst,before,sizeof before))return 0;
    memcpy(after,before,sizeof after);
    const HfField fields[]={HF_FIELD(Equipment,wield_node),HF_FIELD_AT(Equipment,wield_rotation,0),HF_FIELD_AT(Equipment,wield_rotation,1),HF_FIELD_AT(Equipment,wield_rotation,2),HF_FIELD_AT(Equipment,wield_position,0),HF_FIELD_AT(Equipment,wield_position,1),HF_FIELD_AT(Equipment,wield_position,2),HF_FIELD(Equipment,wield_animation),HF_FIELD(Equipment,pickup_animation),HF_FIELD(Equipment,holster_animation),HF_FIELD(Equipment,drop_animation),HF_FIELD(Equipment,ammocheck_animation),HF_FIELD(Equipment,wield_duration),HF_FIELD(Equipment,holster_duration),HF_FIELD(Equipment,wield_duration_attach),HF_FIELD(Equipment,holster_duration_attach),HF_FIELD(Equipment,attach_lerp_time),HF_FIELD(Equipment,grip_type)};
    for(size_t i=0;i<sizeof fields/sizeof *fields;i++){
        if(fields[i].offset+fields[i].size>sizeof after)return 0;
        memcpy(after+fields[i].offset,native+fields[i].offset,fields[i].size);
    }
    if(!memcmp(before,after,sizeof after))return 1;
    if(api->write(dst,after,sizeof after)||api->read(dst,check,sizeof check)||memcmp(check,after,sizeof after)){
        api->write(dst,before,sizeof before);return 0;
    }
    return 1;
}
int rc_read_material_swap(const HfApi* api,uint64_t entity,unsigned char out[1888]){
    uint32_t size=0;int status=-1;
    uintptr_t row=api->component_record("MaterialSwapComponentData",entity,&size);
    if(!row||size!=1888){row=private_table_record_status(api,entity,89,96,48,1888,&status);if(!row)return status==0?0:-1;}
    return api->read(row,out,1888)?-1:1;
}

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
int rc_set_hud_sprite(const HfApi* api,uint64_t entity,uint64_t sprite){
    uint32_t size=0;uintptr_t row=api->component_record("EncyclopediaComponentData",entity,&size);
    if(!row||size!=56){int status=-1;row=private_table_record_status(api,entity,76,1330,665,56,&status);}
    if(!row||!sprite)return 0;
    uint64_t old=0,check=0;if(api->read(row+48,&old,8))return 0;
    if(old==sprite)return 1;
    if(api->write(row+48,&sprite,8)||api->read(row+48,&check,8)||check!=sprite){api->write(row+48,&old,8);return 0;}
    return 1;
}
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


/* One read-only entity-ready snapshot. No hooks, frame polling, camera writes,
 * or edits to donor records: compare the actual native aiming carriers. */
void rc_capture_aim_setup(const HfApi* api,HfMod* mod,uint64_t target)
{
    const struct {const char* name;uint32_t index,slots,count,stride;} tables[]={
        {"Equipment",233,688,345,232},{"Wieldable",111,1010,505,32},{"WeaponData",236,730,366,1232}};
    const uint64_t ids[]={0xa8cffb316f0b5c5full,0x43a58cb89cfa197cull,target};
    size_t image=0;uintptr_t game=api->module_base("game.dll",&image),world=0;
    if(!game||image<0x346bfa0u||api->read(game+0x346bf98u,&world,8)||!world)return;
    for(unsigned t=0;t<3;t++){
        uintptr_t table=0;unsigned char header[32],map[2048*16],data[1232];uint32_t index=0,extent=0;
        if(api->read(world+0xf12478u+8u*tables[t].index,&table,8)||table<32||api->read(table-32,header,32))continue;
        memcpy(&index,header,4);memcpy(&extent,header+20,4);
        uint32_t slots=rc_grown_slots(extent,tables[t].slots,tables[t].count*tables[t].stride);
        if(index!=tables[t].index||memcmp(header+8,"LDLD",4)||!slots||api->read(table,map,slots*16))continue;
        for(unsigned e=0;e<3;e++){
            unsigned hits=0;uint32_t row=0;
            for(unsigned i=0;i<slots;i++){uint64_t key=0;memcpy(&key,map+16*i,8);if(key==ids[e]){memcpy(&row,map+16*i+8,4);hits++;}}
            if(hits!=1||row>=tables[t].count+(e==2?1024u:0u)||api->read(table+slots*16+(uintptr_t)row*tables[t].stride,data,tables[t].stride))continue;
            for(unsigned off=0;off<tables[t].stride;off+=64){
                char hex[129];unsigned n=tables[t].stride-off;if(n>64)n=64;
                const char digits[]="0123456789abcdef";
                for(unsigned j=0;j<n;j++){hex[2*j]=digits[data[off+j]>>4];hex[2*j+1]=digits[data[off+j]&15];}hex[2*n]=0;
                api->log(mod,"Royal aim capture: %016llx %s +%u %s",(unsigned long long)ids[e],tables[t].name,off,hex);
            }
        }
    }
}

/* Build25480438: the native first-person calculation at game+0x1278F68
 * consumes WeaponData +328/+332 and stores the aspect/FOV-adjusted placement
 * at the active view's +0x90. The Maxigun's negative pair is unsuitable for
 * this shoulder optic. Confirmed in-session on2026-11-20: copy only these
 * eight bytes from AC-8 into the unique private Chaingun record.
 * These fields are not named in SDK20; no native mapping/table is widened. */
int rc_copy_autocannon_view_placement(const HfApi* api,uint64_t entity,uint64_t source)
{
    uintptr_t dst=private_table_record(api,entity,236,730,366,1232);
    if(!dst)return 0;
    size_t image=0;uintptr_t game=api->module_base("game.dll",&image),world=0,table=0;
    unsigned char map[2048*16];uint32_t row=0,hits=0,slots=0;
    if(!game||api->read(game+0x346bf98u,&world,8)||!world||
       api->read(world+0xf12478u+8u*236,&table,8)||!(slots=table_slots(api,table,236,730,366u*1232u))||api->read(table,map,(size_t)slots*16))return 0;
    for(unsigned i=0;i<slots;i++){uint64_t key=0;uint32_t candidate=0;memcpy(&key,map+16*i,8);memcpy(&candidate,map+16*i+8,4);if(key==source){hits++;row=candidate;}}
    if(hits!=1||row>=366)return 0;
    uintptr_t src=table+(uintptr_t)slots*16+(uintptr_t)row*1232;if(src==dst)return 0;
    unsigned char before[1232],native[1232],after[1232],check[1232];
    static const unsigned char expected[8]={0x71,0x3d,0x8a,0xbe,0x66,0x66,0xe6,0xbe};
    static const unsigned char reviewed[8]={0xae,0x47,0xe1,0x3d,0xae,0x47,0xe1,0x3d};
    if(api->read(src,native,sizeof native)||api->read(dst,before,sizeof before)||memcmp(native+328,reviewed,8))return 0;
    if(!memcmp(before+328,reviewed,8))return 1;
    if(memcmp(before+328,expected,8))return 0;
    memcpy(after,before,sizeof after);memcpy(after+328,native+328,8);
    if(api->write(dst+328,after+328,8)||api->read(dst,check,sizeof check)||memcmp(check,after,sizeof after)){
        api->write(dst+328,before+328,8);return 0;
    }
    return 1;
}

/* A deferred SDK reference can retain the donor projectile even after the
 * private row is published. Accept only that donor value (or the wanted one),
 * verify both distinct component identities and the projectile's own id. */
int rc_restore_private_projectile(const HfApi* api,uint64_t entity,uint64_t donor,uint32_t wanted){
 uint32_t size=0,native_size=0,current=0,native=0,type=0,check=0;
 if(!api||!api->component_record||!api->projectile_row||!api->read||!api->write||!entity||entity==donor||!wanted)return 0;
 uintptr_t row=api->component_record("ProjectileWeaponComponentData",entity,&size);
 uintptr_t source=api->component_record("ProjectileWeaponComponentData",donor,&native_size),projectile=api->projectile_row(wanted);
 if(!row||!source||row==source||size!=sizeof(HfProjectileWeapon)||native_size!=size||!projectile||
    api->read(projectile,&type,4)||type!=wanted||api->read(row,&current,4)||api->read(source,&native,4))return 0;
 if(current==wanted)return 1;if(current!=native)return 0;
 if(api->write(row,&wanted,4)||api->read(row,&check,4)||check!=wanted){api->write(row,&current,4);return 0;}return 1;
}
