from pathlib import Path
import re
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';R=P/'trailblazer-reference/src';S=P/'attachments/src'
def write(n,s):(S/n).write_text(s)
defs=(R/'rail_defs.inc').read_text();defs=defs[:defs.index('constexpr RailHost rail_hosts')]+'''constexpr RailHost rail_hosts[]={{"muster",0x34d3d6e1cecf1bddull,MUSTER_SIDE_NODE_COUNT}};
constexpr uint32_t rail_startup_slots[][10]={{3,2,1,4,6,9,0,0,0,0}};
bool rail_host(uint32_t id){return id==0x34d3d6e1u;}
uint32_t rail_host_nodes(uint64_t entity){return entity==rail_hosts[0].entity?rail_hosts[0].nodes:0;}
'''
defs=defs.replace('0x34449c4d68412bc4ull,0x2252e5a18470efb1ull','0x098d37dfa9b3f957ull,0x1edb27a44ac2de20ull');write('side_defs.inc',defs)
persist=(R/'rail_persistence.inc').read_text();a=persist.index(' const uint32_t stock_slots[]');b=persist.index(' bool changed=',a);persist=persist[:a]+' const uint32_t required[]={6,9};const unsigned count=2;\n'+persist[b:];write('side_persistence.inc',persist)
for name in ['rail_runtime.inc','rail_controls.inc']:
 text=(R/name).read_text().replace('#include "rail_controls.inc"','#include "side_controls.inc"');write(name.replace('rail_','side_'),text)
