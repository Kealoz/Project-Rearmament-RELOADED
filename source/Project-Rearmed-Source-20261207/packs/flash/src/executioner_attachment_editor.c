#include "nightly_compat.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "executioner_attachment_editor.h"
#include "hellforge_functions.h"
/* SDK attachments own their delta bytes, but SDK20's static stats snapshot
 * cannot address appended deltas. These two UI-only adapters expose an exact
 * allowlist through F8's existing saved mod-field/co-op/reset machinery.
 * All other SDK requests pass through. No per-frame combat hook is added. */
typedef struct AttachmentDef {uint32_t weapon,base,id;uint64_t key,base_key;const char* name;int factory;uint64_t unit;const char* title;} AttachmentDef;
typedef struct AttachmentField {unsigned attachment,component,member,type;} AttachmentField;
#include "executioner_attachment_generated.h"
#define N(a) (sizeof(a)/sizeof(*(a)))
static const HfApi* api;static HfMod* owner;
static int (*next_get)(HfMod*,HfRef,const HfField*,HfLiveValue*);
static int (*next_set)(HfMod*,HfRef,const HfField*,const HfValue*,uint32_t);
static HfFn_EntityDelta delta;static HfFn_AttachmentItemById item;
static SRWLOCK lock=SRWLOCK_INIT;
static struct {float base;double wanted;int captured,held;} values[N(attachment_fields)];
static int wait_reason=-1,ready_reported;
static int waiting(int reason){if(reason!=wait_reason){wait_reason=reason;api->log(owner,"Executioner attachment editor: waiting at check %d (1=native lookups, 2=table, 100+item, 1000+field, 2000+menu)",reason);}return 0;}
static uintptr_t table(uint64_t t[10]){
 size_t size=0;uintptr_t game=api->module_base("game.dll",&size),world=0,at=0;
 if(!game||size<0x346bfa0u||api->read(game+0x346bf98u,&world,8)||!world||api->read(world+0xf12e98u,&at,8)||!at||api->read(at,t,80))return 0;
 return t[4]&&t[6]&&t[8]&&t[5]<1000000&&t[7]<1000000&&t[9]<64*1024*1024?at:0;
}
static uintptr_t member(const uint64_t t[10],uint64_t key,unsigned component,unsigned offset){
 if(!delta)return 0;
 uint32_t s[2];uintptr_t p=(uintptr_t)delta(key),found=0;
 if(!p||api->read(p,s,8)||!s[0]||s[0]>64||(uint64_t)s[1]+s[0]>t[5])return 0;
 for(uint32_t i=0;i<s[0];i++){
  uint32_t c[3];if(api->read(t[4]+12ull*(s[1]+i),c,12)||c[2]>128||(uint64_t)c[1]+c[2]>t[7])return 0;
  for(uint32_t j=0;j<c[2];j++){
   uint32_t m[3];if(api->read(t[6]+12ull*(c[1]+j),m,12)||(uint64_t)m[2]+m[1]>t[9])return 0;
   if(c[0]==component&&m[0]==offset&&m[1]==4){if(found)return 0;found=t[8]+m[2];}
  }
 }
 return found;
}
static uintptr_t address(unsigned i,const uint64_t t[10]){
 const AttachmentField* f=&attachment_fields[i];const AttachmentDef* a=&attachment_defs[f->attachment];
 uintptr_t p=member(t,a->key,f->component,f->member),base=member(t,a->base_key,f->component,f->member);
 return p&&base&&p!=base?p:0;
}
static int match(HfRef target,const HfField* f){
 if(!f||!f->component||strcmp(f->component,"ExecutionerAttachmentStats"))return -1;
 unsigned i=f->offset/4;
 if(f->layout!=25480438u||f->offset%4||i>=N(attachment_fields)||f->size!=4||f->type!=attachment_fields[i].type||target!=attachment_defs[attachment_fields[i].attachment].id)return -2;
 return (int)i;
}
static double decode(unsigned type,const void* bytes){float v;uint32_t u;int32_t n;memcpy(&v,bytes,4);memcpy(&u,bytes,4);memcpy(&n,bytes,4);return type==HF_TYPE_F32?v:type==HF_TYPE_U32?(double)u:(double)n;}
static int write_value(unsigned i,uintptr_t p,double n){
 unsigned type=attachment_fields[i].type;unsigned char before[4],out[4],check[4];
 if(!isfinite(n)||api->read(p,before,4))return 0;
 if(type==HF_TYPE_F32){if(n>3.402823466e38||n< -3.402823466e38)return 0;float v=(float)n;memcpy(out,&v,4);}
 else {if(n!=floor(n)||(type==HF_TYPE_U32?(n<0||n>4294967295.0):(n< -2147483648.0||n>2147483647.0)))return 0;uint32_t v=type==HF_TYPE_U32?(uint32_t)n:(uint32_t)(int32_t)n;memcpy(out,&v,4);}
 if(api->write(p,out,4)||api->read(p,check,4)||memcmp(out,check,4)){api->write(p,before,4);return 0;}return 1;
}
static int capture(unsigned i,uintptr_t p){
 if(values[i].captured)return 1;unsigned char b[4];if(api->read(p,b,4))return 0;
 if(presets[i].set){if(attachment_fields[i].type==HF_TYPE_F32){float value=(float)presets[i].value;memcpy(b,&value,4);}else{uint32_t value=(uint32_t)presets[i].value;memcpy(b,&value,4);}}
 values[i].wanted=decode(attachment_fields[i].type,b);if(!isfinite(values[i].wanted))return 0;
 /* Store exact base bytes, including integer fields. */
 memcpy(&values[i].base,b,4);values[i].captured=1;return 1;
}
static int read_field(HfMod* mod,HfRef target,const HfField* field,HfLiveValue* out){
 int i=match(target,field);if(i==-1)return next_get(mod,target,field,out);if(i<0||!out)return 0;
 AcquireSRWLockExclusive(&lock);uint64_t t[10];uintptr_t p=table(t)?address((unsigned)i,t):0;unsigned char b[4];
 int ok=p&&capture((unsigned)i,p)&&!api->read(p,b,4);
 if(ok){memset(out,0,sizeof *out);out->now.type=out->base.type=field->type;out->now.number=decode(field->type,b);out->base.number=decode(field->type,&values[i].base);out->mod=api->mod_id?api->mod_id(owner):"armscompanies.marlon.rearmed";}
 ReleaseSRWLockExclusive(&lock);return ok;
}
static int set_field(HfMod* mod,HfRef target,const HfField* field,const HfValue* v,uint32_t flags){
 int i=match(target,field);if(i==-1)return next_set(mod,target,field,v,flags);if(i<0||(flags&~HF_LIVE_BASE)||(v&&v->type!=field->type))return 0;
 AcquireSRWLockExclusive(&lock);uint64_t t[10];uintptr_t p=table(t)?address((unsigned)i,t):0;
 int ok=p&&capture((unsigned)i,p);double wanted=ok?(v?v->number:decode(field->type,&values[i].base)):0;
 if(ok)ok=write_value((unsigned)i,p,wanted);
 if(ok){values[i].wanted=wanted;values[i].held=v!=NULL;}
 ReleaseSRWLockExclusive(&lock);return ok;
}
/* Replace item identities only inside the weapon's private mastery packet.
 * Preserve ordering, model/unit fields, upgrade costs and all other slots. */

