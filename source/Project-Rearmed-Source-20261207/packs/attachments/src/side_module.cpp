#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <string>
#include <iterator>
#include <cstring>
#include "hellforge_mod.h"
#include "side_module.h"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*);
extern "C" {
#include "tick_dispatch.h"
}
#include "side_model_generated.h"
extern "C" void pack_menu_reset(void);
namespace {
const HfApi* api=nullptr;HfMod* mod=nullptr;
bool read(uintptr_t at,void* out,size_t size){return at&&api->read(at,out,size)==0;}
template<class T>bool read(uintptr_t at,T& out){return read(at,&out,sizeof out);}
uint32_t attachment_child(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;return(k^(k>>24))*0x5bd1e995u^weapon*0x5bd1e995u;}
HfWeaponCustomization* customization_record(uint64_t entity){uint32_t size=0;auto row=api->component_record("WeaponCustomizationComponentData",entity,&size);return row&&size==sizeof(HfWeaponCustomization)?(HfWeaponCustomization*)row:nullptr;}
void add_slot(HfWeaponCustomization& row,uint32_t slot){if(std::find(std::begin(row.slots),std::end(row.slots),slot)!=std::end(row.slots))return;for(auto& x:row.slots)if(!x){x=slot;return;}}
void add_default(HfWeaponCustomization& row,uint32_t slot,uint32_t id){for(unsigned i=0;i<20;i+=2)if(row.defaults[i]==slot){row.defaults[i+1]=id;return;}for(unsigned i=0;i<20;i+=2)if(!row.defaults[i]){row.defaults[i]=slot;row.defaults[i+1]=id;return;}}
#include "side_defs.inc"
#include "side_paint.h"
#include "side_persistence.inc"
#include "side_ui.inc"
#include "side_model_records.inc"
#include "side_rails.inc"
#include "side_startup.h"
#include "side_runtime.inc"
bool side_installed=false,side_pending=false;ULONGLONG side_started=0,side_next=0;
SideStartup side_startup;
void side_bridge_step(HfMod* owner,ULONGLONG now){
 if(side_startup.step(now,[&](){return rail_runtime_prerequisite(owner);},[&](){
  return pack_side_queue_install(api,owner)&&install_rail_persistence(owner)&&install_side_menu(owner)&&install_rails(owner)&&install_rail_runtime(owner);
 })){
  side_installed=side_startup.state==SideStartup::State::installed;
  api->log(owner,"Rearmed rifle side modules: native bridge %s after %llu ms",side_installed?"installed":"failed; choices withheld",static_cast<unsigned long long>(now-side_startup.started));
 }
}
void side_loaded(HfMod* owner,HfEvent,void*){
 const auto now=GetTickCount64();side_startup.begin(now);side_bridge_step(owner,now);
 if(side_startup.state==SideStartup::State::pending)api->log(owner,"Rearmed rifle side modules: engine node API not ready; retrying for up to 90 seconds before installing hooks");
}
void side_entities(HfMod*,HfEvent,void*){rail_ready=false;for(auto& ready:rail_host_ready)ready=false;side_pending=true;side_started=GetTickCount64();side_next=0;}
void side_tick(HfMod* owner,float dt,void*){
 const auto now=GetTickCount64();side_bridge_step(owner,now);
 if(side_pending&&now>=side_next){side_next=now+250;if(now-side_started>=90000){side_pending=false;api->log(owner,"Rearmed rifle side modules: setup timed out; choices withheld");}
 else if(side_installed&&api->load_package(owner,SIDE_MODULE_PACKAGE)==HF_PACKAGE_RESIDENT&&prepare_rails(owner)){side_pending=false;api->log(owner,"Rearmed rifle side modules: ready");}}
 if(side_installed)rail_runtime_tick(owner,dt,nullptr);
}
}
extern "C" int pack_side_init(const HfApi* hf,HfMod* owner){api=hf;mod=owner;if(!register_rails(owner))return 0;return !api->on(owner,HF_EVENT_GAME_LOADED,side_loaded,nullptr)&&!api->on(owner,HF_EVENT_ENTITIES_READY,side_entities,nullptr)&&rearmed_tick_add(hf,owner,side_tick,nullptr);}
extern "C" unsigned pack_side_choices(uint32_t weapon,uint32_t mask,uint32_t* out,unsigned cap){if(!rail_ready||!rail_published(weapon)||!out)return 0;unsigned n=0;for(unsigned side=0;side<2;side++)if(mask&(1u<<rail_slots[side]))for(unsigned kind=0;kind<3;kind++){if(kind&&!rail_side_available(weapon,side))continue;const auto& o=rail_options_for(weapon)[side][kind];if(!o.bound||n>=cap)return 0;out[n++]=o.item;}return n;}
extern "C" uint32_t pack_side_list_mask(uint32_t weapon,uint32_t mask){return rail_ready&&stock_test_rows&&weapon==stock_test_weapon&&rail_published(weapon)?mask|(1u<<6)|(1u<<9):mask;}
extern "C" __attribute__((used,noinline)) uint64_t pack_side_preview_queue(uint64_t base,const void* list,uint32_t lane,const void** out){if(out){*out=list;rail_config_for_view(base,list,lane,out);}return base;}

extern "C" unsigned pack_side_defaults(uint32_t weapon,uint32_t* out,unsigned cap){
 const int h=rail_index(weapon);if(h<0||!rail_registered[h]||!out||cap<2)return 0;
 for(unsigned side=0;side<2;side++){const auto id=rail_host_options[h][side][0].item;if(!id)return 0;out[side]=id;}return 2;
}

extern "C" int pack_side_preview_paint(uint64_t host,void* row){return row&&rail_ready&&rail_host_nodes(host)&&rail_published(uint32_t(host>>32))?side_preview_paint(static_cast<unsigned char*>(row)):0;}
