#include "tick_dispatch.h"
#define TICK_CLIENTS 16u
static struct {HfMod* mod;HfTickCallback fn;void* user;} clients[TICK_CLIENTS];
static unsigned count,started,running;
static const HfApi* owner_api;static HfMod* owner_mod;
static void dispatch(HfMod* mod,float dt,void* user){
    (void)mod;(void)user;if(running)return;running=1;
    const unsigned n=count;
    for(unsigned i=0;i<n;i++)clients[i].fn(clients[i].mod,dt,clients[i].user);
    running=0;
}
int rearmed_tick_add(const HfApi* hf,HfMod* mod,HfTickCallback fn,void* user){
    if(!hf||!hf->on_game_thread||!fn)return 0;
    if(owner_api&&(owner_api!=hf||owner_mod!=mod))return 0;
    for(unsigned i=0;i<count;i++)if(clients[i].fn==fn&&clients[i].user==user)return 1;
    if(started||count==TICK_CLIENTS)return 0;
    owner_api=hf;owner_mod=mod;clients[count].mod=mod;clients[count].fn=fn;clients[count].user=user;count++;return 1;
}
int rearmed_tick_start(const HfApi* hf,HfMod* mod){
    if(!count)return 1;
    if(hf!=owner_api||mod!=owner_mod)return 0;
    if(started)return 1;
    if(!hf->on_game_thread(mod,dispatch,NULL))return 0;
    started=1;
    if(hf->log)hf->log(mod,"Rearmed updates: %u tasks share one SDK game-thread callback; no additional engine hook",count);
    return 1;
}
