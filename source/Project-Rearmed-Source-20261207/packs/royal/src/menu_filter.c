#include "menu_filter.h"
#include <stdlib.h>
#include <string.h>
static uint32_t mixed(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;k^=k>>24;return k*0x5bd1e995u^weapon*0x5bd1e995u;}
int royal_filter_native_menu(const HfApi* api,HfMod* mod,uint32_t weapon,uint32_t donor,uint32_t mask,uint32_t* removed){
    if(removed)*removed=0;
    if(!mask||!api->function||!api->module_base)return 0;
    HfFn_MasteryPackageOf package=(HfFn_MasteryPackageOf)api->function(mod,"MasteryPackageOf");
    if(!package)return 0;
    uintptr_t root=(uintptr_t)package(weapon),native=(uintptr_t)package(donor),levels=0;
    uint64_t count=0;
    if(!root||!native||root==native||api->read(root+96,&levels,8)||api->read(root+104,&count,8)||!levels||!count||count>64)return 0;
    size_t image_size=0;uintptr_t game=api->module_base("game.dll",&image_size);uint32_t groups=0,accepted[2048],allowed=0;
    if(!game||image_size<0x37c5b58u||api->read(game+0x348da98u,&groups,4)||!groups||groups>32)return 0;
    for(uint32_t g=0;g<groups;g++){
        uintptr_t group=0,items=0;uint32_t n=0;
        if(api->read(game+0x37c5b50u+8u*g,&group,8))return 0;
        if(!group)continue;
        if(api->read(group,&items,8)||api->read(group+8,&n,4)||n>4096||(n&&!items))return 0;
        for(uint32_t i=0;i<n;i++){
            uint32_t id=0,slot=0;uintptr_t slots=0;
            if(api->read(items+88ull*i+8,&id,4)||api->read(items+88ull*i+48,&slots,8))return 0;
            if(!id||!slots)continue;
            if(api->read(slots,&slot,4))return 0;
            if(slot>9||!(mask&(1u<<slot)))continue;
            if(allowed>=2048)return 0;accepted[allowed++]=mixed(id,weapon);
        }
    }
    if(!allowed)return 0;
    /* The game owns these arrays and frees them on shutdown. Compact the
     * private package in place; never publish CRT allocations or interior
     * pointers into an engine-owned container. Scratch storage stays local. */
    uintptr_t donor_levels=0;uint64_t donor_count=0;
    if(api->read(native+96,&donor_levels,8)||api->read(native+104,&donor_count,8)||
       !donor_levels||levels==donor_levels||!donor_count||donor_count>64)return 0;
    unsigned char source_levels[64*0x848],native_levels[64*0x848];
    size_t bytes=(size_t)count*0x848,extra=0;
    if(api->read(levels,source_levels,bytes)||api->read(donor_levels,native_levels,(size_t)donor_count*0x848))return 0;
    typedef struct Plan {uintptr_t rows,count_address;uint64_t n,kept;size_t stride,offset;} Plan;
    Plan plans[128];unsigned plan_count=0;
    for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
        size_t offset=kind?0x838:0x828,stride=kind?48:12;uintptr_t rows=0;uint64_t n=0;
        memcpy(&rows,source_levels+l*0x848+offset,8);memcpy(&n,source_levels+l*0x848+offset+8,8);
        if(n>128||(n&&!rows)||extra+(size_t)n*stride>256*1024)return 0;
        if(!n)continue;
        uintptr_t end=rows+(size_t)n*stride;if(end<rows)return 0;
        if(rows<levels+bytes&&end>levels)return 0;
        for(uint64_t dl=0;dl<donor_count;dl++)for(unsigned dk=0;dk<2;dk++){
            uintptr_t dp=0;uint64_t dn=0;size_t doff=dk?0x838:0x828,dstride=dk?48:12;
            memcpy(&dp,native_levels+dl*0x848+doff,8);memcpy(&dn,native_levels+dl*0x848+doff+8,8);
            if(dn>128||(dn&&!dp))return 0;
            if(dp&&rows<dp+(size_t)dn*dstride&&end>dp)return 0;
        }
        for(unsigned j=0;j<plan_count;j++)if(rows<plans[j].rows+(size_t)plans[j].n*plans[j].stride&&end>plans[j].rows)return 0;
        plans[plan_count++]=(Plan){rows,levels+l*0x848+offset+8,n,0,stride,extra};extra+=(size_t)n*stride;
    }
    if(!extra)return 0;
    unsigned char* scratch=(unsigned char*)malloc(extra*2);if(!scratch)return 0;
    unsigned char* desired=scratch+extra;uint32_t dropped=0,retained=0;
    for(unsigned j=0;j<plan_count;j++){
        Plan* p=&plans[j];if(api->read(p->rows,scratch+p->offset,(size_t)p->n*p->stride)){free(scratch);return 0;}
        memcpy(desired+p->offset,scratch+p->offset,(size_t)p->n*p->stride);
        for(uint64_t i=0;i<p->n;i++){
            uint32_t reward=0;memcpy(&reward,scratch+p->offset+i*p->stride+(p->stride==12?4:0),4);int valid=0;
            for(uint32_t a=0;a<allowed;a++)if(reward==accepted[a]){valid=1;break;}
            if(valid){memcpy(desired+p->offset+p->kept*p->stride,scratch+p->offset+i*p->stride,p->stride);p->kept++;}else dropped++;
        }
        retained+=(uint32_t)p->kept;
    }
    if(!retained||!dropped){free(scratch);return retained?2:0;}
    uintptr_t check_levels=0;if(api->read(root+96,&check_levels,8)||check_levels!=levels){free(scratch);return 0;}
    unsigned touched=0;int failed=0;
    for(unsigned j=0;j<plan_count;j++){
        Plan* p=&plans[j];if(p->n==p->kept)continue;touched=j+1;
        size_t size=(size_t)p->kept*p->stride;unsigned char check[128*48];uint64_t check_count=0;
        if((size&&(api->write(p->rows,desired+p->offset,size)||api->read(p->rows,check,size)||memcmp(check,desired+p->offset,size)))||
           api->write(p->count_address,&p->kept,8)||api->read(p->count_address,&check_count,8)||check_count!=p->kept){failed=1;break;}
    }
    if(failed)for(unsigned j=0;j<touched;j++){
        Plan* p=&plans[j];if(p->n==p->kept)continue;
        api->write(p->rows,scratch+p->offset,(size_t)p->n*p->stride);api->write(p->count_address,&p->n,8);
    }
    free(scratch);if(failed)return 0;
    if(removed)*removed=dropped;return 1;
}
