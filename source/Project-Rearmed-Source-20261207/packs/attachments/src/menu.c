#include "side_module.h"
#include "nightly_compat.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "pack.h"
#include "mastery_pin.h"
#define LEVEL 0x848u
#define RULES 96u
static const HfApi* api;static HfMod* owner;static HfFn_MasteryPackageOf next_package;
typedef uint8_t (*AttachmentListFn)(uintptr_t,uintptr_t*,uint32_t*,uint32_t,uint32_t,uint32_t,uint8_t);
static AttachmentListFn next_list;
static HfFn_BuildCustomizationList next_builder;
typedef struct ReclaimerBuild {
 uint8_t root[112];
 uintptr_t source_levels;
 uint64_t level_count;
 uint8_t* copy;
 int borrowed;
} ReclaimerBuild;
static _Thread_local ReclaimerBuild* reclaimer_build;

static void build_reclaimer(uint8_t* screen,const uint32_t* weapon){
 if(!weapon||*weapon!=0xcc610058u||!pack_published()){next_builder(screen,weapon);return;}
 ReclaimerBuild state={0};
 ReclaimerBuild* prior=reclaimer_build;
 reclaimer_build=&state;
 next_builder(screen,weapon);
 reclaimer_build=prior;
 free(state.copy);
}

static uint8_t* borrow_reclaimer_root(uint8_t* source){
 ReclaimerBuild* b=reclaimer_build;
 if(!source||b->borrowed||api->read((uintptr_t)source,b->root,sizeof b->root))return NULL;
 memcpy(&b->source_levels,b->root+96,8);
 memcpy(&b->level_count,b->root+104,8);
 /* The builder sees an empty view until its descriptor query is complete. */
 memset(b->root+96,0,16);
 b->borrowed=1;
 return b->root;
}

static unsigned trace_queries;
static const unsigned char list_pin[]={0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08};
static unsigned generation=1;static SRWLOCK lock=SRWLOCK_INIT;
typedef struct View {struct View* retired;uintptr_t source;unsigned generation;unsigned char stamp[112],root[112];} View;
static struct {uint32_t weapon;View* view;} views[RULES];static unsigned view_count;
static uint32_t mixed(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;k^=k>>24;return k*0x5bd1e995u^weapon*0x5bd1e995u;}
static int reconcile_reclaimer(ReclaimerBuild* b,uintptr_t rows,uint32_t count){
 if(!b->source_levels||!b->level_count||b->level_count>64||!rows||!count||count>512)return 0;
 uint32_t allowed[512];
 unsigned char seen[512]={0};
 for(uint32_t i=0;i<count;i++){
  uint32_t id=0;if(api->read(rows+88u*i+8,&id,4))return 0;
  allowed[i]=mixed(id,0xcc610058u);
 }
 const size_t bytes=(size_t)b->level_count*LEVEL;
 /* Retain at most one mastery row per returned descriptor. */
 b->copy=(uint8_t*)malloc(bytes+(size_t)count*48);
 if(!b->copy||api->read(b->source_levels,b->copy,bytes))return 0;
 uint8_t* cursor=b->copy+bytes;
 unsigned total=0,bayonet=0;
 for(uint64_t l=0;l<b->level_count;l++)for(unsigned kind=0;kind<2;kind++){
  uint8_t* slot=b->copy+l*LEVEL+(kind?0x838:0x828);
  unsigned stride=kind?48:12,id_off=kind?0:4;
  uintptr_t src=0;uint64_t length=0,kept=0;
  memcpy(&src,slot,8);memcpy(&length,slot+8,8);
  if(length>128||(length&&!src))return 0;
  uint8_t* first=cursor;
  for(uint64_t j=0;j<length;j++){
   uint8_t row[48];uint32_t id=0;
   if(api->read(src+j*stride,row,stride))return 0;
   memcpy(&id,row+id_off,4);
   unsigned match=0;for(;match<count&&allowed[match]!=id;match++){}
   if(match==count||seen[match])continue;
   seen[match]=1;memcpy(cursor,row,stride);cursor+=stride;kept++;total++;
   if(id==mixed(0x0c895347u,0xcc610058u))bayonet=1;
  }
  uintptr_t dst=kept?(uintptr_t)first:0;
  memcpy(slot,&dst,8);memcpy(slot+8,&kept,8);
 }
 uintptr_t levels=(uintptr_t)b->copy;
 memcpy(b->root+96,&levels,8);memcpy(b->root+104,&b->level_count,8);
 api->log(owner,"Reclaimer Customize: %u matched mastery rows against %u descriptors, bayonet=%s",total,count,bayonet?"included":"absent");
 return 1;
}

