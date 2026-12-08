// Creates owned rail entities after assembly,
// never asks the magazine animation code to own or hide their models.
#include "hellforge_globals.h"
struct RailLive { uint32_t id=0,unit=0,kind[2]{},child[2]{},waits=0; uint64_t resource=0; bool waiting=false; unsigned char paint[40]{}; };
std::array<RailLive,128> rail_live{};
HfFn_ApplySpawnDeltas rail_runtime_next=nullptr;
HfFn_WeaponCustomizationRecord rail_runtime_record=nullptr;
HfFn_EntityDescriptor rail_descriptor=nullptr;
HfFn_RequestEntitySpawn rail_spawn=nullptr;
HfFn_RemoveEntity rail_remove=nullptr;
HfFn_UnitFromHandle rail_unit=nullptr;
HfFn_UnitResourceName rail_resource_name=nullptr;
HfFn_WorldLinkUnitHandles rail_link=nullptr;
HfFn_UnitHasNode rail_has_node=nullptr;
HfFn_UnitNode rail_node=nullptr;
HfFn_CanGetResource rail_available=nullptr;
bool rail_runtime_host(uint64_t resource){
 return rail_host_nodes(resource)!=0;
}
using RailPaintFn=void(*)(const void*,uint32_t);
RailPaintFn rail_paint_next=nullptr;
void rail_paint_child(const RailLive& fit,unsigned side){
 if(!rail_paint_next||!fit.child[side]||!fit.kind[side])return;
 const auto d=uintptr_t(rail_descriptor(fit.child[side]));uint64_t resource=0;uint32_t id=0,unit=0;
 const uint64_t expected=rail_models_for(fit.resource)[fit.kind[side]];
 if(!d||!read(d,resource)||resource!=expected||!read(d+8,id)||id!=fit.child[side]||!read(d+12,unit)||!unit||!rail_unit(unit))return;
 uint32_t aliases[5];const unsigned n=side_paint_slots(expected,aliases);
 for(unsigned i=0;i<n;i++){unsigned char paint[40];memcpy(paint,fit.paint,40);memcpy(paint,&aliases[i],4);rail_paint_next(paint,unit);}
}
void rail_paint_apply(const void* paint,uint32_t unit){
 rail_paint_next(paint,unit);unsigned char snapshot[40];uint32_t name=0;
 if(!paint||!read(uintptr_t(paint),snapshot,sizeof snapshot))return;memcpy(&name,snapshot,4);if(name!=0x7c4a4a11)return;
 for(auto& fit:rail_live)if(fit.id&&fit.unit==unit&&rail_published(uint32_t(fit.resource>>32))){
  const auto d=uintptr_t(rail_descriptor(fit.id));uint64_t resource=0;uint32_t id=0,current=0;
  if(!d||!read(d,resource)||resource!=fit.resource||!read(d+8,id)||id!=fit.id||!read(d+12,current)||current!=unit)continue;
  if(memcmp(fit.paint,snapshot,40)){memcpy(fit.paint,snapshot,40);for(unsigned side=0;side<2;side++)rail_paint_child(fit,side);}
 }
}
#include "side_controls.inc"
void rail_remove_owned(void* world,uint32_t id){
 if(!id)return;const auto desc=uintptr_t(rail_descriptor(id));uint64_t resource=0;uint32_t found=0;
 if(desc&&read(desc,resource)&&rail_owned_model(resource)&&read(desc+8,found)&&found==id)rail_remove(world,id);
}
void rail_runtime_apply(void* world,uint8_t* descriptor,void* third,void* list){
 rail_runtime_next(world,descriptor,third,list);
 static unsigned trace=0;uint64_t diagnostic_resource=0;if(descriptor&&read(uintptr_t(descriptor),diagnostic_resource)&&rail_runtime_host(diagnostic_resource)&&trace++<24)api->log(mod,"Side diagnostic assembly: host %016llx descriptor %llx list %llx",static_cast<unsigned long long>(diagnostic_resource),static_cast<unsigned long long>(uintptr_t(descriptor)),static_cast<unsigned long long>(uintptr_t(list)));
 uint64_t resource=0;uint32_t id=0,count=0;uint64_t keys[10]{};
 if(!rail_ready||!descriptor||!list||!read(uintptr_t(descriptor),resource)||!rail_runtime_host(resource)||!rail_published(uint32_t(resource>>32))||!read(uintptr_t(descriptor)+8,id)||!id||!read(uintptr_t(list),count)||count>10||(count&&!read(uintptr_t(list)+8,keys,count*8)))return;
 const auto row=uintptr_t(rail_runtime_record(descriptor));uint32_t size=0;const auto shared=api->component_record("WeaponCustomizationComponentData",resource,&size);
 if(!row||!shared||row==shared||size!=sizeof(HfWeaponCustomization))return;
 uint32_t kinds[2]{};for(unsigned side=0;side<2;side++)for(unsigned k=1;k<3;k++)for(unsigned j=0;j<count;j++)if(keys[j]==rail_options_for(uint32_t(resource>>32))[side][k].key)kinds[side]=k;
 for(unsigned side=0;side<2;side++)if(!rail_side_available(uint32_t(resource>>32),side))kinds[side]=0;
 // Delta placeholders are consumed here, before native unit assembly runs.
 uint64_t refs[2]{};if(!read(row+144,refs))return;
 for(auto ref:refs)if(ref&&!rail_owned_model(ref))return;
 const uint64_t zero[2]{};if(api->write(row+144,zero,sizeof zero))return;
 RailLive* fit=nullptr;for(auto& r:rail_live)if(r.id==id){fit=&r;break;}
 if(!fit)for(auto& r:rail_live)if(!r.id){fit=&r;break;}
 if(!fit){api->log(mod,"Rail prototype: live weapon capacity exhausted");return;}
 unsigned char paint_row[600]{};if(read(row,paint_row,sizeof paint_row))side_body_paint(paint_row,fit->paint);
 fit->id=id;fit->resource=resource;fit->kind[0]=kinds[0];fit->kind[1]=kinds[1];fit->waiting=true;fit->waits=0;
 api->log(mod,"Rail prototype: queued host %u resource %016llx left %u right %u",id,static_cast<unsigned long long>(resource),kinds[0],kinds[1]);
}
void rail_runtime_tick(HfMod* owner,float,void*){
 static ULONGLONG next=0;const auto now=GetTickCount64();if(now<next)return;next=now+100;
 if(!rail_runtime_next||!rail_ready||!api->game_state)return;const auto state=api->game_state(owner);if(state!=HF_STATE_SHIP&&state!=HF_STATE_MISSION)return;
 auto* world=hf_global_EntityManager(owner);if(!world)return;
 for(auto& fit:rail_live){
  if(!fit.id)continue;const auto desc=uintptr_t(rail_descriptor(fit.id));uint64_t resource=0;uint32_t id=0,unit=0;
  const bool alive=desc&&read(desc,resource)&&read(desc+8,id)&&id==fit.id&&resource==fit.resource&&read(desc+12,unit)&&unit&&rail_unit(unit);
  if(!alive){if(fit.waiting&&!fit.unit&&++fit.waits<100)continue;for(auto child:fit.child)rail_remove_owned(world,child);fit={};continue;}
  if(!fit.waiting&&fit.unit==unit){rail_control_refresh(fit);continue;}
  const auto object=uintptr_t(rail_unit(unit));uintptr_t engine_world=0;if(!object||!read(object+0x18,engine_world)||!engine_world)continue;
  bool resident=true;for(auto kind:fit.kind)if(kind&&!rail_available(api->resource_hash("unit"),rail_models_for(fit.resource)[kind]))resident=false;
  if(!resident){if(++fit.waits<100)continue;api->log(owner,"Rail prototype: host %u rail asset did not become resident; spawn skipped",fit.id);fit.waiting=false;fit.unit=unit;continue;}
  for(unsigned side=0;side<2;side++){
   if(fit.child[side]){rail_remove_owned(world,fit.child[side]);fit.child[side]=0;}
   if(!fit.kind[side])continue;
   const uint32_t name=side?0xff60dc32u:0x23569738u;if(!rail_has_node(unit,name))continue;
   const auto node=rail_node(unit,name);if(node>=rail_host_nodes(fit.resource))continue;
   alignas(16) std::array<unsigned char,0x8a0> context{};memcpy(context.data()+0x7b0,&fit.id,4);
   alignas(16) std::array<unsigned char,0x58> request{};request[0]=1;const uint32_t none=0x7fff;memcpy(request.data()+4,&none,4);
   const float pose[]={1.f,0.f,0.f,0.f,0.f,1.f,0.f,0.f,0.f,0.f,1.f,0.f,0.f,0.f,0.f,1.f};memcpy(request.data()+8,pose,sizeof pose);
   const auto ctx=uintptr_t(context.data());memcpy(request.data()+0x48,&ctx,8);uint32_t made=0;rail_spawn(&made,rail_models_for(fit.resource)[fit.kind[side]],request.data());
   const auto child=uintptr_t(rail_descriptor(made));uint32_t child_unit=0;uint64_t child_resource=0;
   if(!made||!child||!read(child,child_resource)||child_resource!=rail_models_for(fit.resource)[fit.kind[side]]||!read(child+12,child_unit)||!child_unit||!rail_unit(child_unit)){rail_remove_owned(world,made);continue;}
   if(rail_resource_name&&rail_resource_name(child_unit)!=child_resource){api->log(owner,"Side module spawn: actual model differs from owned entity; child removed");rail_remove_owned(world,made);continue;}
   rail_link(reinterpret_cast<void*>(engine_world),child_unit,0,unit,node);fit.child[side]=made;rail_paint_child(fit,side);
   api->log(owner,"Rail prototype: host %u unit %u side %u kind %u child %u unit %u node %u",fit.id,unit,side,fit.kind[side],made,child_unit,node);
  }
  fit.unit=unit;fit.waiting=false;rail_control_refresh(fit);
 }
}
SidePrerequisite rail_runtime_prerequisite(HfMod* owner){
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
bool install_rail_runtime(HfMod* owner){
 if(rail_runtime_next)return true;
 rail_runtime_record=hf_fn_WeaponCustomizationRecord(owner);rail_descriptor=hf_fn_EntityDescriptor(owner);rail_spawn=hf_fn_RequestEntitySpawn(owner);rail_remove=hf_fn_RemoveEntity(owner);rail_unit=hf_fn_UnitFromHandle(owner);rail_resource_name=hf_fn_UnitResourceName(owner);rail_link=hf_fn_WorldLinkUnitHandles(owner);rail_available=hf_fn_CanGetResource(owner);
 if(rail_runtime_prerequisite(owner)!=SidePrerequisite::ready)return false;
 const auto apply=hf_fn_ApplySpawnDeltas(owner);if(!apply||!rail_runtime_record||!rail_descriptor||!rail_spawn||!rail_remove||!rail_unit||!rail_link||!rail_has_node||!rail_node||!rail_available){api->log(owner,"Rail runtime API availability: apply %u record %u descriptor %u spawn %u remove %u unit %u link %u has-node %u node %u available %u",!!apply,!!rail_runtime_record,!!rail_descriptor,!!rail_spawn,!!rail_remove,!!rail_unit,!!rail_link,!!rail_has_node,!!rail_node,!!rail_available);return false;}
 size_t size=0;const auto game=api->module_base("game.dll",&size);
 if(!game||size<0x5740c7||uintptr_t(apply)!=game+0x5740b0||!api->code_matches(game+0x5740b0,"4C 8B DC 4D 89 4B 20 4D 89 43 18 55 41 54 41 55 48 8B EC 48 83 EC 70")){api->log(owner,"Rail runtime assembly pin failed: address %llx game %llx",static_cast<unsigned long long>(uintptr_t(apply)),static_cast<unsigned long long>(game));return false;}
 if(api->hook_ex(owner,uintptr_t(apply),reinterpret_cast<void*>(rail_runtime_apply),reinterpret_cast<void**>(&rail_runtime_next),1200))return false;
 if(api->code_matches(game+0x6eb330,"40 57 41 56 48 83 EC 28 83 39 00 8B FA 4C 8B F1")&&api->code_matches(game+0x6eb429,"48 8B 05 D8 AE C3 02 4C 8B C3 BA 68 29 66 7E")){
  if(api->hook_ex(owner,game+0x6eb330,reinterpret_cast<void*>(rail_paint_apply),reinterpret_cast<void**>(&rail_paint_next),200))rail_paint_next=nullptr;
 }
 api->log(owner,"Side module native paint bridge: %s",rail_paint_next?"installed":"unavailable");
 return install_rail_controls(owner,game);
}
