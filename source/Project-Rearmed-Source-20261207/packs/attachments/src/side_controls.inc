// Native Hold-R flashlight control for independently owned side-rail lights.
// Never persist a rail entity in the launcher's CWC child link.
using RailFlashFn=uint32_t(*)(uintptr_t,uint32_t);
using RailFlashSetFn=void(*)(uintptr_t,uintptr_t,uint32_t,uint32_t);
RailFlashFn rail_flash_get_next=nullptr,rail_flash_cycle_next=nullptr;
RailFlashSetFn rail_flash_set_next=nullptr;
uintptr_t rail_control_game=0;
bool rail_map_index(uintptr_t map,uint32_t key,uint32_t& index){
 uintptr_t entries=0;uint32_t slots=0,empty=0,mult=0;
 if(!read(map,entries)||!read(map+8,slots)||!read(map+12,empty)||!read(map+16,mult)||!entries||!slots||(slots&(slots-1))||slots>1048576||key==empty)return false;
 for(uint32_t p=0;p<slots&&p<64;p++){
  uint32_t pair[2]{};if(!read(entries+8ull*((key*mult+p)&(slots-1)),pair))return false;
  if(pair[0]==empty)return false;if(pair[0]==key){index=pair[1];return index!=UINT32_MAX;}
 }return false;
}
RailLive* rail_control_fit(uint32_t weapon){
 const auto descriptor=uintptr_t(rail_descriptor(weapon));uint32_t id=0;uint64_t resource=0;
 if(!descriptor||!read(descriptor+8,id)||id!=weapon||!read(descriptor,resource)||!rail_runtime_host(resource))return nullptr;
 for(auto& fit:rail_live)if(fit.id==weapon&&fit.resource==resource)return &fit;
 return nullptr;
}
uintptr_t rail_child_flash_mode(uint32_t weapon,uint32_t child,bool owned){
 const auto descriptor=uintptr_t(rail_descriptor(child));uint32_t id=0,index=0,count=0,parent=0;uint64_t resource=0;uintptr_t manager=0,rows=0;
 if(!child||!descriptor||!read(descriptor,resource)||(owned&&resource!=rail_models[1]&&resource!=rail_backed_models[1])||!read(descriptor+8,id)||id!=child||!read(rail_control_game+0x3326910,manager)||!manager||!rail_map_index(manager+0x28,id,index)||!read(manager+0x10,count)||index>=count||!read(manager+0x50,rows)||!rows||!read(rows+8ull*index,parent)||parent!=weapon)return 0;
 return rows+8ull*index+4;
}
uintptr_t rail_flash_mode(const RailLive& fit,unsigned side){
 return fit.kind[side]==1?rail_child_flash_mode(fit.id,fit.child[side],true):0;
}
uintptr_t rail_cwc_link(uint32_t weapon){
 const auto manager=uintptr_t(hf_global_WeaponCustomizations(mod));uintptr_t rows=0;uint32_t index=0,count=0;
 if(!manager||!rail_map_index(manager+0x278,weapon,index)||!read(manager+0x26c,count)||index>=count||!read(manager+0x2a0,rows)||!rows)return 0;
 return rows+128ull*index+0x64;
}
struct RailLights {uint32_t child[3]{};uintptr_t mode[3]{};unsigned count=0;};
RailLights rail_lights(const RailLive& fit){
 RailLights lights{};uint32_t native=0;const auto link=rail_cwc_link(fit.id);
 if(link&&read(link,native)){const auto row=rail_child_flash_mode(fit.id,native,false);if(row){lights.child[0]=native;lights.mode[0]=row;lights.count=1;}}
 for(unsigned side=0;side<2;side++){
  const auto row=rail_flash_mode(fit,side);if(!row)continue;
  bool duplicate=false;for(unsigned i=0;i<lights.count;i++)if(lights.child[i]==fit.child[side])duplicate=true;
  if(!duplicate){lights.child[lights.count]=fit.child[side];lights.mode[lights.count++]=row;}
 }return lights;
}
uint32_t rail_flash_get(uintptr_t unused,uint32_t weapon){
 auto* fit=rail_control_fit(weapon);if(!fit)return rail_flash_get_next(unused,weapon);
 const auto lights=rail_lights(*fit);uint32_t mode=2;
 return lights.count&&read(lights.mode[0],mode)&&mode<3?mode:2;
}
uint32_t rail_flash_cycle(uintptr_t unused,uint32_t weapon){
 auto* fit=rail_control_fit(weapon);if(!fit)return rail_flash_cycle_next(unused,weapon);
 const auto lights=rail_lights(*fit);if(!lights.count)return 0;
 const auto link=rail_cwc_link(weapon);uint32_t original=0,check=0;if(!link||!read(link,original))return 0;
 const auto child=lights.child[0];
 if(child!=original&&(api->write(link,&child,4)||!read(link,check)||check!=child)){api->write(link,&original,4);return 0;}
 const auto result=rail_flash_cycle_next(unused,weapon);
 if(child!=original)api->write(link,&original,4);
 uint32_t mode=2;if(read(lights.mode[0],mode)&&mode<3)for(unsigned i=1;i<lights.count;i++)api->write(lights.mode[i],&mode,4);
 return result;
}
void rail_flash_set(uintptr_t manager,uintptr_t unused,uint32_t weapon,uint32_t mode){
 auto* fit=rail_control_fit(weapon);if(!fit){rail_flash_set_next(manager,unused,weapon,mode);return;}
 if(mode>=3)return;const auto lights=rail_lights(*fit);for(unsigned i=0;i<lights.count;i++)api->write(lights.mode[i],&mode,4);
}
void rail_control_refresh(const RailLive& fit){
 // Native WeaponData runtime +35c is its dedicated flashlight menu lane.
 // The first three lanes (launcher, optic and fire mode) are untouched.
 uintptr_t manager=0,rows=0;uint32_t index=0,count=0,current=0;
 if(!read(rail_control_game+0x3326ce0,manager)||!manager||!rail_map_index(manager+0x30,fit.id,index)||!read(manager+0x18,count)||index>=count||!read(manager+0x58,rows)||!rows)return;
 const auto lane=rows+0x3f0ull*index+0x35c;if(!read(lane,current)||(current!=0&&current!=5))return;
 const uint32_t wanted=rail_lights(fit).count?5:0;if(current!=wanted)api->write(lane,&wanted,4);
}
bool install_rail_controls(HfMod* owner,uintptr_t game){
 if(rail_flash_cycle_next)return true;
 if(!api->code_matches(game+0x74d230,"48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20")||
    !api->code_matches(game+0x74d3d0,"48 89 5C 24 20 55 56 57 41 56 41 57 48 83 EC 40")||
    !api->code_matches(game+0x74d640,"40 53 41 54 48 83 EC 08 8B 15 E6 65 D3 02")||
    !api->code_matches(game+0x752cd4,"C7 83 5C 03 00 00 05 00 00 00")){api->log(owner,"AR-32 flashlight control compatibility pin failed; controls were not installed");return false;}
 rail_control_game=game;
 if(api->hook_ex(owner,game+0x74d230,reinterpret_cast<void*>(rail_flash_get),reinterpret_cast<void**>(&rail_flash_get_next),1200)||
    api->hook_ex(owner,game+0x74d640,reinterpret_cast<void*>(rail_flash_set),reinterpret_cast<void**>(&rail_flash_set_next),1200)||
    api->hook_ex(owner,game+0x74d3d0,reinterpret_cast<void*>(rail_flash_cycle),reinterpret_cast<void**>(&rail_flash_cycle_next),1200))return false;
 api->log(owner,"AR-32 rails: native flashlight Hold-R lane and mode routing installed");return true;
}