static View* prepare(unsigned index,uintptr_t source,uint32_t weapon){
 unsigned char root[112];uintptr_t levels=0;uint64_t count=0;
 if(!source||api->read(source,root,112))return NULL;memcpy(&levels,root+96,8);memcpy(&count,root+104,8);
 if(!levels||!count||count>=64)return NULL;
 View* old=views[index].view;if(old&&old->source==source&&old->generation==generation&&!memcmp(old->stamp,root,112))return old;
 uint32_t items[32],extra[32];unsigned n=pack_choices(weapon,0x3feu,items,32),added=0,total=0,cards=rc_customization_limit(api,owner);
 if(!n)return NULL;
 unsigned char* original=(unsigned char*)malloc((size_t)count*LEVEL);if(!original)return NULL;
 if(api->read(levels,original,(size_t)count*LEVEL)){free(original);return NULL;}
 unsigned char seen[32]={0};
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  unsigned off=kind?0x838:0x828,stride=kind?48:12,id_off=kind?0:4;uintptr_t rows=0;uint64_t size=0;
  memcpy(&rows,original+l*LEVEL+off,8);memcpy(&size,original+l*LEVEL+off+8,8);
  if(size>128||(size&&!rows)||total+size>cards){free(original);return NULL;}total+=(unsigned)size;
  for(uint64_t r=0;r<size;r++){uint32_t id=0;if(api->read(rows+r*stride+id_off,&id,4)){free(original);return NULL;}for(unsigned j=0;j<n;j++)if(id==mixed(items[j],weapon))seen[j]=1;}
 }
 for(unsigned i=0;i<n;i++)if(!seen[i])extra[added++]=mixed(items[i],weapon);
 if(!added||total+added>cards){free(original);return NULL;}
 size_t bytes=sizeof(View)+(size_t)(count+1)*LEVEL+12u*added;View* v=(View*)calloc(1,bytes);if(!v){free(original);return NULL;}
 v->source=source;v->generation=generation;memcpy(v->stamp,root,112);memcpy(v->root,root,112);
 unsigned char* copy=(unsigned char*)(v+1);memcpy(copy,original,(size_t)count*LEVEL);free(original);
 unsigned char* reward=copy+(size_t)(count+1)*LEVEL;
 for(unsigned i=0;i<added;i++){uint32_t row[3]={1,extra[i],1};memcpy(reward+12u*i,row,12);}
 uintptr_t ptr=(uintptr_t)reward,new_levels=(uintptr_t)copy;uint64_t reward_count=added;
 memcpy(copy+count*LEVEL+0x828,&ptr,8);memcpy(copy+count*LEVEL+0x830,&reward_count,8);
 count++;memcpy(v->root+96,&new_levels,8);memcpy(v->root+104,&count,8);v->retired=old;views[index].view=v;
 api->log(owner,"Attachments menu %08x: %u new rewards in borrowed view; owning mastery allocations unchanged",weapon,added);return v;
}
static uint8_t* package(uint32_t weapon){
 uintptr_t source=(uintptr_t)next_package(weapon);if(!pack_published())return(uint8_t*)source;
 if(reclaimer_build&&weapon==0xcc610058u&&!reclaimer_build->borrowed)
  return borrow_reclaimer_root((uint8_t*)source);
 uint32_t items[32];if(!pack_choices(weapon,0x3feu,items,32))return(uint8_t*)source;
 AcquireSRWLockExclusive(&lock);unsigned i=0;for(;i<view_count;i++)if(views[i].weapon==weapon)break;
 if(i==view_count){if(view_count==RULES){ReleaseSRWLockExclusive(&lock);return(uint8_t*)source;}views[i].weapon=weapon;view_count++;}
 View* v=prepare(i,source,weapon);ReleaseSRWLockExclusive(&lock);return v?v->root:(uint8_t*)source;
}
/* Observation only. Read the EXACT list handed back to the game after
 * manufacturer filters. No repairs, allocations or live memory writes. */
