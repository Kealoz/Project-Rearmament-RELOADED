/* 0.3.2.03: Marin's startup verification accepts a player's own edit (F8 or the
 * Local Stats file) when get_live reports Marin's value as the field's base, and
 * still rejects every other mismatch. Build (from packs/marin):
 *   zig cc -target x86_64-windows-gnu -std=c11 -UNDEBUG -I <sdk> -I src tests/user_edit_test.c
 *     src/assets.c src/fixes.c src/native_compat.c src/menu_safety.c src/tick_dispatch.c src/traits_editor.c */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/guns.c"
#ifdef NDEBUG
#error Assertions required
#endif
/* Registration helpers this test does not exercise. */
int marin_additions_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
int marin_attachment_editor_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
int marin_attachment_editor_ready(void){return 1;}
int rearmed_editor_init(const HfApi* hf,HfMod* mod){(void)hf;(void)mod;return 0;}
void marin_menu_views_reset(void){}
int marin_side_addition_ready(uint32_t item){(void)item;return 0;}
int marin_filter_native_menu(const HfApi* hf,HfMod* mod,uint32_t w,uint32_t d,uint32_t m,const uint32_t* a,size_t n,uint32_t* r){(void)hf;(void)mod;(void)w;(void)d;(void)m;(void)a;(void)n;(void)r;return 1;}
static unsigned char row[256];
static HfValue base;static int live_ok,live_calls,logs;
static uintptr_t component(const char* name,uint64_t id,uint32_t* size){(void)name;(void)id;*size=sizeof row;return (uintptr_t)row;}
static int read_memory(uintptr_t at,void* out,size_t bytes){memcpy(out,(void*)at,bytes);return 0;}
static int get_live(HfMod* mod,HfRef target,const HfField* field,HfLiveValue* out){
    (void)target;(void)field;assert(mod==self);live_calls++;if(!live_ok)return 0;
    out->now.type=field->type;out->base=base;out->mod="armscompanies.marinkunzie.rearmed";return HF_APPLIES_NOW;}
static void count_log(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;logs++;}
static void put_u32(unsigned at,uint32_t v){memcpy(row+at,&v,4);}
static void put_f32(unsigned at,float v){memcpy(row+at,&v,4);}
int main(void){
    static HfApi hf;hf.size=sizeof hf;hf.version=20;hf.component_record=component;hf.read=read_memory;hf.get_live=get_live;hf.log=count_log;
    api=&hf;self=(HfMod*)&hf;
    HfSet sets[2]={{{"WeaponMagazineComponentData",25480438,8,4,HF_TYPE_U32,0},HF_U32(7)},
                   {{"WeaponMagazineComponentData",25480438,12,4,HF_TYPE_F32,0},HF_F32(3)}};
    put_u32(8,7);put_f32(12,3);
    live_calls=0;assert(matches(1,sets,2)&&live_calls==0);             /* untouched: plain pass, no get_live */
    put_u32(8,12);base=sets[0].value;live_ok=1;logs=0;
    assert(matches(1,sets,2)&&logs==1);                                 /* player edit over Marin's base: accepted, logged once */
    assert(matches(1,sets,2)&&logs==1);                                 /* repeated poll: no second log line */
    base.number=9;assert(!matches(1,sets,2));                           /* base is someone else's value: fails */
    base=sets[0].value;live_ok=0;assert(!matches(1,sets,2));            /* get_live cannot read: fails */
    live_ok=1;base.type=HF_TYPE_I32;assert(!matches(1,sets,2));         /* type mismatch: fails */
    put_u32(8,7);put_f32(12,1.2f);base=sets[1].value;assert(matches(1,sets,2)); /* float field edited, base 3.0f: accepted */
    base.number=3.0000001;assert(matches(1,sets,2));                    /* compared as f32, as the record stores it */
    base.number=2.5;assert(!matches(1,sets,2));
    hf.get_live=NULL;base=sets[1].value;assert(!matches(1,sets,2));     /* no get_live in the API: old strict behaviour */
    puts("PASS: player edits over Marin's base value verify; other mismatches, unreadable fields and type changes still fail");
    return 0;
}
