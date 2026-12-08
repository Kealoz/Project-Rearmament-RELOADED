#include <assert.h>
#include <stdio.h>
#include "../src/attachment_editor.c"
static uint64_t tables[10];static uint32_t comps[2*N(attachment_fields)][3],members[2*N(attachment_fields)][3];
static unsigned char bytes[8*N(attachment_fields)],items[N(attachment_defs)][88];
static unsigned char roots[6][112],levels[3][0x848],reward[3][2*12],upgrade[3][48],records[3][4872];
static uintptr_t fake_game=0x10000000,fake_world=0x20000000;
static int reads(uintptr_t p,void* out,size_t n){
 if(p==fake_game+0x346bf98u){assert(n==8);memcpy(out,&fake_world,8);return 0;}
 if(p==fake_world+0xf12e98u){uintptr_t t=(uintptr_t)tables;memcpy(out,&t,8);return 0;}
 if(!p)return 1;memcpy(out,(void*)p,n);return 0;
}
static int writes(uintptr_t p,const void* in,size_t n){memcpy((void*)p,in,n);return 0;}
static uintptr_t module(const char* s,size_t* n){assert(!strcmp(s,"game.dll"));*n=0x4000000;return fake_game;}
/* Every definition exposes all its allowlisted members in one component list. */
static uint32_t grouped[2*N(attachment_defs)][2];
static uint8_t* lookup_delta(uint64_t key){for(unsigned a=0;a<N(attachment_defs);a++){if(key==attachment_defs[a].key)return (uint8_t*)grouped[2*a];if(key==attachment_defs[a].base_key)return (uint8_t*)grouped[2*a+1];}return NULL;}
static uint8_t* lookup_item(uint32_t id){for(unsigned a=0;a<N(attachment_defs);a++)if(id==attachment_defs[a].id)return items[a];return NULL;}
static uint8_t* package(uint32_t id){for(unsigned i=0;i<3;i++){if(id==weapons[i])return roots[i];if(id==donors[i])return roots[3+i];}return NULL;}
static uintptr_t function(HfMod* m,const char* name){(void)m;return !strcmp(name,"MasteryPackageOf")?(uintptr_t)package:0;}
static uintptr_t record(const char* name,HfRef ref,uint32_t* size){assert(!strcmp(name,"WeaponCustomizationComponentData"));for(unsigned i=0;i<3;i++)if((uint32_t)(ref>>32)==weapons[i]){*size=4872;return (uintptr_t)records[i];}return 0;}
static uint64_t entity(uint32_t id){return (uint64_t)id<<32;}
static const char* id(HfMod* m){(void)m;return "armscompanies.trio.rearmed";}
static int get_next(HfMod* m,HfRef r,const HfField* f,HfLiveValue* o){(void)m;(void)r;(void)f;(void)o;return 17;}
static int set_next(HfMod* m,HfRef r,const HfField* f,const HfValue* v,uint32_t flags){(void)m;(void)r;(void)f;(void)v;(void)flags;return 19;}
static unsigned early_function_calls,registered,hooks;
static uintptr_t unavailable(HfMod* m,const char* name){(void)m;(void)name;early_function_calls++;return 0;}
static uint32_t add_copy(HfMod* m,const HfAttachment* a){(void)m;assert(a->size==sizeof *a&&a->unit==0&&a->weapon_count==1);for(unsigned i=0;i<N(attachment_defs);i++)if(!strcmp(a->name,attachment_defs[i].name)){assert(!attachment_defs[i].factory);registered++;return attachment_defs[i].id;}assert(0);return 0;}
static int hook(HfMod* m,uintptr_t target,void* detour,void** next,int32_t priority){(void)m;assert(detour&&next&&priority==120);assert(target==(uintptr_t)get_next||target==(uintptr_t)set_next);*next=(void*)target;hooks++;return 0;}
static void quiet(HfMod* m,const char* text,...){(void)m;(void)text;}
int main(void){
 for(unsigned i=0;i<N(attachment_defs);i++)for(unsigned j=0;j<i;j++)assert(attachment_defs[i].id!=attachment_defs[j].id);
 HfApi hf={0};hf.function=unavailable;hf.get_live=get_next;hf.set_live=set_next;hf.add_attachment=add_copy;hf.hook_ex=hook;hf.log=quiet;
 assert(!royal_attachment_editor_init(&hf,(HfMod*)1));assert(early_function_calls==0&&registered==24&&hooks==2);
 assert(!royal_attachment_editor_ready()&&early_function_calls==2); /* game not loaded: wait, not a mod-init failure */
 hf.read=reads;hf.write=writes;hf.module_base=module;hf.function=function;hf.component_record=record;hf.weapon_entity=entity;hf.mod_id=id;api=&hf;delta=lookup_delta;item=lookup_item;next_get=get_next;next_set=set_next;
 tables[4]=(uintptr_t)comps;tables[5]=2*N(attachment_fields);tables[6]=(uintptr_t)members;tables[7]=2*N(attachment_fields);tables[8]=(uintptr_t)bytes;tables[9]=sizeof bytes;
 unsigned cursor=0;
 for(unsigned a=0;a<N(attachment_defs);a++){
  memcpy(items[a]+32,&attachment_defs[a].key,8);
  for(unsigned own=0;own<2;own++){
   unsigned start=cursor;
   for(unsigned i=0;i<N(attachment_fields);i++)if(attachment_fields[i].attachment==a){
    const AttachmentField* f=&attachment_fields[i];comps[cursor][0]=f->component;comps[cursor][1]=cursor;comps[cursor][2]=1;members[cursor][0]=f->member;members[cursor][1]=4;members[cursor][2]=cursor*4;
    if(f->type==HF_TYPE_F32){float v=1.25f;memcpy(bytes+cursor*4,&v,4);}else{uint32_t v=45;memcpy(bytes+cursor*4,&v,4);}cursor++;
   }
   grouped[2*a+own][0]=cursor-start;grouped[2*a+own][1]=start;
  }
 }
 assert(cursor==2*N(attachment_fields));
 for(unsigned i=0;i<N(attachment_fields);i++){
  const AttachmentField* f=&attachment_fields[i];const AttachmentDef* d=&attachment_defs[f->attachment];HfField field={"RoyalAttachmentStats",25480438,(uint16_t)(i*4),4,f->type,0};HfLiveValue v;
  assert(read_field(NULL,d->id,&field,&v));double original=v.now.number;assert(v.base.number==original);
  uint64_t t[10];assert(table(t));uintptr_t base=member(t,d->base_key,f->component,f->member);unsigned char before[4];memcpy(before,(void*)base,4);
  HfValue changed={f->type,f->type==HF_TYPE_F32?-6.5:61,0};assert(set_field(NULL,d->id,&field,&changed,0));assert(read_field(NULL,d->id,&field,&v)&&v.now.number==changed.number&&v.base.number==original);assert(!memcmp(before,(void*)base,4));
  assert(!set_field(NULL,d->base,&field,&changed,0));changed.number=NAN;assert(!set_field(NULL,d->id,&field,&changed,0));assert(set_field(NULL,d->id,&field,NULL,HF_LIVE_BASE));assert(read_field(NULL,d->id,&field,&v)&&v.now.number==original);
 }
 HfField vanilla={"WeaponDataComponentData",25480438,0,4,HF_TYPE_F32,0};assert(read_field(NULL,1,&vanilla,NULL)==17);assert(set_field(NULL,1,&vanilla,NULL,0)==19);
 for(unsigned wi=0;wi<3;wi++){
  const AttachmentDef* a=NULL;for(unsigned j=0;j<N(attachment_defs);j++)if(attachment_defs[j].weapon==weapons[wi]&&!attachment_defs[j].factory){a=&attachment_defs[j];break;}assert(a);
  uintptr_t ptr=(uintptr_t)levels[wi];uint64_t count=1;memcpy(roots[wi]+96,&ptr,8);memcpy(roots[wi]+104,&count,8);
  ptr=(uintptr_t)reward[wi];count=2;memcpy(levels[wi]+0x828,&ptr,8);memcpy(levels[wi]+0x830,&count,8);uint32_t old=rc_attachment_mix(a->base,a->weapon),other=123456;memcpy(reward[wi]+4,&old,4);memcpy(reward[wi]+16,&other,4);
  ptr=(uintptr_t)upgrade[wi];count=1;memcpy(levels[wi]+0x838,&ptr,8);memcpy(levels[wi]+0x840,&count,8);memcpy(upgrade[wi],&old,4);
  memcpy(records[wi]+4,&a->base,4);unsigned char before[0x848];memcpy(before,levels[wi],sizeof before);
  assert(menu(wi));assert(menu(wi));memcpy(&ptr,roots[wi]+96,8);uintptr_t rows=0;memcpy(&rows,(void*)(ptr+0x828),8);uint32_t got;memcpy(&got,(void*)(rows+4),4);assert(got==rc_attachment_mix(a->id,a->weapon));memcpy(&got,(void*)(rows+16),4);assert(got==other);assert(!memcmp(before,levels[wi],sizeof before));memcpy(&got,records[wi]+4,4);assert(got==a->id);
 }
 assert(royal_attachment_editor_ready());
 {const AttachmentField* f=&attachment_fields[0];const AttachmentDef* d=&attachment_defs[f->attachment];HfField field={"RoyalAttachmentStats",25480438,0,4,f->type,0};HfValue want={f->type,7,0};assert(set_field(NULL,d->id,&field,&want,0));uint64_t t[10];assert(table(t));uintptr_t at=address(0,t);assert(write_value(0,at,1));assert(royal_attachment_editor_ready());HfLiveValue got;assert(read_field(NULL,d->id,&field,&got)&&got.now.number==7);assert(set_field(NULL,d->id,&field,NULL,HF_LIVE_BASE));}
 puts("PASS: pre-game initialization with native functions unavailable; all private attachment fields edit/reset, native bytes unchanged, malformed/NaN requests rejected, unrelated API requests chain, private menus preserve counts/order and are idempotent");
}

