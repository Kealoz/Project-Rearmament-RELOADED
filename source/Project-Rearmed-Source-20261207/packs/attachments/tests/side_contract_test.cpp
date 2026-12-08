#include <cassert>
#include <cstdio>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace test {
unsigned entities=0,attachments=0,fields=0;
HfWeaponCustomization native_row{};unsigned type_calls=0;
int get(uintptr_t at,void* out,size_t n){if(!at)return 1;memcpy(out,reinterpret_cast<void*>(at),n);return 0;}
void* type_record(uint64_t){++type_calls;return &native_row;}
uint64_t host(uint32_t id){return id==0x34d3d6e1u?rail_hosts[0].entity:0;}
uint64_t hash(const char* s){if(strstr(s,"rail_backed/flashlight"))return rail_backed_models[1];if(strstr(s,"rail_backed/laser"))return rail_backed_models[2];if(strstr(s,"muster_rail/flashlight"))return rail_models[1];if(strstr(s,"muster_rail/laser"))return rail_models[2];return 0x1234000000000000ull+attachments;}
uint64_t entity(HfMod*,const HfEntity* e){assert(e->own_all==1&&e->parts&&e->parts[0].from==0x84354339522c932dull);assert(e->base==0xe6b6467135035059ull||e->base==0x7441b048b94491fcull);assert(!strcmp(e->name,e->unit));entities++;return hash(e->name);}
uint32_t attachment(HfMod*,const HfAttachment* a){assert(a->weapon_count==1&&a->weapons[0]==0x34d3d6e1u);assert(a->base==rail_bases[0]||a->base==rail_bases[1]);assert(strstr(a->name,"armscompanies/rearmed/side_modules/muster/"));return 100u+attachments++;}
int field(HfMod*,uint64_t host,const HfField* f,const HfValue*){assert(host==rail_hosts[0].entity&&!strcmp(f->component,"WeaponCustomizationComponentData"));fields++;return 0;}
}
int main(){
 HfApi mock{};mock.weapon_entity=test::host;mock.add_entity=test::entity;mock.add_attachment=test::attachment;mock.resource_hash=test::hash;mock.set_field=test::field;mock.read=test::get;api=&mock;
 assert(register_rails(nullptr)&&test::entities==4&&test::attachments==6&&test::fields==0);
 assert(rail_host(0x34d3d6e1)&&!rail_host(0xaa035309)&&rail_host_nodes(rail_hosts[0].entity)==39&&!rail_host_nodes(0x34d3d6e100000000ull));
 rail_ready=true;rail_host_ready[0]=true;for(auto& side:rail_options)for(auto& o:side)o.bound=true;
 uint32_t items[8]{};assert(pack_side_choices(0xaa035309,0x3ff,items,8)==0);assert(pack_side_choices(0x34d3d6e1,30,items,8)==0);assert(pack_side_choices(0x34d3d6e1,1u<<6,items,8)==3);assert(pack_side_choices(0x34d3d6e1,(1u<<6)|(1u<<9),items,8)==6);assert(pack_side_choices(0x34d3d6e1,1u<<6,items,2)==0);
 assert(pack_side_list_mask(0x34d3d6e1,30)==30);stock_test_rows=1;stock_test_weapon=0x34d3d6e1;assert(pack_side_list_mask(0x34d3d6e1,30)==606&&pack_side_list_mask(0xaa035309,30)==30);
 std::array<unsigned char,88> config{};uint32_t count=4;memcpy(config.data(),&count,4);uint64_t keys[]={0x111,rail_options[0][1].key,0x222,rail_options[1][2].key};memcpy(config.data()+8,keys,sizeof keys);
 assert(select_rail_key(config,0,rail_options[0][2].key));uint64_t after[10]{};memcpy(after,config.data()+8,80);assert(after[0]==0x111&&after[1]==0x222&&after[2]==keys[3]&&after[3]==rail_options[0][2].key);auto before=config;assert(!select_rail_key(config,2,1)&&config==before);count=11;memcpy(config.data(),&count,4);before=config;assert(!select_rail_key(config,0,1)&&config==before);
 HfWeaponCustomization row{};row.slots[0]=1;row.slots[1]=2;row.slots[2]=3;row.slots[3]=4;row.defaults[0]=3;row.defaults[1]=0x80fbe63d;add_slot(row,6);add_slot(row,9);add_default(row,6,100);add_default(row,9,103);assert(row.defaults[0]==3&&row.defaults[1]==0x80fbe63d&&row.defaults[2]==6&&row.defaults[4]==9&&row.slots[4]==6&&row.slots[5]==9);auto slots=row;add_slot(row,6);assert(!memcmp(&row,&slots,sizeof row));
 // A preceding shared hook changes the immediate return address. Both the
 // native caller and another mod's forwarding caller must retain our slots.
 rail_next_type_record=test::type_record;rail_saved_slot_return=0x1036459;
 test::native_row=row;test::native_row.slots[4]=test::native_row.slots[5]=0;
 const auto original=test::native_row;
 for(auto caller:{uintptr_t(0x1036459),uintptr_t(0xdeadbeef)}){
  auto* view=static_cast<HfWeaponCustomization*>(rail_saved_type_at(rail_hosts[0].entity,caller));
  assert(view!=&test::native_row&&view->slots[4]==6&&view->slots[5]==9);
  assert(!memcmp(&test::native_row,&original,sizeof original));
 }
 assert(rail_saved_type_at(0xaa03530900000000ull,0xdeadbeef)==&test::native_row&&test::type_calls==3);
 test::native_row=row;assert(rail_saved_type_at(rail_hosts[0].entity,0xdeadbeef)==&test::native_row);
 rail_ready=false;assert(pack_side_choices(0x34d3d6e1,0x3ff,items,8)==0);puts("PASS: exact-host registration, independent side config, shared-hook startup validation, original row preservation, foreign forwarding and capacity guards");
}
