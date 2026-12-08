#include <assert.h>
#include <stdio.h>
#include "../src/tick_dispatch.c"
static HfTickCallback registered;static unsigned registrations,seen[20],calls;static int refused;
static int sdk_register(HfMod* mod,HfTickCallback cb,void* user){assert(mod==(HfMod*)1&&!user);registrations++;if(refused)return 0;registered=cb;return 1;}
static void task(HfMod* mod,float dt,void* user){assert(mod==(HfMod*)1&&dt==.25f);seen[calls++]=(unsigned)(uintptr_t)user;}
int main(void){
 HfApi hf={0};hf.on_game_thread=sdk_register;
 assert(!rearmed_tick_add(&hf,(HfMod*)1,NULL,NULL));
 for(unsigned i=0;i<7;i++)assert(rearmed_tick_add(&hf,(HfMod*)1,task,(void*)(uintptr_t)i));
 assert(!registrations&&count==7);assert(rearmed_tick_add(&hf,(HfMod*)1,task,NULL)&&count==7);
 assert(!rearmed_tick_add(&hf,(HfMod*)2,task,NULL));
 refused=1;assert(!rearmed_tick_start(&hf,(HfMod*)1)&&!started);refused=0;
 assert(rearmed_tick_start(&hf,(HfMod*)1)&&registrations==2);assert(rearmed_tick_start(&hf,(HfMod*)1)&&registrations==2);
 assert(!rearmed_tick_add(&hf,(HfMod*)1,task,(void*)99));
 registered((HfMod*)1,.25f,NULL);assert(calls==7);for(unsigned i=0;i<7;i++)assert(seen[i]==i);
 puts("PASS: seven tasks use one successful SDK registration; callback order/context/dt retained; registration failure propagates, retry/dedup/ownership guards pass");return 0;
}
