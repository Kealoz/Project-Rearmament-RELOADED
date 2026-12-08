from pathlib import Path
import json,re,sys
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129'
plan=json.loads((P/'host-plan.json').read_text());hosts=plan['hosts'];S=P/'attachments/src'
sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from sdk_hash import resource_hash as H

def change(path,old,new):
 t=path.read_text();assert old in t,(path,old[:100]);path.write_text(t.replace(old,new))

def options_for(t,expr):
 return t.replace('rail_options[side]',f'rail_options_for({expr})[side]').replace('rail_options[s]',f'rail_options_for({expr})[s]')

# Three fixed style groups fit the SDK's 16-host definition limit. Register
# only installed members; all weapon profiles still save independently.
# This keeps the rollout at eighteen choices rather than 156 definitions.
backed=0
for h in hosts:
 h['group']=0 if not h['style']else 1+backed//16
 if h['style']:backed+=1
defs=(S/'side_defs.inc').read_text();defs=defs.replace('RailOption rail_options[2][3]{};','')
defs=defs[:defs.index('struct RailHost')]+'''struct RailHost {const char* slug;uint64_t entity;uint32_t nodes,style;const wchar_t* dll;uint32_t group;};
constexpr RailHost rail_hosts[]={
'''+''.join('{"%s",0x%sull,%su,%su,L"%s_guns.dll",%su},\n'%(h['slug'],h['unit'],h['node_count'],h['style'],{'marin':'marin','royal':'royal'}.get(h['pack'],h['pack']),h['group'])for h in hosts)+'''};
RailOption rail_host_options[std::size(rail_hosts)][2][3]{};
[[maybe_unused]] auto& rail_options=rail_host_options[0]; // Stable Muster fixture/save identities.
bool rail_registered[std::size(rail_hosts)]{},rail_host_ready[std::size(rail_hosts)]{};
int rail_index(uint32_t id){for(unsigned i=0;i<std::size(rail_hosts);i++)if(uint32_t(rail_hosts[i].entity>>32)==id)return int(i);return -1;}
bool rail_host(uint32_t id){return rail_index(id)>=0;}
auto& rail_options_for(uint32_t id){const int i=rail_index(id);return rail_host_options[i>=0?i:0];}
bool rail_published(uint32_t id){const int i=rail_index(id);return i>=0&&rail_host_ready[i];}
uint32_t rail_host_nodes(uint64_t entity){const int i=rail_index(uint32_t(entity>>32));return i>=0&&rail_hosts[i].entity==entity?rail_hosts[i].nodes:0;}
constexpr uint64_t rail_backed_models[]={0,0x%016xull,0x%016xull};
const uint64_t* rail_models_for(uint64_t entity){const int i=rail_index(uint32_t(entity>>32));return i>=0&&rail_hosts[i].style?rail_backed_models:rail_models;}
bool rail_owned_model(uint64_t resource){return resource&&(resource==rail_models[1]||resource==rail_models[2]||resource==rail_backed_models[1]||resource==rail_backed_models[2]);}
'''%(H('armscompanies/shared/side_modules/rail_backed/flashlight'),H('armscompanies/shared/side_modules/rail_backed/laser'))
(S/'side_defs.inc').write_text(defs)

