#pragma once
#include <stdlib.h>
#include <string.h>
#include "hellforge_mod.h"
typedef struct RcAttachmentRemap {uint32_t from,to;} RcAttachmentRemap;
static uint32_t rc_attachment_mix(uint32_t a,uint32_t weapon){uint32_t k=a*0x5bd1e995u;k^=k>>24;return k*0x5bd1e995u^weapon*0x5bd1e995u;}
/* Rebind item ids inside already owned arrays. Do not replace levels, reward
 * or upgrade pointers: engine teardown must see its original allocations. */
static int rc_rebind_mastery_items(const HfApi* api,HfMod* mod,uint32_t weapon,uint32_t donor,const RcAttachmentRemap* map,size_t map_count){
    if(!map_count)return 1;if(map_count>128||!map||!api->function)return 0;
    HfFn_MasteryPackageOf get=(HfFn_MasteryPackageOf)api->function(mod,"MasteryPackageOf");if(!get)return 0;
    uintptr_t root=(uintptr_t)get(weapon),native=(uintptr_t)get(donor),levels=0,native_levels=0;uint64_t count=0,native_count=0;
    if(!root||!native||root==native||api->read(root+96,&levels,8)||api->read(root+104,&count,8)||!levels||!count||count>64||
       api->read(native+96,&native_levels,8)||api->read(native+104,&native_count,8)||native_count>64||(native_count&&!native_levels)||levels==native_levels)return 0;
    unsigned char head[64*0x848],source[64*0x848];size_t bytes=(size_t)count*0x848;
    if(api->read(levels,head,bytes)||(native_count&&api->read(native_levels,source,(size_t)native_count*0x848)))return 0;
    size_t possible=0;
    for(uint64_t l=0;l<count;l++)for(unsigned k=0;k<2;k++){uint64_t n=0;memcpy(&n,head+l*0x848+(k?0x840:0x830),8);if(n>128)return 0;possible+=(size_t)n;}
    typedef struct Patch {uintptr_t at;uint32_t before,after;} Patch;
    Patch* patches=possible?(Patch*)malloc(possible*sizeof *patches):NULL;if(possible&&!patches)return 0;
    size_t used=0;int valid=1;
    for(uint64_t l=0;l<count&&valid;l++)for(unsigned k=0;k<2&&valid;k++){
        size_t off=k?0x838:0x828,stride=k?48:12,id_off=k?0:4;uintptr_t rows=0;uint64_t n=0;
        memcpy(&rows,head+l*0x848+off,8);memcpy(&n,head+l*0x848+off+8,8);if(!n)continue;
        uintptr_t end=rows+(size_t)n*stride;if(!rows||end<rows||(rows<levels+bytes&&end>levels)){valid=0;break;}
        for(uint64_t dl=0;dl<native_count&&valid;dl++)for(unsigned dk=0;dk<2;dk++){
            uintptr_t p=0;uint64_t dn=0;memcpy(&p,source+dl*0x848+(dk?0x838:0x828),8);memcpy(&dn,source+dl*0x848+(dk?0x840:0x830),8);
            if(dn>128||(dn&&!p)||(p&&(rows==p||(rows<p+(size_t)dn*(dk?48:12)&&end>p)))){valid=0;break;}
        }
        for(uint64_t j=0;j<n&&valid;j++){
            uint32_t id=0;uintptr_t at=rows+j*stride+id_off;if(api->read(at,&id,4)){valid=0;break;}
            for(size_t m=0;m<map_count;m++)if(id==rc_attachment_mix(map[m].from,weapon)){
                uint32_t target=rc_attachment_mix(map[m].to,weapon);if(id!=target)patches[used++]=(Patch){at,id,target};break;
            }
        }
    }
    uint32_t size=0;uintptr_t record=api->component_record("WeaponCustomizationComponentData",api->weapon_entity(weapon),&size);
    uint32_t donor_size=0;uintptr_t donor_record=api->component_record("WeaponCustomizationComponentData",api->weapon_entity(donor),&donor_size);
    unsigned char defaults[80],before[80],check[80];
    if(!valid||!record||record==donor_record||size!=4872||api->read(record,before,80)){free(patches);return 0;}
    memcpy(defaults,before,80);
    for(unsigned j=0;j<10;j++){uint32_t id=0;memcpy(&id,defaults+j*8+4,4);for(size_t m=0;m<map_count;m++)if(id==map[m].from){memcpy(defaults+j*8+4,&map[m].to,4);break;}}
    uintptr_t current=0;if(api->read(root+96,&current,8)||current!=levels){free(patches);return 0;}
    size_t touched=0;
    for(size_t i=0;i<used;i++){
        uint32_t value=0;touched=i+1;
        if(api->write(patches[i].at,&patches[i].after,4)||api->read(patches[i].at,&value,4)||value!=patches[i].after){valid=0;break;}
    }
    int changed_defaults=memcmp(defaults,before,80)!=0;
    if(valid&&changed_defaults&&(api->write(record,defaults,80)||api->read(record,check,80)||memcmp(check,defaults,80)))valid=0;
    if(!valid){for(size_t i=0;i<touched;i++)api->write(patches[i].at,&patches[i].before,4);if(changed_defaults)api->write(record,before,80);}
    free(patches);return valid;
}
