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

/* Read-only donor lookup for tables omitted from SDK20's public record index. */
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
    api->read(own+128,&before,4)||before<1||before>10)return 0;
 if(before==category)return 1;
 if(api->write(own+128,&category,4)||api->read(own+128,&check,4)||check!=category){api->write(own+128,&before,4);return 0;}
 return 1;
}
/* 0.3.2.04: the trait writers below change Marin's base of a weapon's trait slots;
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
static int trait_remove(const HfApi* api,uint64_t entity,uint32_t item,uint32_t trait){
 uintptr_t row;uint32_t live[8],base[8];
 if(!trait_row_begin(api,entity,item,&row,live,base))return 0;
 for(unsigned i=3;i<8;i++)if(base[i]==trait)base[i]=0;
 return trait_row_commit(api,entity,row,live,base);
}
int rc_remove_weapon_trait(const HfApi* api,uint64_t entity,uint32_t item,uint32_t trait){
 rc_traits_lock();int ok=trait_remove(api,entity,item,trait);rc_traits_unlock();return ok;
}
/* SDK20 does not name the round-loader's event/behavior fields in the prefix
 * and tail. The old working Castigator copied the full De-Escalator feed.
 * Restore that behavior while retaining all32 bytes of private ammo settings. */
int rc_restore_round_feed_behavior(const HfApi* api,uint64_t entity,uint64_t donor){
 uintptr_t own=private_table_record(api,entity,117,50,26,sizeof(HfWeaponRounds));uint32_t n=0;
 uintptr_t source=api->component_record("WeaponRoundsComponentData",donor,&n);
 if(!source||n!=sizeof(HfWeaponRounds))source=native_record(api,donor,117,50,26,sizeof(HfWeaponRounds));
 HfWeaponRounds before,expected,check;
 if(!own||!source||own==source||api->read(own,&before,sizeof before)||api->read(source,&expected,sizeof expected)||
    expected.feed_capacity_1!=6.0f||expected.feed_capacity_2!=0.0f||!expected.primary_projectile)return 0;
 memcpy((unsigned char*)&expected+64,(unsigned char*)&before+64,32);
 if(!memcmp(&before,&expected,sizeof before))return 1;
 if(api->write(own,&expected,sizeof expected)||api->read(own,&check,sizeof check)||memcmp(&expected,&check,sizeof check)){api->write(own,&before,sizeof before);return 0;}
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
    if(!entity||!count||count>33)return 0;
    uintptr_t row=api->component_record(component,entity,&size);
    /* component_record refuses shared entity records in SDK20. */
    if(!row||size!=expected||size>sizeof before||api->read(row,before,size))return 0;
    memcpy(after,before,size);
    for(size_t i=0;i<count;i++){
        uint32_t offset=patches[i].offset,current=0;
        int allowed=rounds?(offset==offsetof(HfWeaponRounds,primary_projectile)||offset==offsetof(HfWeaponRounds,alternate_projectile)):
            ((offset>=offsetof(HfWeaponMagazine,pattern)&&offset<offsetof(HfWeaponMagazine,pattern)+sizeof(((HfWeaponMagazine*)0)->pattern)&&!(offset%4))||offset==offsetof(HfWeaponMagazine,first_projectile));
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

int rc_set_hud_sprite(const HfApi* api,uint64_t entity,uint64_t sprite){
    uint32_t size=0;uintptr_t row=api->component_record("EncyclopediaComponentData",entity,&size);
    if(!row||size!=56){int status=-1;row=private_table_record_status(api,entity,76,1330,665,56,&status);}
    if(!row||!sprite)return 0;
    uint64_t old=0,check=0;if(api->read(row+48,&old,8))return 0;
    if(old==sprite)return 1;
    if(api->write(row+48,&sprite,8)||api->read(row+48,&check,8)||check!=sprite){api->write(row+48,&old,8);return 0;}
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
int rc_add_weapon_trait(const HfApi* api,uint64_t entity,uint32_t item,uint32_t trait){
 rc_traits_lock();int ok=trait_add(api,entity,item,trait);rc_traits_unlock();return ok;
}

/* A registered launcher's deferred native feed can survive SDK enum validation.
 * Correct only its private projectile reference, after checking both identities. */
int rc_restore_private_projectile(const HfApi* api,uint64_t entity,uint64_t donor,uint32_t wanted){
 uint32_t size=0,native_size=0,current=0,native=0,type=0,check=0;
 uintptr_t row=api->component_record("ProjectileWeaponComponentData",entity,&size),source=api->component_record("ProjectileWeaponComponentData",donor,&native_size),projectile=api->projectile_row(wanted);
 if(!row||!source||row==source||size!=sizeof(HfProjectileWeapon)||native_size!=size||!wanted||!projectile||api->read(projectile,&type,4)||type!=wanted||api->read(row,&current,4)||api->read(source,&native,4))return 0;
 if(current==wanted)return 1;if(current&&current!=native)return 0;
 if(api->write(row,&wanted,4)||api->read(row,&check,4)||check!=wanted){api->write(row,&current,4);return 0;}return 1;
}
