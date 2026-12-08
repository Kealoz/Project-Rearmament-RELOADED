#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/executioner_attachment_editor.c"
#ifdef NDEBUG
#error Assertions required
#endif
static uint32_t records[22][2],components[64][3],members[64][3];
static float data[64];static unsigned char catalogue[11][88];
static unsigned registrations,hooks,foreign_get,foreign_set;static int fail_write;
static uintptr_t native_delta(uint64_t key){for(unsigned i=0;i<N(attachment_defs);i++){if(attachment_defs[i].key==key)return(uintptr_t)records[2*i];if(attachment_defs[i].base_key==key)return(uintptr_t)records[2*i+1];}return 0;}
static uint8_t* descriptor(uint32_t id){for(unsigned i=0;i<N(attachment_defs);i++)if(attachment_defs[i].id==id)return catalogue[i];return NULL;}
static uintptr_t module(const char* n,size_t* bytes){assert(!strcmp(n,"game.dll"));*bytes=0x5000000;return 0x10000000;}
static uintptr_t function(HfMod* m,const char* n){(void)m;return !strcmp(n,"EntityDelta")?(uintptr_t)native_delta:!strcmp(n,"AttachmentItemById")?(uintptr_t)descriptor:0;}
static int readmem(uintptr_t at,void* dst,size_t n){
 if(at==0x10000000+0x346bf98){uintptr_t x=0x20000000;assert(n==8);memcpy(dst,&x,n);return 0;}
 if(at==0x20000000+0xf12e98){uintptr_t x=0x30000000;assert(n==8);memcpy(dst,&x,n);return 0;}
 if(at==0x30000000){uint64_t t[10]={0,0,0,0,(uintptr_t)components,64,(uintptr_t)members,64,(uintptr_t)data,sizeof data};assert(n==80);memcpy(dst,t,n);return 0;}
 memcpy(dst,(void*)at,n);return 0;
}
static int writemem(uintptr_t at,const void* src,size_t n){assert(at>=(uintptr_t)data&&at+n<=(uintptr_t)(data+64));if(fail_write){fail_write=0;return 1;}memcpy((void*)at,src,n);return 0;}
static void quiet(HfMod* m,const char* fmt,...){(void)m;(void)fmt;}
static uint32_t add(HfMod* m,const HfAttachment* a){(void)m;assert(registrations<N(attachment_defs));const AttachmentDef* d=&attachment_defs[registrations++];assert(a->base==d->base&&a->weapon_count==1&&a->weapons[0]==0x66931737u&&a->unit==d->unit&&!strcmp(a->name,d->name));return d->id;}
static int get_other(HfMod* m,HfRef r,const HfField* f,HfLiveValue* v){(void)m;(void)r;(void)f;(void)v;foreign_get++;return 7;}
static int set_other(HfMod* m,HfRef r,const HfField* f,const HfValue* v,uint32_t flags){(void)m;(void)r;(void)f;(void)v;(void)flags;foreign_set++;return 8;}
static int hook(HfMod* m,uintptr_t target,void* detour,void** next,int32_t priority){(void)m;(void)detour;assert(priority==120);if(target==(uintptr_t)get_other)*next=(void*)get_other;else{assert(target==(uintptr_t)set_other);*next=(void*)set_other;}hooks++;return 0;}
int main(void){
 unsigned cursor=0;
 for(unsigned a=0;a<N(attachment_defs);a++){
  memcpy(catalogue[a]+32,&attachment_defs[a].key,8);
  for(unsigned clone=0;clone<2;clone++){
   records[2*a+clone][1]=cursor;
   for(unsigned i=0;i<N(attachment_fields);i++)if(attachment_fields[i].attachment==a){const AttachmentField* f=&attachment_fields[i];components[cursor][0]=f->component;components[cursor][1]=cursor;components[cursor][2]=1;members[cursor][0]=f->member;members[cursor][1]=4;members[cursor][2]=4*cursor;data[cursor]=(float)i+1;records[2*a+clone][0]++;cursor++;}
  }
 }
 assert(cursor==64);float original[64];memcpy(original,data,sizeof data);
 HfApi hf={0};hf.add_attachment=add;hf.get_live=get_other;hf.set_live=set_other;hf.hook_ex=hook;hf.function=function;hf.module_base=module;hf.read=readmem;hf.write=writemem;hf.log=quiet;
 assert(!executioner_attachment_editor_init(&hf,(HfMod*)1)&&registrations==11&&hooks==2);assert(executioner_attachment_editor_ready());
 for(unsigned i=0;i<N(attachment_fields);i++){
  HfField field={"ExecutionerAttachmentStats",25480438,4*i,4,HF_TYPE_F32,0};HfLiveValue live;uint32_t id=attachment_defs[attachment_fields[i].attachment].id;
  assert(read_field((HfMod*)1,id,&field,&live));double before=live.now.number;HfValue wanted=HF_F32(before+5);
  assert(set_field((HfMod*)1,id,&field,&wanted,0));assert(read_field((HfMod*)1,id,&field,&live)&&live.now.number==before+5&&live.base.number==before);
  assert(!set_field((HfMod*)1,id^1,&field,&wanted,0));
  fail_write=1;HfValue wrong=HF_F32(before+9);assert(!set_field((HfMod*)1,id,&field,&wrong,0));assert(read_field((HfMod*)1,id,&field,&live)&&live.now.number==before+5);
  assert(set_field((HfMod*)1,id,&field,NULL,HF_LIVE_BASE));assert(read_field((HfMod*)1,id,&field,&live)&&live.now.number==before);
 }
 assert(!memcmp(original,data,sizeof data));
 HfField foreign={"WeaponDataComponentData",25480438,0,4,HF_TYPE_F32,0};assert(read_field(NULL,1,&foreign,NULL)==7&&set_field(NULL,1,&foreign,NULL,0)==8&&foreign_get==1&&foreign_set==1);
 for(unsigned i=0;i<N(attachment_defs);i++){assert(executioner_attachment_editor_base(attachment_defs[i].id)==attachment_defs[i].base);assert(executioner_attachment_editor_item(0x66931737u,attachment_defs[i].base)==attachment_defs[i].id);assert(executioner_attachment_editor_item(0x9d60cb41u,attachment_defs[i].base)==attachment_defs[i].base);}
 puts("PASS eleven exact-host attachment registrations; all32 private F8 reads/edits/reset, foreign-target rejection, failure rollback, vanilla isolation and API passthrough");return 0;
}
