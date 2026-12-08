#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <math.h>
#include "pack.h"
#include "hellforge_functions.h"
/* SDK20 copies existing delta members but cannot append the missing selector
 * or firing-event members. Complete only assembled instances AFTER the native
 * delta pass. Never replace delta storage, mutate templates, or poll firing. */
static RearmedEffectHost effect_hosts[1024];
static unsigned effect_count;
static const HfApi* api;
static HfMod* owner;
static HfFn_ApplySpawnDeltas next_apply;
static HfFn_WeaponDataRecord weapon_data;
static HfFn_ProjectileWeaponRecord projectile_data;
static int installed;
static unsigned reports;
static uint64_t host_entities[1024],eligible_entities[256];
static unsigned eligible_count;
static const unsigned char apply_pin[]={0x4c,0x8b,0xdc,0x4d,0x89,0x4b,0x20,0x4d,0x89,0x43,0x18,0x55,0x41,0x54,0x41,0x55,0x48,0x8b,0xec,0x48,0x83,0xec,0x70};
static const uint32_t shots[]={0x7ab6db2du,0xcf89216eu,0xe6bba425u,0x216b4a05u};
static int copy_out(uintptr_t row,unsigned offset,const void* wanted,size_t n){
 unsigned char before[64],check[64];if(!row||n>sizeof before||api->read(row+offset,before,n))return 0;
 if(!memcmp(before,wanted,n))return 1;
 if(api->write(row+offset,wanted,n)||api->read(row+offset,check,n)||memcmp(check,wanted,n)){api->write(row+offset,before,n);return 0;}return 1;
}
/* Native reload-copy manager layout independently reviewed at 779410:
 * entity->index map +60, live count +98, 80-byte record array +A0.
 * Only read the map; require an existing exact entity and live index. */
