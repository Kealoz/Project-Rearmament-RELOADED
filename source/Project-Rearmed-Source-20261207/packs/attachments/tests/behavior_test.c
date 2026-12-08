#include <assert.h>
#include <stdio.h>
#include "../src/behavior.c"
void pack_label_refresh(uint32_t entity){(void)entity;}
void pack_label_assembled(uint32_t entity,uint64_t resource,unsigned variant){assert(entity==23&&resource==0x1234567890abcdefull&&variant<=1);}
static const RearmedEffectHost fixture_effects[]={{0xffa15058u,0x7feea88f936e084cull,5,-1},{0xffa15058u,0xed12336bfb9946b7ull,5,-1},{0xffa15058u,0xe0a220bf2ab3211aull,5,-1},{0xffa15058u,0x4d5ddefa48e060abull,5,-1},{0xffa15058u,0xac23c672723dce56ull,4,0},{0xffa15058u,0x5980fb862fded04eull,1,-1},{0xffa15058u,0x51c26b09cd8dc2b5ull,1,-1}};
unsigned pack_effect_hosts(RearmedEffectHost* out,unsigned cap){unsigned n=sizeof fixture_effects/sizeof *fixture_effects;assert(cap>=n);memcpy(out,fixture_effects,sizeof fixture_effects);return n;}
int pack_delta_fast_reload(const uint64_t* keys,unsigned n,float* out){for(unsigned i=0;i<n;i++)if(keys[i]==0x7feea88f936e084cull){*out=2.5f;return 1;}return 0;}
static unsigned char wd[1232],pw[616],reload[80],base_wd[1232],base_pw[616],base_reload[80],snap_wd[1232],snap_pw[616],snap_reload[80];
static unsigned char world_bytes[0x757300];static uint32_t map[8][2];
static uintptr_t fail_at;static unsigned calls,writes,fail_write,hooks;static int aliases,bad_pin;
static int visible_cost_delta;
static struct {uint64_t resource;uint32_t entity,pad;} desc={0x1234567890abcdefull,23,0};
static struct {uint32_t count,pad;uint64_t keys[10];} list;
static int rd(uintptr_t p,void* out,size_t n){if(p==0x105740b0u){assert(n==sizeof apply_pin);memcpy(out,apply_pin,n);if(bad_pin)((unsigned char*)out)[0]^=1;return 0;}if(!p)return 1;memcpy(out,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* in,size_t n){
 int good=(p>=(uintptr_t)base_wd+160&&p+n<=(uintptr_t)base_wd+184)||(p>=(uintptr_t)wd&&p+n<=(uintptr_t)wd+sizeof wd)||(p>=(uintptr_t)pw&&p+n<=(uintptr_t)pw+sizeof pw)||(p>=(uintptr_t)reload&&p+n<=(uintptr_t)reload+sizeof reload);assert(good);writes++;
 if(fail_write&&(!fail_at||p==fail_at)){fail_write=0;return 1;}memcpy((void*)p,in,n);return 0;
}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static uint64_t weapon(uint32_t item){return item==0xffa15058u?desc.resource:0;}
static uintptr_t record(const char* name,uint64_t entity,uint32_t* n){
 assert(entity==desc.resource);if(!strcmp(name,"WeaponDataComponentData")){*n=sizeof base_wd;return(uintptr_t)base_wd;}
 if(!strcmp(name,"ProjectileWeaponComponentData")){*n=sizeof base_pw;return(uintptr_t)base_pw;}
 if(!strcmp(name,"WeaponReloadComponentData")){*n=sizeof base_reload;return(uintptr_t)base_reload;}assert(0);return 0;
}
static void* wd_get(void* d){assert(d==&desc);return aliases?base_wd:wd;}
static void* pw_get(void* d){assert(d==&desc);return aliases?base_pw:pw;}
int pack_delta_horizontal(const uint64_t* keys,unsigned count,float base,float* out){(void)keys;(void)count;*out=base;return 1;}
int pack_delta_ergo(const uint64_t* keys,unsigned count,float base,float* out){
 *out=base;for(unsigned i=0;i<count;i++){
  if(keys[i]==0xe0a220bf2ab3211aull)*out=-20.0f;
  if(keys[i]==0xac23c672723dce56ull)*out=-10.0f;
 }return 1;
}
static void original(void* world,uint8_t* d,void* third,void* fourth){
 assert(world==world_bytes&&d==(uint8_t*)&desc&&third==(void*)0x9999&&fourth==&list);calls++;
 memcpy(wd,base_wd,sizeof wd);memcpy(pw,base_pw,sizeof pw);memcpy(reload,base_reload,sizeof reload);
 for(unsigned i=0;i<list.count&&i<10;i++){
  if((list.keys[i]==0x5980fb862fded04eull||list.keys[i]==0x51c26b09cd8dc2b5ull)){if(visible_cost_delta){float cost=-12;memcpy(wd+960,&cost,4);}else{uint32_t mode=8;memcpy(wd+156,&mode,4);}}
  if(list.keys[i]==0xe0a220bf2ab3211aull){float e=-20.0f;memcpy(wd+960,&e,4);}
  if(list.keys[i]==0xac23c672723dce56ull){float e=-10.0f;memcpy(wd+960,&e,4);uint64_t muzzle=0xe97a19938695f2c6ull;memcpy(pw+224,&muzzle,8);}
  if(list.keys[i]==0xe0a220bf2ab3211aull||list.keys[i]==0xed12336bfb9946b7ull||list.keys[i]==0x4d5ddefa48e060abull)memset(reload+8,0x77,52);
 }
}
static uintptr_t module(const char* name,size_t* n){assert(!strcmp(name,"game.dll"));*n=0x4000000;return 0x10000000;}
static uintptr_t function(HfMod* m,const char* name){(void)m;return!strcmp(name,"ApplySpawnDeltas")?0x105740b0u:!strcmp(name,"WeaponDataRecord")?(uintptr_t)wd_get:!strcmp(name,"ProjectileWeaponRecord")?(uintptr_t)pw_get:0;}
static int hook(HfMod* m,uintptr_t at,void* detour,void** next,int32_t priority){(void)m;assert(at==0x105740b0u&&detour==(void*)apply&&priority==100);*next=(void*)original;hooks++;return 0;}
static void invoke(void){apply(world_bytes,(uint8_t*)&desc,(void*)0x9999,&list);assert((!memcmp(base_wd,snap_wd,160)&&!memcmp(base_wd+184,snap_wd+184,sizeof base_wd-184))&&!memcmp(base_pw,snap_pw,sizeof base_pw)&&!memcmp(base_reload,snap_reload,sizeof base_reload));}
int main(void){
 HfApi hf={0};hf.read=rd;hf.read_code=rd;hf.write=wr;hf.weapon_entity=weapon;hf.component_record=record;hf.log=quiet;hf.module_base=module;hf.function=function;hf.hook_ex=hook;api=&hf;for(unsigned i=0;i<sizeof effect_hosts/sizeof *effect_hosts;i++)host_entities[i]=weapon(effect_hosts[i].item);next_apply=original;weapon_data=wd_get;projectile_data=pw_get;
 bad_pin=1;assert(!pack_behavior_ready(&hf,NULL)&&!hooks);bad_pin=0;assert(pack_behavior_ready(&hf,NULL)&&hooks==1);assert(pack_behavior_ready(&hf,NULL)&&hooks==1);
 memset(base_wd,0x12,sizeof base_wd);memset(base_pw,0x34,sizeof base_pw);memset(base_reload,0x56,sizeof base_reload);
 memset(base_wd+160,0,24);
 memcpy(snap_wd,base_wd,sizeof base_wd);memcpy(snap_pw,base_pw,sizeof base_pw);memcpy(snap_reload,base_reload,sizeof base_reload);
 uintptr_t m=(uintptr_t)world_bytes+0x7571c8,map_address=(uintptr_t)map,data=(uintptr_t)reload;uint32_t slots=8,empty=UINT32_MAX,mult=1,live=1;
 memcpy((void*)(m+0x60),&map_address,8);memcpy((void*)(m+0x68),&slots,4);memcpy((void*)(m+0x6c),&empty,4);memcpy((void*)(m+0x70),&mult,4);memcpy((void*)(m+0x98),&live,4);memcpy((void*)(m+0xa0),&data,8);
 for(unsigned i=0;i<8;i++)map[i][0]=empty;map[23&7][0]=23;map[23&7][1]=0;
 list.count=3;list.keys[0]=0x5980fb862fded04eull;list.keys[1]=0xac23c672723dce56ull;list.keys[2]=0xe0a220bf2ab3211aull;invoke();
 assert(calls==1&&writes==6);assert(!memcmp(base_wd+160,wd+160,24));assert(!memcmp(base_wd+184,snap_wd+184,sizeof base_wd-184));uint64_t sprite=0;memcpy(&sprite,wd+168,8);assert(sprite==0xbbb8b36d5fca4411ull);
 uint32_t shot=0;memcpy(&shot,pw+260,4);assert(shot==0x7ab6db2du&&pw[237]==0&&pw[556]==1);assert(!memcmp(reload,base_reload,80));
 /* Each custom magazine keeps this host's own hand events and duration. */
 const uint64_t mags[]={0xed12336bfb9946b7ull,0xe0a220bf2ab3211aull,0x4d5ddefa48e060abull};
 list.count=1;for(unsigned i=0;i<3;i++){list.keys[0]=mags[i];unsigned prior=writes;invoke();assert(writes==prior+1&&!memcmp(reload,base_reload,80));}
 list.count=1;list.keys[0]=0x51c26b09cd8dc2b5ull;invoke();memcpy(&sprite,wd+168,8);assert(sprite==0xbbb8b36d5fca4411ull);
 /* Unfitting all three returns to the native assembled records. */
 list.count=0;unsigned before=writes;invoke();assert(writes==before&&!memcmp(wd,base_wd,sizeof wd)&&!memcmp(pw,base_pw,sizeof pw));
 /* Unrelated keys, bad list lengths and shared aliases are untouched. */
 list.count=1;list.keys[0]=0x99;invoke();assert(writes==before);
 list.count=11;invoke();assert(writes==before);
 list.count=2;list.keys[0]=0x5980fb862fded04eull;list.keys[1]=0xac23c672723dce56ull;aliases=1;invoke();assert(writes==before);aliases=0;
 list.count=1;list.keys[0]=0xac23c672723dce56ull;fail_write=1;invoke();uint64_t muzzle=0;memcpy(&muzzle,pw+224,8);assert(pw[237]==base_pw[237]&&muzzle==0xe97a19938695f2c6ull);
 list.keys[0]=0xe0a220bf2ab3211aull;map[23&7][1]=1;before=writes;invoke();assert(writes==before);
 /* Regression: the native UI reads display metadata on the TYPE, while
  * runtime functions are from the assembled instance. Reproduce captured
  * all-zero type display fields and require the type lookup to see labels. */
 map[23&7][1]=0;list.count=1;list.keys[0]=0x5980fb862fded04eull;
 memset(base_wd+160,0,24);before=writes;invoke();assert(writes==before+4);
 uint64_t type_icon=0;uint32_t type_label=0;memcpy(&type_icon,base_wd+160,8);memcpy(&type_label,base_wd+176,4);
 assert(type_icon==0x07d9e4c091930da7ull&&type_label==0xce8237dbu);
 float ergo=0;memcpy(&ergo,wd+960,4);assert(fabsf(ergo-(-12.0f))<0.001f);
 list.count=2;list.keys[1]=0xe0a220bf2ab3211aull;invoke();memcpy(&ergo,wd+960,4);assert(ergo==-32.0f);
 invoke();memcpy(&ergo,wd+960,4);assert(ergo==-32.0f); /* no accumulating penalty */
 list.count=1;list.keys[0]=0xe0a220bf2ab3211aull;invoke();memcpy(&ergo,wd+960,4);assert(ergo==-20.0f);
 list.keys[0]=0x51c26b09cd8dc2b5ull;invoke();memcpy(&ergo,wd+960,4);assert(fabsf(ergo-(-12.0f))<0.001f);
 list.keys[0]=0x5980fb862fded04eull;
 /* Existing type display values belong to the host and are preserved. */
 memset(base_wd+160,0x6a,24);unsigned char kept[24];memcpy(kept,base_wd+160,24);before=writes;invoke();assert(writes==before+3&&!memcmp(kept,base_wd+160,24));
 /* Failed metadata write restores the original private row. */
 memset(base_wd+160,0,24);fail_at=(uintptr_t)base_wd+160;fail_write=1;invoke();fail_at=0;assert(!memcmp(base_wd+160,snap_wd+160,24));
 /* Unfitted and shared-instance paths never fill the type's metadata. */
 list.count=0;before=writes;invoke();assert(writes==before&&!memcmp(base_wd+160,snap_wd+160,24));
 list.count=1;aliases=1;invoke();assert(writes==before&&!memcmp(base_wd+160,snap_wd+160,24));aliases=0;
 visible_cost_delta=1;list.count=1;list.keys[0]=0x5980fb862fded04eull;invoke();uint32_t restored_mode=0;memcpy(&restored_mode,wd+156,4);memcpy(&ergo,wd+960,4);assert(restored_mode==8&&ergo==-12);float recoil=0;memcpy(&recoil,wd+28,4);assert(recoil==5.0f);
 list.count=2;list.keys[1]=0xe0a220bf2ab3211aull;invoke();memcpy(&ergo,wd+960,4);assert(ergo==-32);invoke();memcpy(&ergo,wd+960,4);assert(ergo==-32);
 list.count=0;invoke();assert(!memcmp(wd,base_wd,sizeof wd));

 /* Fast Mag preserves host event routing while replacing only duration;
  * normal mags and removal keep the original timing and native template. */
 float normal=4.0f;memcpy(base_reload+56,&normal,4);memcpy(snap_reload,base_reload,80);
 list.count=1;list.keys[0]=0x7feea88f936e084cull;invoke();float duration=0;memcpy(&duration,reload+56,4);assert(duration==2.5f);assert(!memcmp(reload+8,base_reload+8,48));assert(!memcmp(base_reload,snap_reload,80));
 list.keys[0]=0xe0a220bf2ab3211aull;invoke();memcpy(&duration,reload+56,4);assert(duration==4.0f);
 list.count=0;invoke();assert(!memcmp(reload,base_reload,80));
 puts("PASS: visible GP cost delta, fitted selector restoration, no double penalty, combination/removal, TYPE metadata regression and native-template isolation");return 0;
}

