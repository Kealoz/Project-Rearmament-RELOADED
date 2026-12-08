/* Freelancer trait layer: F8 Trait 1-5 on Freelancer's own weapons. The player's picks are answered by
 * the pack (HellForge refuses them), stay on top of Freelancer's own trait setup in any order,
 * reset to Freelancer's value, and anything else passes through. Build (from packs/freelancer):
 *   zig cc -target x86_64-windows-gnu -std=c11 -UNDEBUG -I <sdk> -I src tests/traits_editor_test.c src/native_compat.c */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/traits_editor.c"
#ifdef NDEBUG
#error Assertions required
#endif
#define GAME 0x7000000000ull
#define WORLD 0x7100000000ull
#ifndef SLOTS
#define SLOTS 386u /* -DSLOTS=610u: the table as HellForge grows it (run ff40a84f) */
#endif
#define NATIVE 193u
#define LIGHT 300892437u
#define MEDIUM 3085090887u
#define HEAVY 658390125u
#define STUN 53671078u
#define EXPLOSIVE 1325312028u
static unsigned char memory[32+SLOTS*16+(NATIVE+16)*32];
static unsigned char* table=memory+32;
static int passed_get,passed_set,logs;
static uintptr_t module_base(const char* name,size_t* size){(void)name;*size=0x346bfa0u;return (uintptr_t)GAME;}
static int read_memory(uintptr_t at,void* out,size_t n){
    uintptr_t world=(uintptr_t)WORLD,t=(uintptr_t)table;
    if(at==GAME+0x346bf98u){memcpy(out,&world,8);return 0;}
    if(at==WORLD+0xf12478u+8u*29){memcpy(out,&t,8);return 0;}
    if(at<(uintptr_t)memory||at+n>(uintptr_t)memory+sizeof memory)return 1;
    memcpy(out,(void*)at,n);return 0;
}
static int write_memory(uintptr_t at,const void* in,size_t n){
    if(at<(uintptr_t)memory||at+n>(uintptr_t)memory+sizeof memory)return 1;
    memcpy((void*)at,in,n);return 0;
}
static void count_log(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;logs++;}
static const char* mod_id(HfMod* mod){(void)mod;return "armscompanies.marinkunzie.rearmed";}
static int fake_get(HfMod* m,HfRef t,const HfField* f,HfLiveValue* o){(void)m;(void)t;(void)f;(void)o;passed_get++;return 7;}
static int fake_set(HfMod* m,HfRef t,const HfField* f,const HfValue* v,uint32_t fl){(void)m;(void)t;(void)f;(void)v;(void)fl;passed_set++;return 9;}
static void* detour_get;static void* detour_set;
static int hook_ex(HfMod* mod,uintptr_t target,void* detour,void** original,int32_t priority){
    (void)mod;(void)priority;
    if(target==(uintptr_t)fake_get){detour_get=detour;*original=(void*)fake_get;return 0;}
    if(target==(uintptr_t)fake_set){detour_set=detour;*original=(void*)fake_set;return 0;}
    return 1;
}
static uint32_t* row_of(unsigned row){return (uint32_t*)(table+SLOTS*16+row*32);}
static void map(unsigned slot,uint64_t entity,uint32_t row,uint32_t item,const uint32_t traits[5]){
    memcpy(table+slot*16,&entity,8);memcpy(table+slot*16+8,&row,4);
    uint32_t* r=row_of(row);memset(r,0,32);r[0]=item;for(unsigned k=0;k<5;k++)r[3+k]=traits[k];
}
static int get(uint64_t e,unsigned k,HfLiveValue* out){
    HfField f={"LoadoutEntryComponentData",25480438u,(uint16_t)(12+4*k),4,HF_TYPE_U32,0};
    return ((int(*)(HfMod*,HfRef,const HfField*,HfLiveValue*))detour_get)(NULL,e,&f,out);
}
static int set(uint64_t e,unsigned k,const HfValue* v){
    HfField f={"LoadoutEntryComponentData",25480438u,(uint16_t)(12+4*k),4,HF_TYPE_U32,0};
    return ((int(*)(HfMod*,HfRef,const HfField*,const HfValue*,uint32_t))detour_set)(NULL,e,&f,v,0);
}
int main(void){
    static HfApi hf;hf.size=sizeof hf;hf.version=20;hf.module_base=module_base;hf.read=read_memory;hf.write=write_memory;
    hf.log=count_log;hf.mod_id=mod_id;hf.get_live=fake_get;hf.set_live=fake_set;hf.hook_ex=hook_ex;
    uint32_t header[8]={29,0,0,0,0,SLOTS*16+NATIVE*32+4+4*NATIVE,0,0};memcpy(&header[2],"LDLD",4);memcpy(memory,header,32);
    const uint64_t E=0xcc610058daaed656ull,F=0x086b94e6f9a1ebcdull,OTHER=0x1111222233334444ull;
    const uint32_t ei=(uint32_t)(E>>32),fi=(uint32_t)(F>>32);
    const uint32_t light[5]={LIGHT,0,0,0,0},none[5]={0};
    map(0,E,NATIVE+1,ei,light);
    freelancer_traits_own(E,ei);freelancer_traits_own(F,fi);
    assert(freelancer_traits_editor_init(&hf,(HfMod*)&hf)==0&&detour_get&&detour_set);
    HfLiveValue live;HfValue stun=HF_U32(STUN),medium=HF_U32(MEDIUM),bad=HF_U32(12345);
    /* a pick before Freelancer's setup: written at once, base is what the record held */
    assert(set(E,0,&stun)==(int)HF_APPLIES_RESPAWN&&row_of(NATIVE+1)[3]==STUN);
    assert(get(E,0,&live)==(int)HF_APPLIES_RESPAWN&&live.now.number==STUN&&live.base.number==LIGHT);
    /* Freelancer's setup changes its base; the pick stays on top */
    assert(rc_set_penetration_trait(&hf,E,ei,HEAVY)&&row_of(NATIVE+1)[3]==STUN);
    assert(get(E,0,&live)&&live.base.number==HEAVY);
    assert(rc_set_penetration_trait(&hf,E,ei,HEAVY)&&row_of(NATIVE+1)[3]==STUN); /* repeated poll: no change */
    /* reset: back to Freelancer's value */
    assert(set(E,0,NULL)==(int)HF_APPLIES_RESPAWN&&row_of(NATIVE+1)[3]==HEAVY);
    /* a pick over a slot the pack later fills: the pick wins; reset shows Freelancer's */
    assert(set(E,1,&medium)&&row_of(NATIVE+1)[4]==MEDIUM);
    /* the category writer keeps the pick */
    row_of(NATIVE+1)[1]=1;assert(rc_set_loadout_category(&hf,E,ei,3)&&row_of(NATIVE+1)[1]==3&&row_of(NATIVE+1)[4]==MEDIUM);
    /* the pack's own tag writer fills the base slot under the pick; reset shows it */
    assert(rc_add_effect_trait(&hf,E,ei,2097258772u)&&row_of(NATIVE+1)[4]==MEDIUM);
    assert(rc_add_effect_trait(&hf,E,ei,2097258772u)&&row_of(NATIVE+1)[4]==MEDIUM); /* repeated poll: no change */
    assert(set(E,1,NULL)&&row_of(NATIVE+1)[4]==2097258772u);
    row_of(NATIVE+1)[4]=0;rc_traits_overlay(E,row_of(NATIVE+1),row_of(NATIVE+1)); /* clear for the next case */
    /* the editor's list only */
    logs=0;assert(set(E,2,&bad)==0&&row_of(NATIVE+1)[5]==0&&logs==1);
    /* other weapons and other fields pass through untouched */
    passed_set=passed_get=0;assert(set(OTHER,0,&stun)==9&&passed_set==1);
    HfField other={"WeaponMagazineComponentData",25480438u,12,4,HF_TYPE_U32,0};
    assert(((int(*)(HfMod*,HfRef,const HfField*,HfLiveValue*))detour_get)(NULL,E,&other,&live)==7&&passed_get==1);
    /* a pick before the world has the record: held, then put on with Freelancer's setup */
    assert(set(F,0,&stun)==(int)HF_APPLIES_RESPAWN);
    map(1,F,NATIVE+2,fi,none);
    assert(rc_set_penetration_trait(&hf,F,fi,MEDIUM)&&row_of(NATIVE+2)[3]==STUN);
    assert(get(F,0,&live)&&live.now.number==STUN&&live.base.number==MEDIUM);
    assert(set(F,0,NULL)&&row_of(NATIVE+2)[3]==MEDIUM);
    /* a header that is neither the vanilla size nor a whole grown index: refused */
    {uint32_t odd=SLOTS*16+NATIVE*32+4+4*NATIVE+8;memcpy(memory+20,&odd,4);assert(!rc_loadout_row(&hf,E,ei));}
    printf("PASS (%u slots): F8 trait picks on Freelancer weapons are answered, kept over Freelancer's setup in either order, reset to Freelancer's value; others pass through\n",SLOTS);
    return 0;
}
