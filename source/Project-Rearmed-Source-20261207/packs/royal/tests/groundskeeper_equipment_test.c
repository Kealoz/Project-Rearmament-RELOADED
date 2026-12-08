#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/brushcutter.c"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned char memory[32+688*16+346*232];
static const uintptr_t game_base=0x10000000,state_base=0x20000000,table_base=0x30000020;
static uintptr_t no_record(const char*n,uint64_t e,uint32_t*s){(void)n;(void)e;if(s)*s=0;return 0;}
static uintptr_t module(const char*n,size_t*s){CHECK(!strcmp(n,"game.dll"));*s=0x4000000;return game_base;}
static int read_mem(uintptr_t p,void*out,size_t n){
 if(p==game_base+0x346BF98u && n==8){memcpy(out,&state_base,8);return 0;}
 if(p==state_base+0xF12478u+8u*233u && n==8){memcpy(out,&table_base,8);return 0;}
 if(p<table_base-32 || p+n>table_base-32+sizeof memory)return 1;
 memcpy(out,memory+(p-(table_base-32)),n);return 0;
}
static int write_mem(uintptr_t p,const void*in,size_t n){
 if(p<table_base-32 || p+n>table_base-32+sizeof memory)return 1;
 memcpy(memory+(p-(table_base-32)),in,n);return 0;
}
static void log_msg(HfMod*m,const char*s,...){(void)m;(void)s;}
static HfEquipment* row(unsigned i){return (HfEquipment*)(memory+32+688*16+i*232);}
static void index_row(unsigned at,uint64_t key,unsigned record){memcpy(memory+32+16*at,&key,8);memcpy(memory+40+16*at,&record,4);}
int main(void){
 HfApi api={0};api.component_record=no_record;api.module_base=module;api.read=read_mem;api.write=write_mem;api.log=log_msg;host=&api;
 uint32_t component=233,extent=688*16+345*232;memcpy(memory,&component,4);memcpy(memory+8,"LDLD",4);memcpy(memory+20,&extent,4);
 brushcutter_entity=123456;
 index_row(1,brushcutter_entity,345);index_row(2,HF_ENTITY_CQC2,100);index_row(3,HF_ENTITY_CQC9_DEFOLIATION_TOOL,101);
 row(100)->equipment_type=1;row(100)->wield_node=123;row(100)->holster_unit=0x4198db818d9f1522ull;
 row(101)->wwise_index=42;*row(345)=*row(100);row(345)->wwise_index=7;
 HfEquipment saber=*row(100),defoliator=*row(101);
 configure_equipment(NULL);CHECK(equipment_configured);CHECK(row(345)->holster_unit==0 && row(345)->wwise_index==saber.wwise_index);
 CHECK(!memcmp(&saber,row(100),sizeof saber)&&!memcmp(&defoliator,row(101),sizeof defoliator));
 equipment_configured=0;*row(345)=saber;index_row(4,987654,345);
 configure_equipment(NULL);CHECK(!equipment_configured && row(345)->holster_unit==saber.holster_unit);
 memset(memory+32+16*4,0,16);component=999;memcpy(memory,&component,4);
 configure_equipment(NULL);CHECK(!equipment_configured && row(345)->holster_unit==saber.holster_unit);
 puts("PASS: deferred chainsword audio/sheath edits only reach a validated private equipment record; native donors, shared records and invalid layouts remain unchanged.");
}

int rc_set_penetration_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(e==brushcutter_entity&&item==brushcutter_item&&trait==658390125u);return 1;}
