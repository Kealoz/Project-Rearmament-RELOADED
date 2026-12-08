using StockCompare=int(*)(const void*,const void*);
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
uint64_t stock_preview_base(void* widget){uintptr_t descriptor=0;uint64_t base=0;return widget&&read(uintptr_t(widget)+0x7f8,descriptor)&&read(descriptor+8,base)&&rail_published(uint32_t(base>>32))?base:0;}
bool stock_requeue_selection(void* widget){
 // The native clear/requeue method copies baseline +0x908 to preview +0x960
 // before it queues the model. Temporarily supply the new preview selection
 // as that baseline, then restore it. The native queue copies its list before
 // returning; no saved preset, backend selection or owning pointer is changed.
 const auto baseline=uintptr_t(widget)+0x908,preview=uintptr_t(widget)+0x960;
 std::array<unsigned char,88> original{},selected{},check{};
 if(!read(baseline,original)||!read(preview,selected))return false;
 uint32_t count=0;memcpy(&count,selected.data(),4);if(count>10)return false;
 const bool changed=original!=selected;
 if(changed&&(api->write(baseline,selected.data(),selected.size())||!read(baseline,check)||check!=selected)){api->write(baseline,original.data(),original.size());return false;}
 const auto prior_base=rail_forced_base;const auto prior_lane=rail_forced_lane;const auto prior_config=rail_forced_config;
 uint32_t lane=0;const auto base=stock_preview_base(widget);
 const bool own=rail_ready&&base&&read(uintptr_t(widget)+0x7f0,lane)&&lane<8;
 if(own){rail_forced_base=base;rail_forced_lane=lane;rail_forced_config=selected;}
 stock_refreshing=true;stock_refresh_preview(widget);stock_refreshing=false;
 rail_forced_base=prior_base;rail_forced_lane=prior_lane;rail_forced_config=prior_config;
 // Refresh overwrites both lists from the profile. Keep the user's current
 // unsaved choice available to the native Equip/Save action afterwards.
 if(own&&(api->write(preview,selected.data(),selected.size())||!read(preview,check)||check!=selected))return false;
 if(api->write(baseline,original.data(),original.size())||!read(baseline,check)||check!=original){
  api->write(baseline,original.data(),original.size());stock_refresh_preview=nullptr;
  api->log(mod,"Stock live preview disabled: baseline restore failed; reopen Customize to refresh");return false;
 }
 return true;
}
struct StockCategoryGuard {
 uintptr_t changed=0;uint32_t previous=3;bool entered=false;
 explicit StockCategoryGuard(bool wanted,uint32_t mapped=8){
  if(!wanted)return;
  uint32_t slots[5]{};if(!stock_category_table||!read(stock_category_table,slots))return;
  if(stock_category_context){++stock_category_context;entered=true;return;}
  const uint32_t expected[]={3,2,1,4,5};if(memcmp(slots,expected,sizeof slots))return;
  if(mapped!=8&&mapped!=6&&mapped!=9)return;
  const uint32_t stock=mapped;uint32_t check=0;
  if(api->write(stock_category_table,&stock,4)||!read(stock_category_table,check)||check!=stock){api->write(stock_category_table,&previous,4);return;}
  changed=stock_category_table;++stock_category_context;entered=true;
 }
 ~StockCategoryGuard(){
  if(changed){uint32_t check=0;if(api->write(changed,&previous,4)||!read(changed,check)||check!=previous){api->write(changed,&previous,4);stock_menu_ready=false;api->log(mod,"Trailblazer stock category restore failed; stock menu disabled");}}
  if(entered)--stock_category_context;
 }
};

void stock_configure(void* widget,uint32_t selected,uint32_t slot,uint64_t a,void* b,void* c){
 static unsigned trace=0;if(trace++<48)api->log(mod,"Side diagnostic configure: widget %llx base %016llx selected %08x slot %u",static_cast<unsigned long long>(uintptr_t(widget)),static_cast<unsigned long long>(stock_preview_base(widget)),selected,slot);
 if(rail_ready)slot=rail_selected_slot(stock_preview_base(widget),selected,slot);
 stock_next_configure(widget,selected,slot,a,b,c);
 if(rail_ready&&(slot==6||slot==9))rail_preview_choice(widget,selected,slot);
}
// Native setup has distinct lists: mask 8 is Paint, ~8 is Attachments.
// Track them by address AND host; a hidden paint-list Fill must not change
// the active rail page or remap the native Pattern category.
struct RailNativeList {uintptr_t list=0;uint32_t weapon=0;bool pattern=false;};
std::array<RailNativeList,128> rail_native_lists{};
void rail_note_native_list(uintptr_t list,uint32_t weapon,uint32_t mask){
 if(mask!=8u&&mask!=0xfffffff7u)return;
 for(auto& entry:rail_native_lists)if(entry.list==list){entry={list,weapon,mask==8u};return;}
 for(auto& entry:rail_native_lists)if(!entry.list){entry={list,weapon,mask==8u};return;}
 // Refuse an untracked panel if the bounded table fills.
}
int rail_native_list_kind(uintptr_t list,uint32_t weapon){
 for(const auto& entry:rail_native_lists)if(entry.list==list&&entry.weapon==weapon)return entry.pattern?2:1;
 return 0;
}
void stock_fill(void* list,const uint8_t* data,uint32_t mask){
 uint32_t weapon=0;const bool host=rail_ready&&data&&read(uintptr_t(data)+8,weapon)&&rail_published(weapon);
 if(host)rail_note_native_list(uintptr_t(list),weapon,mask);
 const auto page=rail_page.load();
 const bool own=host&&mask!=8u&&rail_native_list_kind(uintptr_t(list),weapon)==1&&page>=1&&page<=2;
 StockCategoryGuard guard(own,own?rail_slots[page-1]:6);stock_next_fill(list,data,mask);
}
void stock_build(uint8_t* screen,const uint32_t* selection){uint32_t weapon=0;const bool own=rail_ready&&screen&&selection&&read(uintptr_t(selection),weapon)&&rail_published(weapon);const auto previous=stock_test_rows;const auto prior=stock_test_weapon;if(own){stock_test_rows=uintptr_t(screen)+0x40;stock_test_weapon=weapon;}stock_next_build(screen,selection);stock_test_rows=previous;stock_test_weapon=prior;}
void stock_sort(void* rows,size_t count,size_t stride,StockCompare compare){
 // Same null-descriptor guard as the ammo fix, restricted to this builder's
 // temporary 64-entry array and the known native attachment comparator.
 if(stock_test_rows&&uintptr_t(rows)==stock_test_rows&&stride==24&&uintptr_t(compare)==stock_native_compare&&count<=64){
  std::array<unsigned char,64*24> before{},after{};uint32_t kept=0;
  if(read(uintptr_t(rows),before.data(),count*24)){
   for(size_t i=0;i<count;i++){uintptr_t definition=0;memcpy(&definition,before.data()+24*i,8);if(definition){memcpy(after.data()+24*kept,before.data()+24*i,24);++kept;}}
   if(kept!=count){
    const uint32_t original=uint32_t(count);
    if(!api->write(uintptr_t(rows),after.data(),kept*24)&&!api->write(uintptr_t(rows)-4,&kept,4))count=kept;
    else{api->write(uintptr_t(rows),before.data(),count*24);api->write(uintptr_t(rows)-4,&original,4);return;}
   }
  }else return;
 }
 stock_next_sort(rows,count,stride,compare);
}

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
