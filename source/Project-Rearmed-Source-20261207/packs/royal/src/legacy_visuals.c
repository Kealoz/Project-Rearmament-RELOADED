#include "tick_dispatch.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "legacy_visuals.h"
#include "hellforge_functions.h"

/* Appearance-only substitutions on the non-GL Legacy. Existing attachment
 * identities and all of their delta/stat bytes are left alone. The native
 * paths construct previews and apply an attachment after a selection/spawn;
 * neither path runs as a per-frame firing hook. Asset names were recovered
 * from the original Legacy backport; no donor game's records are edited. */
enum { RECORD_BYTES=4872, MAX_INSTANCES=65536 };
typedef uint64_t (*ApplyDelta)(void*,const void*,const void*);
typedef uint64_t (*BuildPreview)(const void*,uint64_t,void*);
static const HfApi* api;
static ApplyDelta next_apply;static BuildPreview next_preview;
static uint64_t rifle,units[3];static volatile LONG armed;
static int pending;static ULONGLONG began,next_check;
static const uint64_t native_magazines[]={0xa4fa3ef43a8cecafull,0x7be1e04a7738e673ull,0xe8de5e95b9635c21ull};
static const uint32_t model_offsets[]={128,144,152};
static const char* const names[]={"trio/ar23l_legacy/factory/standard_magazine","trio/ar23l_legacy/factory/extended_magazine","trio/ar23l_legacy/factory/drum_magazine"};
static unsigned remap(uintptr_t record){
    unsigned changed=0;
    for(unsigned i=0;i<3;i++){
        uint64_t before=0;if(api->read(record+model_offsets[i],&before,8))continue;
        for(unsigned j=0;j<3;j++)if(before==native_magazines[j]){
            uint64_t check=0;
            if(!api->write(record+model_offsets[i],&units[j],8)&&!api->read(record+model_offsets[i],&check,8)&&check==units[j])changed++;
            else api->write(record+model_offsets[i],&before,8);
            break;
        }
    }
    return changed;
}
static uintptr_t instance(uintptr_t manager,uint32_t entity){
    uintptr_t buckets=0,records=0;uint32_t capacity=0,empty=0,multiplier=0,count=0;
    if(!manager||api->read(manager+0x2b8,&buckets,8)||api->read(manager+0x2c0,&capacity,4)||
       api->read(manager+0x2c4,&empty,4)||api->read(manager+0x2c8,&multiplier,4)||
       api->read(manager+0x2f0,&count,4)||api->read(manager+0x2f8,&records,8)||
       !buckets||!records||!capacity||capacity>MAX_INSTANCES||(capacity&(capacity-1))||count>MAX_INSTANCES||entity==empty)return 0;
    for(uint32_t i=0;i<capacity;i++){
        uint32_t pair[2];uintptr_t at=buckets+8ull*((entity*multiplier+i)&(capacity-1));
        if(api->read(at,pair,sizeof pair)||pair[0]==empty)return 0;
        if(pair[0]==entity){if(pair[1]>=count)return 0;return records+(uintptr_t)pair[1]*RECORD_BYTES;}
    }
    return 0;
}
static uint64_t apply(void* manager,const void* ref,const void* delta){
    uint64_t result=next_apply(manager,ref,delta),resource=0;uint32_t entity=0;
    if(armed&&ref&&!api->read((uintptr_t)ref,&resource,8)&&resource==rifle&&
       !api->read((uintptr_t)ref+8,&entity,4)){
        uintptr_t own=instance((uintptr_t)manager,entity);if(own)remap(own);
    }
    return result;
}
static uint64_t preview(const void* list,uint64_t base,void* out){
    uint64_t result=next_preview(list,base,out);
    if(armed&&(result&0xff)&&base==rifle&&out)remap((uintptr_t)out);
    return result;
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;InterlockedExchange(&armed,0);pending=1;began=GetTickCount64();next_check=0;}
static void tick(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_check)return;next_check=now+250;
    if(now-began>90000){pending=0;api->log(mod,"Legacy magazines: models not resident; visual remap remains disabled");return;}
    HfFn_CanGetResource resident=(HfFn_CanGetResource)api->function(mod,"CanGetResource");if(!resident)return;
    for(unsigned i=0;i<3;i++)if(!resident(0xe0a48d0be9a7453full,units[i]))return;
    pending=0;InterlockedExchange(&armed,1);api->log(mod,"Legacy magazines: original standard, extended and drum visuals ready; existing item IDs/stats and GL variant preserved; polling stopped");
}
static void loaded(HfMod* mod,HfEvent event,void* user){
    (void)event;(void)user;size_t bytes=0;uintptr_t game=api->module_base("game.dll",&bytes);
    if(!game||bytes<=0x751400||
       !api->code_matches(game+0x7512e0,"48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 8B 42 08 49 8B E8")||
       !api->code_matches(game+0x50eee0,"40 53 55 48 81 EC F8 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 E0 00 00 00 48 8B D9 49")){
        api->log(mod,"Legacy magazine appearance paths differ from reviewed build; no hooks installed");return;
    }
    if(api->hook_ex(mod,game+0x7512e0,(void*)apply,(void**)&next_apply,0)||
       api->hook_ex(mod,game+0x50eee0,(void*)preview,(void**)&next_preview,0)){
        api->log(mod,"Legacy magazine visual hook refused; remap remains disabled");return;
    }
    api->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL);rearmed_tick_add(api,mod,tick,NULL);
}
int royal_magazines_init(const HfApi* hf,HfMod* mod){
    api=hf;rifle=hf->resource_hash("trio/ar23l_legacy/weapon");
    for(unsigned i=0;i<3;i++)units[i]=hf->resource_hash(names[i]);
    return hf->on(mod,HF_EVENT_GAME_LOADED,loaded,NULL);
}
