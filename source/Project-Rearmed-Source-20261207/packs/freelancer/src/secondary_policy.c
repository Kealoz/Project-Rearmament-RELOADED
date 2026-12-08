#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "secondary_policy.h"
#include "native_compat.h"
#include "hellforge_functions.h"
typedef struct SecondaryHost {uint32_t id;uint64_t entity;} SecondaryHost;
#include "secondary_hosts.h"
#define HOST_COUNT (sizeof secondary_hosts/sizeof *secondary_hosts)
static const HfApi* category_api;
static HfMod* category_mod;
static HfFn_BuildArmoryList category_build,category_next;
static HfFn_ArmoryEntryOf category_entry;
static int category_loaded,category_pending,category_registered,category_reported,category_hook_reported;
static ULONGLONG category_started,category_next_tick;
/* The policy owns no table/cache allocation. It changes only the pack's exact
 * registered private loadout rows, then lets the SDK builder rebuild ranges.
 * No equipment, model, ammo, pose or optional-menu readiness gates this step. */
static int category_apply(void){
 int ok=1;
 for(unsigned i=0;i<HOST_COUNT;i++){
  const SecondaryHost* h=&secondary_hosts[i];
  if(category_api->weapon_entity(h->id)!=h->entity||!rc_set_loadout_category(category_api,h->entity,h->id,3))ok=0;
 }
 return ok;
}
static int category_cached(void){
 if(!category_entry)return 0;
 uintptr_t cell=category_api->global(category_mod,"Armory"),list=0;uint32_t first=0,count=0;
 if(!cell||category_api->read(cell,&list,8)||!list||category_api->read(list+0x1b24+3*4,&first,4)||category_api->read(list+0x1b40+3*4,&count,4)||first<224||first>40960||!count||count>40960-first)return 0;
 for(unsigned i=0;i<HOST_COUNT;i++){
  const SecondaryHost* h=&secondary_hosts[i];uintptr_t row=(uintptr_t)category_entry(h->id);uint32_t id=0,type=0;uint64_t entity=0;
  if(row<list+(uintptr_t)first*32||row>=list+(uintptr_t)(first+count)*32||(row-list)%32||category_api->read(row,&id,4)||category_api->read(row+8,&entity,8)||category_api->read(row+16,&type,4)||id!=h->id||entity!=h->entity||type!=3)return 0;
 }
 return 1;
}
static void category_schedule(void){
 if(!category_pending){category_pending=1;category_started=GetTickCount64();category_next_tick=0;}
}
static void category_builder(void* list){
 /* This remains installed after bounded startup polling stops. F8/other mods
  * may rebuild later: always enforce before calling the next builder exactly
  * once. Multiple manufacturer policies compose in the SDK hook chain. */
 int applied=category_apply();category_next(list);
 if(!applied||!category_cached())category_schedule();
}
static int category_install(void){
 if(category_next)return 1;
 if(!category_loaded)return 0;
 if(!category_build)category_build=(HfFn_BuildArmoryList)category_api->function(category_mod,"BuildArmoryList");
 if(!category_entry)category_entry=(HfFn_ArmoryEntryOf)category_api->function(category_mod,"ArmoryEntryOf");
 if(!category_build||!category_entry)return 0;
 if(category_api->hook_ex(category_mod,(uintptr_t)category_build,(void*)category_builder,(void**)&category_next,1000)||!category_next)return 0;
 if(!category_hook_reported){category_hook_reported=1;category_api->log(category_mod,"Secondary policy: SDK armoury rebuild hook installed; %u exact private host(s), no frame hook",(unsigned)HOST_COUNT);}
 return 1;
}
static void category_event(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)user;
 if(event==HF_EVENT_GAME_LOADED){category_loaded=1;category_install();}
 if(event==HF_EVENT_ENTITIES_READY){category_reported=0;category_pending=0;category_schedule();}
}
void rearmed_secondary_tick(HfMod* mod){
 (void)mod;if(!category_pending)return;
 ULONGLONG now=GetTickCount64();if(now<category_next_tick)return;category_next_tick=now+250;
 if(now-category_started>90000){category_pending=0;category_api->log(category_mod,"Secondary policy: verification timed out; retain logs. Other weapon setup cannot block this policy.");return;}
 if(!category_install()||!category_apply())return;
 if(!category_cached()){
  uintptr_t cell=category_api->global(category_mod,"Armory"),list=0;
  if(!cell||category_api->read(cell,&list,8)||!list)return;
  category_build((void*)list); /* SDK hook chain, never a private cache edit. */
 }
 if(category_cached()){
  category_pending=0;
  if(!category_reported){category_reported=1;category_api->log(category_mod,"Secondary policy: %u private weapon(s) verified in secondary range; startup polling stopped, rebuild protection remains active",(unsigned)HOST_COUNT);}
 }
}
int rearmed_secondary_init(const HfApi* api,HfMod* mod){
 if(category_registered)return 1;
 if(!api||!api->on||!api->function||!api->hook_ex||!api->read||!api->global||!api->weapon_entity||!api->log)return 0;
 category_api=api;category_mod=mod;
 /* Registration is safe before game.dll exists. Native function lookup and
  * hook installation are deferred to GAME_LOADED, as in the menu guard. */
 if(api->on(mod,HF_EVENT_GAME_LOADED,category_event,NULL)||api->on(mod,HF_EVENT_ENTITIES_READY,category_event,NULL))return 0;
 category_registered=1;return 1;
}
