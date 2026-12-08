#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/factory_menu.c"
#ifdef NDEBUG
#error Assertions required
#endif
static unsigned char roots[2][112],native_roots[2][112],levels[2][0x848],rewards[2][24],items[2][88];
static unsigned writes,hooks;static int alias,bad_pin;
static uintptr_t game_base;
static uint8_t* package(uint32_t id){
 if(id==10)return alias?native_roots[0]:roots[0];if(id==11)return roots[1];
 if(id==20)return native_roots[0];if(id==21)return native_roots[1];return NULL;
}
static uint8_t* item(uint32_t id){return id==100?items[0]:id==101?items[1]:NULL;}
static uint8_t* query_package(uint32_t id);
static uintptr_t function(HfMod* mod,const char* name){(void)mod;if(!strcmp(name,"MasteryPackageOf"))return (uintptr_t)query_package;if(!strcmp(name,"AttachmentItemById"))return (uintptr_t)item;return 0;}
static int read_memory(uintptr_t p,void* out,size_t n){memcpy(out,(const void*)p,n);return 0;}
static int write_memory(uintptr_t p,const void* in,size_t n){(void)p;(void)in;(void)n;assert(!"Scope overlay must never overwrite game-owned arrays or roots");return 1;}
static uintptr_t module_base(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x2000000;return game_base;}
static int read_code(uintptr_t p,void* out,size_t n){assert(p==game_base+0x11f4f00u&&n==sizeof mastery_pin);memcpy(out,mastery_pin,n);if(bad_pin)((unsigned char*)out)[n-1]^=1;return 0;}
static int hook_query(HfMod* mod,const char* name,void* fn,void** next,int32_t priority){(void)mod;(void)name;(void)fn;(void)next;(void)priority;assert(!"Named call-only function must never be hooked");return 1;}
static int hook_direct(HfMod* mod,uintptr_t p,void* fn,void** next,int32_t priority){(void)mod;assert(p==game_base+0x11f4f00u&&fn==(void*)scope_package&&priority==0);hooks++;*next=(void*)package;return 0;}
static uint8_t* query_package(uint32_t id){return next_package?scope_package(id):package(id);}


static void setup(unsigned i){
 uintptr_t p=(uintptr_t)levels[i];uint64_t one=1,two=2;memcpy(roots[i]+96,&p,8);memcpy(roots[i]+104,&one,8);
 p=(uintptr_t)rewards[i];memcpy(levels[i]+0x828,&p,8);memcpy(levels[i]+0x830,&two,8);
 uint32_t reward=mix(50,10+i),id=100+i;memcpy(rewards[i]+4,&reward,4);
 reward=0xaabbccddu;memcpy(rewards[i]+16,&reward,4);memcpy(items[i]+8,&id,4);
}
int main(void){
 HfApi api={0};api.function=function;api.read=read_memory;api.write=write_memory;api.hook_function=hook_query;api.module_base=module_base;api.read_code=read_code;api.hook_ex=hook_direct;game_base=(uintptr_t)query_package-0x11f4f00u;setup(0);setup(1);
 bad_pin=1;assert(!royal_factory_scope_menu(&api,NULL,0,10,20,100,50)&&!hooks&&!next_package);bad_pin=0;
 unsigned char original_level[0x848],original_rewards[24],native_before[sizeof native_roots];
 memcpy(original_level,levels[0],sizeof original_level);memcpy(original_rewards,rewards[0],24);memcpy(native_before,native_roots,sizeof native_before);
 assert(royal_factory_scope_menu(&api,NULL,0,10,20,100,50)==1&&writes==0);
 uintptr_t p=0,rp=0;uint64_t n=0;memcpy(&p,roots[0]+96,8);assert(p==(uintptr_t)levels[0]);memcpy(&p,scope_package(10)+96,8);assert(p!=(uintptr_t)levels[0]);
 memcpy(&rp,(void*)(p+0x828),8);memcpy(&n,(void*)(p+0x830),8);assert(n==2);
 uint32_t reward=0;memcpy(&reward,(void*)(rp+4),4);assert(reward==mix(100,10));
 memcpy(&reward,(void*)(rp+16),4);assert(reward==0xaabbccddu);
 assert(!memcmp(original_level,levels[0],sizeof original_level)&&!memcmp(original_rewards,rewards[0],24)&&!memcmp(native_before,native_roots,sizeof native_before));
 assert(royal_factory_scope_menu(&api,NULL,0,10,20,100,50)==2&&writes==0);
 alias=1;assert(!royal_factory_scope_menu(&api,NULL,0,10,20,100,50)&&writes==0);alias=0;
 reward=mix(101,11);memcpy(rewards[1]+4,&reward,4);
 assert(royal_factory_scope_menu(&api,NULL,1,11,21,101,50)==2&&writes==0);
 reward=999;memcpy(rewards[1]+4,&reward,4);assert(!royal_factory_scope_menu(&api,NULL,1,11,21,101,50));
 reward=mix(0xe8c28b34u,11);memcpy(rewards[1]+4,&reward,4);
 assert(royal_factory_scope_menu(&api,NULL,1,11,21,101,50)==1&&writes==0);
 memcpy(&p,scope_package(11)+96,8);memcpy(&rp,(void*)(p+0x828),8);memcpy(&n,(void*)(p+0x830),8);assert(n==3);
 memcpy(&reward,(void*)(rp+4),4);assert(reward==mix(0xe8c28b34u,11));
 memcpy(&reward,(void*)(rp+24+4),4);assert(reward==mix(101,11));
 uint64_t too_many=65;memcpy(roots[1]+104,&too_many,8);assert(!royal_factory_scope_menu(&api,NULL,1,11,21,101,50));
 assert(!royal_factory_scope_menu(&api,NULL,2,11,21,101,50)&&writes==0);
 assert(hooks==1);puts("PASS: full function pin verified; named call-only hook avoided; query-only factory-scope reward repair and bounded fallback; engine roots/allocations unchanged; other rewards/native data preserved; idempotent; invalid and aliased packages refused");return 0;
}
