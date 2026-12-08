#include <assert.h>
#include <stdio.h>
#include "../src/child_guard.c"
static unsigned char cwc[0x2b0],wm[0x48],light_manager[0x50],runtime[128],snapshot[128];
static uint32_t cm[8][2],im[8][2],lights[8][2];
static struct {uint64_t resource;uint32_t entity,pad;} descriptor={0x123456789abcdef0ull,23,0};
static const uintptr_t game=0x10000000;
static unsigned writes,forwards,hooked,fail_write,bad_pin,flashlight_present;
static uint32_t replacement_child;
static uintptr_t unreadable;
static void* describe(uint32_t id){return id==23?&descriptor:NULL;}
static int readmem(uintptr_t p,void* b,size_t n){
 if(p==unreadable)return 1;
 if(p==game+0x3483c34u){uint32_t none=0;assert(n==4);memcpy(b,&none,4);return 0;}
 if(p==game+0x3326a38u){uintptr_t v=(uintptr_t)cwc;assert(n==8);memcpy(b,&v,8);return 0;}
 if(p==game+0x3326730u){uintptr_t v=(uintptr_t)wm;assert(n==8);memcpy(b,&v,8);return 0;}
 if(p==game+0x3326910u){uintptr_t v=(uintptr_t)light_manager;assert(n==8);memcpy(b,&v,8);return 0;}
 memcpy(b,(void*)p,n);return 0;
}
static int writemem(uintptr_t p,const void* b,size_t n){
 assert(p==(uintptr_t)runtime+0x64&&n==4);writes++;
 if(fail_write){fail_write=0;return 1;}memcpy((void*)p,b,n);return 0;
}
static int readcode(uintptr_t p,void* b,size_t n){
 static const unsigned char wield[]={0x44,0x88,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08};
 static const unsigned char cycle[]={0x48,0x89,0x5c,0x24,0x20,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x40};
 static const unsigned char lookup[]={0x48,0x8b,0x47,0x50,0x8b,0xd1,0x41,0x8b,0xc8,0x8b,0x5c,0xd0,0x04};
 if(p==game+0x74d3d0u){assert(n==sizeof cycle);memcpy(b,cycle,n);}
 else if(p==game+0x74d5bcu){assert(n==sizeof lookup);memcpy(b,lookup,n);}
 else{assert(p==game+0x7882e0u&&n==sizeof wield);memcpy(b,wield,n);}
 if(bad_pin)((unsigned char*)b)[0]^=1;
 return 0;
}
static uintptr_t module(const char* name,size_t* n){assert(!strcmp(name,"game.dll"));*n=0x4000000;return game;}
static uintptr_t function(HfMod* m,const char* name){(void)m;assert(!strcmp(name,"EntityDescriptor"));return(uintptr_t)describe;}
static void original(void* m,uint32_t a,uint32_t s,uint32_t w,uint32_t e){
 assert(m==(void*)99&&a==11&&s==0&&w==23&&e==7);
 if(flashlight_present){
  uint32_t link=1;
  memcpy(&link,runtime+0x64,4);
  assert(link==0);
  if(replacement_child)memcpy(runtime+0x64,&replacement_child,4);
 }
 forwards++;
}
static int hook(HfMod* m,const char* name,void* detour,void** next,int32_t priority){
 (void)m;assert(!strcmp(name,"Wield")&&detour==(void*)guard_wield&&priority==300);*next=(void*)original;hooked++;return 0;
}
static uint32_t original_cycle(uintptr_t first,uint32_t weapon){assert(first==99&&weapon==23);return 2;}
static int hook_cycle(HfMod* mod,uintptr_t target,void* detour,void** next,int32_t priority){
 (void)mod;
 assert(target==game+0x74d3d0u&&detour==(void*)guard_flashlight_cycle&&priority==300);
 *next=(void*)original_cycle;
 return 0;
}
static void quiet(HfMod* m,const char* fmt,...){(void)m;(void)fmt;}
static uint64_t entity(uint32_t item){assert(item==123||item==124);return descriptor.resource;}
unsigned pack_effect_hosts(RearmedEffectHost* out,unsigned capacity){assert(capacity==1024);out[0]=(RearmedEffectHost){123,111,1,-1};out[1]=(RearmedEffectHost){123,222,1,-1};out[2]=(RearmedEffectHost){124,333,3,-1};return 3;}
static void reset(uint32_t child){
 memset(cwc,0,sizeof cwc);memset(wm,0,sizeof wm);memset(runtime,0x5a,sizeof runtime);
 for(unsigned i=0;i<8;i++)cm[i][0]=cm[i][1]=im[i][0]=im[i][1]=UINT32_MAX;
 uintptr_t p=(uintptr_t)cm;memcpy(cwc+0x278,&p,8);uint32_t slots=8,empty=UINT32_MAX,mult=1;
 memcpy(cwc+0x280,&slots,4);memcpy(cwc+0x284,&empty,4);memcpy(cwc+0x288,&mult,4);p=(uintptr_t)runtime;memcpy(cwc+0x2a0,&p,8);cm[23&7][0]=23;cm[23&7][1]=0;
 p=(uintptr_t)im;memcpy(wm+0x18,&p,8);memcpy(wm+0x20,&slots,4);memcpy(wm+0x24,&empty,4);memcpy(wm+0x28,&mult,4);
 memcpy(runtime+0x64,&child,4);memcpy(snapshot,runtime,sizeof runtime);writes=0;unreadable=0;descriptor.resource=guard_hosts[0];
}
static uint32_t child(void){uint32_t v;memcpy(&v,runtime+0x64,4);return v;}
int main(void){
 HfApi api={0};api.read=readmem;api.write=writemem;api.read_code=readcode;api.module_base=module;api.function=function;api.hook_function=hook;api.weapon_entity=entity;api.log=quiet;
 bad_pin=1;assert(!pack_child_guard_ready(&api,NULL)&&!hooked);bad_pin=0;assert(pack_child_guard_ready(&api,NULL)&&hooked==1&&guard_count==1);assert(pack_child_guard_ready(&api,NULL)&&hooked==1);
 reset(508);guard_wield((void*)99,11,0,23,7);assert(child()==0&&writes==1&&forwards==1);memcpy(snapshot+0x64,runtime+0x64,4);assert(!memcmp(snapshot,runtime,128));
 reset(508);im[508&7][0]=508;im[508&7][1]=3;guard_child(23);assert(child()==508&&!writes);
 reset(508);unreadable=(uintptr_t)im[508&7];guard_child(23);assert(child()==508&&!writes);
 reset(508);descriptor.resource^=1;guard_child(23);assert(child()==508&&!writes);
 reset(0);guard_child(23);assert(!writes);
 reset(UINT32_MAX);guard_child(23);assert(child()==0&&writes==1);
 reset(23);guard_child(23);assert(!writes);
 reset(508);cm[23&7][1]=UINT32_MAX;guard_child(23);assert(!writes);
 reset(508);fail_write=1;guard_child(23);assert(child()==508&&writes==2);
 reset(508);im[508&7][0]=508;im[508&7][1]=UINT32_MAX;guard_child(23);assert(child()==0&&writes==1);
 api.hook_ex=hook_cycle;
 bad_pin=1;assert(!pack_flashlight_guard_ready(&api,NULL));
 bad_pin=0;assert(pack_flashlight_guard_ready(&api,NULL));
 reset(0);descriptor.resource=light_hosts[0];
 assert(guard_flashlight_cycle(99,23)==0&&!writes);
 reset(508);descriptor.resource=light_hosts[0];
 memset(lights,0xff,sizeof lights);
 uintptr_t light_entries=(uintptr_t)lights;
 uint32_t slots=8,empty=UINT32_MAX,mult=1;
 memcpy(light_manager+0x28,&light_entries,8);
 memcpy(light_manager+0x30,&slots,4);
 memcpy(light_manager+0x34,&empty,4);
 memcpy(light_manager+0x38,&mult,4);
 assert(guard_flashlight_cycle(99,23)==0&&!writes);
 lights[508&7][0]=508;lights[508&7][1]=3;
 assert(guard_flashlight_cycle(99,23)==2&&!writes);
 unreadable=(uintptr_t)lights[508&7];
 assert(guard_flashlight_cycle(99,23)==2&&!writes);
 unreadable=0;descriptor.resource^=1;lights[508&7][1]=UINT32_MAX;
 assert(guard_flashlight_cycle(99,23)==2&&!writes);
 guard_hosts[0]=light_hosts[0];
 reset(508);flashlight_present=1;lights[508&7][1]=3;
 guard_wield((void*)99,11,0,23,7);
 assert(child()==508&&writes==2&&guard_flashlight_cycle(99,23)==2);
 reset(508);replacement_child=509;
 guard_wield((void*)99,11,0,23,7);
 assert(child()==509&&writes==1);
 reset(508);replacement_child=0;lights[508&7][1]=UINT32_MAX;
 guard_wield((void*)99,11,0,23,7);
 assert(child()==0&&writes==1&&guard_flashlight_cycle(99,23)==0);
 /* Slot-1-only host (BR-36C pattern): not a light host, link cleared. */
 light_count=0;descriptor.resource=guard_hosts[0];
 reset(0);assert(guard_flashlight_cycle(99,23)==0&&!writes);
 reset(508);lights[508&7][1]=UINT32_MAX;assert(guard_flashlight_cycle(99,23)==0&&!writes);
 reset(508);lights[508&7][1]=3;assert(guard_flashlight_cycle(99,23)==2&&!writes);
 reset(0);descriptor.resource^=1;assert(guard_flashlight_cycle(99,23)==2&&!writes);
 puts("PASS: launcher-only host with cleared or light-less link refuses Hold-R cycle; light child and foreign weapons forwarded");
 puts("PASS: reproduces native missing-child index; clears only owned runtime child link; valid, unreadable, foreign, absent/self links unchanged; rollback and code pin checked; native Wield arguments forwarded unchanged");return 0;
}