static void trace_list(uint32_t weapon,uint32_t subtype,uint32_t mask,uint8_t locked,uintptr_t rows_ref,uintptr_t count_ref){
 if(weapon!=0x34d3d6e1u||trace_queries>=24)return;
 trace_queries++;
 uintptr_t world=0,storage=0;size_t game_size=0;
 uintptr_t game=api->module_base?api->module_base("game.dll",&game_size):0;
 if(game&&game_size>0x346bfa0u&&!api->read(game+0x346bf98u,&world,8)&&world)api->read(world+0xf12e98u,&storage,8);
 HfFn_CanGetResource resident=api->function?(HfFn_CanGetResource)api->function(owner,"CanGetResource"):NULL;
 unsigned gp=resident?resident(0xe0a48d0be9a7453full,0x0cef9da5f925bfc1ull):0;
 unsigned scope=resident?resident(0xe0a48d0be9a7453full,0x95c0c602e45971d8ull):0;
 api->log(owner,"Muster trace %u readiness: published=%d world=%llx delta-storage=%llx GP-model=%u scope-model=%u",trace_queries,pack_published(),(unsigned long long)world,(unsigned long long)storage,gp,scope);
 uintptr_t rows=0;uint32_t n=0;
 if(api->read(rows_ref,&rows,8)||api->read(count_ref,&n,4)||n>512||(n&&!rows)){
  api->log(owner,"Muster trace %u: unreadable list",trace_queries);return;
 }
 uint32_t ids[512];
 for(uint32_t i=0;i<n;i++)if(api->read(rows+88u*i+8,&ids[i],4))return;
 api->log(owner,"Muster trace %u: subtype=%u mask=%08x locked=%u rows=%u pointer=%llx",trace_queries,subtype,mask,locked,n,(unsigned long long)rows);
 for(uint32_t i=0;i<n;i++)api->log(owner,"Muster trace %u descriptor %u: item=%08x child=%08x",trace_queries,i,ids[i],mixed(ids[i],weapon));
 uintptr_t root=(uintptr_t)package(weapon),levels=0;uint64_t count=0;unsigned total=0,missing=0;
 if(!root||api->read(root+96,&levels,8)||api->read(root+104,&count,8)||!levels||count>64)return;
 for(uint64_t l=0;l<count;l++)for(unsigned k=0;k<2;k++){
  uintptr_t rewards=0;uint64_t rn=0;unsigned off=k?0x838:0x828,stride=k?48:12,idoff=k?0:4;
  if(api->read(levels+l*LEVEL+off,&rewards,8)||api->read(levels+l*LEVEL+off+8,&rn,8)||rn>128||(rn&&!rewards))return;
  for(uint64_t j=0;j<rn;j++){
   uint32_t child=0;if(api->read(rewards+j*stride+idoff,&child,4))return;
   uint32_t i=0;for(;i<n;i++)if(mixed(ids[i],weapon)==child)break;
   total++;if(i==n){missing++;api->log(owner,"Muster trace %u MISSING child=%08x level=%u kind=%u",trace_queries,child,(unsigned)l,k);}
  }
 }
 api->log(owner,"Muster trace %u: mastery=%u descriptors=%u unmatched=%u root=%llx",trace_queries,total,n,missing,(unsigned long long)root);
}
/* Native menus use the list count but build cards only from mastery rewards.
 * Extra native definitions can leave unbuilt cards in the renderer. Intersect
 * only caller-owned temporary rows for native hosts, using their CURRENT
 * mastery view. Mod-added hosts retain their manufacturer filters. */
