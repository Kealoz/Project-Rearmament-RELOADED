from pathlib import Path
import shutil
W=Path.cwd();old=W/'projects/rearmed-rifle-side-rollout-20261129';P=W/'projects/rearmed-side-followup-20261129';P.mkdir(exist_ok=True)
for pack in ['attachments','marin','marlon']:
 for sub in ['src','tests']:
  dst=P/pack/sub
  if not dst.exists():shutil.copytree(old/pack/sub,dst)
 (P/pack/'build/stage').mkdir(parents=True,exist_ok=True)
for name in ['host-plan.json','AGENTS.md']:
 if not(P/name).exists():shutil.copy2(old/name,P/name)
s=P/'attachments/src/side_ui.inc';t=s.read_text();start=t.index('void stock_fill(');end=t.index('\nvoid stock_build(',start)
t=t[:start]+'''// Native setup has distinct lists: mask 8 is Paint, ~8 is Attachments.
// Track them by address AND host; a hidden paint-list Fill must not change
// the active rail page or remap the native Pattern category.
struct RailNativeList {uintptr_t list=0;uint32_t weapon=0;bool pattern=false;};
std::array<RailNativeList,32> rail_native_lists{};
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
}'''+t[end:];s.write_text(t)
s=P/'attachments/src/side_rails.inc';t=s.read_text();needle=' const auto page=rail_page.load();if(rail_list!=list)';assert needle in t
t=t.replace(needle,''' // Paint is a separate native panel, not a rail page. Never refill, hide,
 // reflow or draw rail controls on it; keyboard Q/E follows this same path.
 const int kind=rail_native_list_kind(list,weapon);
 if(kind!=1){
  if(kind==2){rail_page=0;rail_filled_page=0;rail_last_frame=0;rail_list=0;rail_original_tabs=0;}
  rail_next_list(widget,dt);return;
 }
 const auto page=rail_page.load();if(rail_list!=list)''');s.write_text(t)
# A panel transition regression test executes the real Fill/Update hooks.
s=P/'attachments/tests/side_preview_test.cpp';t=s.read_text();t=t.replace('unsigned refreshes=0;','unsigned refreshes=0;unsigned fills=0,updates=0;uint32_t expected_category=3;')
t=t.replace('void refresh(void* w){','''void fill(void*,const uint8_t*,uint32_t){++fills;assert(*reinterpret_cast<uint32_t*>(stock_category_table)==expected_category);}
void update(void*,float){++updates;}
void refresh(void* w){''')
needle=' puts("PASS: cached side selection';i=t.index(needle)
t=t[:i]+''' // Native paint setup is often filled while a rail page is selected.
 // It must keep category 3 and must not disturb that page until shown.
 std::array<uint32_t,5> categories={3,2,1,4,5};stock_category_table=uintptr_t(categories.data());stock_next_fill=fixture::fill;
 std::array<unsigned char,32> data{};const uint32_t weapon=uint32_t(rail_hosts[0].entity>>32);memcpy(data.data()+8,&weapon,4);
 std::array<unsigned char,32> attachment_marker{};rail_page=1;
 stock_fill(attachment_marker.data(),data.data(),0xfffffff7u);assert(rail_native_list_kind(uintptr_t(attachment_marker.data()),weapon)==1);
 auto paint=std::make_unique<unsigned char[]>(0x3fe700);memset(paint.get(),0,0x3fe700);
 stock_fill(paint.get(),data.data(),8u);assert(rail_page.load()==1&&categories[0]==3);
 fixture::expected_category=6;stock_fill(attachment_marker.data(),data.data(),0x37eu);assert(categories[0]==3);
 float width[2]={1424.f,300.f};uint32_t flow=4;auto descriptor=uintptr_t(data.data());
 memcpy(paint.get()+12,width,sizeof width);memcpy(paint.get()+0x3fe380,&flow,4);memcpy(paint.get()+0x3fe660,&descriptor,8);
 rail_next_list=fixture::update;rail_last_frame=GetTickCount64();rail_filled_page=1;rail_list=uintptr_t(attachment_marker.data());
 rail_list_update(paint.get(),0.f);assert(fixture::updates==1&&!rail_page.load()&&!rail_last_frame.load()&&!rail_list&&categories[0]==3);
 // Stale address reused for a foreign host is not recognized.
 assert(!rail_native_list_kind(uintptr_t(paint.get()),weapon^1u));
'''+t[i:];t=t.replace('#include <cstdarg>','#include <cstdarg>\n#include <memory>');s.write_text(t)
print('Isolated source copy and native paint-panel fix prepared',P)
