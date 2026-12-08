#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "weapon_animations.h"
#include "covenant.h"
#include "native_compat.h"
#include "tick_dispatch.h"
#include "reload_pins.h"
/* Build25480438 common clip insertion: called by normal graph playback at
 * 56128b/561553/56ab9d and by manual crossfade at55c569. Its sole instance
 * allocator call is4ed036->4ecd70. Six arguments reviewed through every stack
 * read in4ecff0..4ed14f. Never force a reload or alter the graph's timing. */
typedef void* (*InsertFn)(uintptr_t,uint32_t*,uintptr_t,uint8_t,const float*,float);
typedef struct Clip {uint64_t from,to;uintptr_t original,replacement;} Clip;
static Clip quorum_clips[]={
 {0xdb0c587083e5aafeull,0x9497d575b87d3137ull,0,0},
 {0x8370f553c96e1b1dull,0xb2d3431e8042641cull,0,0}};
static Clip lifeline_clips[]={
 {0x07156875671cf8faull,0x12c2f5f2ede313e6ull,0,0},
 {0x68cf32f791fcc2d3ull,0x27540132b63b3a5eull,0,0},
 {0x6e7867c063a0317aull,0x128ee34048e2c913ull,0,0},
 {0x8a78dcd57530bd2cull,0xc50d18029f50c9dcull,0,0}};
static Clip covenant_clips[]={{0x9b9a14ef5c3b9617ull,0x2bdf94b0ef80fe69ull,0,0},{0xd4d693bdba940346ull,0x441ee7b236eeaff3ull,0,0},{0x8ef279c7b0e1d7a4ull,0x1917cf611b407c4dull,0,0},{0xcf90116f1bdca93full,0xb44a79d56e72745cull,0,0},{0x771711880ad309b9ull,0xcfaf384210e8a919ull,0,0},{0x9b242ecd3ae2e034ull,0x1aeae551be592411ull,0,0},
 /* The source replaces the full Legacy reload but does not supply separate
  * partial clips. Use that supplied motion for its standing/crouched partial
  * states as well. Native reload ability, timing, events and blending remain. */
 {0x8f5ab5b8e1058ca7ull,0x2bdf94b0ef80fe69ull,0,0},
 {0x1ee5d24c7dd480fcull,0x441ee7b236eeaff3ull,0,0}};
static const struct {uint64_t entity;const char* name;Clip* clips;unsigned count;} targets[]={
 {0x42805ecb50b33d53ull,"Quorum",quorum_clips,2},
 {0xe4f61bafd58d76a6ull,"Lifeline",lifeline_clips,4},
 {COVENANT_ENTITY,"Covenant",covenant_clips,8}};
#define TARGET_COUNT (sizeof targets/sizeof *targets)