t=(S/'side_rails.inc').read_text();a=t.index('bool register_rails(');b=t.index('bool bind_rail_delta',a)
t=t[:a]+'''bool register_rails(HfMod* owner){
 const uint64_t donors[]={0xe6b6467135035059ull,0x7441b048b94491fcull};
 const char* models[][2]={{"armscompanies/shared/side_modules/muster_rail/flashlight","armscompanies/shared/side_modules/muster_rail/laser"},{"armscompanies/shared/side_modules/rail_backed/flashlight","armscompanies/shared/side_modules/rail_backed/laser"}};
 for(unsigned style=0;style<2;style++)for(unsigned i=0;i<2;i++){
  const HfEntityPart parts[]={{"UnitComponentData",0x84354339522c932dull},{nullptr,0}};
  HfEntity e{};e.size=sizeof e;e.base=donors[i];e.name=models[style][i];e.unit=e.name;e.own_all=1;e.parts=parts;
  if(api->add_entity(owner,&e)!=(style?rail_backed_models:rail_models)[i+1])return false;
 }
 const char* kinds[]={"none","flashlight","laser"};const char* labels[]={"Nothing","Flashlight","Laser"};
 const char* groups[]={"muster","rifles_rail_backed_1","rifles_rail_backed_2"};
 for(unsigned group=0;group<3;group++){
  uint32_t weapons[16]{};unsigned members[16]{},count=0;
  for(unsigned h=0;h<std::size(rail_hosts);h++){
   const auto& host=rail_hosts[h];const uint32_t weapon=uint32_t(host.entity>>32);
   if(host.group!=group||!api->weapon_entity||api->weapon_entity(weapon)!=host.entity)continue;
   if(count==16)return false;weapons[count]=weapon;members[count++]=h;
  }
  if(!count)continue;
  RailOption options[2][3]{};
  for(unsigned side=0;side<2;side++)for(unsigned kind=0;kind<3;kind++){
   const auto path=std::string("armscompanies/rearmed/side_modules/")+groups[group]+"/"+(side?"right/":"left/")+kinds[kind];
   HfAttachment a{};a.size=sizeof a;a.base=rail_bases[side];a.name=path.c_str();a.name_text=labels[kind];a.description="Independent side module. Other attachment selections are retained.";a.weapons=weapons;a.weapon_count=count;
   auto& o=options[side][kind];o.item=api->add_attachment(owner,&a);o.key=api->resource_hash(("hellforge/attachment/"+path).c_str());if(!o.item)return false;
  }
  for(unsigned i=0;i<count;i++){memcpy(rail_host_options[members[i]],options,sizeof options);rail_registered[members[i]]=true;}
 }
 return true;
}
'''+t[b:]
a=t.index('bool prepare_rails(');b=t.index('bool select_rail_key',a)
t=t[:a]+'''bool prepare_rails(HfMod* owner){
 const auto lookup=hf_fn_EntityDelta(owner);const auto item=hf_fn_AttachmentItemById(owner);
 size_t size=0;const auto game=api->module_base("game.dll",&size);uintptr_t world=0,table=0;uint64_t t[10]{};
 if(!lookup||!item||!game||size<0x346bfa0||!read(game+0x346bf98,world)||!read(world+0xf12e98,table)||!read(table,t)||!t[4]||!t[6]||!t[8]||t[5]>1000000||t[7]>1000000||t[9]>64*1024*1024)return false;
 bool complete=true;
 using Ready=int(*)(uint32_t);
 for(unsigned h=0;h<std::size(rail_hosts);h++){
  if(!rail_registered[h]||rail_host_ready[h])continue;
  const auto& host=rail_hosts[h];const auto module=GetModuleHandleW(host.dll);
  const auto ready=module?reinterpret_cast<Ready>(GetProcAddress(module,"rearmed_side_host_ready_v1")):nullptr;
  if(!ready||!ready(uint32_t(host.entity>>32))){complete=false;continue;}
  const auto models=rail_models_for(host.entity);bool bound=true;
  for(unsigned side=0;side<2;side++)for(unsigned kind=0;kind<3;kind++){
   auto& o=rail_host_options[h][side][kind];if(!o.bound)o.bound=bind_rail_delta(o,rail_bases[side],side?152u:144u,models[kind],t,lookup,item);bound&=o.bound;
  }
  if(!bound){complete=false;continue;}
  const auto row=reinterpret_cast<uintptr_t>(customization_record(host.entity));HfWeaponCustomization before{},after{},check{};
  if(!read(row,before)){complete=false;continue;}after=before;
  for(unsigned side=0;side<2;side++){add_slot(after,rail_slots[side]);add_default(after,rail_slots[side],rail_host_options[h][side][0].item);}
  if(std::find(std::begin(after.slots),std::end(after.slots),6u)==std::end(after.slots)||std::find(std::begin(after.slots),std::end(after.slots),9u)==std::end(after.slots)){complete=false;continue;}
  if(api->write(row,&after,sizeof after)||!read(row,check)||memcmp(&check,&after,sizeof after)){api->write(row,&before,sizeof before);complete=false;continue;}
  rail_host_ready[h]=true;rail_ready=true;api->log(owner,"Rifle side modules: %s ready (%s)",host.slug,host.style?"rail-backed":"existing rails");
 }
 return complete;
}
'''+t[b:]
# Selection lists are host-specific, not a shared universal list.
t=t.replace('bool select_rail_key(std::array<unsigned char,88>& config,unsigned side,uint64_t wanted)','bool select_rail_key(std::array<unsigned char,88>& config,unsigned side,uint64_t wanted,uint32_t weapon=0x34d3d6e1u)')
a=t.index('bool select_rail_key');b=t.index('struct RailView',a);t=t[:a]+options_for(t[a:b],'weapon')+t[b:]
a=t.index('bool remember_rail_config');b=t.index('std::array<RailView',a);t=t[:a]+options_for(t[a:b],'uint32_t(view.base>>32)')+t[b:]
t=t.replace('select_rail_key(config,side,view.chosen[side])','select_rail_key(config,side,view.chosen[side],uint32_t(base>>32))')
a=t.index('uint32_t rail_selected_slot(');b=t.index('void rail_list_update(',a);t=t[:a]+options_for(t[a:b],'uint32_t(base>>32)')+t[b:]
t=t.replace('rail_options_for(uint32_t(base>>32))[s][0].key))','rail_options_for(uint32_t(base>>32))[s][0].key,uint32_t(base>>32)))')
t=t.replace('!rail_host(uint32_t(base>>32))','!rail_published(uint32_t(base>>32))').replace('!rail_host(weapon)','!rail_published(weapon)')
(S/'side_rails.inc').write_text(t)

