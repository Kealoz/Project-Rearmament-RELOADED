#include <cassert>
#include <cstdio>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace test {
constexpr uintptr_t game=0x10000000,exe=0x20000000,cell=0x30000000,engine=0x30001000,unit=0x30002000;
unsigned phase=0;bool pin=true,foreign=false;unsigned hooks=0,probes=0;
uintptr_t base(const char* name,size_t* size){*size=0x4000000;return !strcmp(name,"game.dll")?game:exe;}
uintptr_t global(HfMod*,const char* name){assert(!strcmp(name,"EngineApi"));return cell;}
int memread(uintptr_t p,void* out,size_t n){assert(n==8);uintptr_t v=0;if(p==cell)v=phase>=1?engine:0;else if(p==engine+0x18)v=phase>=2?unit:0;else if(p==unit+0x6d0)v=phase>=3?exe+0x1fe590+(foreign?1:0):0;else if(p==unit+0x6d8)v=phase>=4?exe+0x1fe5e0:0;else return 1;memcpy(out,&v,n);return 0;}
int matches(uintptr_t p,const char*){assert(p==game+0x749655||p==game+0x749682);return pin;}
void log(HfMod*,const char*,...){}
}
int main(){
 HfApi mock{};mock.size=sizeof mock;mock.module_base=test::base;mock.global=test::global;mock.read=test::memread;mock.code_matches=test::matches;mock.log=test::log;api=&mock;struct {const HfApi* api;} owner{&mock};auto* m=reinterpret_cast<HfMod*>(&owner);
 auto probe=[&](){++test::probes;return rail_runtime_prerequisite(m);};auto install=[](){++test::hooks;return true;};
 // Actual native readiness probe sees each partially constructed engine table.
 SideStartup startup;assert(!startup.step(100,probe,install)&&!test::probes);startup.begin(100);
 for(unsigned i=0;i<4;i++){test::phase=i;assert(!startup.step(100+250*i,probe,install));assert(test::hooks==0);assert(!rail_has_node&&!rail_node);}
 test::phase=4;assert(startup.step(1100,probe,install));assert(startup.state==SideStartup::State::installed&&test::hooks==1&&rail_has_node&&rail_node);
 startup.begin(1200);assert(!startup.step(100000,probe,install)&&test::hooks==1);
 // Polling bounded to 250ms; a missing table times out without installing.
 SideStartup timeout;test::phase=0;timeout.begin(1000);auto before=test::probes;assert(!timeout.step(1000,probe,install));assert(!timeout.step(1001,probe,install)&&test::probes==before+1);assert(timeout.step(91000,probe,install));assert(timeout.state==SideStartup::State::failed&&test::hooks==1);test::phase=4;assert(!timeout.step(92000,probe,install));
 // Incompatible pointers or native witnesses fail closed, without hooks.
 for(unsigned mode=0;mode<2;mode++){SideStartup bad;bad.begin(0);test::foreign=mode==0;test::pin=mode!=1;assert(bad.step(0,probe,install));assert(bad.state==SideStartup::State::failed&&test::hooks==1);}
 test::foreign=false;test::pin=true;
 // Failed hook chain is never retried, even if it installed earlier hooks.
 SideStartup partial;partial.begin(0);assert(partial.step(0,probe,[](){++test::hooks;return false;}));assert(partial.state==SideStartup::State::failed);assert(!partial.step(1000,probe,install)&&test::hooks==2);
 // ENTITIES_READY does not start or reset bridge initialization; both orders
 // leave the same startup deadline and preserve readiness deferral.
 side_startup={};side_entities(m,HF_EVENT_ENTITIES_READY,nullptr);assert(side_pending&&side_startup.state==SideStartup::State::idle);
 side_startup.begin(500);side_entities(m,HF_EVENT_ENTITIES_READY,nullptr);assert(side_startup.started==500&&side_startup.state==SideStartup::State::pending);
 puts("PASS: delayed/partial engine table, exact native pins, no early hooks, bounded polling and timeout, install once, no partial-chain retry, independent entity event order");
}
