#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <memory>
#include "../src/side_module.cpp"
extern "C" int pack_side_queue_install(const HfApi*,HfMod*){return 1;}
extern "C" int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*){return 1;}
extern "C" void pack_menu_reset(void){}
namespace fixture {
std::array<unsigned char,0xb00> widget{};std::array<uint64_t,2> descriptor{};unsigned refreshes=0;unsigned fills=0,updates=0;uint32_t expected_category=3;
int get(uintptr_t p,void* out,size_t n){if(!p)return 1;memcpy(out,reinterpret_cast<void*>(p),n);return 0;}
int put(uintptr_t p,const void* in,size_t n){if(!p)return 1;memcpy(reinterpret_cast<void*>(p),in,n);return 0;}
void log(HfMod*,const char*,...){}
void fill(void*,const uint8_t*,uint32_t){++fills;assert(*reinterpret_cast<uint32_t*>(stock_category_table)==expected_category);}
void update(void*,float){++updates;}
void clear(void*){}
void refresh(void* w){
 assert(w==widget.data()&&stock_refreshing);++refreshes;
 // Real 18EBAC0 replaces +908 and +960 from the saved profile before queue.
 std::array<unsigned char,88> expected{};memcpy(expected.data(),widget.data()+0x960,88);
 memset(widget.data()+0x908,0,88);memset(widget.data()+0x960,0,88);
 const void* queued=nullptr;auto base=pack_side_preview_queue(rail_hosts[0].entity,widget.data()+0x960,3,&queued);
 assert(base==rail_hosts[0].entity&&queued&&!memcmp(queued,expected.data(),88));
}
}
int main(){
 HfApi mock{};mock.read=fixture::get;mock.write=fixture::put;mock.log=fixture::log;api=&mock;
 auto* w=fixture::widget.data();fixture::descriptor[1]=rail_hosts[0].entity;auto ptr=uintptr_t(fixture::descriptor.data());memcpy(w+0x7f8,&ptr,8);uint32_t lane=3;memcpy(w+0x7f0,&lane,4);
 rail_ready=true;rail_host_ready[0]=true;stock_refresh_preview=fixture::refresh;for(unsigned side=0;side<2;side++)for(unsigned k=0;k<3;k++)rail_options[side][k]={100+side*3+k,1000+side*3+k,true};
 std::array<unsigned char,88> baseline{},selected{};uint32_t n=4;memcpy(baseline.data(),&n,4);uint64_t keys[]={0xabc,0xdef,rail_options[0][0].key,rail_options[1][1].key};memcpy(baseline.data()+8,keys,sizeof keys);selected=baseline;assert(select_rail_key(selected,0,rail_options[0][2].key));memcpy(w+0x908,baseline.data(),88);memcpy(w+0x960,selected.data(),88);
 // Native Configure/queue can cache the new selection before this callback.
 rail_views[lane]={uintptr_t(w),rail_hosts[0].entity,{rail_options[0][2].key,rail_options[1][1].key}};
 rail_preview_choice(w,rail_options[0][2].item,6);assert(fixture::refreshes==1);assert(!memcmp(w+0x908,baseline.data(),88));uint32_t count=0;memcpy(&count,w+0x960,4);assert(count==4);std::array<uint64_t,4> actual{},expected={0xabc,0xdef,rail_options[0][2].key,rail_options[1][1].key};memcpy(actual.data(),w+0x968,32);std::sort(actual.begin(),actual.end());std::sort(expected.begin(),expected.end());assert(actual==expected);
 assert(!rail_forced_base);const void* foreign=nullptr;assert(!rail_config_for_view(1,w+0x960,3,&foreign));
 stock_refreshing=true;rail_preview_choice(w,rail_options[0][2].item,6);assert(fixture::refreshes==1);stock_refreshing=false;
 rail_preview_choice(w,0xf0000000u,6);assert(fixture::refreshes==1);
 // Repeating a selection still restores the baseline even if it already
 // equals the current preview before native refresh reloads the profile.
 memcpy(selected.data(),w+0x960,88);memcpy(w+0x908,selected.data(),88);rail_preview_choice(w,rail_options[0][2].item,6);
 assert(fixture::refreshes==2&&!memcmp(w+0x908,selected.data(),88)&&!memcmp(w+0x960,selected.data(),88)&&!rail_forced_base);
 // Native paint setup is often filled while a rail page is selected.
 // It must keep category 3 and must not disturb that page until shown.
 std::array<uint32_t,5> categories={3,2,1,4,5};stock_category_table=uintptr_t(categories.data());stock_next_fill=fixture::fill;
 std::array<unsigned char,32> data{};const uint32_t weapon=uint32_t(rail_hosts[0].entity>>32);memcpy(data.data()+8,&weapon,4);
 auto attachment_marker=std::make_unique<unsigned char[]>(0x3fe700);memset(attachment_marker.get(),0,0x3fe700);rail_page=1;
 fixture::expected_category=6;stock_fill(attachment_marker.get(),data.data(),0xfffffff7u);assert(rail_native_list_kind(uintptr_t(attachment_marker.get()),weapon)==1);
 auto paint=std::make_unique<unsigned char[]>(0x3fe700);memset(paint.get(),0,0x3fe700);
 fixture::expected_category=3;stock_fill(paint.get(),data.data(),8u);assert(rail_page.load()==1&&categories[0]==3);
 fixture::expected_category=6;stock_fill(attachment_marker.get(),data.data(),0x37eu);assert(categories[0]==3);
 float width[2]={1424.f,300.f};uint32_t flow=4;auto descriptor=uintptr_t(data.data());
 memcpy(paint.get()+12,width,sizeof width);memcpy(paint.get()+0x3fe380,&flow,4);memcpy(paint.get()+0x3fe660,&descriptor,8);
 rail_next_list=fixture::update;rail_last_frame=GetTickCount64();rail_filled_page=1;rail_list=uintptr_t(attachment_marker.get());
 rail_list_update(paint.get(),0.f);assert(fixture::updates==1&&!rail_page.load()&&!rail_last_frame.load()&&rail_list==uintptr_t(attachment_marker.get())&&rail_filled_page==UINT32_MAX&&categories[0]==3);
 // Returning from Paint restores native attachment cards rather than
 // leaving the borrowed side cards in their place.
 memcpy(attachment_marker.get()+12,width,sizeof width);memcpy(attachment_marker.get()+0x3fe380,&flow,4);memcpy(attachment_marker.get()+0x3fe660,&descriptor,8);
 rail_clear_focus=fixture::clear;fixture::expected_category=3;const auto fills_before=fixture::fills;
 rail_list_update(attachment_marker.get(),0.f);assert(fixture::updates==2&&fixture::fills==fills_before+1&&rail_filled_page==0&&categories[0]==3);
 // Stale address reused for a foreign host is not recognized.
 assert(!rail_native_list_kind(uintptr_t(paint.get()),weapon^1u));
 puts("PASS: cached side selection still rebuilds preview; baseline/opposite side preserved; recursion and foreign choices ignored");
}
