#include "side_module.h"
#include "nightly_compat.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pack.h"
#include "hellforge_functions.h"
/* SDK attachments own their delta bytes, but SDK20's static stats snapshot
 * cannot address appended deltas. These two UI-only adapters expose an exact
 * allowlist through F8's existing saved mod-field/co-op/reset machinery.
 * SDK model overrides are used for each unique magazine/muzzle. Reused models and
 * the unsupported underbarrel slot use guarded private delta rebinding only.
 * All other SDK requests pass through. No per-frame combat hook is added. */
typedef struct AttachmentDef {uint32_t weapon,base,id;uint64_t key,base_key;const char* name;int factory;uint64_t unit;const char* title;unsigned slot;uint64_t model,entity;} AttachmentDef;
typedef struct AttachmentField {unsigned attachment,component,member,type;} AttachmentField;
#include "attachment_generated.h"
#define N(a) (sizeof(a)/sizeof(*(a)))
static const HfApi* api;static HfMod* owner;
static int (*next_get)(HfMod*,HfRef,const HfField*,HfLiveValue*);
static int (*next_set)(HfMod*,HfRef,const HfField*,const HfValue*,uint32_t);
static HfFn_EntityDelta delta;static HfFn_AttachmentItemById item;
static SRWLOCK lock=SRWLOCK_INIT;
static struct {float base;double wanted;int captured,held;} values[N(attachment_fields)];
static unsigned char active[N(attachment_defs)];
static int wait_reason=-1,ready_reported;
#include "registry.h"
static int waiting(int reason){if(reason!=wait_reason){wait_reason=reason;api->log(owner,"Rearmed optional attachment editor: waiting at check %d (1=native lookups, 2=table, 100+item, 1000+field, 2000+menu)",reason);}return 0;}
/* Normalize the SDK-owned modifier layout to a typed flat ergonomics cost.
 * The firing selector is completed on the assembled instance as before.
 * No arrays are grown or pointers replaced. */
