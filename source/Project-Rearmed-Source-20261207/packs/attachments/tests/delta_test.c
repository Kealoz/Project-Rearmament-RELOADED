#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../src/deltas.c"
_Static_assert(N(presets)==N(attachment_fields),"each editor field needs a reset preset");
#define MAX 512
static uint64_t tab[10];static uint32_t comps[MAX][3],members[MAX][3],groups[2*N(attachment_defs)][2];
static unsigned char data[8192],items[N(attachment_defs)][88],snapshot[8192];static unsigned used,cursor,writes,native_mask[8192],partial,registrations,hook_count;
static uintptr_t game=0x10000000,world=0x20000000;
static unsigned native_member[MAX];
static unsigned fail_after;
static int rd(uintptr_t at,void* out,size_t n){if(at==game+0x346bf98u){memcpy(out,&world,8);return 0;}if(at==world+0xf12e98u){uintptr_t p=(uintptr_t)tab;memcpy(out,&p,8);return 0;}if(!at)return 1;memcpy(out,(void*)at,n);return 0;}
static int wr(uintptr_t at,const void* in,size_t n){
 if(fail_after&&!--fail_after)return 1;
 if(at>=(uintptr_t)members&&at+n<=(uintptr_t)members+sizeof members){size_t off=at-(uintptr_t)members;assert(n==4&&off%12==0&&!native_member[off/12]);memcpy((void*)at,in,n);writes++;return 0;}
 assert(at>=(uintptr_t)data&&at+n<=(uintptr_t)data+sizeof data);size_t i=at-(uintptr_t)data;for(size_t j=0;j<n;j++)assert(!native_mask[i+j]);memcpy((void*)at,in,n);writes++;return 0;}
static uintptr_t module(const char* name,size_t* n){assert(!strcmp(name,"game.dll"));*n=0x4000000;return game;}
static uint8_t* lookup(uint32_t id){for(unsigned i=0;i<N(attachment_defs);i++)if(id==attachment_defs[i].id)return items[i];return NULL;}
static uint8_t* delta_lookup(uint64_t key){for(unsigned i=0;i<N(attachment_defs);i++){if(key==attachment_defs[i].key)return(uint8_t*)groups[2*i];if(key==attachment_defs[i].base_key)return(uint8_t*)groups[2*i+1];}return NULL;}
static uintptr_t functions(HfMod* m,const char* name){(void)m;return!strcmp(name,"EntityDelta")?(uintptr_t)delta_lookup:!strcmp(name,"AttachmentItemById")?(uintptr_t)lookup:0;}
static uint64_t weapon(uint32_t id){return partial==2?0:partial==1&&id!=0xffa15058u?0:((uint64_t)id<<32);}
static void quiet(HfMod* m,const char* text,...){(void)m;(void)text;}
static int old_get(HfMod* m,HfRef r,const HfField* f,HfLiveValue* o){(void)m;(void)r;(void)f;(void)o;return 17;}
static int old_set(HfMod* m,HfRef r,const HfField* f,const HfValue* v,uint32_t flags){(void)m;(void)r;(void)f;(void)v;(void)flags;return 19;}
static int hook(HfMod* m,uintptr_t target,void* d,void** next,int32_t p){(void)m;(void)d;assert(p==120);assert(target==(uintptr_t)old_get||target==(uintptr_t)old_set);*next=(void*)target;hook_count++;return 0;}
/* Match SDK AttTaken and add_path rules: unit!=0 becomes add_path, so
 * shared models must use unit0 and bind their private deltas after cloning. */
/* Independent SDK add_path contract from attachments.c ApiAddAttachment:
 * unit!=0 uses unit; unit0 hashes "hellforge/attachment/" + name. */
