#ifndef KINETIC_CHECKED_RECORDS_H
#define KINETIC_CHECKED_RECORDS_H
#include <string.h>
/* The installed loader's plan omits Equipment and Encyclopedia even though
 * own_all copies them. Use their reviewed table layout only if its header,
 * extent and unique entity ownership all validate. A table HellForge grew keeps
 * its layout with a larger index (table_growth.c RebuildTable): its slot count is
 * read from the header. Refuse any other size. */
static uintptr_t checked_table_record(const HfApi* api,const char* name,uint32_t index,
                                     uint32_t slots,uint32_t native_count,uint32_t stride,
                                     uint64_t entity,int own) {
    uint32_t actual=0;
    uintptr_t direct=api->component_record(name,entity,&actual);
    if(direct && actual==stride)return direct;
    size_t image_size=0;
    uintptr_t game=api->module_base?api->module_base("game.dll",&image_size):0,state=0,table=0;
    unsigned char header[32];uint32_t component=0,extent=0;
    if(!game || image_size<0x346BFA0u || api->read(game+0x346BF98u,&state,8)||!state ||
       api->read(state+0xF12478u+8u*index,&table,8)||table<32 || api->read(table-32,header,32))return 0;
    memcpy(&component,header,4);memcpy(&extent,header+20,4);
    if(component!=index || memcmp(header+8,"LDLD",4))return 0;
    if(extent!=slots*16u+native_count*stride){
        uint32_t tail=native_count*stride;
        if(extent<tail||(extent-tail)%16u||(extent-tail)/16u<=slots||(extent-tail)/16u>2048u)return 0;
        slots=(extent-tail)/16u;
    }
    uint32_t found=0,record=0;
    for(uint32_t i=0;i<slots;++i) {
        uint64_t key=0;uint32_t row=0;
        if(api->read(table+16u*i,&key,8)||api->read(table+16u*i+8,&row,4))return 0;
        if(key==entity){record=row;++found;}
    }
    if(found!=1 || (own && (record<native_count || record>=native_count+1024u)))return 0;
    uint64_t offset=(uint64_t)slots*16u+(uint64_t)record*stride;
    /* OwnedCopy retains the native extent in its header; appended own rows
     * occupy separately committed pages beyond it. Native reads stay bounded
     * by that extent. An own row also needs a unique index and readable pages. */
    if(!own && offset+stride>extent)return 0;
    if(own)for(uint32_t i=0;i<slots;++i) {
        uint64_t key=0;uint32_t row=0;
        if(api->read(table+16u*i,&key,8)||api->read(table+16u*i+8,&row,4))return 0;
        if(key && key!=entity && row==record)return 0;
    }
    unsigned char probe[32];
    if(api->read(table+(uintptr_t)offset,probe,sizeof probe) ||
       api->read(table+(uintptr_t)offset+stride-sizeof probe,probe,sizeof probe))return 0;
    return table+(uintptr_t)offset;
}
#endif
