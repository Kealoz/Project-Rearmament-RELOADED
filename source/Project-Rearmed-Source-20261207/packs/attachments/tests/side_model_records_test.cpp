#include <cassert>
#include <cstdio>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace test {
uint64_t keys[]={rail_models[1],rail_models[2],rail_backed_models[1],rail_backed_models[2],0xe6b6467135035059ull,0x7441b048b94491fcull};
unsigned char rows[6][16]{},unit_rows[4][136]{};unsigned writes=0;int fail=-1;bool pin=true,alias=false;
void* lookup(uint64_t key){for(unsigned i=0;i<6;i++)if(keys[i]==key)return alias&&i==0?rows[4]:rows[i];return nullptr;}
uintptr_t base(const char*,size_t* size){*size=0x4000000;return uintptr_t(lookup)-0x4f3120;}
int matches(uintptr_t,const char*){return pin;}
int memread(uintptr_t p,void* out,size_t n){memcpy(out,reinterpret_cast<void*>(p),n);return 0;}
int memwrite(uintptr_t p,const void* in,size_t n){assert(n==8);for(unsigned i=4;i<6;i++)assert(p!=uintptr_t(rows[i]));if(int(writes++)==fail)return 1;memcpy(reinterpret_cast<void*>(p),in,n);return 0;}
uintptr_t component(const char* name,uint64_t key,uint32_t* size){assert(!strcmp(name,"UnitComponentData"));*size=136;for(unsigned i=0;i<4;i++)if(key==keys[i])return uintptr_t(unit_rows[i]);return 0;}
void log(HfMod*,const char*,...){}
void reset(){writes=0;fail=-1;pin=true;alias=false;memset(rows,0,sizeof rows);for(unsigned i=0;i<6;i++){uint64_t donor=keys[4+i%2];memcpy(rows[i],&donor,8);float scale=1;memcpy(rows[i]+8,&scale,4);if(i<4)memcpy(unit_rows[i],&keys[i],8);}}
}
int main(){HfApi mock{};mock.module_base=test::base;mock.code_matches=test::matches;mock.read=test::memread;mock.write=test::memwrite;mock.component_record=test::component;mock.log=test::log;api=&mock;
 test::reset();unsigned char donors[32];memcpy(donors,test::rows[4],32);assert(prepare_side_model_records(nullptr)&&test::writes==4);for(unsigned i=0;i<4;i++)assert(!memcmp(test::rows[i],&test::keys[i],8));assert(!memcmp(donors,test::rows[4],32));assert(prepare_side_model_records(nullptr)&&test::writes==4);
 test::reset();test::alias=true;assert(!prepare_side_model_records(nullptr)&&!test::writes);
 test::reset();test::pin=false;assert(!prepare_side_model_records(nullptr)&&!test::writes);
 test::reset();test::rows[2][8]=1;assert(!prepare_side_model_records(nullptr)&&!test::writes);
 test::reset();test::unit_rows[1][0]^=1;assert(!prepare_side_model_records(nullptr)&&!test::writes);
 test::reset();test::fail=2;unsigned char before[sizeof test::rows];memcpy(before,test::rows,sizeof before);assert(!prepare_side_model_records(nullptr)&&!memcmp(before,test::rows,sizeof before));
 puts("PASS: four owned accessory rows, donors untouched, idempotent, no shared/foreign/bad-pin writes, rollback on failure");}