t=(S/'side_module.cpp').read_text();a=t.index('bool side_host_verified()');b=t.index('void side_loaded',a);t=t[:a]+t[b:]
t=t.replace('namespace {','extern "C" void pack_menu_reset(void);\nnamespace {',1)
t=t.replace('side_installed&&side_host_verified()&&','side_installed&&')
t=t.replace('void side_entities(HfMod*,HfEvent,void*){rail_ready=false;','void side_entities(HfMod*,HfEvent,void*){rail_ready=false;for(auto& ready:rail_host_ready)ready=false;')
t=t.replace('!rail_host(weapon)||!out','!rail_published(weapon)||!out').replace('for(const auto& o:rail_options[side])','for(const auto& o:rail_options_for(weapon)[side])')
t=t.replace('&&rail_host(weapon)?','&&rail_published(weapon)?').replace('Rearmed Muster side modules','Rearmed rifle side modules')
(S/'side_module.cpp').write_text(t)

t=(S/'side_runtime.inc').read_text().replace('(resource==rail_models[1]||resource==rail_models[2])','rail_owned_model(resource)')
t=t.replace('!rail_runtime_host(resource)||!read','!rail_runtime_host(resource)||!rail_published(uint32_t(resource>>32))||!read')
t=t.replace('rail_options[side][k]','rail_options_for(uint32_t(resource>>32))[side][k]')
t=t.replace('ref!=rail_models[1]&&ref!=rail_models[2]','!rail_owned_model(ref)')
t=t.replace('rail_models[kind]','rail_models_for(fit.resource)[kind]').replace('rail_models[fit.kind[side]]','rail_models_for(fit.resource)[fit.kind[side]]')
(S/'side_runtime.inc').write_text(t)
change(S/'side_controls.inc','(owned&&resource!=rail_models[1])','(owned&&resource!=rail_models[1]&&resource!=rail_backed_models[1])')
change(S/'side_ui.inc','&&rail_host(uint32_t(base>>32))?','&&rail_published(uint32_t(base>>32))?')
change(S/'side_ui.inc','&&rail_host(weapon)','&&rail_published(weapon)')
change(S/'side_rails.inc','rail_host_ready[h]=true;rail_ready=true;','rail_host_ready[h]=true;rail_ready=true;pack_menu_reset();')
change(S/'menu.c','weapon==0xcc610058u&&mask==0x3e','weapon==0xcc610058u&&(mask&~0x240u)==0x3e')
print('Shared controller generalized for',len(hosts),'independent optional hosts; two shared visual styles')
(P/'host-plan.json').write_text(json.dumps(plan,indent=2))
