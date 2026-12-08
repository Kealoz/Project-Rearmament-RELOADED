#include "factory_menu.h"
#include "nightly_compat.h"
#include "mastery_pin.h"
#include <string.h>
typedef struct ScopePacket {
    uintptr_t root,source_levels;
    uint32_t weapon;
    unsigned char root_copy[112];
    unsigned char levels[64*0x848];
    unsigned char rewards[129*12];
} ScopePacket;
static ScopePacket packets[2];
static HfFn_MasteryPackageOf next_package;
/* Only the query returns our view. The engine's manager keeps its original
 * root/arrays for destruction, as in SoA's private mastery query overlay. */
static uint8_t* scope_package(uint32_t weapon){
    uintptr_t original=(uintptr_t)next_package(weapon);
    for(unsigned i=0;i<2;i++)if(packets[i].weapon==weapon&&packets[i].root==original)return packets[i].root_copy;
    return (uint8_t*)original;
}
static int install_scope_query(const HfApi* api,HfMod* mod){
    if(next_package)return 1;
    /* The named SDK entry is call-only. Chain the reviewed complete function
     * directly, as in the other manufacturer menu overlays. read_code returns
     * original instructions even when another pack already chains this entry. */
    if(!api->function||!api->module_base||!api->read_code||!api->hook_ex)return 0;
    size_t size=0;uintptr_t game=api->module_base("game.dll",&size);
    uintptr_t target=api->function(mod,"MasteryPackageOf");
    unsigned char code[sizeof mastery_pin];
    if(!game||size<0x11f4f00u+sizeof mastery_pin||target!=game+0x11f4f00u||
       api->read_code(target,code,sizeof code)||memcmp(code,mastery_pin,sizeof code))return 0;
    return !api->hook_ex(mod,target,(void*)scope_package,(void**)&next_package,0)&&next_package;
}
static uintptr_t optic_model_field(const HfApi* api,HfFn_EntityDelta delta,
    const uint64_t table[10],uint64_t key)
{
    uint32_t setting[2];uintptr_t entry=(uintptr_t)delta(key),found=0;
    if(!entry||api->read(entry,setting,sizeof setting)||setting[0]>64||
       (uint64_t)setting[1]+setting[0]>table[5])return 0;
    for(uint32_t i=0;i<setting[0];i++){
        uint32_t component[3];
        if(api->read((uintptr_t)table[4]+12ull*(setting[1]+i),component,sizeof component)||
           component[2]>128||(uint64_t)component[1]+component[2]>table[7])return 0;
        for(uint32_t j=0;j<component[2];j++){
            uint32_t member[3];
            if(api->read((uintptr_t)table[6]+12ull*(component[1]+j),member,sizeof member)||
               (uint64_t)member[2]+member[1]>table[9])return 0;
            if(component[0]==271&&member[0]==120&&member[1]==8){
                if(found)return 0;found=(uintptr_t)table[8]+member[2];
            }
        }
    }
    return found;
}
int royal_factory_scope_model(const HfApi* api,HfMod* mod,uint32_t scope,uint32_t base,uint64_t unit){
    if(!api->function||!api->module_base||!unit)return 0;
    HfFn_AttachmentItemById item=(HfFn_AttachmentItemById)api->function(mod,"AttachmentItemById");
    HfFn_EntityDelta delta=(HfFn_EntityDelta)api->function(mod,"EntityDelta");
    if(!item||!delta)return 0;
    uintptr_t own=(uintptr_t)item(scope),native=(uintptr_t)item(base);uint64_t key=0,base_key=0;
    if(!own||!native||own==native||api->read(own+32,&key,8)||api->read(native+32,&base_key,8)||key!=unit||!base_key||key==base_key)return 0;
    size_t image_size=0;uintptr_t game=api->module_base("game.dll",&image_size),world=0,table_at=0;uint64_t table[10];
    if(!game||image_size<0x346bfa0u||api->read(game+0x346bf98u,&world,8)||!world||
       api->read(world+0xf12e98u,&table_at,8)||!table_at||api->read(table_at,table,sizeof table)||
       !table[4]||!table[6]||!table[8]||table[5]>1000000||table[7]>1000000||table[9]>64*1024*1024)return 0;
    uintptr_t target=optic_model_field(api,delta,table,key),source=optic_model_field(api,delta,table,base_key);
    uint64_t before=0,original=0,check=0;
    if(!target||!source||target==source||api->read(target,&before,8)||api->read(source,&original,8)||!original)return 0;
    if(before==unit)return 2;
    if(before!=original)return 0;
    if(api->write(target,&unit,8)||api->read(target,&check,8)||check!=unit){api->write(target,&before,8);return 0;}
    return 1;
}
static uint32_t mix(uint32_t attachment,uint32_t weapon){
    uint32_t k=attachment*0x5bd1e995u;k^=k>>24;
    return k*0x5bd1e995u^weapon*0x5bd1e995u;
}
int royal_factory_scope_menu(const HfApi* api,HfMod* mod,unsigned index,uint32_t weapon,
    uint32_t donor,uint32_t scope,uint32_t base_scope)
{
    if(index>=2||!weapon||!scope||!api->function)return 0;
    HfFn_MasteryPackageOf package=(HfFn_MasteryPackageOf)api->function(mod,"MasteryPackageOf");
    HfFn_AttachmentItemById item=(HfFn_AttachmentItemById)api->function(mod,"AttachmentItemById");
    if(!package||!item)return 0;
    uintptr_t root=(uintptr_t)(next_package?next_package(weapon):package(weapon)),native=(uintptr_t)(next_package?next_package(donor):package(donor));
    uint32_t id=0;uintptr_t definition=(uintptr_t)item(scope);
    if(!root||!native||root==native||!definition||api->read(definition+8,&id,4)||id!=scope)return 0;
    unsigned char header[112];if(api->read(root,header,sizeof header))return 0;
    uintptr_t levels=0;uint64_t count=0;
    memcpy(&levels,header+96,8);memcpy(&count,header+104,8);
    if(!levels||!count||count>64)return 0;
    ScopePacket* p=&packets[index];
    if(p->root==root&&p->source_levels==levels&&p->weapon==weapon)return 2;
    if(api->read(levels,p->levels,(size_t)count*0x848))return 0;
    uint32_t wanted=mix(scope,weapon),original=mix(base_scope,weapon);
    uint64_t found_level=0,found_row=0,found_count=0,total=0;uintptr_t found_rewards=0;int found=0;
    unsigned char fallback[12];int fallback_found=0;
    for(uint64_t level=0;level<count;level++){
        uintptr_t rewards=0;uint64_t n=0;unsigned char rows[128*12];
        memcpy(&rewards,p->levels+level*0x848+0x828,8);
        memcpy(&n,p->levels+level*0x848+0x830,8);
        if(n>128||(n&&(!rewards||api->read(rewards,rows,(size_t)n*12))))return 0;
        uint64_t upgrades=0;memcpy(&upgrades,p->levels+level*0x848+0x840,8);
        if(upgrades>128)return 0;total+=n+upgrades;
        for(uint64_t j=0;j<n;j++){
            uint32_t reward=0;memcpy(&reward,rows+j*12+4,4);
            if(reward==wanted)return 2;
            if(reward==original){found_level=level;found_row=j;found_count=n;found_rewards=rewards;found=1;}
            /* Some donors do not reward their factory 2x at all. Their
             * level-zero 4x reward is a known optic template in that case. */
            if(!level&&reward==mix(0xe8c28b34u,weapon)){memcpy(fallback,rows+j*12,12);fallback_found=1;}
        }
    }
    if(found){
        if(!found_count||api->read(found_rewards,p->rewards,(size_t)found_count*12))return 0;
        memcpy(p->rewards+found_row*12+4,&wanted,4);
    }else{
        if(!fallback_found||total>=rc_customization_limit(api,mod))return 0;
        found_level=0;memcpy(&found_rewards,p->levels+0x828,8);memcpy(&found_count,p->levels+0x830,8);
        if(found_count>=128||!found_rewards||api->read(found_rewards,p->rewards,(size_t)found_count*12))return 0;
        memcpy(p->rewards+found_count*12,fallback,12);memcpy(p->rewards+found_count*12+4,&wanted,4);
        found_count++;memcpy(p->levels+0x830,&found_count,8);
    }
    uintptr_t replacement=(uintptr_t)p->rewards;
    memcpy(p->levels+found_level*0x848+0x828,&replacement,8);
    if(!install_scope_query(api,mod))return 0;
    memcpy(p->root_copy,header,sizeof header);replacement=(uintptr_t)p->levels;
    memcpy(p->root_copy+96,&replacement,8);p->weapon=weapon;p->source_levels=levels;
    p->root=root;return 1;
}
