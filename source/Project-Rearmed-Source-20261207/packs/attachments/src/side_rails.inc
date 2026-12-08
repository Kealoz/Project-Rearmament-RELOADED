// Experimental independent side rails. Native profile/configuration remains
// the source of truth. No ammo, trigger, stock or underbarrel gameplay edits.
bool register_rails(HfMod* owner){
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
bool bind_rail_delta(const RailOption& option,uint32_t base_item,unsigned offset,uint64_t model,const uint64_t t[10],HfFn_EntityDelta lookup,HfFn_AttachmentItemById item){
 const auto own=reinterpret_cast<uintptr_t>(item(option.item)),native=reinterpret_cast<uintptr_t>(item(base_item));uint64_t key=0,native_key=0;
 if(!own||!native||own==native||!read(own+32,key)||key!=option.key||!read(native+32,native_key)||!native_key||key==native_key)return false;
 const auto setting=reinterpret_cast<uintptr_t>(lookup(key)),donor=reinterpret_cast<uintptr_t>(lookup(native_key));uint32_t s[2]{},ds[2]{};
 if(!setting||!donor||!read(setting,s)||!read(donor,ds)||!s[0]||s[0]>64||s[1]==ds[1]||uint64_t(s[1])+s[0]>t[5])return false;
 const auto component=t[4]+12ull*s[1];uint32_t m[3]{};uint32_t index=0;bool found=false;
 for(unsigned comp=0;comp<s[0]&&!found;comp++){
  uint32_t part[3]{};if(!read(t[4]+12ull*(s[1]+comp),part)||part[2]>128||uint64_t(part[1])+part[2]>t[7])return false;
  for(unsigned j=0;j<part[2]&&!found;j++){
   if(!read(t[6]+12ull*(part[1]+j),m)||uint64_t(m[2])+m[1]>t[9])return false;bool room=m[1]>=8;
   if(!room&&m[1]==4&&j+1<part[2]){uint32_t next[3]{};if(!read(t[6]+12ull*(part[1]+j+1),next))return false;room=next[2]==m[2]+4&&next[1]>=4;}
   if(room&&uint64_t(m[2])+8<=t[9]){index=part[1]+j;found=true;}
  }
 }
 if(!found)return false;
 const uint32_t ns[]={1u,s[1]},nc[]={271u,index,1u},nm[]={offset,8u,m[2]};
 struct Patch{uintptr_t at;size_t size;const void* wanted;std::array<unsigned char,12> before{},check{};};
 Patch patches[]={{t[8]+m[2],8,&model},{t[6]+12ull*index,12,nm},{component,12,nc},{setting,8,ns}};
 for(auto& p:patches)if(!read(p.at,p.before.data(),p.size))return false;
 for(auto& p:patches)if(api->write(p.at,p.wanted,p.size)||!read(p.at,p.check.data(),p.size)||memcmp(p.check.data(),p.wanted,p.size)){for(auto& undo:patches)api->write(undo.at,undo.before.data(),undo.size);return false;}
 return true;
}
bool prepare_rails(HfMod* owner){
 if(!prepare_side_model_records(owner))return false;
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
  rail_host_ready[h]=true;rail_ready=true;pack_menu_reset();api->log(owner,"Rifle side modules: %s ready (%s)",host.slug,host.style?"rail-backed":"existing rails");
 }
 return complete;
}
bool select_rail_key(std::array<unsigned char,88>& config,unsigned side,uint64_t wanted,uint32_t weapon=0x34d3d6e1u){
 if(side>1||!wanted)return false;uint32_t n=0;memcpy(&n,config.data(),4);if(n>10)return false;uint64_t keys[10]{};unsigned kept=0;
 for(unsigned i=0;i<n;i++){uint64_t key=0;memcpy(&key,config.data()+8+8*i,8);bool own=false;for(const auto& o:rail_options_for(weapon)[side])if(o.key&&o.key==key)own=true;if(!own)keys[kept++]=key;}
 if(kept==10)return false;keys[kept++]=wanted;const uint32_t count=kept;memcpy(config.data(),&count,4);memcpy(config.data()+8,keys,sizeof keys);return true;
}
struct RailView{uintptr_t widget=0;uint64_t base=0;uint64_t chosen[2]{};};
bool remember_rail_config(RailView& view,const std::array<unsigned char,88>& config){
 uint32_t count=0;memcpy(&count,config.data(),4);if(count>10)return false;
 for(unsigned side=0;side<2;side++)if(!view.chosen[side]){
  for(unsigned i=0;i<count;i++){uint64_t key=0;memcpy(&key,config.data()+8+8*i,8);for(const auto& o:rail_options_for(uint32_t(view.base>>32))[side])if(o.key&&key==o.key)view.chosen[side]=key;}
 }
 return true;
}
std::array<RailView,8> rail_views{};
std::atomic<ULONGLONG> rail_last_frame{0};
using RailUpdate=void(*)(void*,float);using RailPreviewUpdate=void(*)(void*,uint32_t,float);using RailVisible=void(*)(void*,uint8_t);
RailUpdate rail_next_list=nullptr;RailPreviewUpdate rail_next_preview=nullptr;StockRelease rail_next_release=nullptr;RailVisible rail_set_visible=nullptr;
StockRelease rail_clear_focus=nullptr;
StockRelease rail_anchor_card=nullptr,rail_layout_flow=nullptr;
bool rail_reflow_cards(uintptr_t list){
 if(!list||!rail_anchor_card||!rail_layout_flow)return false;
 const auto group=list+0x330,parent=group+0xca3c8;uint32_t count=0,flow=0;
 if(!read(group+0xcc4d4,count)||!count||count>64||!read(parent+0x20,flow)||flow!=4)return false;
 // A previously empty Pattern group acquires these nodes only after Fill.
 // Validate the native links before asking it to anchor the new cards.
 std::array<uintptr_t,64> nodes{};
 for(unsigned i=0;i<count;i++){
  const auto node=group+0xca4c8+0x80ull*i;uintptr_t widget=0,owner=0;
  if(!read(node,widget)||widget!=group+0x3c8+0x3280ull*i||!read(node+8,owner)||owner!=parent)return false;
  nodes[i]=node;
 }
 for(unsigned i=0;i<count;i++)rail_anchor_card(reinterpret_cast<void*>(nodes[i]));
 rail_layout_flow(reinterpret_cast<void*>(parent));
 rail_layout_flow(reinterpret_cast<void*>(list+0x3fe360));
 return true;
}
int rail_screen=0;uintptr_t rail_widget=0,rail_list=0;unsigned rail_filled_page=0,rail_original_tabs=0;
bool rail_config_for_view(uint64_t base,const void* incoming,uint32_t lane,const void** output){
 if(!rail_ready||!incoming||!output||lane>=rail_views.size()||!rail_published(uint32_t(base>>32)))return false;
 if(rail_forced_base==base&&rail_forced_lane==lane){*output=rail_forced_config.data();return true;}
 auto& view=rail_views[lane];if(!view.widget||view.base!=base||stock_preview_base(reinterpret_cast<void*>(view.widget))!=base)return false;
 thread_local std::array<std::array<unsigned char,88>,8> scratch{};auto& config=scratch[lane];if(!read(uintptr_t(incoming),config)||!remember_rail_config(view,config))return false;
 for(unsigned side=0;side<2;side++)if(view.chosen[side]&&!select_rail_key(config,side,view.chosen[side],uint32_t(base>>32)))return false;*output=config.data();return true;
}
void rail_release(void* widget){
 for(auto& v:rail_views)if(v.widget==uintptr_t(widget))v={};
 if(rail_widget==uintptr_t(widget)){rail_widget=0;rail_list=0;rail_filled_page=0;rail_last_frame=0;rail_page=0;}rail_next_release(widget);
}
void rail_preview_update(void* widget,uint32_t unit,float dt){
 rail_next_preview(widget,unit,dt);const auto base=stock_preview_base(widget);uint8_t visible=0;
 static unsigned trace=0;if(base&&trace++<8)api->log(mod,"Side diagnostic preview: widget %llx base %016llx unit %u",static_cast<unsigned long long>(uintptr_t(widget)),static_cast<unsigned long long>(base),unit);
 if(!rail_ready||!rail_published(uint32_t(base>>32))||!read(uintptr_t(widget)+0x7c1,visible)||!visible)return;
 if(rail_widget!=uintptr_t(widget)){rail_widget=uintptr_t(widget);rail_page=0;}
 uint32_t lane=0;if(!read(uintptr_t(widget)+0x7f0,lane)||lane>=rail_views.size())return;auto& view=rail_views[lane];if(view.widget!=uintptr_t(widget)||view.base!=base)view={uintptr_t(widget),base,{0,0}};
}
uint32_t rail_selected_slot(uint64_t base,uint32_t selected,uint32_t fallback){
 if(!rail_published(uint32_t(base>>32)))return fallback;
 for(unsigned side=0;side<2;side++)for(const auto& o:rail_options_for(uint32_t(base>>32))[side])if(o.bound&&(selected==o.item||selected==attachment_child(o.item,uint32_t(base>>32))))return rail_slots[side];
 return fallback;
}
void rail_preview_choice(void* widget,uint32_t selected,uint32_t slot){
 const auto diagnostic_base=stock_preview_base(widget);if(diagnostic_base)api->log(mod,"Side diagnostic choice: widget %llx refreshing %u refresh %u selected %08x slot %u",static_cast<unsigned long long>(uintptr_t(widget)),unsigned(stock_refreshing),!!stock_refresh_preview,selected,slot);
 if(stock_refreshing||!stock_refresh_preview)return;const auto base=stock_preview_base(widget);uint32_t lane=0;
 if(!rail_published(uint32_t(base>>32))||!read(uintptr_t(widget)+0x7f0,lane)||lane>=rail_views.size())return;
 const unsigned side=slot==9;const RailOption* option=nullptr;for(const auto& o:rail_options_for(uint32_t(base>>32))[side])if(o.item==selected||attachment_child(o.item,uint32_t(base>>32))==selected)option=&o;if(!option){api->log(mod,"Side diagnostic choice: option mismatch %08x candidates %08x %08x %08x",selected,rail_options_for(uint32_t(base>>32))[side][0].item,rail_options_for(uint32_t(base>>32))[side][1].item,rail_options_for(uint32_t(base>>32))[side][2].item);return;}
 const uint32_t focus=3;api->write(uintptr_t(widget)+0x7dc,&focus,4);
#ifdef TRAILBLAZER_RAIL_TEST
 api->log(mod,"Rail preview trace: base %016llx selected %08x side %u lane %u",static_cast<unsigned long long>(base),selected,side,lane);
#endif
 auto& view=rail_views[lane];if(view.widget!=uintptr_t(widget)||view.base!=base)view={uintptr_t(widget),base,{0,0}};
 // Native Configure has already updated the selection cache here. Slots6/9
 // have no native partial-model refresh, so even the cached same-key case
 // must requeue once. stock_refreshing prevents recursive refresh calls.
 std::array<unsigned char,88> config{},check{};const auto at=uintptr_t(widget)+0x960;
 if(!read(at,config)||!remember_rail_config(view,config)){api->log(mod,"Side diagnostic choice: config rejected");return;}
 for(unsigned s=0;s<2;s++)if(!select_rail_key(config,s,s==side?option->key:view.chosen[s]?view.chosen[s]:rail_options_for(uint32_t(base>>32))[s][0].key,uint32_t(base>>32)))return;
 if(api->write(at,config.data(),config.size())||!read(at,check)||check!=config){api->log(mod,"Side diagnostic choice: config write rejected");return;}
 view.chosen[side]=option->key;stock_requeue_selection(widget);
 api->log(mod,"AR-32 native rail preview: side %u item %08x widget %llx",side,selected,static_cast<unsigned long long>(uintptr_t(widget)));
}
void rail_list_update(void* widget,float dt){
 if(!rail_ready){rail_next_list(widget,dt);return;}
 const auto list=uintptr_t(widget);uintptr_t data=0;uint32_t weapon=0;float size[2]{};uint32_t flow=0;
 if(!read(list+0x3fe660,data)||!data||!read(data+8,weapon)||!rail_published(weapon)||!read(list+12,size)||size[0]!=1424.f||!read(list+0x3fe380,flow)||flow!=4){rail_next_list(widget,dt);return;}
 // Paint is a separate native panel, not a rail page. Never refill, hide,
 // reflow or draw rail controls on it; keyboard Q/E follows this same path.
 const int kind=rail_native_list_kind(list,weapon);
 if(kind!=1){
  if(kind==2){
   rail_page=0;rail_last_frame=0;
   // Retain the attachment panel identity so returning to it rebuilds its
   // native cards, even when the game reuses the existing panel without Fill.
   if(rail_list)rail_filled_page=UINT32_MAX;
  }
  rail_next_list(widget,dt);return;
 }
 const auto page=rail_page.load();if(rail_list!=list){rail_list=list;rail_filled_page=0;rail_original_tabs=0;}
 if(!rail_filled_page){unsigned mask=0;for(unsigned g=0;g<5;g++){uint32_t count=0;if(read(list+0x330+0xcc4e0ull*g+0xcc4d4,count)&&count&&count<=64)mask|=1u<<g;}rail_original_tabs=mask;}
 if(page!=rail_filled_page){
  // Fill hides existing cards but appends at each group's current count.
  // Its normal caller clears those counts before filling a fresh panel.
  uint32_t counts[5]{},zero=0,check=1;bool ok=true;
  for(unsigned g=0;g<5;g++)if(!read(list+0x330+0xcc4e0ull*g+0xcc4d4,counts[g])||counts[g]>64)ok=false;
  if(ok){
   for(unsigned g=0;g<5;g++){const auto group=list+0x330+0xcc4e0ull*g;rail_clear_focus(reinterpret_cast<void*>(group));const auto at=group+0xcc4d4;if(api->write(at,&zero,4)||!read(at,check)||check)ok=false;}
   if(ok){
    stock_fill(widget,reinterpret_cast<const uint8_t*>(data),0x37e);
    // An old stock/rail card can occupy the same index after a tab change.
    // Clear the focus index so its first click emits a native selection event.
    for(unsigned g=0;g<5;g++)rail_clear_focus(reinterpret_cast<void*>(list+0x330+0xcc4e0ull*g));
    rail_filled_page=page;
   }
   else for(unsigned g=0;g<5;g++)api->write(list+0x330+0xcc4e0ull*g+0xcc4d4,&counts[g],4);
  }
 }
 // The borrowed rail group must not become an extra Pattern tab on rifles
 // which never had a stock/paint group. Publish only the original groups to
 // the horizontal menu, then restore the rail rows for picking and layout.
 uint32_t borrowed_count=0;bool borrowed_hidden=false;
 if(page&&!false&&read(list+0x330+0xcc4d4,borrowed_count)&&borrowed_count&&borrowed_count<=64){
  const uint32_t zero=0;borrowed_hidden=api->write(list+0x330+0xcc4d4,&zero,4)==0;
 }
 rail_next_list(widget,dt);
 if(borrowed_hidden)api->write(list+0x330+0xcc4d4,&borrowed_count,4);
 rail_last_frame=GetTickCount64();if(!rail_page.load())return;
 for(unsigned group=0;group<5;group++){
  const auto at=list+0x330+0xcc4e0ull*group;uint32_t count=0;if(!read(at+0xcc4d4,count)||count>64)continue;rail_set_visible(reinterpret_cast<void*>(at),group==0);
  rail_set_visible(reinterpret_cast<void*>(at+0x110),0);
  for(unsigned i=0;i<count;i++)rail_set_visible(reinterpret_cast<void*>(at+0x3c8+0x3280ull*i),group==0);
 }
 // The horizontal menu may have hidden this borrowed group before its own
 // layout pass. Reflow after our visibility change, not while it was hidden.
 rail_reflow_cards(list);
}
unsigned rail_native_tab_mask(uintptr_t,uint32_t){return rail_original_tabs;}
unsigned rail_tab_columns(unsigned mask){unsigned count=0;for(unsigned group=0;group<5;group++)count+=(mask>>group)&1u;return count;}
int draw_rails(void*,const HfDraw* d,const HfInput* input,float){
 if(input->closing)return 0;static bool was_down=false;DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
 const bool down=pid==GetCurrentProcessId()&&(GetAsyncKeyState(VK_LBUTTON)&0x8000);const bool clicked=down&&!was_down;was_down=down;
 const auto last=rail_last_frame.load();if(!rail_ready||!last||GetTickCount64()-last>180)return 1;
 const auto yellow=HF_RGBA(255,233,0,255),grey=HF_RGBA(98,99,98,255);const float left=(d->width-1920.f)*.5f+83.88f,top=d->height-341.f;
 const auto weapon=uint32_t(stock_preview_base(reinterpret_cast<void*>(rail_widget))>>32);
 const unsigned native_mask=rail_native_tab_mask(rail_list,weapon),columns=rail_tab_columns(native_mask);
 if(clicked&&input->y>=top&&input->y<top+38&&input->x>=left&&input->x<left+columns*155)rail_page=0;
 uint32_t group_flags=0;const bool stock_active=!rail_page.load()&&rail_list&&read(rail_list+0x330,group_flags)&&(group_flags&0x10);
 if(rail_page.load()){
  const char* labels[]={"Pattern","Optics","Underbarrel","Muzzle","Magazine"};unsigned column=0;
  if(false)labels[0]="Stock";
  for(unsigned group=0;group<5;group++){
   if(!(native_mask&(1u<<group)))continue;
   const float x=left+column++*155;d->rect(x,top,x+147,top+38,HF_RGBA(12,13,14,248),grey,1.5f);d->text(x+73.5f,top+19,labels[group],18,HF_FACE_TITLE,HF_ALIGN_CENTRE,yellow);
  }
 }
 if(false){d->rect(left,top,left+147,top+38,HF_RGBA(12,13,14,248),stock_active?yellow:grey,1.5f);d->text(left+73.5f,top+19,"Stock",18,HF_FACE_TITLE,HF_ALIGN_CENTRE,yellow);}
 for(unsigned side=0;side<2;side++){
  const float x=left+(columns+side)*155;const bool hover=input->x>=x&&input->x<x+147&&input->y>=top&&input->y<top+38;
  if(clicked&&hover)rail_page=side+1;
  d->rect(x,top,x+147,top+38,HF_RGBA(12,13,14,248),hover||rail_page.load()==side+1?yellow:grey,1.5f);d->text(x+73.5f,top+19,side?"Right Rail":"Left Rail",18,HF_FACE_TITLE,HF_ALIGN_CENTRE,yellow);
 }
 return 1;
}
bool install_rails(HfMod* owner){
 if(rail_screen)return true;size_t size=0;const auto game=api->module_base("game.dll",&size);
 if(!game||size<0x1a044c0||!api->add_screen||!api->screen_show||!api->code_matches(game+0x18ea830,"48 8B C4 48 89 58 18 48 89 78 20 55")||!api->code_matches(game+0x1a044a0,"48 89 5C 24 20 57 48 83 EC 40 0F 29 74 24 30")||!api->code_matches(game+0x14508e0,"48 83 EC 28 44 8B 01 4C 8B D1"))return false;
 rail_set_visible=reinterpret_cast<RailVisible>(game+0x14508e0);
 if(!api->code_matches(game+0x1a07d00,"40 53 48 83 EC 20 48 63 81 D8 C4 0C 00"))return false;
 rail_clear_focus=reinterpret_cast<StockRelease>(game+0x1a07d00);
 if(!api->code_matches(game+0x18f59c0,"48 83 EC 28 48 8B 51 08 4C 8B D9 8B 4A 20")||!api->code_matches(game+0x18f5c70,"40 57 48 83 EC 70 48 83 79 08 00"))return false;
 rail_anchor_card=reinterpret_cast<StockRelease>(game+0x18f59c0);rail_layout_flow=reinterpret_cast<StockRelease>(game+0x18f5c70);
 if(!rail_next_preview&&api->hook_ex(owner,game+0x18ea830,reinterpret_cast<void*>(rail_preview_update),reinterpret_cast<void**>(&rail_next_preview),1100))return false;
 if(!rail_next_list&&api->hook_ex(owner,game+0x1a044a0,reinterpret_cast<void*>(rail_list_update),reinterpret_cast<void**>(&rail_next_list),1100))return false;
 if(!rail_next_release&&api->hook_ex(owner,game+0x18e8470,reinterpret_cast<void*>(rail_release),reinterpret_cast<void**>(&rail_next_release),1100))return false;
 HfScreen screen{};screen.size=sizeof screen;screen.name="Rearmed Muster Side Modules";screen.draw=draw_rails;rail_screen=api->add_screen(owner,&screen);if(rail_screen)api->screen_show(owner,rail_screen,1);return rail_screen!=0;
}