static struct {uint32_t avatar;uintptr_t pool;unsigned target;} active[64];
static SRWLOCK lock=SRWLOCK_INIT;
static const HfApi* api;static HfMod* owner;
static HfFn_EntityDescriptor descriptor;static HfFn_CanGetResource can_get;
static HfFn_ResourceManagerGet resource_get;static HfFn_Wield next_wield;
static InsertFn next_insert;static uintptr_t exe;static int hooks_ready;
static volatile LONG enabled,route_logs;
static unsigned pending,swp_fitted,clips_ready,fps_fitted[2];static ULONGLONG started,next_poll;
static int target_index(uint64_t resource){for(unsigned i=0;i<TARGET_COUNT;i++)if(targets[i].entity==resource)return(int)i;return -1;}
static uintptr_t avatar_pool(uint32_t handle){
 uintptr_t manager=0,table=0,generations=0,unit=0,vtable=0,getter=0,player=0;uint32_t count=0,index=handle&0x3fffff;uint8_t generation=0;
 static const unsigned char getter_pin[]={0x48,0x8b,0x81,0x68,0x01,0x00,0x00,0xc3};unsigned char code[8];
 if(!exe||!handle||api->read(exe+0x1a100f0,&manager,8)||!manager||api->read(manager+0x98,&count,4)||index>=count||count>0x400000||
    api->read(manager+0xa0,&generations,8)||!generations||api->read(generations+index,&generation,1)||generation!=(handle>>22)||
    api->read(manager+0x88,&table,8)||!table||api->read(table+8ull*index,&unit,8)||!unit||api->read(unit,&vtable,8)||!vtable||
    api->read(vtable+0x1a8,&getter,8)||getter<exe||api->read_code(getter,code,8)||memcmp(code,getter_pin,8)||
    api->read(unit+0x168,&player,8)||!player)return 0;
 return player+8;
}
static void remember(uint32_t avatar,uint32_t weapon){
 if(!avatar||!descriptor)return;
 uint64_t resource=0;uint32_t unit=0;int target=-1;uintptr_t pool=0,wd=weapon?(uintptr_t)descriptor(weapon):0;
 if(wd&&!api->read(wd,&resource,8))target=target_index(resource);
 if(target>=0){uintptr_t ad=(uintptr_t)descriptor(avatar);if(ad&&!api->read(ad+12,&unit,4))pool=avatar_pool(unit);}
 AcquireSRWLockExclusive(&lock);unsigned slot=64;
 for(unsigned i=0;i<64;i++)if(active[i].avatar==avatar){slot=i;break;}
 if(slot==64&&pool)for(unsigned i=0;i<64;i++)if(!active[i].pool){slot=i;break;}
 if(slot<64){active[slot].avatar=pool?avatar:0;active[slot].pool=pool;active[slot].target=target<0?0:(unsigned)target;}
 ReleaseSRWLockExclusive(&lock);
}
static uintptr_t routed(uintptr_t pool,uintptr_t clip){
 if(!pool||!clip||!InterlockedCompareExchange(&enabled,0,0))return clip;
 AcquireSRWLockShared(&lock);int target=-1;uintptr_t result=clip;
 for(unsigned i=0;i<64;i++)if(active[i].pool==pool){target=(int)active[i].target;break;}
 if(target>=0)for(unsigned i=0;i<targets[target].count;i++){
  const Clip* c=&targets[target].clips[i];if(c->original==clip&&c->replacement){result=c->replacement;break;}
 }
 ReleaseSRWLockShared(&lock);return result;
}
static void* insert_clip(uintptr_t pool,uint32_t* out,uintptr_t clip,uint8_t loop,const float* speed,float blend){
 uintptr_t next=routed(pool,clip);
 if(next!=clip&&InterlockedIncrement(&route_logs)<=8)api->log(owner,"Marlon supplied reload PLAYED: player pool %p clip %p -> %p",(void*)pool,(void*)clip,(void*)next);
 return next_insert(pool,out,next,loop,speed,blend);
}
static void wield(void* manager,uint32_t avatar,uint32_t slot,uint32_t weapon,uint32_t extra){next_wield(manager,avatar,slot,weapon,extra);remember(avatar,weapon);}
static void changed(HfMod* mod,const HfWeaponEvent* event,void* user){
 (void)mod;(void)user;if(!event)return;if(event->previous_avatar&&event->previous_avatar!=event->avatar)remember(event->previous_avatar,0);remember(event->avatar,event->entity);
}
typedef uint32_t* (*ReloadChoiceFn)(uint32_t*,uint32_t,uint32_t);
static ReloadChoiceFn next_choice;
static uint32_t* covenant_choice(uint32_t* out,uint32_t weapon,uint32_t kind){
 _Alignas(16) unsigned char saved[96];
 __asm__ volatile("movaps %%xmm0,0(%0); movaps %%xmm1,16(%0); movaps %%xmm2,32(%0); movaps %%xmm3,48(%0); movaps %%xmm4,64(%0); movaps %%xmm5,80(%0)"::"r"(saved):"memory");
 uint32_t* result=next_choice(out,weapon,kind);
 if(result==out&&out&&(kind==1||kind==3)&&descriptor){
  uint64_t resource=0;uintptr_t row=(uintptr_t)descriptor(weapon);
  if(row&&!api->read(row,&resource,8)&&resource==COVENANT_ENTITY){
   uint32_t current=0;if(!api->read((uintptr_t)out,&current,4)){
    static const uint32_t from[]={0x282d892c,0xf511ec9d,0xee3187f8,0x8feeabf8};
    static const uint32_t to[]={0x96106b35,0xa465de63,0xb0183fba,0xe62931b3};
    for(unsigned i=0;i<4;i++)if(current==from[i]){memcpy(out,&to[i],4);break;}
   }
  }
 }
 __asm__ volatile("movaps 0(%0),%%xmm0; movaps 16(%0),%%xmm1; movaps 32(%0),%%xmm2; movaps 48(%0),%%xmm3; movaps 64(%0),%%xmm4; movaps 80(%0),%%xmm5"::"r"(saved):"xmm0","xmm1","xmm2","xmm3","xmm4","xmm5","memory");
 return result;
}
static void loaded(HfMod* mod,HfEvent event,void* user){
 (void)event;(void)user;size_t size=0;exe=api->module_base("helldivers2.exe",&size);unsigned char code[64];
 descriptor=(HfFn_EntityDescriptor)api->function(mod,"EntityDescriptor");can_get=(HfFn_CanGetResource)api->function(mod,"CanGetResource");
 if(!descriptor||!can_get||!exe||size<0x1a10210||api->read_code(exe+0x4ecff0,code,sizeof insert_pin)||memcmp(code,insert_pin,sizeof insert_pin)||
    api->read_code(exe+0x5f2290,code,sizeof resource_get_pin)||memcmp(code,resource_get_pin,sizeof resource_get_pin)){
  api->log(mod,"Marlon reload routing: engine code differs from reviewed25480438; native clips retained");return;
 }
 resource_get=(HfFn_ResourceManagerGet)(exe+0x5f2290);
 if(api->hook_function(mod,"Wield",(void*)wield,(void**)&next_wield,200)||api->hook_ex(mod,exe+0x4ecff0,(void*)insert_clip,(void**)&next_insert,200)){
  api->log(mod,"Marlon reload routing unavailable; native clips retained");return;
 }
 size_t game_size=0;uintptr_t game=api->module_base("game.dll",&game_size);
 static const unsigned char selector_pin[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x20};
 if(game&&game_size>0x11c3050&&!api->read_code(game+0x11c3030,code,sizeof selector_pin)&&!memcmp(code,selector_pin,sizeof selector_pin)){
  if(api->hook_ex(mod,game+0x11c3030,(void*)covenant_choice,(void**)&next_choice,200))api->log(mod,"Covenant magazine reload-event routing unavailable");
 }else api->log(mod,"Covenant reload selector differs; own Legacy reload events retained");
 hooks_ready=1;api->log(mod,"Marlon reload: reviewed common graph clip insertion hooked; fourteen scoped reload mappings await residency");
}
static int cache_clips(void){
 if(!hooks_ready)return 0;uintptr_t core=0,manager=0;const uint64_t type=0x931e336d7646cc26ull;unsigned mask=0;
 if(api->read(exe+0x1a10208,&core,8)||!core||api->read(core+0x3f8,&manager,8)||!manager)return 0;
 for(unsigned t=0;t<TARGET_COUNT;t++){
  uintptr_t orig[8],replacement[8];unsigned n=0;
  for(unsigned i=0;i<targets[t].count;i++){
   Clip* c=&targets[t].clips[i];if(!can_get(type,c->from)||!can_get(type,c->to))break;
   orig[n]=(uintptr_t)resource_get((void*)manager,&type,&c->from,NULL);replacement[n]=(uintptr_t)resource_get((void*)manager,&type,&c->to,NULL);
   if(!orig[n]||!replacement[n]||orig[n]==replacement[n])break;n++;
  }
  if(n!=targets[t].count){AcquireSRWLockExclusive(&lock);for(unsigned i=0;i<targets[t].count;i++)targets[t].clips[i].original=targets[t].clips[i].replacement=0;ReleaseSRWLockExclusive(&lock);continue;}
  AcquireSRWLockExclusive(&lock);for(unsigned i=0;i<n;i++){targets[t].clips[i].original=orig[i];targets[t].clips[i].replacement=replacement[i];}ReleaseSRWLockExclusive(&lock);mask|=1u<<t;
 }
 /* A missing new weapon must never disable the two accepted reloads. */
 if(mask)InterlockedExchange(&enabled,1);return mask==((1u<<TARGET_COUNT)-1);
}
static void entities(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)event;(void)user;InterlockedExchange(&enabled,0);pending=1;swp_fitted=clips_ready=0;memset(fps_fitted,0,sizeof fps_fitted);started=GetTickCount64();next_poll=0;
 AcquireSRWLockExclusive(&lock);memset(active,0,sizeof active);for(unsigned t=0;t<TARGET_COUNT;t++)for(unsigned i=0;i<targets[t].count;i++)targets[t].clips[i].original=targets[t].clips[i].replacement=0;ReleaseSRWLockExclusive(&lock);
}
static void fit(HfMod* mod,float dt,void* user){
 (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_poll)return;next_poll=now+250;
 if(now-started>90000){pending=0;api->log(mod,"Marlon reload setup incomplete: custom clips=%u SWP pose=%u",clips_ready,swp_fitted);return;}
 for(unsigned i=0;i<2;i++)if(!fps_fitted[i]&&rc_fit_liberator_fps(api,targets[i].entity)){fps_fitted[i]=1;api->log(mod,"Marlon %s: Liberator grip90 and first-person placement verified on private rows; supplied gun/reload resources and native timing retained",targets[i].name);}
 if(!swp_fitted&&rc_fit_swp_reload_pose(api,0x8a64ef8de6323e78ull)){swp_fitted=1;api->log(mod,"Marlon SWP45: Reprimand grip/handedness paired with its reload ability and synchronized private magazine clips");}
 if(!clips_ready&&cache_clips()){clips_ready=1;api->log(mod,"Marlon Quorum/Lifeline/Covenant: all14 reload mappings resident; scoped graph routing enabled");}
 if(swp_fitted&&clips_ready&&fps_fitted[0]&&fps_fitted[1])pending=0;
}
int marlon_weapon_animations_init(const HfApi* hf,HfMod* mod){
 api=hf;owner=mod;if(!hf->function||!hf->hook_function||!hf->hook_ex||!hf->subscribe)return 1;
 if(!hf->subscribe(mod,HF_ON_WEAPON,(HfListener)changed,NULL,200))return 1;
 return hf->on(mod,HF_EVENT_GAME_LOADED,loaded,NULL)||hf->on(mod,HF_EVENT_ENTITIES_READY,entities,NULL)||!rearmed_tick_add(hf,mod,fit,NULL);
}
