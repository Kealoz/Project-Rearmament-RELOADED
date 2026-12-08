struct RailOption {uint32_t item=0;uint64_t key=0;bool bound=false;};

constexpr uint32_t rail_slots[]={6u,9u},rail_bases[]={0x5cd7f1bfu,0x7e7d4eeeu};
constexpr uint64_t rail_models[]={0,0x098d37dfa9b3f957ull,0x1edb27a44ac2de20ull};
bool rail_ready=false;
// Native refresh reloads the saved profile before queuing. Keep this one
// synchronous preview request independent of that older saved selection.
thread_local uint64_t rail_forced_base=0;
thread_local uint32_t rail_forced_lane=0;
thread_local std::array<unsigned char,88> rail_forced_config{};
std::atomic<unsigned> rail_page{0};
void rail_preview_choice(void*,uint32_t,uint32_t);
uint32_t rail_selected_slot(uint64_t,uint32_t,uint32_t);
struct RailHost {const char* slug;uint64_t entity;uint32_t nodes,style;const wchar_t* dll;uint32_t group;};
constexpr RailHost rail_hosts[]={
{"muster",0x34d3d6e1cecf1bddull,39u,0u,L"marlon_guns.dll",0u},
{"ar52_reclaimer",0xcc610058daaed656ull,46u,1u,L"marin_guns.dll",1u},
{"fal_battle_rifle",0x58cf163edbd094aeull,39u,1u,L"marin_guns.dll",1u},
{"sar50_whisperer",0xe9204e8fe93de2d4ull,40u,1u,L"marin_guns.dll",1u},
{"br36_inflictor",0x8c743a9493006347ull,39u,1u,L"marin_guns.dll",1u},
{"hellhound",0x086b94e6f9a1ebcdull,38u,1u,L"marin_guns.dll",1u},
{"ar25gl_obliterator",0x2bbafa8fab068a7cull,41u,1u,L"marin_guns.dll",1u},
{"sar38_oppressor",0xe6e04ccf264c08bcull,40u,1u,L"marin_guns.dll",1u},
{"ar24_custodian",0xfb14480da260ef38ull,45u,1u,L"marin_guns.dll",1u},
{"br70_mandate",0x3555d546fb7052f3ull,40u,1u,L"marin_guns.dll",1u},
{"br36c_inflictor",0x21dc68bbc1916d44ull,39u,1u,L"marin_guns.dll",1u},
{"br62h",0x384e85bb6b07a94eull,40u,1u,L"marin_guns.dll",1u},
{"jar5c",0xc2d8d9e2820bb13dull,40u,1u,L"marin_guns.dll",1u},
{"carbine",0xffa15058655ea155ull,45u,1u,L"marlon_guns.dll",1u},
{"dominator_barrett",0x61ff5d97fa7ffb26ull,40u,0u,L"marlon_guns.dll",0u},
{"quorum",0x42805ecb50b33d53ull,44u,1u,L"marlon_guns.dll",1u},
{"liberator",0x96af27bce4880e26ull,45u,1u,L"marlon_guns.dll",1u},
{"tenderizer",0x94560608db4c3d66ull,40u,1u,L"marlon_guns.dll",1u},
{"covenant",0xd34c1be9c9a032e5ull,42u,0u,L"marlon_guns.dll",0u},
{"ar23l_legacy",0x7e98e706c3042017ull,42u,1u,L"royal_guns.dll",2u},
{"ar23lgl_legacy",0x5acc800c4bf09dd2ull,42u,1u,L"royal_guns.dll",2u},
{"detainment",0x2831d409798274b4ull,40u,1u,L"freelancer_guns.dll",2u},
{"redline",0x115ff18552991e55ull,46u,1u,L"freelancer_guns.dll",2u},
{"justice",0x703760d5dd0dce89ull,47u,0u,L"flash_guns.dll",0u},
{"shredder",0x4ba326103a1fc4d1ull,39u,1u,L"flash_guns.dll",2u},
{"executioner",0x669317371a840d60ull,39u,1u,L"flash_guns.dll",2u},
{"smg45_insinuator",0xca6c090fdc902efdull,41u,1u,L"marin_guns.dll",2u},
{"smg45gl_insinuator",0xaddf5209ce78015dull,41u,1u,L"marin_guns.dll",2u},
{"swp45_reprisal",0x8a64ef8de6323e78ull,42u,1u,L"marlon_guns.dll",2u},
{"mp5k_sidearm",0xdd643a424bec3015ull,40u,1u,L"marlon_guns.dll",2u},
{"mp9s_warden",0x6e3e3751861f09abull,40u,1u,L"marlon_guns.dll",2u},
{"reprimand_pdw",0xe4f61bafd58d76a6ull,41u,0u,L"marlon_guns.dll",0u},
{"hunter",0x6cd425526a5f5123ull,37u,1u,L"flash_guns.dll",2u},
{"guard",0x8fef7bd4c39fee0dull,43u,1u,L"flash_guns.dll",2u},
};
RailOption rail_host_options[std::size(rail_hosts)][2][3]{};
[[maybe_unused]] auto& rail_options=rail_host_options[0]; // Stable Muster fixture/save identities.
bool rail_registered[std::size(rail_hosts)]{},rail_host_ready[std::size(rail_hosts)]{};
int rail_index(uint32_t id){for(unsigned i=0;i<std::size(rail_hosts);i++)if(uint32_t(rail_hosts[i].entity>>32)==id)return int(i);return -1;}
[[maybe_unused]] bool rail_host(uint32_t id){return rail_index(id)>=0;}
auto& rail_options_for(uint32_t id){const int i=rail_index(id);return rail_host_options[i>=0?i:0];}
bool rail_published(uint32_t id){const int i=rail_index(id);return i>=0&&rail_host_ready[i];}
uint32_t rail_host_nodes(uint64_t entity){const int i=rail_index(uint32_t(entity>>32));return i>=0&&rail_hosts[i].entity==entity?rail_hosts[i].nodes:0;}
constexpr uint64_t rail_backed_models[]={0,0x762a710b5e6136afull,0xcaeb2bed8fdb2744ull};
const uint64_t* rail_models_for(uint64_t entity){const int i=rail_index(uint32_t(entity>>32));return i>=0&&rail_hosts[i].style?rail_backed_models:rail_models;}
bool rail_owned_model(uint64_t resource){return resource&&(resource==rail_models[1]||resource==rail_models[2]||resource==rail_backed_models[1]||resource==rail_backed_models[2]);}

// Justice charging handle occupies the left rail; keep that side empty.
bool rail_side_available(uint32_t weapon,unsigned side){
 if(side>1)return false;
 switch(weapon){
 case 0xca6c090fu:return (0x2u&(1u<<side))!=0;
 case 0xaddf5209u:return (0x2u&(1u<<side))!=0;
 case 0x8a64ef8du:return (0x1u&(1u<<side))!=0;
 case 0xdd643a42u:return (0x1u&(1u<<side))!=0;
 case 0x6e3e3751u:return (0x1u&(1u<<side))!=0;
 case 0xe4f61bafu:return (0x2u&(1u<<side))!=0;
 case 0x6cd42552u:return (0x1u&(1u<<side))!=0;
 case 0x8fef7bd4u:return (0x1u&(1u<<side))!=0;
 case 0x703760d5u:return side==1;
 default:return rail_host(weapon);
 }
}