int executioner_attachment_editor_ready(void){
 /* Native lookups cannot be resolved from mod_init: game.dll is not loaded.
  * This runs in the existing bounded ENTITIES_READY startup pass instead. */
 if(!delta)delta=(HfFn_EntityDelta)api->function(owner,"EntityDelta");
 if(!item)item=(HfFn_AttachmentItemById)api->function(owner,"AttachmentItemById");
 if(!delta||!item)return waiting(1);
 uint64_t t[10];if(!table(t))return waiting(2);
 for(unsigned a=0;a<N(attachment_defs);a++){
  const AttachmentDef* d=&attachment_defs[a];uintptr_t p=(uintptr_t)item(d->id);uint64_t key=0;
  if(!p||api->read(p+32,&key,8)||key!=d->key)return waiting(100+(int)a);
 }
 AcquireSRWLockExclusive(&lock);int ok=1,failed=-1;
 for(unsigned i=0;i<N(attachment_fields);i++){uintptr_t p=address(i,t);if(!p||(!values[i].held&&presets[i].set&&!write_value(i,p,presets[i].value))||!capture(i,p)||(values[i].held&&!write_value(i,p,values[i].wanted))){ok=0;failed=(int)i;break;}}
 ReleaseSRWLockExclusive(&lock);if(!ok)return waiting(1000+failed);
 
 if(!ready_reported){rc_nightly_note(api,owner);ready_reported=1;api->log(owner,"Executioner attachment editor: all private fields and menus ready");}
 return 1;
}
int executioner_attachment_editor_init(const HfApi* hf,HfMod* mod){
 api=hf;owner=mod;if(!api->add_attachment||!api->get_live||!api->set_live||!api->hook_ex)return 1;
 for(unsigned i=0;i<N(attachment_defs);i++){
  const AttachmentDef* d=&attachment_defs[i];if(d->factory)continue;
  HfAttachment a={0};a.size=sizeof a;a.base=d->base;a.name=d->name;uint32_t owned[16];unsigned count=0;for(unsigned b=0;b<N(bindings);b++)if(bindings[b].definition==i){if(count>=16)return 1;owned[count++]=bindings[b].weapon;}a.weapons=owned;a.weapon_count=count;a.unit=d->unit;a.name_text=d->unit?d->title:NULL;
  if(api->add_attachment(mod,&a)!=d->id)return 1;
 }
 if(api->hook_ex(mod,(uintptr_t)api->get_live,(void*)read_field,(void**)&next_get,120)||api->hook_ex(mod,(uintptr_t)api->set_live,(void*)set_field,(void**)&next_set,120))return 1;
 api->log(mod,"Executioner F8: %u private attachment definitions, %u saved/resettable fields; vanilla requests pass through",(unsigned)N(attachment_defs),(unsigned)N(attachment_fields));return 0;
}

uint32_t executioner_attachment_editor_item(uint32_t weapon,uint32_t original){
 for(unsigned i=0;i<N(bindings);i++)if(bindings[i].weapon==weapon){const AttachmentDef* d=&attachment_defs[bindings[i].definition];if(d->base==original)return d->id;}
 return original;
}

uint32_t executioner_attachment_editor_base(uint32_t id){for(unsigned i=0;i<N(attachment_defs);i++)if(attachment_defs[i].id==id)return attachment_defs[i].base;return id;}
