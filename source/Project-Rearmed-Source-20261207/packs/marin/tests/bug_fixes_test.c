#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.h"
typedef struct Table {unsigned index,slots,native,stride;unsigned char* bytes;uintptr_t address;} Table;
static Table tabs[3];static uintptr_t game=0x10000000,world=0x20000000;
static unsigned writes;static int fail_write;
static Table* table(unsigned idx){for(unsigned i=0;i<3;i++)if(tabs[i].index==idx)return &tabs[i];return NULL;}
static void init(unsigned i,unsigned idx,unsigned slots,unsigned native,unsigned stride){Table* t=&tabs[i];*t=(Table){idx,slots,native,stride,NULL,0};unsigned footer=idx==29?4+4*native:0;t->bytes=calloc(1,32+slots*16+(native+4)*stride+footer);t->address=(uintptr_t)t->bytes+32;memcpy(t->bytes,&idx,4);memcpy(t->bytes+8,"LDLD",4);unsigned extent=slots*16+native*stride+footer;memcpy(t->bytes+20,&extent,4);}
static void map(Table* t,unsigned slot,uint64_t entity,unsigned row){memcpy((void*)(t->address+slot*16),&entity,8);memcpy((void*)(t->address+slot*16+8),&row,4);}
static unsigned char* row(Table* t,unsigned r){return(void*)(t->address+t->slots*16+r*t->stride);}
static uintptr_t module(const char* n,size_t* size){assert(!strcmp(n,"game.dll"));*size=0x4000000;return game;}
static int read_memory(uintptr_t p,void* out,size_t n){if(p==game+0x346bf98u){memcpy(out,&world,8);return 0;}for(unsigned i=0;i<3;i++)if(p==world+0xf12478u+tabs[i].index*8){memcpy(out,&tabs[i].address,8);return 0;}if(!p)return 1;memcpy(out,(void*)p,n);return 0;}
static int write_memory(uintptr_t p,const void* in,size_t n){writes++;if(fail_write&&writes==(unsigned)fail_write)return 1;memcpy((void*)p,in,n);return 0;}
static uintptr_t component(const char* name,HfRef id,uint32_t* n){(void)name;(void)id;*n=0;return 0; /* Exercise the SDK-omitted native table fallback. */}
int main(void){
 init(0,233,688,345,232);init(1,29,386,193,32);init(2,117,50,26,136);HfApi hf={0};hf.read=read_memory;hf.write=write_memory;hf.module_base=module;hf.component_record=component;
 const uint64_t own=0xca6c090fdc902efdull;Table* eq=table(233);map(eq,0,own,345);map(eq,1,HF_ENTITY_SMG32_REPRIMAND,0);uint32_t old=2,smg=4;memcpy(row(eq,345)+128,&old,4);memcpy(row(eq,0)+128,&smg,4);unsigned char before[232],native[232];memcpy(before,row(eq,345),232);memcpy(native,row(eq,0),232);
 assert(rc_set_weapon_class(&hf,own,HF_ENTITY_SMG32_REPRIMAND,4));memcpy(before+128,&smg,4);assert(!memcmp(before,row(eq,345),232)&&!memcmp(native,row(eq,0),232));unsigned count=writes;assert(rc_set_weapon_class(&hf,own,HF_ENTITY_SMG32_REPRIMAND,4)&&writes==count);
 map(eq,2,0x1234,345);assert(!rc_set_weapon_class(&hf,own,HF_ENTITY_SMG32_REPRIMAND,4));map(eq,2,0,0);
 const uint64_t ballista=0xe9326b360687d264ull;
 map(eq,2,ballista,346);map(eq,3,HF_ENTITY_APW1_ANTIMATERIEL_RIFLE,1);
 uint32_t sniper=3;memcpy(row(eq,1)+128,&sniper,4);memcpy(row(eq,346)+128,&old,4);
 memcpy(before,row(eq,346),232);memcpy(native,row(eq,1),232);
 assert(!rc_set_weapon_class(&hf,ballista,HF_ENTITY_APW1_ANTIMATERIEL_RIFLE,4));
 assert(rc_set_weapon_class(&hf,ballista,HF_ENTITY_APW1_ANTIMATERIEL_RIFLE,3));
 memcpy(before+128,&sniper,4);
 assert(!memcmp(before,row(eq,346),232)&&!memcmp(native,row(eq,1),232));
 Table* load=table(29);map(load,0,own,193);uint32_t fields[8]={0xca6c090f,1,0,300892437u,0x7337dd82u,100,0,0};memcpy(row(load,193),fields,32);assert(rc_remove_weapon_trait(&hf,own,fields[0],0x7337dd82u));fields[4]=0;assert(!memcmp(fields,row(load,193),32));assert(!rc_remove_weapon_trait(&hf,own,111,0x7337dd82u));
 Table* ammo=table(117);map(ammo,0,own,26);map(ammo,1,HF_ENTITY_GL52_DEESCALATOR,0);HfWeaponRounds donor,current;memset(&donor,0xa5,sizeof donor);donor.feed_capacity_1=6;donor.feed_capacity_2=0;donor.primary_projectile=222;memset(&current,0,sizeof current);current.primary_projectile=5000;current.feed_capacity_1=6;current.spare_rounds=40;current.starting_rounds=32;current.rounds_per_reload=1;memcpy(row(ammo,0),&donor,sizeof donor);memcpy(row(ammo,26),&current,sizeof current);
 assert(rc_restore_round_feed_behavior(&hf,own,HF_ENTITY_GL52_DEESCALATOR));assert(!memcmp(row(ammo,26),&donor,64)&&!memcmp(row(ammo,26)+64,(unsigned char*)&current+64,32)&&!memcmp(row(ammo,26)+96,(unsigned char*)&donor+96,40)&&!memcmp(row(ammo,0),&donor,sizeof donor));count=writes;assert(rc_restore_round_feed_behavior(&hf,own,HF_ENTITY_GL52_DEESCALATOR)&&writes==count);
 memcpy(row(ammo,26),&current,sizeof current);fail_write=(int)writes+1;assert(!rc_restore_round_feed_behavior(&hf,own,HF_ENTITY_GL52_DEESCALATOR)&&!memcmp(row(ammo,26),&current,sizeof current));fail_write=0;
 puts("PASS: SMG class changes only private Equipment+128; native data/aliases protected; suppressed trait removed without losing AP/other traits; complete native feed behavior restored with private ammo unchanged, idempotence and rollback");
 for(unsigned i=0;i<3;i++)free(tabs[i].bytes);
}
