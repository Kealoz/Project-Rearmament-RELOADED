#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "pack.h"
#include "hellforge_functions.h"
/* Reviewed build25480438: 7882E0 obtains CWC's runtime child (+64),
 * resolves it in WieldableManager, then 78861A writes wielders[index].
 * A removed child can resolve to UINT32_MAX; native code does not check it.
 * Clear ONLY that invalid runtime link on our registered GP31 hosts.
 * Never edit a descriptor, template, inventory choice, owning array or entity. */
static const HfApi* guard_api;
static HfMod* guard_owner;
static HfFn_Wield guard_next;
static HfFn_EntityDescriptor guard_descriptor;
typedef uint32_t (*FlashlightCycleFn)(uintptr_t, uint32_t);
static FlashlightCycleFn flashlight_next;
static uintptr_t guard_game;
static uint64_t guard_hosts[256];
static uint64_t light_hosts[256];
static unsigned light_count;
static unsigned guard_count,guard_reports;
static uint32_t guard_none;
static int guard_installed;
static int guarded_light_host(uint64_t resource){
 for(unsigned i=0;i<light_count;i++)if(light_hosts[i]==resource)return 1;
 return 0;
}
/* The Wield guard can clear the runtime link of ANY guard host, launcher
 * hosts (slot 1) included, not only light hosts. Hold-R on such a gun then
 * reached native 74d5bc with a missing light row (12-03 crash at +74d5c5 on
 * BR-36C, a slot-1 host). Every guard host gets the light-row check. */
static int guarded_cycle_host(uint64_t resource){
 if(guarded_light_host(resource))return 1;
 for(unsigned i=0;i<guard_count;i++)if(guard_hosts[i]==resource)return 1;
 return 0;
}
/* Returns 1 found, 0 absent, -1 unreadable/unsupported. Unknown is never
 * treated as absent. Bound probing so a damaged map cannot stall switching. */
static int guard_index(uintptr_t map,uint32_t key,uint32_t* result){
 uint64_t entries=0;uint32_t slots=0,empty=0,mult=0;
 if(guard_api->read(map,&entries,8)||guard_api->read(map+8,&slots,4)||
    guard_api->read(map+12,&empty,4)||guard_api->read(map+16,&mult,4)||
    !entries||!slots||(slots&(slots-1))||slots>1048576)return -1;
 if(key==empty)return 0;
 for(uint32_t p=0;p<slots&&p<64;p++){
  uint32_t pair[2];uintptr_t at=(uintptr_t)entries+8ull*((key*mult+p)&(slots-1));
  if(guard_api->read(at,pair,8))return -1;
  if(pair[0]==empty)return 0;
  if(pair[0]==key){if(pair[1]==UINT32_MAX)return 0;*result=pair[1];return 1;}
 }
 return -1;
}
static uintptr_t guard_child_link(uint32_t weapon){
 uintptr_t cwc=0,rows=0;
 uint32_t index=0;
 if(guard_api->read(guard_game+0x3326a38u,&cwc,8)||!cwc||
    guard_index(cwc+0x278,weapon,&index)!=1||index>=1048576||
    guard_api->read(cwc+0x2a0,&rows,8)||!rows)return 0;
 return rows+128ull*index+0x64;
}
static int guard_has_light(uint32_t child){
 uintptr_t lights=0;
 uint32_t index=0;
 if(guard_api->read(guard_game+0x3326910u,&lights,8)||!lights)return -1;
 return guard_index(lights+0x28,child,&index);
}
static uint32_t guard_child(uint32_t weapon){
 uintptr_t desc=(uintptr_t)guard_descriptor(weapon),wieldable=0;
 uint64_t resource=0;uint32_t entity=UINT32_MAX,child=UINT32_MAX,ignored=0;
 if(!desc||guard_api->read(desc,&resource,8)||guard_api->read(desc+8,&entity,4)||entity!=weapon)return guard_none;
 unsigned h=0;for(;h<guard_count&&guard_hosts[h]!=resource;h++){}if(h==guard_count)return guard_none;
 uintptr_t link=guard_child_link(weapon);
 if(!link||guard_api->read(link,&child,4)||child==guard_none||child==entity||
    guard_api->read(guard_game+0x3326730u,&wieldable,8)||!wieldable||
    guard_index(wieldable+0x18,child,&ignored)!=0)return guard_none;
 uint32_t none=guard_none,check=UINT32_MAX;
 if(guard_api->write(link,&none,4)||guard_api->read(link,&check,4)||check!=none){
  guard_api->write(link,&child,4);return guard_none;
 }
 /* Flashlights have a light row but no wieldable row. Hide that child only
  * for the native Wield call, then revalidate its current association. */
 if(guarded_light_host(resource)&&guard_has_light(child)==1)return child;
 if(guard_reports++<16)guard_api->log(guard_owner,
  "Attachments stale-child guard: host %016llx entity %u child %u has no wieldable entry; cleared runtime link only",
  (unsigned long long)resource,entity,child);
 return guard_none;
}
static void guard_wield(void* manager,uint32_t avatar,uint32_t slot,uint32_t weapon,uint32_t extra){
 uint32_t child=guard_child(weapon);
 uintptr_t original_link=child==guard_none?0:guard_child_link(weapon);
 guard_next(manager,avatar,slot,weapon,extra);
 if(!original_link||guard_child_link(weapon)!=original_link||guard_has_light(child)!=1)return;
 uint32_t current=0;
 if(guard_api->read(original_link,&current,4)||current!=guard_none)return;
 if(!guard_api->write(original_link,&child,4)&&guard_reports++<16)
  guard_api->log(guard_owner,"Attachments: flashlight link restored after Wield");
}

