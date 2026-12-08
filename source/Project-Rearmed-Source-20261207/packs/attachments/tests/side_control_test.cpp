#define TRAILBLAZER_RAIL_TEST
#include <cassert>
#include <cstdio>
#include "../src/side_module.cpp"
#include <vector>
namespace gdi {template<class T>T get(const unsigned char* p,size_t off){T v;memcpy(&v,p+off,sizeof v);return v;}}
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace test {
std::array<unsigned char,24> desc[4]{};
std::array<unsigned char,0x2b0> cwc{};
std::array<unsigned char,128> cwcrow{};
std::array<unsigned char,0x60> flash{},data{};
std::array<unsigned char,24> modes{};
std::array<unsigned char,0x3f0> weapon{};
std::array<uint32_t,16> cmap{},fmap{},dmap{};
std::vector<unsigned char> game(0x3326cf0);
uintptr_t cwcptr=uintptr_t(cwc.data());unsigned forwarded=0,cycled=0,expected_child=11;
template<class T> void put(uintptr_t at,T value){memcpy((void*)at,&value,sizeof value);}
int memread(uintptr_t p,void* out,size_t n){if(!p)return 1;memcpy(out,(void*)p,n);return 0;}
int memwrite(uintptr_t p,const void* in,size_t n){if(!p)return 1;memcpy((void*)p,in,n);return 0;}
uintptr_t global(HfMod*,const char*){return uintptr_t(&cwcptr);}
uint8_t* descriptor(uint32_t id){return id>=10&&id<=13?desc[id-10].data():nullptr;}
void map(uintptr_t at,std::array<uint32_t,16>& entries){entries.fill(UINT32_MAX);put(at,uintptr_t(entries.data()));put(at+8,8u);put(at+12,UINT32_MAX);put(at+16,1u);}
void entry(std::array<uint32_t,16>& entries,uint32_t key,uint32_t index){entries[2*(key&7)]=key;entries[2*(key&7)+1]=index;}
uint32_t get(uintptr_t,uint32_t){forwarded++;return 77;}
uint32_t cycle(uintptr_t arg,uint32_t id){assert(arg==123&&id==10);assert(gdi::get<uint32_t>(cwcrow.data(),0x64)==expected_child);const unsigned offset=expected_child==13?20:4;auto mode=gdi::get<uint32_t>(modes.data(),offset);put(uintptr_t(modes.data())+offset,(mode+1)%3);cycled++;return 91;}
void set(uintptr_t,uintptr_t,uint32_t,uint32_t){forwarded++;}
}
int main(){
 HfApi mock{};mock.size=sizeof mock;mock.read=test::memread;mock.write=test::memwrite;mock.global=test::global;struct{const HfApi* api;} owner{&mock};api=&mock;mod=(HfMod*)&owner;
 rail_descriptor=test::descriptor;rail_flash_get_next=test::get;rail_flash_cycle_next=test::cycle;rail_flash_set_next=test::set;rail_control_game=uintptr_t(test::game.data());
 using namespace test;put(uintptr_t(desc[0].data()),uint64_t(0x34d3d6e1cecf1bddull));put(uintptr_t(desc[0].data())+8,10u);
 for(unsigned i=1;i<4;i++){put(uintptr_t(desc[i].data()),rail_models[1]);put(uintptr_t(desc[i].data())+8,10+i);}
 auto& fit=rail_live[0];fit.id=10;fit.resource=0x34d3d6e1cecf1bddull;
 map(uintptr_t(cwc.data())+0x278,cmap);entry(cmap,10,0);put(uintptr_t(cwc.data())+0x26c,1u);put(uintptr_t(cwc.data())+0x2a0,uintptr_t(cwcrow.data()));put(uintptr_t(cwcrow.data())+0x64,42u);
 map(uintptr_t(flash.data())+0x28,fmap);entry(fmap,11,0);entry(fmap,12,1);put(uintptr_t(flash.data())+0x10,2u);put(uintptr_t(flash.data())+0x50,uintptr_t(modes.data()));put(rail_control_game+0x3326910,uintptr_t(flash.data()));put(uintptr_t(modes.data()),10u);put(uintptr_t(modes.data())+8,10u);
 map(uintptr_t(data.data())+0x30,dmap);entry(dmap,10,0);put(uintptr_t(data.data())+0x18,1u);put(uintptr_t(data.data())+0x58,uintptr_t(weapon.data()));put(rail_control_game+0x3326ce0,uintptr_t(data.data()));
 assert(rail_flash_get(0,99)==77&&forwarded==1);assert(rail_flash_get(0,10)==2&&rail_flash_cycle(123,10)==0);
 const uint32_t lanes[]={11,3,1,0};memcpy(weapon.data()+0x350,lanes,sizeof lanes);fit.kind[0]=1;fit.child[0]=11;fit.kind[1]=1;fit.child[1]=12;
 rail_control_refresh(fit);assert(gdi::get<uint32_t>(weapon.data(),0x35c)==5&&!memcmp(weapon.data()+0x350,lanes,12));
 assert(rail_flash_cycle(123,10)==91&&cycled==1&&gdi::get<uint32_t>(cwcrow.data(),0x64)==42);assert(rail_flash_get(0,10)==1&&gdi::get<uint32_t>(modes.data(),12)==1);
 rail_flash_set(0,0,10,2);assert(rail_flash_get(0,10)==2&&gdi::get<uint32_t>(modes.data(),12)==2);rail_flash_set(0,0,99,1);assert(forwarded==2);
 fit.kind[0]=fit.kind[1]=2;rail_control_refresh(fit);assert(gdi::get<uint32_t>(weapon.data(),0x35c)==0&&rail_flash_cycle(123,10)==0);
 // Three simultaneous lights share one native cycle; underbarrel alone also works.
 entry(fmap,13,2);put(uintptr_t(flash.data())+0x10,3u);put(uintptr_t(modes.data())+16,10u);put(uintptr_t(cwcrow.data())+0x64,13u);expected_child=13;
 rail_control_refresh(fit);assert(gdi::get<uint32_t>(weapon.data(),0x35c)==5&&rail_lights(fit).count==1);
 assert(rail_flash_cycle(123,10)==91&&gdi::get<uint32_t>(cwcrow.data(),0x64)==13&&rail_flash_get(0,10)==1);
 fit.kind[0]=fit.kind[1]=1;assert(rail_lights(fit).count==3);assert(rail_flash_cycle(123,10)==91);
 assert(gdi::get<uint32_t>(modes.data(),4)==2&&gdi::get<uint32_t>(modes.data(),12)==2&&gdi::get<uint32_t>(modes.data(),20)==2&&gdi::get<uint32_t>(cwcrow.data(),0x64)==13);
 rail_flash_set(0,0,10,0);for(unsigned off: {4u,12u,20u})assert(gdi::get<uint32_t>(modes.data(),off)==0);
 rail_flash_set(0,0,10,9);assert(rail_flash_get(0,10)==0);
 // Exercise actual runtime host scoping for all six models, including MAR stocks.
 for(const auto& h:rail_hosts){
  fit.resource=h.entity;put(uintptr_t(desc[0].data()),h.entity);assert(rail_runtime_host(h.entity));
  rail_flash_set(0,0,10,0);assert(rail_flash_cycle(123,10)==91&&rail_flash_get(0,10)==1);
  for(unsigned off: {4u,12u,20u})assert(gdi::get<uint32_t>(modes.data(),off)==1);
  assert(gdi::get<uint32_t>(cwcrow.data(),0x64)==13);
 }
 fit.resource=0x34d3d6e1cecf1bddull;put(uintptr_t(desc[0].data()),fit.resource);
 put(uintptr_t(cwcrow.data())+0x64,42u);expected_child=11;
 fit.kind[0]=1;put(uintptr_t(modes.data()),999u);assert(!rail_flash_mode(fit,0));entry(fmap,11,99);assert(!rail_flash_mode(fit,0));
 put(uintptr_t(weapon.data())+0x35c,9u);rail_control_refresh(fit);assert(gdi::get<uint32_t>(weapon.data(),0x35c)==9);
 puts("PASS: native rail control lane, three lights and underbarrel alone, network mode routing, launcher restoration, foreign pass-through, stale child and bounded maps");
}


