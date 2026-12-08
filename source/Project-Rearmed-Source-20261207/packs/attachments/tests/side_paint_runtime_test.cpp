#include <cassert>
#include <cstdio>
#include <vector>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace test {
unsigned char descriptors[3][24]{};
std::vector<uint32_t> targets,slots;
template<class T>void put(unsigned char* p,T value){memcpy(p,&value,sizeof value);}
int memread(uintptr_t p,void* out,size_t n){if(!p)return 1;memcpy(out,reinterpret_cast<void*>(p),n);return 0;}
uint8_t* descriptor(uint32_t id){return id>=10&&id<=12?descriptors[id-10]:nullptr;}
void* unit(uint32_t handle){return handle>=20&&handle<=22?reinterpret_cast<void*>(uintptr_t(1)):nullptr;}
void apply(const void* paint,uint32_t handle){uint32_t slot;memcpy(&slot,paint,4);targets.push_back(handle);slots.push_back(slot);}
}
int main(){
 HfApi mock{};mock.read=test::memread;api=&mock;rail_descriptor=test::descriptor;rail_unit=test::unit;rail_paint_next=test::apply;
 auto& fit=rail_live[0];fit.id=10;fit.unit=20;fit.resource=0x42805ecb50b33d53ull;fit.kind[0]=1;fit.kind[1]=2;fit.child[0]=11;fit.child[1]=12;rail_host_ready[rail_index(uint32_t(fit.resource>>32))]=true;
 for(unsigned i=0;i<3;i++){test::put(test::descriptors[i],i?rail_backed_models[i]:fit.resource);test::put(test::descriptors[i]+8,10+i);test::put(test::descriptors[i]+12,20+i);}
 unsigned char paint[40]{};test::put(paint,uint32_t(0x7c4a4a11));test::put(paint+8,uint64_t(0x123456));rail_paint_apply(paint,20);
 assert(test::targets.size()==11&&test::targets[0]==20);for(unsigned i=1;i<11;i++){assert(test::targets[i]==(i<=5?21:22));assert(test::slots[i]!=0x58e8a7a9&&test::slots[i]!=0xfdd2a7cc);}
 test::targets.clear();rail_paint_apply(paint,20);assert(test::targets.size()==1); // unchanged paint: no repeated child writes
 test::targets.clear();paint[8]++;rail_paint_apply(paint,99);assert(test::targets.size()==1&&test::targets[0]==99); // foreign forward
 test::targets.clear();test::put(test::descriptors[1],uint64_t(0x1234));rail_paint_apply(paint,20);assert(test::targets.size()==6);for(unsigned i=1;i<6;i++)assert(test::targets[i]==22); // stale/foreign child excluded
 test::targets.clear();test::put(paint,uint32_t(0x63f5aacd));rail_paint_apply(paint,20);assert(test::targets.size()==1); // lens does not trigger propagation
 puts("PASS: exact Quorum host, native forwarding, both child styles, no lens changes, no repeated writes, foreign/stale child excluded");
}
