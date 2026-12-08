#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include <stdlib.h>
#include <string.h>
/* SoA's caller-owned ListDetour pattern, scoped to the three Royal rifles. Native14938DB
 * publishes List's count, but1493770 builds cards from mastery rewards.
 * Returning48 definitions for32 cards lets1A042DA walk an unbuilt card.
 * Intersect descriptors with the CURRENT mastery query (including optional
 * packs), without replacing owning arrays or changing the available choices. */
typedef uint8_t (*RoyalListFn)(uintptr_t,uintptr_t*,uint32_t*,uint32_t,uint32_t,uint32_t,uint8_t);
static const HfApi* list_api;
static HfMod* list_owner;
static RoyalListFn list_next;
static HfFn_MasteryPackageOf list_mastery;
static HfFn_AttachmentItemById list_item;
static unsigned list_reports;
static uint32_t child_id(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;k^=k>>24;return k*0x5bd1e995u^weapon*0x5bd1e995u;}
static int resolute_rows(uint32_t weapon,uintptr_t rows_ref,uintptr_t count_ref){
 uintptr_t rows=0,root=(uintptr_t)list_mastery(weapon),levels=0;uint64_t count=0;
 uint32_t n=0,accepted[128],na=0;
 if(!root||list_api->read(root+96,&levels,8)||list_api->read(root+104,&count,8)||!levels||!count||count>64||
    list_api->read(rows_ref,&rows,8)||list_api->read(count_ref,&n,4)||!rows||!n||n>512)return 0;
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  uintptr_t p=0;uint64_t size=0;unsigned off=kind?0x838:0x828,stride=kind?48:12,id_off=kind?0:4;
  if(list_api->read(levels+l*0x848+off,&p,8)||list_api->read(levels+l*0x848+off+8,&size,8)||size>128||(size&&!p))return 0;
  for(uint64_t i=0;i<size;i++){
   uint32_t id=0;if(list_api->read(p+i*stride+id_off,&id,4))return 0;
   unsigned j=0;for(;j<na&&accepted[j]!=id;j++){}
   if(j==na){if(na==128)return 0;accepted[na++]=id;}
  }
 }
 if(!na)return 0;
 unsigned char* saved=(unsigned char*)malloc((size_t)n*88*2);if(!saved)return 0;
 unsigned char* wanted=saved+(size_t)n*88;uint32_t kept=0;
 if(list_api->read(rows,saved,(size_t)n*88)){free(saved);return 0;}
 for(uint32_t i=0;i<n;i++){
  uint32_t id=0;memcpy(&id,saved+88*i+8,4);uintptr_t global=(uintptr_t)list_item(id);
  if(global&&rows<global+88&&rows+(size_t)n*88>global){free(saved);return 0;}
  uint32_t mixed=child_id(id,weapon);unsigned j=0;for(;j<na&&accepted[j]!=mixed;j++){}
  if(j<na)memcpy(wanted+88*kept++,saved+88*i,88);
 }
 if(!kept||kept==n){free(saved);return kept?2:0;}
 int ok=1;unsigned char check[88];uint32_t got=0;
 for(uint32_t i=0;i<kept;i++)if(list_api->write(rows+88*i,wanted+88*i,88)||list_api->read(rows+88*i,check,88)||memcmp(check,wanted+88*i,88)){ok=0;break;}
 if(ok&&(list_api->write(count_ref,&kept,4)||list_api->read(count_ref,&got,4)||got!=kept))ok=0;
 if(!ok){list_api->write(rows,saved,(size_t)n*88);list_api->write(count_ref,&n,4);}
 free(saved);
 if(ok&&list_reports++<8)list_api->log(list_owner,"Royal rifle %08x: returned attachment list %u -> %u, matched current mastery; source definitions and owning arrays unchanged",weapon,n,kept);
 return ok?1:0;
}
static uint8_t resolute_list(uintptr_t manager,uintptr_t* rows,uint32_t* count,uint32_t weapon,uint32_t subtype,uint32_t mask,uint8_t locked){
 uint8_t result=list_next(manager,rows,count,weapon,subtype,mask,locked);
 if(result&&(weapon==0x654a79d5u||weapon==0x7e98e706u||weapon==0x5acc800cu)&&rows&&count)resolute_rows(weapon,(uintptr_t)rows,(uintptr_t)count);
 return result;
}
int royal_resolute_list_ready(const HfApi* api,HfMod* mod){
 if(list_next)return 1;
 list_api=api;list_owner=mod;
 size_t size=0;uintptr_t game=api->module_base("game.dll",&size);
 static const unsigned char pin[]={0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08};unsigned char code[sizeof pin];
 if(!game||size<0x1370430u||!api->read_code||!api->hook_ex||
    api->read_code(game+0x1370420u,code,sizeof code)||memcmp(code,pin,sizeof pin))return 0;
 list_mastery=(HfFn_MasteryPackageOf)api->function(mod,"MasteryPackageOf");
 list_item=(HfFn_AttachmentItemById)api->function(mod,"AttachmentItemById");
 if(!list_mastery||!list_item)return 0;
 return !api->hook_ex(mod,game+0x1370420u,(void*)resolute_list,(void**)&list_next,0)&&list_next;
}