static int gp_cost(const uint64_t t[10],unsigned a);
static uintptr_t table(uint64_t t[10]){
 size_t size=0;uintptr_t game=api->module_base("game.dll",&size),world=0,at=0;
 if(!game||size<0x346bfa0u||api->read(game+0x346bf98u,&world,8)||!world||api->read(world+0xf12e98u,&at,8)||!at||api->read(at,t,80))return 0;
 return t[4]&&t[6]&&t[8]&&t[5]<1000000&&t[7]<1000000&&t[9]<64*1024*1024?at:0;
}
static uintptr_t member(const uint64_t t[10],uint64_t key,unsigned component,unsigned offset,unsigned bytes){
 if(!delta)return 0;
 uint32_t s[2];uintptr_t p=(uintptr_t)delta(key),found=0;
 if(!p||api->read(p,s,8)||!s[0]||s[0]>64||(uint64_t)s[1]+s[0]>t[5])return 0;
 for(uint32_t i=0;i<s[0];i++){
  uint32_t c[3];if(api->read(t[4]+12ull*(s[1]+i),c,12)||c[2]>128||(uint64_t)c[1]+c[2]>t[7])return 0;
  for(uint32_t j=0;j<c[2];j++){
   uint32_t m[3];if(api->read(t[6]+12ull*(c[1]+j),m,12)||(uint64_t)m[2]+m[1]>t[9])return 0;
   if(c[0]==component&&m[0]==offset&&m[1]==bytes){if(found)return 0;found=t[8]+m[2];}
  }
 }
 return found;
}
#include "scope_profile.h"
#include "grip_pose.h"
static uintptr_t address(unsigned i,const uint64_t t[10]){
 const AttachmentField* f=&attachment_fields[i];const AttachmentDef* a=&attachment_defs[f->attachment];
 uintptr_t p=member(t,a->key,f->component,f->member,4),base=member(t,a->base_key,f->component,f->member,4);
 return p&&base&&p!=base?p:0;
}
static int match(HfRef target,const HfField* f){
 if(!f||!f->component||strcmp(f->component,"RearmedAttachmentStats"))return -1;
 unsigned i=f->offset/4;
 if(f->layout!=25480438u||f->offset%4||i>=N(attachment_fields)||f->size!=4||f->type!=attachment_fields[i].type||target!=attachment_defs[attachment_fields[i].attachment].id)return -2;
 return active[attachment_fields[i].attachment]?(int)i:-2;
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
 if(ok){memset(out,0,sizeof *out);out->now.type=out->base.type=field->type;out->now.number=decode(field->type,b);out->base.number=decode(field->type,&values[i].base);out->mod=api->mod_id?api->mod_id(owner):"armscompanies.zz-attachments.rearmed";}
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

int pack_delta_ready(void){
 /* Native lookups cannot be resolved from mod_init: game.dll is not loaded.
  * This runs in the existing bounded ENTITIES_READY startup pass instead. */
 if(!delta)delta=(HfFn_EntityDelta)api->function(owner,"EntityDelta");
 if(!item)item=(HfFn_AttachmentItemById)api->function(owner,"AttachmentItemById");
 if(!delta||!item)return waiting(1);
 uint64_t t[10];if(!table(t))return waiting(2);
 unsigned grip_count=0;
 for(unsigned a=0;a<N(attachment_defs);a++){
  const AttachmentDef* d=&attachment_defs[a];if(!active[a])continue;uintptr_t p=(uintptr_t)item(d->id);uint64_t key=0;
  if(!p||api->read(p+32,&key,8)||key!=d->key)return waiting(100+(int)a);
 }
 for(unsigned a=0;a<N(attachment_defs);a++)if(active[a]){
  const AttachmentDef* d=&attachment_defs[a];unsigned off=d->slot==2?120:d->slot==5?128:d->slot==4?160:192;
  uintptr_t own=member(t,d->key,271,off,8),native=member(t,d->base_key,271,off,8);
  uint64_t before=0,donor=0,check=0,wanted=d->slot==1?d->entity:d->model;
  if(!own||!native||own==native||api->read(own,&before,8)||api->read(native,&donor,8))return waiting(3000+(int)a);
  if(d->slot==3&&donor!=d->base_key)return waiting(3000+(int)a);
  /* The first Fast Mag keeps its original SDK add_path. The SDK initially
   * stamps that private unit into the cloned delta, so replace only that
   * verified value or the original donor value. */
  int fast_mag_alias=d->base==0x71fbef8cu&&d->unit&&before==d->unit;
  if(before!=wanted){
   if(before!=donor&&!fast_mag_alias)return waiting(3000+(int)a);
   if(api->write(own,&wanted,8)||api->read(own,&check,8)||check!=wanted){
    api->write(own,&before,8);
    return waiting(3000+(int)a);
   }
  }
  if(d->slot==1&&!gp_cost(t,a))return waiting(4000+(int)a);
  if(d->slot==2&&!scope_profile(t,a))return waiting(5000+(int)a);
  if(!rc_grip_pose(api,t,d->slot,d->key,d->base_key,d->model,member))return waiting(6000+(int)a);
  if(d->slot==3&&(d->model==0x1ccc1838cf7137c4ull||d->model==0xce5a33e0063824f1ull||d->model==0x177863efec0c9807ull))++grip_count;
 }
 AcquireSRWLockExclusive(&lock);int ok=1,failed=-1;
 for(unsigned i=0;i<N(attachment_fields);i++){if(!active[attachment_fields[i].attachment])continue;uintptr_t p=address(i,t);if(!p||(!values[i].held&&presets[i].set&&!write_value(i,p,presets[i].value))||!capture(i,p)||(values[i].held&&!write_value(i,p,values[i].wanted))){ok=0;failed=(int)i;break;}}
 ReleaseSRWLockExclusive(&lock);if(!ok)return waiting(1000+failed);
 
 if(!ready_reported){rc_nightly_note(api,owner);ready_reported=1;api->log(owner,"Recovered grips: %u private definitions use native hand shapes; original IK_left targets retained",grip_count);api->log(owner,"Rearmed optional attachment editor: all private fields and menus ready");}
 return 1;
}
int pack_delta_init(const HfApi* hf,HfMod* mod){
 api=hf;owner=mod;if(!load_registry())return 1;if(!api->add_attachment||!api->get_live||!api->set_live||!api->hook_ex)return 1;
 for(unsigned i=0;i<N(attachment_defs);i++){
  const AttachmentDef* d=&attachment_defs[i];if(d->factory)continue;
  HfAttachment a={0};a.size=sizeof a;a.base=d->base;a.name=d->name;uint32_t owned[16];unsigned count=0;for(unsigned b=0;b<binding_count;b++)if(bindings[b].definition==i){if(!api->weapon_entity(bindings[b].weapon))continue;if(count>=16)return 1;owned[count++]=bindings[b].weapon;}if(!count)continue;active[i]=1;a.weapons=owned;a.weapon_count=count;a.unit=d->unit;a.name_text=d->title;if(i==30)a.description="An advanced precision optic with 50m, 150m and 300m settings. Original Dune-Walker scope model by NicerJD, used with permission.";if(d->base==0x71fbef8cu)a.description="40-round quick-change magazine. Seven starting magazines; 2.5-second reload.";if(d->slot==1)a.description="Rifle-mounted grenade launcher. Reduces ergonomics by 12 and adds 5 horizontal recoil while fitted.";
  if(api->add_attachment(mod,&a)!=d->id)return 1;
 }
 if(api->hook_ex(mod,(uintptr_t)api->get_live,(void*)read_field,(void**)&next_get,120)||api->hook_ex(mod,(uintptr_t)api->set_live,(void*)set_field,(void**)&next_set,120))return 1;
 api->log(mod,"Rearmed optional F8: %u private attachment definitions, %u saved/resettable fields; vanilla requests pass through",(unsigned)N(attachment_defs),(unsigned)N(attachment_fields));return 0;
}


unsigned pack_choices(uint32_t weapon,uint32_t mask,uint32_t* out,unsigned cap){
 unsigned n=0;for(unsigned b=0;b<binding_count;b++)if(bindings[b].weapon==weapon){unsigned i=bindings[b].definition;if(!active[i]||!(mask&(1u<<(attachment_defs[i].slot==3?1:attachment_defs[i].slot))))continue;if(n>=cap)return 0;out[n++]=attachment_defs[i].id;}return n+pack_side_choices(weapon,mask,out+n,cap-n);
}

unsigned pack_effect_hosts(RearmedEffectHost* out,unsigned cap){
 unsigned n=0;for(unsigned i=0;i<binding_count;i++){unsigned d=bindings[i].definition;if(!active[d]||attachment_defs[d].slot==2)continue;if(n==cap)return 0;out[n++]=(RearmedEffectHost){bindings[i].weapon,attachment_defs[d].key,attachment_defs[d].slot,attachment_defs[d].slot==4?(int)d-6:-1};}return n;
}

/* Reproduce515540's ordered byte copies for JUST the ergonomics modifier.
 * GP's native delta has no960 member. Recompute the unpenalized value from
 * the owned type plus selected deltas so repeat assembly/removal cannot stack
 * our penalty or erase a magazine/suppressor's existing contribution. */
static int delta_float(const uint64_t* keys,unsigned count,unsigned offset,float base,float* out){
 if(!out||count>10||(count&&!keys)||!isfinite(base)||!delta)return 0;
 uint64_t t[10];if(!table(t))return 0;unsigned char value[4];memcpy(value,&base,4);
 for(unsigned a=0;a<count;a++){
  /* GP's visible cost is accounted for once by launcher_ergo, after
   * replaying the other attachments. It must not overwrite their modifier
   * or be deducted twice when native UI and assembly read the same delta. */
  int gp=0;for(unsigned d=0;d<N(attachment_defs);d++)if(attachment_defs[d].slot==1&&keys[a]==attachment_defs[d].key){gp=1;break;}if(gp)continue;
  uint32_t group[2];uintptr_t p=(uintptr_t)delta(keys[a]);
  if(!p||api->read(p,group,8)||group[0]>64||(uint64_t)group[1]+group[0]>t[5])return 0;
  for(unsigned i=0;i<group[0];i++){
   uint32_t c[3];if(api->read(t[4]+12ull*(group[1]+i),c,12)||c[2]>128||(uint64_t)c[1]+c[2]>t[7])return 0;
   if(c[0]!=236)continue;
   for(unsigned j=0;j<c[2];j++){
    uint32_t m[3];if(api->read(t[6]+12ull*(c[1]+j),m,12)||(uint64_t)m[2]+m[1]>t[9])return 0;
    uint64_t end=(uint64_t)m[0]+m[1];unsigned begin=m[0]>offset?m[0]:offset;unsigned stop=end<offset+4?(unsigned)end:offset+4;
    if(begin<stop&&api->read(t[8]+m[2]+begin-m[0],value+begin-offset,stop-begin))return 0;
   }
  }
 }
 float result;memcpy(&result,value,4);if(!isfinite(result))return 0;*out=result;return 1;
}
int pack_delta_ergo(const uint64_t* keys,unsigned count,float base,float* out){return delta_float(keys,count,960,base,out);}
int pack_delta_horizontal(const uint64_t* keys,unsigned count,float base,float* out){return delta_float(keys,count,offsetof(HfWeaponData,recoil_climb_horizontal),base,out);}

/* Clone an existing native slot-1 modifier layout through the SDK, rather
 * than growing shared delta storage. Stable custom IDs/keys remain unchanged.
 * Native angled-grip modifiers are neutralized: only flat ergonomics -12
 * survives. Its extra hand-animation override is redirected to the existing
 * underbarrel-kind field (2), so no grip pose is inherited. */
static int gp_cost(const uint64_t t[10],unsigned a){
 if(a>=N(attachment_defs)||attachment_defs[a].slot!=1||!delta)return 0;
 const AttachmentDef* d=&attachment_defs[a];
 static const uint32_t offsets[]={956,960,964,968,972,976,980,984,988};
 static const uint32_t sizes[]={4,4,4,4,4,4,4,4,32};
 static const uint32_t native_words[]={0,0x40a00000,12,0x3f99999a,4,0x3f99999a,1,0x3f400000,18,0,18,0,18,0,18,0};
 uint32_t wanted[16]={0,0xc1400000,18,0,18,0,18,0,18,0,18,0,18,0,18,0};
 uintptr_t dst[9];unsigned char before[64],check[32];unsigned at=0;
 for(unsigned i=0;i<9;i++){
  dst[i]=member(t,d->key,236,offsets[i],sizes[i]);uintptr_t src=member(t,d->base_key,236,offsets[i],sizes[i]);
  if(!dst[i]||!src||dst[i]==src||api->read(src,check,sizes[i])||memcmp(check,(const unsigned char*)native_words+at,sizes[i])||api->read(dst[i],before+at,sizes[i]))return 0;
  at+=sizes[i];
 }
 uintptr_t group=(uintptr_t)delta(d->key);uint32_t g[2],meta_before[3]={0},meta_check[3];uintptr_t meta=0,hand=0;uint32_t hand_before=0;
 if(!group||api->read(group,g,8)||g[0]>64||(uint64_t)g[0]+g[1]>t[5])return 0;
 for(unsigned i=0;i<g[0];i++){
  uint32_t c[3];if(api->read(t[4]+12ull*(g[1]+i),c,12)||c[2]>128||(uint64_t)c[1]+c[2]>t[7])return 0;if(c[0]!=271)continue;
  for(unsigned j=0;j<c[2];j++){
   uint32_t m[3];uintptr_t p=t[6]+12ull*(c[1]+j);if(api->read(p,m,12)||(uint64_t)m[2]+m[1]>t[9])return 0;
   if(m[1]==4&&(m[0]==4856||(m[0]==4852&&meta))){if(meta)return 0;meta=p;memcpy(meta_before,m,12);hand=t[8]+m[2];}
   else if(m[0]==4852&&m[1]==4){uint32_t v;if(api->read(t[8]+m[2],&v,4)||v!=2)return 0;}
  }
 }
 /* Find the redirected duplicate on repeated readiness calls. */
 if(!meta){
  unsigned seen=0;
  for(unsigned i=0;i<g[0];i++){uint32_t c[3];if(api->read(t[4]+12ull*(g[1]+i),c,12))return 0;if(c[0]!=271)continue;
   for(unsigned j=0;j<c[2];j++){uint32_t m[3];uintptr_t p=t[6]+12ull*(c[1]+j);if(api->read(p,m,12))return 0;if(m[0]==4852&&m[1]==4&&++seen==2){meta=p;memcpy(meta_before,m,12);hand=t[8]+m[2];}}}
 }
 uintptr_t native_hand=member(t,d->base_key,271,4856,4);uint32_t donor_hand=0;
 if(!meta||!hand||!native_hand||hand==native_hand||group==(uintptr_t)delta(d->base_key)||api->read(native_hand,&donor_hand,4)||donor_hand!=0xf37e786du||api->read(hand,&hand_before,4))return 0;
 if(memcmp(before,native_words,64)&&memcmp(before,wanted,64))return 0;
 if(meta_before[0]==4856&&hand_before!=0xf37e786du)return 0;
 if(meta_before[0]==4852&&hand_before!=2)return 0;
 if(!memcmp(before,wanted,64)&&meta_before[0]==4852)return 1;
 int ok=1;at=0;
 for(unsigned i=0;i<9;i++){if(api->write(dst[i],(const unsigned char*)wanted+at,sizes[i])||api->read(dst[i],check,sizes[i])||memcmp(check,(const unsigned char*)wanted+at,sizes[i])){ok=0;break;}at+=sizes[i];}
 uint32_t two=2,off=4852;
 if(ok&&(api->write(hand,&two,4)||api->write(meta,&off,4)||api->read(meta,meta_check,12)||meta_check[0]!=4852||meta_check[1]!=4||meta_check[2]!=meta_before[2]||api->read(hand,check,4)||memcmp(check,&two,4)))ok=0;
 if(!ok){at=0;for(unsigned i=0;i<9;i++){api->write(dst[i],before+at,sizes[i]);at+=sizes[i];}api->write(hand,&hand_before,4);api->write(meta,meta_before,4);}
 return ok;
}

/* Only SDK-owned Fast Mag duration fields; never read a host/native template
 * as a replacement for a missing private modifier. F8 edits stay effective. */
int pack_delta_fast_reload(const uint64_t* keys,unsigned count,float* out){
 if(!out||count>10||(count&&!keys)||!delta)return 0;
 for(unsigned j=0;j<count;j++){
 for(unsigned d=28;d<30;d++)if(active[d]&&keys[j]==attachment_defs[d].key){
  uint64_t t[10];if(!table(t))return 0;uintptr_t p=member(t,keys[j],113,56,4);float v;
  if(!p||api->read(p,&v,4)||!isfinite(v)||v<=0)return 0;*out=v;return 1;
 }
 }
 return 0;
}