static HfFn_AttachmentItemById catalogue_item;
static unsigned native_reports;
static int native_rows(uint32_t weapon,uintptr_t rows_ref,uintptr_t count_ref){
 uintptr_t rows=0,root=(uintptr_t)package(weapon),levels=0;uint64_t count=0;
 uint32_t n=0,accepted[128],na=0;
 if(!root||api->read(root+96,&levels,8)||api->read(root+104,&count,8)||!levels||!count||count>64||
    api->read(rows_ref,&rows,8)||api->read(count_ref,&n,4)||!rows||!n||n>512)return 0;
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  uintptr_t p=0;uint64_t size=0;unsigned off=kind?0x838:0x828,stride=kind?48:12,id_off=kind?0:4;
  if(api->read(levels+l*0x848+off,&p,8)||api->read(levels+l*0x848+off+8,&size,8)||size>128||(size&&!p))return 0;
  for(uint64_t i=0;i<size;i++){
   uint32_t id=0;if(api->read(p+i*stride+id_off,&id,4))return 0;
   unsigned j=0;for(;j<na&&accepted[j]!=id;j++){}
   if(j==na){if(na==128)return 0;accepted[na++]=id;}
  }
 }
 if(!na)return 0;
 unsigned char* saved=(unsigned char*)malloc((size_t)n*88*2);if(!saved)return 0;
 unsigned char* wanted=saved+(size_t)n*88;uint32_t kept=0;
 if(api->read(rows,saved,(size_t)n*88)){free(saved);return 0;}
 for(uint32_t i=0;i<n;i++){
  uint32_t id=0;memcpy(&id,saved+88*i+8,4);uintptr_t global=(uintptr_t)catalogue_item(id);
  if(global&&rows<global+88&&rows+(size_t)n*88>global){free(saved);return 0;}
  uint32_t child=mixed(id,weapon);unsigned j=0;for(;j<na&&accepted[j]!=child;j++){}
  if(j<na)memcpy(wanted+88*kept++,saved+88*i,88);
 }
 if(!kept||kept==n){free(saved);return kept?2:0;}
 int ok=1;unsigned char check[88];uint32_t got=0;
 for(uint32_t i=0;i<kept;i++)if(api->write(rows+88*i,wanted+88*i,88)||api->read(rows+88*i,check,88)||memcmp(check,wanted+88*i,88)){ok=0;break;}
 if(ok&&(api->write(count_ref,&kept,4)||api->read(count_ref,&got,4)||got!=kept))ok=0;
 if(!ok){api->write(rows,saved,(size_t)n*88);api->write(count_ref,&n,4);}
 free(saved);
 if(ok&&native_reports++<8)api->log(owner,"Vanilla menu %08x: attachment cards %u -> %u, matched current mastery; source definitions and owning arrays unchanged",weapon,n,kept);
 return ok?1:0;
}
static uint8_t attachment_list(uintptr_t manager,uintptr_t* rows,uint32_t* count,uint32_t weapon,uint32_t subtype,uint32_t mask,uint8_t locked){
 mask=pack_side_list_mask(weapon,mask);
 uint8_t result=next_list(manager,rows,count,weapon,subtype,mask,locked);
 if(result&&rows&&count&&api->weapon_entity&&!api->weapon_entity(weapon)&&catalogue_item)native_rows(weapon,(uintptr_t)rows,(uintptr_t)count);
 if(reclaimer_build&&reclaimer_build->borrowed&&!reclaimer_build->copy&&weapon==0xcc610058u&&(mask&~0x240u)==0x3e){
  uintptr_t descriptors=0;uint32_t length=0;
  if(!result||!rows||!count||api->read((uintptr_t)rows,&descriptors,8)||
     api->read((uintptr_t)count,&length,4)||!reconcile_reclaimer(reclaimer_build,descriptors,length))
   api->log(owner,"Reclaimer Customize: failed to reconcile mastery; empty view retained");
 }
 if(rows&&count)trace_list(weapon,subtype,mask,locked,(uintptr_t)rows,(uintptr_t)count);
 return result;
}
void pack_menu_reset(void){AcquireSRWLockExclusive(&lock);generation++;ReleaseSRWLockExclusive(&lock);}
int pack_menu_init(const HfApi* hf,HfMod* mod){
 if(next_package)return 1;size_t size=0;uintptr_t game=hf->module_base("game.dll",&size),target=hf->function(mod,"MasteryPackageOf");unsigned char code[sizeof mastery_pin];
 if(!game||size<0x11f4f00u+sizeof code||target!=game+0x11f4f00u||hf->read_code(target,code,sizeof code)||memcmp(code,mastery_pin,sizeof code))return 0;
 unsigned char list_code[sizeof list_pin];
 if(size<0x1370420u+sizeof list_code||hf->read_code(game+0x1370420u,list_code,sizeof list_code)||memcmp(list_code,list_pin,sizeof list_code))return 0;
 catalogue_item=(HfFn_AttachmentItemById)hf->function(mod,"AttachmentItemById");if(!catalogue_item)return 0;
 api=hf;owner=mod;
 if(!next_builder){
  static const unsigned char pin[]={0x40,0x53,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0x20,0x01,0x00,0x00};
  uint8_t entry[sizeof pin];
  if(hf->read_code(game+0x1493770u,entry,sizeof entry)||memcmp(entry,pin,sizeof pin)||
     hf->hook_ex(mod,game+0x1493770u,(void*)build_reclaimer,(void**)&next_builder,1000)||!next_builder)return 0;
 }
 if(!next_list&&(hf->hook_ex(mod,game+0x1370420u,(void*)attachment_list,(void**)&next_list,1000)||!next_list))return 0;
 return !hf->hook_ex(mod,target,(void*)package,(void**)&next_package,1000)&&next_package;
}
