from pathlib import Path
import re
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';T=P/'attachments/tests';R=P/'trailblazer-reference/tests'
control=(R/'rail_control_test.cpp').read_text().replace('#include "../src/trailblazer.cpp"','#include "../src/side_module.cpp"\n#include <vector>\nnamespace gdi {template<class T>T get(const unsigned char* p,size_t off){T v;memcpy(&v,p+off,sizeof v);return v;}}\nextern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}\nextern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}').replace('0xa679ea4e0fa10b8full','0x34d3d6e1cecf1bddull')
(T/'side_control_test.cpp').write_text(control)
(T/'side_contract_test.cpp').write_text('''#include <cassert>
#include <cstdio>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
namespace test {
unsigned entities=0,attachments=0,fields=0;
uint64_t hash(const char* s){if(strstr(s,"muster_rail/flashlight"))return rail_models[1];if(strstr(s,"muster_rail/laser"))return rail_models[2];return 0x1234000000000000ull+attachments;}
uint64_t entity(HfMod*,const HfEntity* e){assert(e->own_all==1&&e->parts&&e->parts[0].base==0x84354339522c932dull);assert(e->base==0xe6b6467135035059ull||e->base==0x7441b048b94491fcull);assert(!strcmp(e->name,e->unit));entities++;return hash(e->name);}
uint32_t attachment(HfMod*,const HfAttachment* a){assert(a->weapon_count==1&&a->weapons[0]==0x34d3d6e1u);assert(a->base==rail_bases[0]||a->base==rail_bases[1]);assert(strstr(a->name,"armscompanies/rearmed/side_modules/muster/"));return 100u+attachments++;}
int field(HfMod*,uint64_t host,const HfField* f,const HfValue*){assert(host==rail_hosts[0].entity&&!strcmp(f->component,"WeaponCustomizationComponentData"));fields++;return 0;}
}
int main(){
 HfApi mock{};mock.add_entity=test::entity;mock.add_attachment=test::attachment;mock.resource_hash=test::hash;mock.set_field=test::field;api=&mock;
 assert(register_rails(nullptr)&&test::entities==2&&test::attachments==6&&test::fields==10);
 assert(rail_host(0x34d3d6e1)&&!rail_host(0xaa035309)&&rail_host_nodes(rail_hosts[0].entity)==39&&!rail_host_nodes(0x34d3d6e100000000ull));
 rail_ready=true;for(auto& side:rail_options)for(auto& o:side)o.bound=true;
 uint32_t items[8]{};assert(pack_side_choices(0xaa035309,0x3ff,items,8)==0);assert(pack_side_choices(0x34d3d6e1,30,items,8)==0);assert(pack_side_choices(0x34d3d6e1,1u<<6,items,8)==3);assert(pack_side_choices(0x34d3d6e1,(1u<<6)|(1u<<9),items,8)==6);assert(pack_side_choices(0x34d3d6e1,1u<<6,items,2)==0);
 assert(pack_side_list_mask(0x34d3d6e1,30)==30);stock_test_rows=1;stock_test_weapon=0x34d3d6e1;assert(pack_side_list_mask(0x34d3d6e1,30)==606&&pack_side_list_mask(0xaa035309,30)==30);
 std::array<unsigned char,88> config{};uint32_t count=4;memcpy(config.data(),&count,4);uint64_t keys[]={0x111,rail_options[0][1].key,0x222,rail_options[1][2].key};memcpy(config.data()+8,keys,sizeof keys);
 assert(select_rail_key(config,0,rail_options[0][2].key));uint64_t after[10]{};memcpy(after,config.data()+8,80);assert(after[0]==0x111&&after[1]==0x222&&after[2]==keys[3]&&after[3]==rail_options[0][2].key);auto before=config;assert(!select_rail_key(config,2,1)&&config==before);count=11;memcpy(config.data(),&count,4);before=config;assert(!select_rail_key(config,0,1)&&config==before);
 HfWeaponCustomization row{};row.slots[0]=1;row.slots[1]=2;row.slots[2]=3;row.slots[3]=4;row.defaults[0]=3;row.defaults[1]=0x80fbe63d;add_slot(row,6);add_slot(row,9);add_default(row,6,100);add_default(row,9,103);assert(row.defaults[0]==3&&row.defaults[1]==0x80fbe63d&&row.defaults[2]==6&&row.defaults[4]==9&&row.slots[4]==6&&row.slots[5]==9);auto slots=row;add_slot(row,6);assert(!memcmp(&row,&slots,sizeof row));
 rail_ready=false;assert(pack_side_choices(0x34d3d6e1,0x3ff,items,8)==0);puts("PASS: exact-host registration, no vanilla/foreign offers, independent side config, existing selection preservation, capacity guards and startup masking");
}
''')
(P/'checks/side_stub.c').write_text('''#include "hellforge_mod.h"
int pack_side_init(const HfApi* a,HfMod* m){(void)a;(void)m;return 1;}
unsigned pack_side_choices(uint32_t a,uint32_t b,uint32_t* c,unsigned d){(void)a;(void)b;(void)c;(void)d;return 0;}
uint32_t pack_side_list_mask(uint32_t a,uint32_t b){(void)a;return b;}
''')
p=P/'marlon/src/menu_policies.h';t=p.read_text();t,n=re.subn(r'(\{0x34d3d6e1u,0x[0-9a-f]+u,)30u,',r'\g<1>606u,',t);assert n==1;p.write_text(t)
print('Prepared exact-host contract and native flashlight routing tests')
