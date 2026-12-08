#include <assert.h>
#include <stdio.h>
#include "../src/weapon_animations.c"
static unsigned char ds[5][24],unit_obj[1024];static uintptr_t units[32],vt[64];static uint8_t generations[32];static HfEventCallback load_cb,ready_cb;static HfWeaponListener listener;static HfTickCallback tick;static unsigned hooks,wields,calls,fits,bad_pin,missing;
static uint32_t choice_value;
static uint32_t* original_choice(uint32_t* out,uint32_t w,uint32_t k){(void)w;(void)k;*out=choice_value;__asm__ volatile("pxor %%xmm3,%%xmm3":::"xmm3");return out;}static uintptr_t got_clip,got_pool;static const uintptr_t fake_exe=0x10000000,core=0x20000000,manager=0x30000000,unit_manager=0x40000000,player=0x50000000;
static uint8_t* desc(uint32_t id){return id>=1&&id<=5?ds[id-1]:NULL;}
static int rd(uintptr_t p,void* b,size_t n){uintptr_t v=0;if(p==fake_exe+0x1a10208)v=core;else if(p==core+0x3f8)v=manager;else if(p==fake_exe+0x1a100f0)v=unit_manager;else if(p==unit_manager+0x88)v=(uintptr_t)units;else if(p==unit_manager+0xa0)v=(uintptr_t)generations;else if(p==unit_manager+0x98){uint32_t c=32;assert(n==4);memcpy(b,&c,4);return 0;}else{memcpy(b,(void*)p,n);return 0;}assert(n==8);memcpy(b,&v,8);return 0;}
static int code(uintptr_t p,void* b,size_t n){if(p==fake_exe+0x4ecff0){assert(n==sizeof insert_pin);memcpy(b,insert_pin,n);if(bad_pin)((char*)b)[0]^=1;}else if(p==fake_exe+0x5f2290){assert(n==sizeof resource_get_pin);memcpy(b,resource_get_pin,n);}else if(p==0x70000000+0x11c3030){unsigned char pin[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x20};assert(n==sizeof pin);memcpy(b,pin,n);}else{unsigned char getter[]={0x48,0x8b,0x81,0x68,1,0,0,0xc3};assert(p==fake_exe+0x2bD9a0&&n==8);memcpy(b,getter,8);}return 0;}
static uint8_t available(uint64_t t,uint64_t n){assert(t==0x931e336d7646cc26ull&&n);return !missing;}
static uintptr_t fn(HfMod* m,const char* n){(void)m;return !strcmp(n,"EntityDescriptor")?(uintptr_t)desc:!strcmp(n,"CanGetResource")?(uintptr_t)available:0;}
static uintptr_t modbase(const char* n,size_t* s){*s=0x4000000;return !strcmp(n,"helldivers2.exe")?fake_exe:0x70000000;}
static void* get(void* m,const uint64_t* type,const uint64_t* key,uint64_t* resolved){assert((uintptr_t)m==manager&&*type==0x931e336d7646cc26ull&&!resolved);unsigned n=0;for(unsigned t=0;t<TARGET_COUNT;t++)for(unsigned i=0;i<targets[t].count;i++,n++){Clip* c=&targets[t].clips[i];if(*key==c->from)return(void*)(uintptr_t)(0x1000+n*0x100);if(*key==c->to)return(void*)(uintptr_t)(0x8000+n*0x100);}assert(0);return NULL;}
static void original_wield(void* m,uint32_t a,uint32_t s,uint32_t w,uint32_t e){assert(m==(void*)99&&a==1&&s==2&&e==3);(void)w;wields++;}
static void* original_insert(uintptr_t p,uint32_t* out,uintptr_t c,uint8_t loop,const float* speed,float blend){assert(loop==1&&*speed==.75f&&blend==.25f);got_pool=p;got_clip=c;calls++;return out;}
static int hook_named(HfMod* m,const char* n,void* d,void** next,int32_t p){(void)m;assert(!strcmp(n,"Wield")&&d==(void*)wield&&p==200);*next=(void*)original_wield;hooks++;return 0;}
static int hook_raw(HfMod* m,uintptr_t p,void* d,void** next,int32_t priority){(void)m;assert(priority==200);if(p==fake_exe+0x4ecff0){assert(d==(void*)insert_clip);*next=(void*)original_insert;}else{assert(p==0x70000000+0x11c3030&&d==(void*)covenant_choice);*next=(void*)original_choice;}hooks++;return 0;}
static int on(HfMod* m,HfEvent e,HfEventCallback f,void* u){(void)m;assert(!u);if(e==HF_EVENT_GAME_LOADED)load_cb=f;else{assert(e==HF_EVENT_ENTITIES_READY);ready_cb=f;}return 0;}
static int sub(HfMod* m,uint32_t k,HfListener f,void* u,int32_t p){(void)m;assert(k==HF_ON_WEAPON&&!u&&p==200);listener=(HfWeaponListener)f;return 1;}
static void logmsg(HfMod* m,const char* f,...){(void)m;(void)f;}
int rearmed_tick_add(const HfApi* h,HfMod* m,HfTickCallback f,void* u){(void)h;(void)m;assert(!u);tick=f;return 1;}
int rc_fit_liberator_fps(const HfApi* h,uint64_t e){(void)h;assert(e==targets[0].entity||e==targets[1].entity);return 1;}
int rc_fit_swp_reload_pose(const HfApi* h,uint64_t e){(void)h;assert(e==0x8a64ef8de6323e78ull);fits++;return 1;}
static void check(uintptr_t p,uintptr_t c,uintptr_t want){uint32_t out=0;float speed=.75f;assert(insert_clip(p,&out,c,1,&speed,.25f)==&out&&got_clip==want&&got_pool==p);}
int main(void){
 HfApi hf={0};hf.function=fn;hf.module_base=modbase;hf.hook_function=hook_named;hf.hook_ex=hook_raw;hf.read=rd;hf.read_code=code;hf.on=on;hf.subscribe=sub;hf.log=logmsg;assert(!marlon_weapon_animations_init(&hf,NULL));assert(!hooks&&load_cb&&ready_cb&&tick&&listener);
 uint32_t unit=(2u<<22)|9;memcpy(ds[0]+12,&unit,4);memcpy(ds[1],&targets[0].entity,8);memcpy(ds[2],&targets[1].entity,8);memcpy(ds[4],&targets[2].entity,8);units[9]=(uintptr_t)unit_obj;generations[9]=2;uintptr_t v=(uintptr_t)vt;memcpy(unit_obj,&v,8);memcpy(unit_obj+0x168,&player,8);vt[0x1a8/8]=fake_exe+0x2bd9a0;
 bad_pin=1;load_cb(NULL,HF_EVENT_GAME_LOADED,NULL);assert(!hooks&&!hooks_ready);bad_pin=0;load_cb(NULL,HF_EVENT_GAME_LOADED,NULL);assert(hooks==3&&hooks_ready);resource_get=get;
 ready_cb(NULL,HF_EVENT_ENTITIES_READY,NULL);missing=1;assert(!cache_clips()&&!enabled);missing=0;tick(NULL,0,NULL);tick(NULL,0,NULL);assert(fits==1&&clips_ready&&swp_fitted&&fps_fitted[0]&&fps_fitted[1]&&!pending&&enabled);
 uintptr_t pool=player+8;check(pool,quorum_clips[0].original,quorum_clips[0].original);wield((void*)99,1,2,2,3);assert(wields==1);
 for(unsigned i=0;i<2;i++)check(pool,quorum_clips[i].original,quorum_clips[i].replacement);
 check(999,quorum_clips[0].original,quorum_clips[0].original);check(pool,123,123);check(pool,lifeline_clips[0].original,lifeline_clips[0].original);
 HfWeaponEvent e={0};e.avatar=1;e.entity=3;listener(NULL,&e,NULL);for(unsigned i=0;i<4;i++)check(pool,lifeline_clips[i].original,lifeline_clips[i].replacement);
 check(pool,quorum_clips[0].original,quorum_clips[0].original);remember(1,5);for(unsigned i=0;i<8;i++)check(pool,covenant_clips[i].original,covenant_clips[i].replacement);wield((void*)99,1,2,4,3);check(pool,lifeline_clips[0].original,lifeline_clips[0].original);remember(1,2);generations[9]=3;assert(!avatar_pool(unit));generations[9]=2;
 uintptr_t prior=quorum_clips[0].original;ready_cb(NULL,HF_EVENT_ENTITIES_READY,NULL);check(pool,prior,prior);assert(hooks==3&&calls==21);
 uint32_t out=0;const uint32_t from[]={0x282d892c,0xf511ec9d,0xee3187f8,0x8feeabf8},to[]={0x96106b35,0xa465de63,0xb0183fba,0xe62931b3};for(unsigned i=0;i<4;i++){choice_value=from[i];assert(covenant_choice(&out,5,i%2?3:1)==&out&&out==to[i]);assert(covenant_choice(&out,2,1)==&out&&out==from[i]);assert(covenant_choice(&out,5,2)==&out&&out==from[i]);}choice_value=123;assert(covenant_choice(&out,5,1)==&out&&out==123);
 puts("PASS: actual graph-insertion adapter routes all14 source/private mappings only for correct avatar/weapon; native arguments/return preserved; Covenant-only magazine reload selection guarded; bad pins/generation/absent resources/switch/reset guarded; no forced reload/timing change");return 0;
}