/* The native flashlight action indexes its rows through the linked child,
 * then sends that child's mode. Without a row there is no mode to cycle. */
static uint32_t guard_flashlight_cycle(uintptr_t unused,uint32_t weapon){
 uintptr_t descriptor=(uintptr_t)guard_descriptor(weapon);
 uint64_t resource=0;
 uint32_t entity=0;
 if(!descriptor||guard_api->read(descriptor,&resource,8)||!guarded_cycle_host(resource)||
    guard_api->read(descriptor+8,&entity,4)||entity!=weapon)
  return flashlight_next(unused,weapon);

 uintptr_t cwc=0,rows=0;
 uint32_t index=0,child=0;
 if(guard_api->read(guard_game+0x3326a38u,&cwc,8)||!cwc)
  return flashlight_next(unused,weapon);
 int status=guard_index(cwc+0x278,weapon,&index);
 if(status==0)return 0;
 if(status!=1||index>=1048576||guard_api->read(cwc+0x2a0,&rows,8)||!rows||
    guard_api->read(rows+128ull*index+0x64,&child,4))
  return flashlight_next(unused,weapon);
 if(child==guard_none)return 0;
 if(guard_has_light(child)==0)return 0;
 return flashlight_next(unused,weapon);
}

int pack_flashlight_guard_ready(const HfApi* api,HfMod* mod){
 if(flashlight_next)return 1;
 static const unsigned char entry[]={0x48,0x89,0x5c,0x24,0x20,0x55,0x56,0x57,
  0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x40};
 static const unsigned char lookup[]={0x48,0x8b,0x47,0x50,0x8b,0xd1,0x41,0x8b,0xc8,0x8b,0x5c,0xd0,0x04};
 unsigned char code[sizeof entry];
 if(!guard_descriptor||!api->hook_ex||
    api->read_code(guard_game+0x74d3d0u,code,sizeof entry)||memcmp(code,entry,sizeof entry)||
    api->read_code(guard_game+0x74d5bcu,code,sizeof lookup)||memcmp(code,lookup,sizeof lookup))
  return 0;
 if(api->hook_ex(mod,guard_game+0x74d3d0u,(void*)guard_flashlight_cycle,(void**)&flashlight_next,300))
  return 0;
 api->log(mod,"Attachments: flashlight mode lookup guard installed for %u hosts (%u light hosts)",guard_count>light_count?guard_count:light_count,light_count);
 return 1;
}

int pack_child_guard_ready(const HfApi* api,HfMod* mod){
 if(guard_installed)return 1;
 guard_api=api;guard_owner=mod;
 size_t size=0;guard_game=api->module_base("game.dll",&size);
 static const unsigned char pin[]={0x44,0x88,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08};
 unsigned char code[sizeof pin];
 if(!guard_game||size<0x3483c38u||!api->hook_function||
    api->read_code(guard_game+0x7882e0u,code,sizeof code)||memcmp(code,pin,sizeof pin))return 0;
 /* Native788528 compares child with this zero-valued entity sentinel;
  * UINT32_MAX belongs to map indices, not this runtime entity field. */
 if(api->read(guard_game+0x3483c34u,&guard_none,4)||guard_none!=0)return 0;
 guard_descriptor=(HfFn_EntityDescriptor)api->function(mod,"EntityDescriptor");
 if(!guard_descriptor)return 0;
 RearmedEffectHost hosts[1024];unsigned n=pack_effect_hosts(hosts,1024);
 guard_count=0;light_count=0;
 for(unsigned i=0;i<n;i++)if(hosts[i].slot==1||hosts[i].slot==3){
  uint64_t resource=api->weapon_entity(hosts[i].item);if(!resource)continue;
  if(hosts[i].slot==3&&!guarded_light_host(resource)){
   if(light_count==256)return 0;
   light_hosts[light_count++]=resource;
  }
  unsigned j=0;for(;j<guard_count&&guard_hosts[j]!=resource;j++){}
  if(j==guard_count){if(guard_count==256)return 0;guard_hosts[guard_count++]=resource;}
 }
 if(!guard_count)return 1;
 if(api->hook_function(mod,"Wield",(void*)guard_wield,(void**)&guard_next,300))return 0;
 guard_installed=1;api->log(mod,"Attachments: reviewed stale-child guard installed for %u GP31 hosts; valid children and all native hosts unchanged",guard_count);
 return 1;
}