rails=(R/'rails.inc').read_text().replace('trio/trailblazer/rails/ar32/flashlight/model','armscompanies/shared/side_modules/muster_rail/flashlight').replace('trio/trailblazer/rails/ar32/laser/model','armscompanies/shared/side_modules/muster_rail/laser').replace('trio/trailblazer/rails/ar32/','armscompanies/rearmed/side_modules/muster/').replace('six shared choices bound across six model hosts','six shared choices bound for Muster').replace('Trailblazer Independent Side Rails','Rearmed Muster Side Modules')
# Muster has no stock or Pattern attachment category. It only borrows that
# unused category while a rail page is selected; no stock subsystem is ported.
rails=rails.replace('is_stock_test(weapon)','false').replace('is_stock_test(uint32_t(stock_preview_base(reinterpret_cast<void*>(rail_widget))>>32))','false')
write('side_rails.inc',rails)
stock=(R/'stock_menu.inc').read_text()
requeue=stock[stock.index('bool stock_requeue_selection'):stock.index('void stock_configure')]
guard=stock[stock.index('struct StockCategoryGuard'):stock.index('bool stock_selection')]
sort=stock[stock.index('void stock_sort'):stock.index('bool install_stock_menu')]
ui='''using StockCompare=int(*)(const void*,const void*);
using StockSort=void(*)(void*,size_t,size_t,StockCompare);
using StockFill=void(*)(void*,const uint8_t*,uint32_t);
using StockConfigure=void(*)(void*,uint32_t,uint32_t,uint64_t,void*,void*);
using StockRefresh=void(*)(void*);using StockRelease=void(*)(void*);
StockRefresh stock_refresh_preview=nullptr;StockFill stock_next_fill=nullptr;
StockConfigure stock_next_configure=nullptr;StockSort stock_next_sort=nullptr;
HfFn_BuildCustomizationList stock_next_build=nullptr;
thread_local bool stock_refreshing=false;
thread_local unsigned stock_category_context=0;
thread_local uintptr_t stock_test_rows=0;thread_local uint32_t stock_test_weapon=0;
uintptr_t stock_category_table=0,stock_native_compare=0;
bool stock_menu_ready=false;
uint64_t stock_preview_base(void* widget){uintptr_t descriptor=0;uint64_t base=0;return widget&&read(uintptr_t(widget)+0x7f8,descriptor)&&read(descriptor+8,base)&&rail_host(uint32_t(base>>32))?base:0;}
'''+requeue+guard+'''
void stock_configure(void* widget,uint32_t selected,uint32_t slot,uint64_t a,void* b,void* c){
 if(rail_ready)slot=rail_selected_slot(stock_preview_base(widget),selected,slot);
 stock_next_configure(widget,selected,slot,a,b,c);
 if(rail_ready&&(slot==6||slot==9))rail_preview_choice(widget,selected,slot);
}
void stock_fill(void* list,const uint8_t* data,uint32_t mask){uint32_t weapon=0;const auto page=rail_page.load();const bool own=rail_ready&&page>=1&&page<=2&&data&&read(uintptr_t(data)+8,weapon)&&rail_host(weapon);StockCategoryGuard guard(own,own?rail_slots[page-1]:6);stock_next_fill(list,data,mask);}
void stock_build(uint8_t* screen,const uint32_t* selection){uint32_t weapon=0;const bool own=rail_ready&&screen&&selection&&read(uintptr_t(selection),weapon)&&rail_host(weapon);const auto previous=stock_test_rows;const auto prior=stock_test_weapon;if(own){stock_test_rows=uintptr_t(screen)+0x40;stock_test_weapon=weapon;}stock_next_build(screen,selection);stock_test_rows=previous;stock_test_weapon=prior;}
'''+sort+'''
bool install_side_menu(HfMod* owner){
 if(stock_menu_ready)return true;size_t size=0;const auto game=api->module_base("game.dll",&size);if(!game||size<=0x21e8220)return false;
 struct Site{uintptr_t rva;const char* pin;void* hook;void** next;};
 const Site sites[]={
 {0x1493770,"40 53 41 56 41 57 48 81 EC 20 01 00 00",(void*)stock_build,(void**)&stock_next_build},
 {0x20be230,"41 54 41 55 41 56 48 81 EC 50 04 00 00",(void*)stock_sort,(void**)&stock_next_sort},
 {0x1a04220,"48 89 5C 24 18 48 89 6C 24 20 56 48 83 EC 20",(void*)stock_fill,(void**)&stock_next_fill},
 {0x18ec2e0,"40 55 53 56 57 41 55 41 56 48 8D 6C 24 A8",(void*)stock_configure,(void**)&stock_next_configure}};
 for(const auto& s:sites)if(!api->code_matches(game+s.rva,s.pin))return false;
 if(!api->code_matches(game+0x18ebd90,"40 53 48 83 EC 20 48 8B D9 E8 42 FC FF FF 48 8B CB 48 83 C4 20 5B E9 15 FD FF FF")||!api->code_matches(game+0x1a042ab,"4C 8D 35 56 3F 7E 00"))return false;
 uint32_t slots[5]{};const uint32_t expected[]={3,2,1,4,5};if(!read(game+0x21e8208,slots)||memcmp(slots,expected,sizeof slots))return false;
 for(const auto& s:sites)if(!*s.next&&api->hook_ex(owner,game+s.rva,s.hook,s.next,1000))return false;
 stock_category_table=game+0x21e8208;stock_native_compare=game+0x1493700;stock_refresh_preview=(StockRefresh)(game+0x18ebd90);stock_menu_ready=true;return true;
}
'''
write('side_ui.inc',ui)
helpers='''#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <string>
#include <iterator>
#include <cstring>
#include "hellforge_mod.h"
#include "side_module.h"
extern "C" {
#include "tick_dispatch.h"
}
#include "side_model_generated.h"
namespace {
const HfApi* api=nullptr;HfMod* mod=nullptr;
bool read(uintptr_t at,void* out,size_t size){return at&&api->read(at,out,size)==0;}
template<class T>bool read(uintptr_t at,T& out){return read(at,&out,sizeof out);}
uint32_t attachment_child(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;return(k^(k>>24))*0x5bd1e995u^weapon*0x5bd1e995u;}
HfWeaponCustomization* customization_record(uint64_t entity){uint32_t size=0;auto row=api->component_record("WeaponCustomizationComponentData",entity,&size);return row&&size==sizeof(HfWeaponCustomization)?(HfWeaponCustomization*)row:nullptr;}
void add_slot(HfWeaponCustomization& row,uint32_t slot){if(std::find(std::begin(row.slots),std::end(row.slots),slot)!=std::end(row.slots))return;for(auto& x:row.slots)if(!x){x=slot;return;}}
void add_default(HfWeaponCustomization& row,uint32_t slot,uint32_t id){for(unsigned i=0;i<20;i+=2)if(row.defaults[i]==slot){row.defaults[i+1]=id;return;}for(unsigned i=0;i<20;i+=2)if(!row.defaults[i]){row.defaults[i]=slot;row.defaults[i+1]=id;return;}}
#include "side_defs.inc"
#include "side_persistence.inc"
#include "side_ui.inc"
#include "side_rails.inc"
#include "side_runtime.inc"
bool side_installed=false,side_pending=false;ULONGLONG side_started=0,side_next=0;
void side_loaded(HfMod* owner,HfEvent,void*){
 side_installed=install_rail_persistence(owner)&&install_side_menu(owner)&&install_rails(owner)&&install_rail_runtime(owner);
 api->log(owner,"Rearmed Muster side modules: native bridge %s",side_installed?"installed":"unavailable; choices withheld");
}
void side_entities(HfMod*,HfEvent,void*){rail_ready=false;side_pending=true;side_started=GetTickCount64();side_next=0;}
void side_tick(HfMod* owner,float dt,void*){
 if(side_pending&&GetTickCount64()>=side_next){side_next=GetTickCount64()+250;if(GetTickCount64()-side_started>90000){side_pending=false;api->log(owner,"Rearmed Muster side modules: setup timed out; choices withheld");}
 else if(side_installed&&api->load_package(owner,SIDE_MODULE_PACKAGE)==HF_PACKAGE_RESIDENT&&prepare_rails(owner)){side_pending=false;api->log(owner,"Rearmed Muster side modules: ready");}}
 rail_runtime_tick(owner,dt,nullptr);
}
}
extern "C" int pack_side_init(const HfApi* hf,HfMod* owner){api=hf;mod=owner;if(!register_rails(owner))return 0;return !api->on(owner,HF_EVENT_GAME_LOADED,side_loaded,nullptr)&&!api->on(owner,HF_EVENT_ENTITIES_READY,side_entities,nullptr)&&rearmed_tick_add(hf,owner,side_tick,nullptr);}
extern "C" unsigned pack_side_choices(uint32_t weapon,uint32_t mask,uint32_t* out,unsigned cap){if(!rail_ready||!rail_host(weapon)||!out)return 0;unsigned n=0;for(unsigned side=0;side<2;side++)if(mask&(1u<<rail_slots[side]))for(const auto& o:rail_options[side]){if(!o.bound||n>=cap)return 0;out[n++]=o.item;}return n;}
extern "C" uint32_t pack_side_list_mask(uint32_t weapon,uint32_t mask){return rail_ready&&stock_test_rows&&weapon==stock_test_weapon&&rail_host(weapon)?mask|(1u<<6)|(1u<<9):mask;}
extern "C" __attribute__((used,noinline)) uint64_t pack_side_preview_queue(uint64_t base,const void* list,uint32_t lane,const void** out){if(out){*out=list;rail_config_for_view(base,list,lane,out);}return base;}
'''
write('side_module.cpp',helpers)
write('side_module.h','''#pragma once
#include "hellforge_mod.h"
#ifdef __cplusplus
extern "C" {
#endif
int pack_side_init(const HfApi*,HfMod*);
unsigned pack_side_choices(uint32_t,uint32_t,uint32_t*,unsigned);
uint32_t pack_side_list_mask(uint32_t,uint32_t);
uint64_t pack_side_preview_queue(uint64_t,const void*,uint32_t,const void**);
#ifdef __cplusplus
}
#endif
''')
# The existing preview queue hook is untouched. Add a separate chained queue
# bridge for configuration reconciliation, retaining root resource identity.
preview=(R/'preview.c').read_text();a=preview.index('__attribute__((naked,noinline,used)) static void stock_preview_queue');b=preview.index('__attribute__((used)) static const PreviewModel',a)
bridge=preview[a:b].replace('stock_preview_queue','side_preview_queue').replace('pack_stock_preview_queue_model','pack_side_preview_queue')
write('side_queue.c','''#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "side_module.h"
__attribute__((used)) static uintptr_t side_preview_queue_next;
'''+bridge+'''
int pack_side_queue_install(const HfApi* api,HfMod* owner){if(side_preview_queue_next)return 1;size_t size=0;const auto_dummy=0; (void)auto_dummy;uintptr_t game=api->module_base("game.dll",&size);if(!game||size<0x139a240||!api->code_matches(game+0x139a220,"48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57"))return 0;return api->hook_ex(owner,game+0x139a220,(void*)side_preview_queue,(void**)&side_preview_queue_next,300)==0&&side_preview_queue_next;}
'''.replace('const auto_dummy=0; (void)auto_dummy;',''))
# install that queue as part of the gated bridge, before any choices publish.
p=S/'side_module.cpp';t=p.read_text().replace('#include "side_module.h"','#include "side_module.h"\nextern "C" int pack_side_queue_install(const HfApi*,HfMod*);').replace('side_installed=install_rail_persistence(owner)','side_installed=pack_side_queue_install(api,owner)&&install_rail_persistence(owner)');p.write_text(t)
# Preserve all existing C features and expose side choices through their same
# optional provider and borrowed mastery views.
for name in ['main.c','deltas.c','menu.c']:
 p=S/name;t=p.read_text();t='#include "side_module.h"\n'+t
 if name=='main.c':t=t.replace('if(pack_delta_init(api,mod)||','if(!pack_side_init(api,mod)||pack_delta_init(api,mod)||')
 if name=='deltas.c':
  old='out[n++]=attachment_defs[i].id;}return n;';assert old in t;t=t.replace(old,'out[n++]=attachment_defs[i].id;}return n+pack_side_choices(weapon,mask,out+n,cap-n);',1)
 if name=='menu.c':t=t.replace('uint8_t result=next_list(manager,rows,count,weapon,subtype,mask,locked);','mask=pack_side_list_mask(weapon,mask);\n uint8_t result=next_list(manager,rows,count,weapon,subtype,mask,locked);')
 p.write_text(t)
print('Prepared isolated Muster controller port; no baseline or installed files changed')
