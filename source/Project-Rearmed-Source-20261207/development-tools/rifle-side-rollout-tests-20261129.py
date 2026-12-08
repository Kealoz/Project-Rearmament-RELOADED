from pathlib import Path
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';T=P/'attachments/tests'
p=T/'side_contract_test.cpp';t=p.read_text()
t=t.replace('uint64_t hash(const char* s){','uint64_t host(uint32_t id){return id==0x34d3d6e1u?rail_hosts[0].entity:0;}\nuint64_t hash(const char* s){if(strstr(s,"rail_backed/flashlight"))return rail_backed_models[1];if(strstr(s,"rail_backed/laser"))return rail_backed_models[2];')
t=t.replace('mock.add_entity=test::entity;','mock.weapon_entity=test::host;mock.add_entity=test::entity;').replace('test::entities==2&&test::attachments==6&&test::fields==10','test::entities==4&&test::attachments==6&&test::fields==0')
t=t.replace('rail_ready=true;','rail_ready=true;rail_host_ready[0]=true;');p.write_text(t)
p=T/'side_preview_test.cpp';t=p.read_text().replace('rail_ready=true;','rail_ready=true;rail_host_ready[0]=true;');p.write_text(t)
(T/'side_rollout_test.cpp').write_text(r'''#include <cassert>
#include <cstdio>
#include <set>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace fixture {
std::set<uint32_t> installed,seen;
unsigned entities=0,attachments=0;
uint64_t host(uint32_t id){for(const auto& h:rail_hosts)if(uint32_t(h.entity>>32)==id&&installed.count(id))return h.entity;return 0;}
uint64_t hash(const char* path){
 const char* names[]={"armscompanies/shared/side_modules/muster_rail/flashlight","armscompanies/shared/side_modules/muster_rail/laser","armscompanies/shared/side_modules/rail_backed/flashlight","armscompanies/shared/side_modules/rail_backed/laser"};
 const uint64_t keys[]={rail_models[1],rail_models[2],rail_backed_models[1],rail_backed_models[2]};
 for(unsigned i=0;i<4;i++)if(!strcmp(path,names[i]))return keys[i];
 uint64_t h=14695981039346656037ull;for(;*path;path++)h=(h^uint8_t(*path))*1099511628211ull;return h;
}
uint64_t entity(HfMod*,const HfEntity* e){assert(e->own_all&&e->unit&&!strcmp(e->name,e->unit));entities++;return hash(e->name);}
uint32_t attachment(HfMod*,const HfAttachment* a){assert(a->weapon_count>=1&&a->weapon_count<=16);for(unsigned i=0;i<a->weapon_count;i++){assert(installed.count(a->weapons[i]));seen.insert(a->weapons[i]);}assert(a->base==rail_bases[0]||a->base==rail_bases[1]);return 100+attachments++;}
int read(uintptr_t p,void* out,size_t n){if(!p)return 1;memcpy(out,(void*)p,n);return 0;}
}
int main(){
 HfApi mock{};mock.weapon_entity=fixture::host;mock.resource_hash=fixture::hash;mock.add_entity=fixture::entity;mock.add_attachment=fixture::attachment;mock.read=fixture::read;api=&mock;
 // A single installed manufacturer must not request absent hosts.
 for(const auto& h:rail_hosts)if(!wcscmp(h.dll,L"marin_guns.dll"))fixture::installed.insert(uint32_t(h.entity>>32));
 assert(fixture::installed.size()>1&&register_rails(nullptr));assert(fixture::entities==4&&fixture::attachments==6&&fixture::seen==fixture::installed);
 unsigned backed=0,direct=0;std::set<uint64_t> exact,keys;std::set<unsigned> groups;
 for(unsigned h=0;h<std::size(rail_hosts);h++){
  const auto& host=rail_hosts[h];assert(exact.insert(host.entity).second&&rail_host_nodes(host.entity)==host.nodes&&rail_host_nodes(host.entity^1ull)==0);
  if(host.style){backed++;assert(rail_models_for(host.entity)==rail_backed_models);}else{direct++;assert(rail_models_for(host.entity)==rail_models);}
  assert(rail_registered[h]==bool(fixture::installed.count(uint32_t(host.entity>>32))));
  if(rail_registered[h]&&groups.insert(host.group).second)for(auto& side:rail_host_options[h])for(auto& o:side)if(o.item)assert(keys.insert(o.key).second);
 }
 assert(direct==4&&backed+direct==26&&rail_owned_model(rail_backed_models[1])&&!rail_owned_model(0)&&!rail_owned_model(1));
 rail_ready=true;uint32_t out[8]{};const uint32_t first=uint32_t(rail_hosts[1].entity>>32),second=uint32_t(rail_hosts[2].entity>>32);
 assert(!pack_side_choices(first,0x3ff,out,8));rail_host_ready[1]=true;
 for(auto& side:rail_host_options[1])for(auto& o:side)o.bound=true;
 assert(pack_side_choices(first,0x3ff,out,8)==6&&!pack_side_choices(second,0x3ff,out,8)&&!pack_side_choices(0xaa035309,0x3ff,out,8));
 rail_host_ready[2]=true;for(auto& side:rail_host_options[2])for(auto& o:side)o.bound=true;
 uint32_t other[8]{};assert(pack_side_choices(second,0x3ff,other,8)==6);assert(!memcmp(out,other,6*4)); // Same visual group; profiles remain per-weapon.
 // Per-host select/remove preserves the opposite side and native choices.
 std::array<unsigned char,88> config{};uint32_t count=4;memcpy(config.data(),&count,4);
 uint64_t selected[]={0xabc,rail_host_options[1][0][1].key,0xdef,rail_host_options[1][1][2].key};memcpy(config.data()+8,selected,sizeof selected);
 assert(select_rail_key(config,0,rail_host_options[1][0][0].key,first));uint64_t result[10]{};memcpy(result,config.data()+8,80);
 assert(result[0]==0xabc&&result[1]==0xdef&&result[2]==selected[3]&&result[3]==rail_host_options[1][0][0].key);
 assert(rail_selected_slot(rail_hosts[1].entity,out[2],1)==6&&rail_selected_slot(0xaa03530900000000ull,out[2],1)==1);
 fixture::entities=fixture::attachments=0;fixture::seen.clear();for(const auto& h:rail_hosts)fixture::installed.insert(uint32_t(h.entity>>32));
 assert(register_rails(nullptr)&&fixture::attachments==18&&fixture::entities==4&&fixture::seen==fixture::installed);
 puts("PASS: optional manufacturers, 26 exact hosts, no foreign leaks, four shared visual assets, independent readiness/save/selection and no SDK host-cap overflow");
}
''')
for p in T.glob('side_*test.cpp'):
 t=p.read_text()
 if 'void pack_menu_reset(void){}'not in t:
  marker='extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}'
  assert marker in t;t=t.replace(marker,marker+'\nextern "C" void pack_menu_reset(void){}');p.write_text(t)
print('Prepared existing regressions and new multi-manufacturer/mixed-style fixture')
