#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/brushcutter.c"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static HfMeleeWeapon own_row,saber_row;
static int writes,alias,damage_writes;
static HfDamageInfo private_damage,native_damage;
static uintptr_t damage_record(uint32_t id){return id==brushcutter_damage?(uintptr_t)&private_damage:(uintptr_t)&native_damage;}
static uintptr_t record(const char* name,uint64_t entity,uint32_t* size){
 if(strcmp(name,"MeleeWeaponComponentData"))return 0;
 if(size)*size=sizeof own_row;
 if(entity==brushcutter_entity)return (uintptr_t)(alias?&saber_row:&own_row);
 if(entity==HF_ENTITY_CQC2)return (uintptr_t)&saber_row;
 return 0;
}
static int rd(uintptr_t at,void* out,size_t size){memcpy(out,(void*)at,size);return 0;}
static int wr(uintptr_t at,const void* in,size_t size){if(at==(uintptr_t)&private_damage){CHECK(size==sizeof private_damage);memcpy((void*)at,in,size);++damage_writes;return 0;}CHECK((at==(uintptr_t)&own_row+8||at==(uintptr_t)&own_row+12)&&size==4);memcpy((void*)at,in,size);++writes;return 0;}
static void log_stub(HfMod* mod,const char* format,...){(void)mod;(void)format;}
int main(void){
 HfApi api={0};api.component_record=record;api.read=rd;api.write=wr;api.log=log_stub;host=&api;api.damage_row=damage_record;brushcutter_entity=12345;brushcutter_damage=2000;private_damage.id=2000;native_damage.id=552;native_damage.standard_damage=125;
 memset(&own_row,0x5a,sizeof own_row);own_row.stamina_cost=.03f;saber_row.stamina_cost=.03f;uint32_t old_damage=552;memcpy((char*)&own_row+12,&old_damage,4);HfMeleeWeapon before=own_row;
 configure_stamina(NULL);CHECK(stamina_configured&&writes==2&&own_row.stamina_cost==.04f&&saber_row.stamina_cost==.03f);
 before.stamina_cost=.04f;memcpy((char*)&before+12,&brushcutter_damage,4);CHECK(!memcmp(&before,&own_row,sizeof before));configure_stamina(NULL);CHECK(writes==2);
 stamina_configured=0;alias=1;configure_stamina(NULL);CHECK(!stamina_configured&&writes==2&&saber_row.stamina_cost==.03f);
 CHECK(damage_writes==1&&private_damage.standard_damage==100&&private_damage.durable_damage==86&&native_damage.standard_damage==125);
 for(unsigned i=0;i<3;++i)CHECK(private_damage.armor_penetration[i]==4);
 puts("PASS: Foreclosure has private 100/86 AP4 damage and 4 percent stamina; native saber and other melee fields unchanged; shared-row alias refused.");
}

int rc_set_penetration_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(e==brushcutter_entity&&item==brushcutter_item&&trait==658390125u);return 1;}
