from pathlib import Path
import shutil
root=Path.cwd(); old=root/'projects/rearmed-equipped-rails-20261129'; new=root/'projects/rearmed-side-startup-retry-20261130'
new.mkdir(exist_ok=True); shutil.copytree(old/'attachments',new/'attachments',dirs_exist_ok=True); (new/'checks').mkdir(exist_ok=True)
(new/'AGENTS.md').write_text('Fix the confirmed one-shot side-module startup readiness failure. Preserve all 0.3.2.21 assets, private model repair, paints, grips, IDs, saved choices, stats and animations. Retry only missing engine readiness on the game-thread dispatcher, bounded to 90 seconds. Install hooks once after exact pins pass; never retry a partially failed hook chain. Fail closed on incompatible pins. Build and run regression checks before installing a candidate. Do not claim the separate ship startup stall is resolved.\n')
src=new/'attachments/src'
(src/'side_startup.h').write_text('''#pragma once
// A missing engine table is transient; incompatible code and a failed hook
// chain are terminal. Never replay a partially installed chain.
enum class SidePrerequisite { waiting, ready, incompatible };
struct SideStartup {
 enum class State { idle, pending, installed, failed };
 State state=State::idle;
 unsigned long long started=0,next=0;
 void begin(unsigned long long now){if(state==State::idle){state=State::pending;started=now;next=now;}}
 template<class Probe,class Install> bool step(unsigned long long now,Probe probe,Install install){
  if(state!=State::pending||now<next)return false;
  next=now+250;
  if(now-started>=90000){state=State::failed;return true;}
  const auto result=probe();
  if(result==SidePrerequisite::waiting)return false;
  state=result==SidePrerequisite::ready&&install()?State::installed:State::failed;
  return true;
 }
};
''')
p=src/'side_runtime.inc'; s=p.read_text(); start=s.index(' // Engine 0.1.58 predates'); end=s.index(' const auto apply=',start)
block=s[start:end]
pre='''SidePrerequisite rail_runtime_prerequisite(HfMod* owner){
 size_t game_size=0,exe_size=0;
 const auto game_base=api->module_base("game.dll",&game_size),exe=api->module_base("helldivers2.exe",&exe_size);
 if(!game_base||!exe)return SidePrerequisite::waiting;
 if(game_size<=0x7496a3||exe_size<=0x1fe600)return SidePrerequisite::incompatible;
 const auto engine=hf_global_EngineApi(owner);uintptr_t unit_api=0,has=0,node=0;
 if(!engine||!read(uintptr_t(engine)+0x18,unit_api)||!unit_api||!read(unit_api+0x6d0,has)||!read(unit_api+0x6d8,node)||!has||!node)return SidePrerequisite::waiting;
 if(has!=exe+0x1fe590||node!=exe+0x1fe5e0||!api->code_matches(game_base+0x749655,"48 8B 0D AC CC BD 02 48 8B 51 18 41 8B 4D 0C 4C 8B 82 D0 06 00 00 BA 6E E3 50 79 41 FF D0")||!api->code_matches(game_base+0x749682,"48 8B 0D 7F CC BD 02 BA 6E E3 50 79 48 8B F0 4C 8B 41 18 41 8B 4D 0C 4D 8B 88 D8 06 00 00 41 FF D1"))return SidePrerequisite::incompatible;
 rail_has_node=reinterpret_cast<HfFn_UnitHasNode>(has);rail_node=reinterpret_cast<HfFn_UnitNode>(node);
 return SidePrerequisite::ready;
}
'''
s=s[:start]+' if(rail_runtime_prerequisite(owner)!=SidePrerequisite::ready)return false;\n'+s[end:]; s=s.replace('bool install_rail_runtime(HfMod* owner){',pre+'bool install_rail_runtime(HfMod* owner){');p.write_text(s)
p=src/'side_module.cpp';s=p.read_text().replace('#include "side_runtime.inc"','#include "side_startup.h"\n#include "side_runtime.inc"')
a=s.index('bool side_installed=');b=s.index('\n}\nextern "C" int pack_side_init',a)
s=s[:a]+'''bool side_installed=false,side_pending=false;ULONGLONG side_started=0,side_next=0;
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
}'''+s[b:];p.write_text(s)
# Use the existing strict build and full regression suite, adding startup coverage.
s=(root/'work/native-grip-build-20261129.py').read_text().replace('projects/rearmed-grip-poses-20261129','projects/rearmed-side-startup-retry-20261130').replace("'grip_pose_test']","'grip_pose_test','side_paint_test','side_paint_runtime_test','side_model_records_test','side_startup_test']").replace('int pack_side_init(const void*a','int pack_side_preview_paint(uint64_t h,void*r){(void)h;(void)r;return 0;}\nint pack_side_init(const void*a')
(root/'work/side-startup-build-20261130.py').write_text(s)
print(new)