static uint64_t sdk_hash(const char* text){
 const unsigned char* p=(const unsigned char*)text;size_t n=strlen(text),left=n;
 const uint64_t m=0xc6a4a7935bd1e995ull;uint64_t h=(uint64_t)n*m;
 while(left>=8){uint64_t k=0;memcpy(&k,p,8);k*=m;k^=k>>47;k*=m;h=(h^k)*m;p+=8;left-=8;}
 if(left){uint64_t tail=0;for(size_t i=0;i<left;i++)tail|=(uint64_t)p[i]<<(8*i);h=(h^tail)*m;}
 h^=h>>47;h*=m;return h^(h>>47);
}
static uint64_t registered_paths[128];static uint32_t registered_ids[128];
static uint32_t add(HfMod* m,const HfAttachment* a){
 (void)m;assert(a->size==sizeof *a&&a->weapon_count&&a->weapon_count<=16&&a->name_text);
 for(unsigned i=0;i<a->weapon_count;i++)assert(weapon(a->weapons[i]));
 for(unsigned i=0;i<N(attachment_defs);i++)if(!strcmp(a->name,attachment_defs[i].name)){
  const AttachmentDef* d=&attachment_defs[i];assert(a->unit==d->unit);
  char sdk_name[256];assert(snprintf(sdk_name,sizeof sdk_name,"hellforge/attachment/%s",a->name)>0);
  uint64_t actual_path=a->unit?a->unit:sdk_hash(sdk_name);
  assert(actual_path==d->key); /* readiness must query the SDK's actual key */
  for(unsigned j=0;j<registrations;j++)assert(registered_paths[j]!=actual_path&&registered_ids[j]!=d->id);
  registered_paths[registrations]=actual_path;registered_ids[registrations++]=d->id;return d->id;
 }assert(0);return 0;
}
static void member_add(unsigned component,unsigned off,unsigned size,int native,uint64_t value){
 native_member[cursor]=native;
 comps[cursor][0]=component;comps[cursor][1]=cursor;comps[cursor][2]=1;members[cursor][0]=off;members[cursor][1]=size;members[cursor][2]=used;if(size==32){for(unsigned j=0;j<8;j++){uint32_t v=(j%2)?0:18;memcpy(data+used+j*4,&v,4);}}else {memset(data+used,0,size);memcpy(data+used,&value,size<8?size:8);}if(native)for(unsigned i=0;i<size;i++)native_mask[used+i]=1;used+=size;cursor++;
}
int main(int argc,char** argv){(void)argv;partial=argc>1?argc-1:0;HfApi hf={0};hf.read=rd;hf.write=wr;hf.module_base=module;hf.function=functions;hf.weapon_entity=weapon;hf.log=quiet;hf.get_live=old_get;hf.set_live=old_set;hf.add_attachment=add;hf.hook_ex=hook;
 assert(sdk_hash("trio/rearmed/attachments/optic/legacy_2x/rollout/1")!=sdk_hash("hellforge/attachment/trio/rearmed/attachments/optic/legacy_2x/rollout/1"));
 assert(pack_delta_init(&hf,NULL)==0&&hook_count==2);assert(registrations==(partial==2?0:partial==1?13:28));
 for(unsigned a=0;a<N(attachment_defs);a++){
  memcpy(items[a]+32,&attachment_defs[a].key,8);
  for(unsigned native=0;native<2;native++){
   unsigned first=cursor;
   if(attachment_defs[a].slot==1){
    const unsigned offsets[]={956,960,964,968,972,976,980,984,988};const uint32_t bits[]={0,0x40a00000,12,0x3f99999a,4,0x3f99999a,1,0x3f400000,18};
    for(unsigned j=0;j<9;j++)member_add(236,offsets[j],j==8?32:4,native,bits[j]);
    member_add(271,4852,4,native,2);member_add(271,4856,4,native,0xf37e786du);
   }
   if(attachment_defs[a].slot==3){
    uint32_t pose=0;
    switch(attachment_defs[a].model){case 0x1ccc1838cf7137c4ull:pose=0x8b6a1c60u;break;case 0xce5a33e0063824f1ull:pose=0x33963a49u;break;case 0x177863efec0c9807ull:pose=0xc6e64aa7u;break;}
    if(pose){member_add(271,4852,4,native,2);member_add(271,4856,4,native,pose);}
   }
   for(unsigned f=0;f<N(attachment_fields);f++)if(attachment_fields[f].attachment==a){const AttachmentField* d=&attachment_fields[f];uint64_t bits=45;if(d->type==HF_TYPE_F32){float v=1.25f;memcpy(&bits,&v,4);}member_add(d->component,d->member,4,native,bits);}
   member_add(271,attachment_defs[a].slot==2?120:attachment_defs[a].slot==5?128:attachment_defs[a].slot==4?160:192,8,native,attachment_defs[a].slot==3?attachment_defs[a].base_key:(!native&&attachment_defs[a].unit)?attachment_defs[a].unit:0x100000000ull+attachment_defs[a].base);
   if(a==30)for(unsigned k=0;k<N(scope_vectors);k++){member_add(236,scope_vectors[k].offset,12,native,0);memcpy(data+used-12,scope_vectors[k].native,12);}
   groups[2*a+native][0]=cursor-first;groups[2*a+native][1]=first;
  }
 }
 tab[4]=(uintptr_t)comps;tab[5]=cursor;tab[6]=(uintptr_t)members;tab[7]=cursor;tab[8]=(uintptr_t)data;tab[9]=used;memcpy(snapshot,data,sizeof data);
 if(!partial){uint64_t wrong=sdk_hash("trio/rearmed/attachments/optic/legacy_2x/rollout/1");memcpy(items[27]+32,&wrong,8);assert(!pack_delta_ready()&&wait_reason==127&&!writes);assert(attachment_defs[27].key==0x5d1484fb5cff3d54ull);memcpy(items[27]+32,&attachment_defs[27].key,8);}
 assert(pack_delta_ready());unsigned checked=0;
 if(!partial){
  uintptr_t dst[N(scope_vectors)];unsigned prior;
  for(unsigned k=0;k<N(scope_vectors);k++){
   dst[k]=member(tab,attachment_defs[30].key,236,scope_vectors[k].offset,12);
   assert(dst[k]&&!memcmp((void*)dst[k],scope_vectors[k].wanted,12));
  }
  prior=writes;assert(scope_profile(tab,30)&&writes==prior);
  /* A failed write at any vector restores the complete private profile. */
  for(unsigned failure=1;failure<=N(scope_vectors);failure++){
   for(unsigned k=0;k<N(scope_vectors);k++)memcpy((void*)dst[k],scope_vectors[k].native,12);
   fail_after=failure;assert(!scope_profile(tab,30)&&!fail_after);
   for(unsigned k=0;k<N(scope_vectors);k++)assert(!memcmp((void*)dst[k],scope_vectors[k].native,12));
  }
  float bad=123;memcpy((void*)dst[2],&bad,4);prior=writes;
  assert(!scope_profile(tab,30)&&writes==prior);
  memcpy((void*)dst[2],scope_vectors[2].native,12);assert(scope_profile(tab,30));
 }
 for(unsigned a=0;a<N(attachment_defs);a++)if(active[a]&&attachment_defs[a].slot==1){
  uintptr_t own=member(tab,attachment_defs[a].key,236,960,4),base=member(tab,attachment_defs[a].base_key,236,960,4);float cost=0;float native_cost=0;assert(own&&base&&own!=base);memcpy(&cost,(void*)own,4);memcpy(&native_cost,(void*)base,4);assert(cost==-12.0f&&native_cost==5.0f);uint32_t kind=99;memcpy(&kind,(void*)member(tab,attachment_defs[a].key,236,956,4),4);assert(kind==0);assert(!member(tab,attachment_defs[a].key,236,156,4));
  unsigned prior=writes;assert(gp_cost(tab,a)&&writes==prior);float result=0;uint64_t keys[]={attachment_defs[a].key};assert(pack_delta_ergo(keys,1,-10,&result)&&result==-10);
 }
 /* Each stage of GP normalization must roll back its private data and
  * metadata on a failed write; the SDK's native donor stays byte-exact. */
 for(unsigned a=0;a<N(attachment_defs);a++)if(active[a]&&attachment_defs[a].slot==1){
  unsigned f=groups[2*a][1],nf=groups[2*a+1][1];assert(comps[f][0]==236&&members[f+10][1]==4);
  unsigned start=members[f][2],source=members[nf][2],hand=members[f+10][2];
  for(unsigned failure=1;failure<=11;failure++){
   memcpy(data+start,data+source,64);members[f+10][0]=4856;uint32_t original=0xf37e786du;memcpy(data+hand,&original,4);
   fail_after=failure;assert(!gp_cost(tab,a)&&!fail_after);assert(!memcmp(data+start,data+source,64)&&members[f+10][0]==4856);uint32_t restored;memcpy(&restored,data+hand,4);assert(restored==original);
  }
  assert(gp_cost(tab,a));
 }
 for(unsigned i=0;i<N(attachment_fields);i++){
  const AttachmentField* d=&attachment_fields[i];HfField f={.component="RearmedAttachmentStats",.layout=25480438u,.offset=(uint16_t)(4*i),.size=4,.type=d->type};HfLiveValue before={0},after={0};uint32_t id=attachment_defs[d->attachment].id;
  if(!active[d->attachment]){assert(!read_field(NULL,id,&f,&before));continue;}
  assert(read_field(NULL,id,&f,&before));HfValue value={0};value.type=f.type;value.number=f.type==HF_TYPE_F32?2.5:80;
  assert(set_field(NULL,id,&f,&value,0));assert(read_field(NULL,id,&f,&after)&&after.now.number==value.number);
  assert(set_field(NULL,id,&f,NULL,0));assert(read_field(NULL,id,&f,&after)&&after.now.number==before.now.number);
  value.number=NAN;assert(!set_field(NULL,id,&f,&value,0));assert(!set_field(NULL,id+1,&f,&value,0));checked++;
 }
 for(unsigned i=0;i<used;i++)if(native_mask[i])assert(snapshot[i]==data[i]);
 uint32_t out[32];unsigned n=pack_choices(0xffa15058u,0x3feu,out,32);assert(n==(partial==2?0:13));assert(!pack_choices(0xaa035309u,0x3feu,out,32));assert(!pack_choices(0xffa15058u,0,out,32));
 assert(pack_choices(0x34d3d6e1u,1u<<2,out,32)==(partial?0:1));
 if(!partial)assert(out[0]==0xdd90a32eu);
 HfField unknown={.component="OtherMod",.layout=25480438u,.offset=0,.size=4,.type=HF_TYPE_F32};HfLiveValue v={0};assert(read_field(NULL,1,&unknown,&v)==17&&set_field(NULL,1,&unknown,NULL,0)==19);
 /* Match native515540 ordered copies without editing native delta storage. */
 float reduced=0;assert(pack_delta_ergo(NULL,0,-4.0f,&reduced)&&reduced==-4.0f);
 uint64_t ek[]={attachment_defs[0].key,attachment_defs[2].key,attachment_defs[10].key};
 assert(pack_delta_ergo(ek,3,0,&reduced)&&reduced==(active[2]?-20.0f:1.25f));
 uint64_t reverse[]={attachment_defs[2].key,attachment_defs[0].key};
 assert(pack_delta_ergo(reverse,2,0,&reduced)&&reduced==(active[0]?-14.0f:1.25f));
 assert(!pack_delta_ergo(ek,11,0,&reduced)&&!pack_delta_ergo(NULL,1,0,&reduced)&&!pack_delta_ergo(ek,1,NAN,&reduced));
 for(unsigned i=0;i<used;i++)if(native_mask[i])assert(snapshot[i]==data[i]);

 if(!partial){float duration=0;uint64_t fk[]={attachment_defs[28].key};assert(pack_delta_fast_reload(fk,1,&duration)&&duration==2.5f);
  unsigned fi=0;while(fi<N(attachment_fields)&&!(attachment_fields[fi].attachment==28&&attachment_fields[fi].component==113&&attachment_fields[fi].member==56))fi++;assert(fi<N(attachment_fields));HfField ff={.component="RearmedAttachmentStats",.layout=25480438u,.offset=(uint16_t)(4*fi),.size=4,.type=HF_TYPE_F32};HfValue vv={.type=HF_TYPE_F32,.number=1.75};assert(set_field(NULL,attachment_defs[28].id,&ff,&vv,0));assert(pack_delta_fast_reload(fk,1,&duration)&&duration==1.75f);assert(set_field(NULL,attachment_defs[28].id,&ff,NULL,0));assert(pack_delta_fast_reload(fk,1,&duration)&&duration==2.5f);fk[0]=attachment_defs[0].key;assert(!pack_delta_fast_reload(fk,1,&duration));assert(!pack_delta_fast_reload(NULL,1,&duration));}
 printf("PASS: %u SDK definitions, %u private fields edit/reset; native deltas unchanged; model bindings, partial/no-host setup, malformed/NaN requests and vanilla exclusion\n",registrations,checked);return 0;
}
