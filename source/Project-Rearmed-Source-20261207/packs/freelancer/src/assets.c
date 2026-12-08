#include "assets.h"
typedef struct ModelRequirement {uint64_t unit;const char* label;} ModelRequirement;
#include "generated_loading.h"
static int states[PACKAGE_COUNT];
static unsigned char resident[MODEL_COUNT],reported_missing[MODEL_COUNT];
static HfFn_CanGetResource can_get;
static int looked_up,reported_ready,reported_settled;
int freelancer_assets_ready(const HfApi* api,HfMod* mod){
    if(!api->load_package||!api->function)return 0;
    if(!looked_up){
        can_get=(HfFn_CanGetResource)api->function(mod,"CanGetResource");looked_up=1;
        if(!can_get){api->log(mod,"Freelancer assets: CanGetResource unavailable; model readiness cannot be verified");return 0;}
    }
    if(!can_get)return 0;
    unsigned loading=0;
    for(unsigned i=0;i<PACKAGE_COUNT;i++){
        if(states[i]==HF_PACKAGE_RESIDENT||states[i]==-1)continue;
        int next=api->load_package(mod,required_packages[i]);
        if(next!=states[i]||!next)api->log(mod,"Freelancer assets: container %016llx status %d",(unsigned long long)required_packages[i],next);
        states[i]=next?next:-1; /* a refusal is terminal; no per-frame retry flood */
        loading+=next==HF_PACKAGE_LOADING;
    }
    unsigned count=0;
    for(unsigned i=0;i<MODEL_COUNT;i++){
        resident[i]=can_get(0xe0a48d0be9a7453full,required_models[i].unit)!=0;
        if(!resident[i]&&!reported_missing[i]){
            reported_missing[i]=1;api->log(mod,"Freelancer assets: model unavailable %016llx (%s)",(unsigned long long)required_models[i].unit,required_models[i].label);
        }
        count+=resident[i]!=0;
    }
    if(!loading&&!reported_settled){
        reported_settled=1;
        api->log(mod,"Freelancer assets: package requests settled; %u/%u required model resources resident",count,MODEL_COUNT);
        for(unsigned i=0;i<MODEL_COUNT;i++)if(!resident[i])
            api->log(mod,"Freelancer assets: still unavailable %016llx (%s)",(unsigned long long)required_models[i].unit,required_models[i].label);
    }
    if(count!=MODEL_COUNT||loading)return 0;
    if(!reported_ready){reported_ready=1;api->log(mod,"Freelancer assets: all %u body/fixed-part unit resources resident",MODEL_COUNT);}
    return 1;
}
