#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <string.h>
#include "traits_editor.h"
#include "native_compat.h"
/* F8's Armory page offers Trait 1..5 (LoadoutEntryComponentData +12..+28) for every
 * Freelancer weapon. HellForge cannot find a mod weapon's loadout record, so it refuses
 * those edits and the editor never saves them. Freelancer already finds that record for
 * its own trait setup (native_compat.c), so it answers get_live/set_live for exactly
 * these fields of its own weapons. Everything else passes through unchanged. */
#define MAX_OWN 48u
typedef struct Own {uint64_t entity;uint32_t item;uint32_t base[5],held[5];unsigned char known,mask,refused_logged;} Own;
static Own own[MAX_OWN];static unsigned own_count;
static const HfApi* api;static HfMod* owner;static SRWLOCK lock=SRWLOCK_INIT;
static int (*next_get)(HfMod*,HfRef,const HfField*,HfLiveValue*);
static int (*next_set)(HfMod*,HfRef,const HfField*,const HfValue*,uint32_t);
/* The editor's trait list (None and the 24 armory traits it offers). */
static const uint32_t allowed[]={0u,3591930318u,1064601703u,2170674031u,1865818670u,2297916711u,4104165606u,1325312028u,
    2901461855u,3746778495u,658390125u,2097258772u,2783978577u,612466998u,300892437u,3085090887u,681329901u,4044730534u,
    1501540430u,2623638484u,1582959385u,3952269953u,53671078u,1933041026u,3408600132u};

void freelancer_traits_own(uint64_t entity,uint32_t item){
    if(!entity||!item)return;
    for(unsigned i=0;i<own_count;i++)if(own[i].entity==entity)return;
    if(own_count<MAX_OWN){own[own_count].entity=entity;own[own_count].item=item;own_count++;}
}
static Own* find(uint64_t entity){for(unsigned i=0;i<own_count;i++)if(own[i].entity==entity)return &own[i];return NULL;}
static int slot_of(const HfField* f){
    if(!f||!f->component||(strcmp(f->component,"LoadoutEntryComponentData")&&strcmp(f->component,"LoadoutEntry")))return -1;
    if((f->layout&&f->layout!=25480438u)||f->size!=4||f->type!=HF_TYPE_U32||f->offset<12||f->offset>28||f->offset%4)return -1;
    return (f->offset-12)/4;
}
static int allowed_value(const HfValue* v,uint32_t* out){
    if(!v||v->type!=HF_TYPE_U32||!isfinite(v->number)||v->number<0||v->number>4294967295.0||v->number!=floor(v->number))return 0;
    uint32_t n=(uint32_t)v->number;
    for(unsigned i=0;i<sizeof allowed/sizeof *allowed;i++)if(allowed[i]==n){*out=n;return 1;}
    return 0;
}
static void capture(Own* o,const uint32_t row[8]){if(o->known)return;for(unsigned k=0;k<5;k++)o->base[k]=row[3+k];o->known=1;}

void rc_traits_lock(void){AcquireSRWLockExclusive(&lock);}
void rc_traits_unlock(void){ReleaseSRWLockExclusive(&lock);}
void rc_traits_base_view(uint64_t entity,uint32_t row[8]){
    Own* o=find(entity);if(!o||!o->known)return;
    for(unsigned k=0;k<5;k++)if(o->mask&(1u<<k))row[3+k]=o->base[k];
}
void rc_traits_overlay(uint64_t entity,const uint32_t base[8],uint32_t out[8]){
    memcpy(out,base,32);Own* o=find(entity);if(!o)return;
    for(unsigned k=0;k<5;k++){o->base[k]=base[3+k];if(o->mask&(1u<<k))out[3+k]=o->held[k];}
    o->known=1;
}

static int read_field(HfMod* mod,HfRef target,const HfField* field,HfLiveValue* out){
    int k=slot_of(field);Own* o=k<0?NULL:find(target);
    if(!o)return next_get(mod,target,field,out);
    if(!out)return 0;
    rc_traits_lock();uint32_t row[8];uintptr_t at=rc_loadout_row(api,o->entity,o->item);
    int ok=at&&!api->read(at,row,sizeof row)&&row[0]==o->item;
    if(ok){capture(o,row);memset(out,0,sizeof *out);out->now.type=out->base.type=HF_TYPE_U32;out->now.number=row[3+k];out->base.number=o->base[k];
        out->mod=api->mod_id?api->mod_id(owner):"armscompanies.freelancer.rearmed";}
    rc_traits_unlock();return ok?(int)HF_APPLIES_RESPAWN:0;
}
static int set_field(HfMod* mod,HfRef target,const HfField* field,const HfValue* v,uint32_t flags){
    int k=slot_of(field);Own* o=k<0?NULL:find(target);
    if(!o)return next_set(mod,target,field,v,flags);
    uint32_t wanted=0;
    if((flags&~HF_LIVE_BASE)||(v&&!allowed_value(v,&wanted))){
        if(!o->refused_logged){o->refused_logged=1;api->log(owner,"Freelancer F8 traits: %016llx Trait %d refused (not one of the armory's traits, or flags %u)",(unsigned long long)o->entity,k+1,(unsigned)flags);}
        return 0;
    }
    rc_traits_lock();
    unsigned char mask=o->mask;uint32_t held=o->held[k];
    if(v){o->mask|=(unsigned char)(1u<<k);o->held[k]=wanted;}else o->mask&=(unsigned char)~(1u<<k);
    uint32_t row[8],out[8],check[8];uintptr_t at=rc_loadout_row(api,o->entity,o->item);int ok=1;
    /* No record yet (before the world loads): the pick is held and goes on with
     * Freelancer's own trait setup (rc_traits_overlay), which runs when it does. */
    if(at){
        ok=!api->read(at,row,sizeof row)&&row[0]==o->item;
        if(ok){
            if(!o->known){for(unsigned j=0;j<5;j++)o->base[j]=row[3+j];o->known=1;
                /* picks held before the record was found were never written: row is still the base */}
            memcpy(out,row,sizeof out);for(unsigned j=0;j<5;j++)out[3+j]=(o->mask&(1u<<j))?o->held[j]:o->base[j];
            if(memcmp(out,row,sizeof out)&&(api->write(at,out,sizeof out)||api->read(at,check,sizeof check)||memcmp(check,out,sizeof check))){api->write(at,row,sizeof row);ok=0;}
        }
        if(!ok){o->mask=mask;o->held[k]=held;}
    }
    rc_traits_unlock();
    if(ok)api->log(owner,"Freelancer F8 traits: %016llx Trait %d %s %08x",(unsigned long long)o->entity,k+1,v?"set to":"back to Freelancer's",v?wanted:(o->known?o->base[k]:0u));
    return ok?(int)HF_APPLIES_RESPAWN:0;
}
int freelancer_traits_editor_init(const HfApi* hf,HfMod* mod){
    api=hf;owner=mod;if(!api->get_live||!api->set_live||!api->hook_ex)return 1;
    if(api->hook_ex(mod,(uintptr_t)api->get_live,(void*)read_field,(void**)&next_get,121)||
       api->hook_ex(mod,(uintptr_t)api->set_live,(void*)set_field,(void**)&next_set,121))return 1;
    api->log(mod,"Freelancer F8: armory Trait 1-5 of %u Freelancer weapons answered here (saved, resettable); other requests pass through",own_count);
    return 0;
}