static uintptr_t reload_instance(uintptr_t world,uint32_t entity){
 uintptr_t m=world+0x7571c8u,map=0,data=0;uint32_t slots=0,empty=0,mult=0,live=0;
 if(!world||entity==UINT32_MAX||api->read(m+0x60,&map,8)||api->read(m+0x68,&slots,4)||api->read(m+0x6c,&empty,4)||api->read(m+0x70,&mult,4)||api->read(m+0x98,&live,4)||api->read(m+0xa0,&data,8)||!map||!data||!slots||(slots&(slots-1))||slots>1048576||!live||live>slots||entity==empty)return 0;
 for(uint32_t probe=0;probe<slots;probe++){
  uint32_t pair[2];uintptr_t at=map+8ull*((entity*mult+probe)&(slots-1));if(api->read(at,pair,8))return 0;
  if(pair[0]==empty)return 0;if(pair[0]==entity)return pair[1]<live?data+80ull*pair[1]:0;
 }return 0;
}
static uintptr_t own_template(const char* name,uint64_t resource,unsigned expected){
 uint32_t size=0;uintptr_t p=api->component_record(name,resource,&size);return size==expected?p:0;
}
static int suppress(void* descriptor,uint64_t resource,int profile){
 if(profile<0||profile>=4)return 0;
 uintptr_t row=(uintptr_t)projectile_data(descriptor),base=own_template("ProjectileWeaponComponentData",resource,sizeof(HfProjectileWeapon));
 uint64_t muzzle=0;unsigned char before[616],after[616],check[616];
 if(!row||!base||row==base||api->read(row,before,sizeof before))return 0;
 memcpy(&muzzle,before+224,8);if(muzzle!=0xe97a19938695f2c6ull)return 0;
 memcpy(after,before,sizeof after);after[237]=0;after[556]=1;
 uint32_t zero=0,shot=shots[profile];const unsigned offsets[]={252,256,268,272,528,532};
 for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++)memcpy(after+offsets[i],&zero,4);
 memcpy(after+260,&shot,4);memcpy(after+536,&shot,4);
 if(api->write(row,after,sizeof after)||api->read(row,check,sizeof check)||memcmp(check,after,sizeof after)){api->write(row,before,sizeof before);return 0;}return 1;
}
static int launcher(void* descriptor,uint64_t resource){
 uintptr_t row=(uintptr_t)weapon_data(descriptor),base=own_template("WeaponDataComponentData",resource,sizeof(HfWeaponData));uint32_t mode=0;
 if(!row||!base||row==base||api->read(row+156,&mode,4))return 0;
 /* The attachment's private delta now exposes its ergo cost to the UI.
  * Restore the selector flag on this fitted, assembled instance only. */
 if(mode!=8){const uint32_t selector=8;if(!copy_out(row,156,&selector,4))return 0;}
 /* The reviewed One-Two control block; custom launcher's HUD sprite. */
 const uint64_t icons[]={0x07d9e4c091930da7ull,0xbbb8b36d5fca4411ull};
 unsigned char control[32];memcpy(control,icons,16);
 const uint32_t fields[]={0xce8237dbu,0x049e6efcu,11,3};memcpy(control+16,fields,16);
 /* The native R-menu option builder759C00 gets the descriptor resource;
  * its icon getter75A331 and label getter182934F then call509570, the
  * TYPE WeaponData lookup, not509A40's assembled instance. Fill only empty
  * display fields on this SDK-owned host type. Never change its functions,
  * fire modes, stats or a native donor. The live function11 remains fitted-only. */
 unsigned char display[24];if(api->read(base+160,display,sizeof display))return 0;
 const unsigned starts[]={0,8,16,20},lengths[]={8,8,4,4};
 for(unsigned i=0;i<4;i++){
  int empty=1;for(unsigned j=0;j<lengths[i];j++)if(display[starts[i]+j]){empty=0;break;}
  if(empty)memcpy(display+starts[i],control+starts[i],lengths[i]);
 }
 if(!copy_out(base,160,display,sizeof display))return 0;
 return copy_out(row,160,control,sizeof control);
}
static int launcher_ergo(void* descriptor,uint64_t resource,const uint64_t* keys,unsigned count,int fitted){
 uintptr_t row=(uintptr_t)weapon_data(descriptor),base=own_template("WeaponDataComponentData",resource,sizeof(HfWeaponData));float original,wanted;
 if(!row||!base||row==base||api->read(base+960,&original,4)||!pack_delta_ergo(keys,count,original,&wanted))return 0;
 float recoil_base,recoil,old_cost,old_recoil;
 const unsigned horizontal=offsetof(HfWeaponData,recoil_climb_horizontal);
 if(api->read(base+horizontal,&recoil_base,4)||!pack_delta_horizontal(keys,count,recoil_base,&recoil)||api->read(row+960,&old_cost,4)||api->read(row+horizontal,&old_recoil,4))return 0;
 if(fitted){wanted-=12.0f;recoil+=5.0f;}if(!isfinite(wanted)||!isfinite(recoil))return 0;
 if(!copy_out(row,960,&wanted,4))return 0;
 if(!copy_out(row,horizontal,&recoil,4)){copy_out(row,960,&old_cost,4);return 0;}
 return 1;
}
static int magazine_reload(uintptr_t world,uint64_t resource,uint32_t entity,const uint64_t* keys,unsigned count){
 uintptr_t row=reload_instance(world,entity),base=own_template("WeaponReloadComponentData",resource,sizeof(HfWeaponReload));unsigned char original[52];
 if(!row||!base||row==base||api->read(base+8,original,sizeof original))return 0;
 float duration;if(pack_delta_fast_reload(keys,count,&duration))memcpy(original+48,&duration,4);
 return copy_out(row,8,original,sizeof original);
}
static void apply(void* world,uint8_t* descriptor,void* third,void* list){
 /* r9 is the list in build25480438: the code at5740d2 and5740f6
  * reads its count and keys. Pass all four native arguments unchanged. */
 next_apply(world,descriptor,third,list);
 uint64_t resource=0,keys[10];uint32_t entity=UINT32_MAX,count=0;
 if(!descriptor||!list||api->read((uintptr_t)descriptor,&resource,8)||!resource)return;
 unsigned low=0,high=eligible_count;while(low<high){unsigned mid=low+(high-low)/2;if(eligible_entities[mid]<resource)low=mid+1;else high=mid;}
 if(low==eligible_count||eligible_entities[low]!=resource)return;
 if(api->read((uintptr_t)descriptor+8,&entity,4)||entity==UINT32_MAX||api->read((uintptr_t)list,&count,4)||count>10||(count&&api->read((uintptr_t)list+8,keys,8u*count)))return;
 unsigned mask=0;int profile=-1,launcher_host=0,launcher_variant=-1;
 for(unsigned i=0;i<effect_count;i++){
  const RearmedEffectHost* h=&effect_hosts[i];
  if(host_entities[i]!=resource)continue;if(h->slot==1)launcher_host=1;
  for(unsigned j=0;j<count;j++)if(keys[j]==h->key){mask|=1u<<h->slot;if(h->slot==4)profile=h->profile;if(h->slot==1)launcher_variant=keys[j]==0x51c26b09cd8dc2b5ull||keys[j]==0x8eeaa0cef4f40076ull;}
 }
 unsigned completed=0;if(launcher_host&&launcher_ergo(descriptor,resource,keys,count,!!(mask&(1u<<1))))completed|=8;
 if((mask&(1u<<1))&&launcher(descriptor,resource))completed|=1;
 if((mask&(1u<<4))&&suppress(descriptor,resource,profile))completed|=2;
 if((mask&(1u<<5))&&magazine_reload((uintptr_t)world,resource,entity,keys,count))completed|=4;
 unsigned fresh=completed&~reports;if(fresh){reports|=fresh;api->log(owner,"Attachments: assembled private instance verified: GP31=%u suppressed-audio=%u magazine-reload=%u launcher-ergo=%u; native templates untouched",!!(completed&1),!!(completed&2),!!(completed&4),!!(completed&8));}
 if(launcher_variant>=0)pack_label_assembled(entity,resource,(unsigned)launcher_variant);
}
int pack_behavior_ready(const HfApi* hf,HfMod* mod){
 api=hf;owner=mod;effect_count=pack_effect_hosts(effect_hosts,1024);eligible_count=0;
 for(unsigned i=0;i<effect_count;i++){
  if(effect_hosts[i].slot==3){host_entities[i]=0;continue;}
  uint64_t entity=host_entities[i]=api->weapon_entity(effect_hosts[i].item);if(!entity)continue;
  unsigned at=0;for(;at<eligible_count;at++)if(eligible_entities[at]>=entity)break;
  if(at<eligible_count&&eligible_entities[at]==entity)continue;if(eligible_count==256)return 0;
  memmove(eligible_entities+at+1,eligible_entities+at,(eligible_count-at)*sizeof(uint64_t));eligible_entities[at]=entity;eligible_count++;
 }
 if(!eligible_count||installed)return 1;size_t size=0;uintptr_t game=api->module_base("game.dll",&size);unsigned char code[sizeof apply_pin];
 uintptr_t fn=api->function(mod,"ApplySpawnDeltas");
 if(!game||size<0x5740c7u||fn!=game+0x5740b0u||!api->read_code||api->read_code(fn,code,sizeof code)||memcmp(code,apply_pin,sizeof code))return 0;
 weapon_data=(HfFn_WeaponDataRecord)api->function(mod,"WeaponDataRecord");projectile_data=(HfFn_ProjectileWeaponRecord)api->function(mod,"ProjectileWeaponRecord");
 if(!weapon_data||!projectile_data||api->hook_ex(mod,fn,(void*)apply,(void**)&next_apply,100))return 0;
 installed=1;api->log(mod,"Attachments: pinned assembly-only completion installed; no firing/frame hook or global delta-storage replacement");return 1;
}
