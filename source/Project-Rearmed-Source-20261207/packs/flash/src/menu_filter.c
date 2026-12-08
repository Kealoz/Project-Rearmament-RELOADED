#include "side_defaults.h"
#include "nightly_compat.h"
/* Adapted from Scope of Authority sl_mags.c's Prepared/MasteryDetour pattern
 * (Beezle, used with permission). A borrowed query view only: the game's
 * manager, allocations and owning pointers are never changed. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "menu_filter.h"
#include "attachment_editor.h"
#include "crusher_attachments.h"
#include "flash_extras.h"
#include "executioner_menu_defs.h"
#include "hellforge_functions.h"
#include "mastery_pin.h"
#include "optional_attachments.h"
#define MENU_RULES 64u
#define MENU_ITEMS 2048u
#define LEVEL_BYTES 0x848u
#define MAX_LEVELS 64u
#define MAX_ROWS 128u
#define MASTERY_RVA 0x11f4f00u

typedef struct MenuView {
 struct MenuView* retired;
 uintptr_t source,source_levels;
 unsigned generation,choices,added,dropped;
 unsigned char root[112],stamp[112];
} MenuView;
typedef struct MenuRule {
 uint32_t weapon,donor,mask,accepted[MENU_ITEMS],original[MENU_ITEMS];
 unsigned count,base_count;
 MenuView* view;
} MenuRule;
static const HfApi* menu_api;
static HfMod* menu_mod;
static HfFn_MasteryPackageOf next_package;
static HfFn_AttachmentItemById lookup_item;
typedef uint8_t (*AttachmentListFn)(uintptr_t,uintptr_t*,uint32_t*,uint32_t,uint32_t,uint32_t,uint8_t);
static AttachmentListFn next_list;
static const unsigned char list_pin[]={0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08};
#define LIST_RVA 0x1370420u
static MenuRule rules[MENU_RULES];
static unsigned rule_count,generation=1;
static volatile LONG hosts_ready;
static SRWLOCK menu_lock=SRWLOCK_INIT;
static int hook_ready,hook_wait_logged;
static uint32_t mixed(uint32_t item,uint32_t weapon){uint32_t k=item*0x5bd1e995u;k^=k>>24;return k*0x5bd1e995u^weapon*0x5bd1e995u;}

/* Refresh on UI queries, so an optional provider becoming ready after the
 * manufacturer's bounded startup is seen without another polling callback. */
static void extend_rule(MenuRule* rule){
 uint32_t optional[32],accepted[MENU_ITEMS];unsigned count=rule->base_count;
 if(count>MENU_ITEMS)return;memcpy(accepted,rule->accepted,count*4);
 unsigned n=rearmed_optional_choices(rule->weapon,rule->mask,optional,32);
 unsigned card_limit=rc_customization_limit(menu_api,menu_mod);
 for(unsigned i=0;i<n&&count<card_limit;i++){
  uintptr_t row=(uintptr_t)lookup_item(optional[i]),slots=0;uint64_t size=0;uint32_t slot=0;
  if(!row||menu_api->read(row+48,&slots,8)||menu_api->read(row+56,&size,8)||!slots||!size||size>16||menu_api->read(slots,&slot,4)||slot>9||!(rule->mask&(1u<<slot)))continue;
  uint32_t id=mixed(optional[i],rule->weapon);unsigned j=0;for(;j<count;j++)if(accepted[j]==id)break;
  if(j==count)accepted[count++]=id;
 }
 if(count!=rule->count||memcmp(rule->accepted,accepted,count*4)){
  rule->count=count;memcpy(rule->accepted,accepted,count*4);if(rule->view)rule->view->generation=0;
 }
}
/* The only ownership change is within our own malloc block. Inner upgrade
 * metadata stays borrowed; neither the engine nor we free those inner arrays. */
static MenuView* prepare_view(MenuRule* rule,uintptr_t source){
 unsigned char root[112];uintptr_t levels=0;uint64_t count=0;
 if(!source||menu_api->read(source,root,sizeof root))return NULL;
 memcpy(&levels,root+96,8);memcpy(&count,root+104,8);
 if(!levels||!count||count>MAX_LEVELS)return NULL;
 if(rule->view&&rule->view->source==source&&rule->view->generation==generation&&
    !memcmp(rule->view->stamp,root,sizeof root))return rule->view;
 size_t level_bytes=(size_t)count*LEVEL_BYTES;
 unsigned char* original=(unsigned char*)malloc(level_bytes);
 if(!original||menu_api->read(levels,original,level_bytes)){free(original);return NULL;}
 size_t reward_rows=rule->count,upgrade_rows=0;
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  uintptr_t rows=0;uint64_t n=0;size_t off=kind?0x838:0x828;
  memcpy(&rows,original+l*LEVEL_BYTES+off,8);memcpy(&n,original+l*LEVEL_BYTES+off+8,8);
  if(n>MAX_ROWS||(n&&!rows)){free(original);return NULL;}
  if(kind)upgrade_rows+=(size_t)n;else reward_rows+=(size_t)n;
 }
 size_t bytes=sizeof(MenuView)+level_bytes+reward_rows*12+upgrade_rows*48;
 if(bytes>4*1024*1024){free(original);return NULL;}
 MenuView* view=(MenuView*)calloc(1,bytes);
 if(!view){free(original);return NULL;}
 view->source=source;view->source_levels=levels;view->generation=generation;view->choices=rule->count;
 memcpy(view->root,root,112);memcpy(view->stamp,root,112);
 unsigned char* copy=(unsigned char*)(view+1);memcpy(copy,original,level_bytes);
 unsigned char* cursor=copy+level_bytes;unsigned char seen[MENU_ITEMS]={0};
 unsigned char* first_rewards=NULL;uint64_t first_count=0;
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  size_t off=kind?0x838:0x828,stride=kind?48:12,id_off=kind?0:4;
  uintptr_t from=0;uint64_t n=0,kept=0;memcpy(&from,original+l*LEVEL_BYTES+off,8);memcpy(&n,original+l*LEVEL_BYTES+off+8,8);
  size_t capacity=(size_t)n+(!kind&&!l?rule->count:0);unsigned char* out=cursor;cursor+=capacity*stride;
  if(n&&menu_api->read(from,out,(size_t)n*stride)){free(original);free(view);return NULL;}
  /* The native builder increments its output count even when a reward or
   * unlock has no descriptor in the filtered list (1493c94/1493f6b).
   * Such entries reach the sorter with a null pointer. Only accepted,
   * unique children may enter this private query view. Owning data stays
   * untouched; the original native package still serves every donor query. */
  for(uint64_t i=0;i<n;i++){
   uint32_t id=0;memcpy(&id,out+i*stride+id_off,4);unsigned match=rule->count;
   for(unsigned j=0;j<rule->count;j++)if(id==rule->accepted[j]){match=j;break;}
   if(match==rule->count||seen[match]){view->dropped++;continue;}
   seen[match]=1;if(kept!=i)memmove(out+kept*stride,out+i*stride,stride);kept++;
  }
  uintptr_t to=kept?(uintptr_t)out:0;memcpy(copy+l*LEVEL_BYTES+off,&to,8);memcpy(copy+l*LEVEL_BYTES+off+8,&kept,8);
  if(!kind&&!l){first_rewards=out;first_count=kept;}
 }
 /* SDK items already have private catalogue/inventory children. Their new
  * reward entries, including factory defaults, make the menu match them. */
 for(unsigned i=0;i<rule->count;i++)if(!seen[i]){
  uint32_t reward[3]={1,rule->accepted[i],1};memcpy(first_rewards+12*first_count,reward,12);first_count++;view->added++;
 }
 uintptr_t rewards=first_count?(uintptr_t)first_rewards:0;
 memcpy(copy+0x828,&rewards,8);memcpy(copy+0x830,&first_count,8);
 uintptr_t own_levels=(uintptr_t)copy;memcpy(view->root+96,&own_levels,8);
 free(original);
 /* Keep previous query views alive for any caller still using one. None is
  * stored in the engine manager or freed by the engine at shutdown. */
 view->retired=rule->view;rule->view=view;
 if(menu_api->log)menu_api->log(menu_mod,"Flash menu view %08x: %u valid choices, %u extra rewards, %u unmatched/duplicate entries removed from query view; owning allocations unchanged",rule->weapon,view->choices,view->added,view->dropped);
 return view;
}
static uint8_t* menu_package(uint32_t weapon){
 uintptr_t source=(uintptr_t)next_package(weapon);
 AcquireSRWLockExclusive(&menu_lock);
 MenuView* view=NULL;
 for(unsigned i=0;i<rule_count;i++)if(rules[i].weapon==weapon){extend_rule(&rules[i]);view=prepare_view(&rules[i],source);break;}
 ReleaseSRWLockExclusive(&menu_lock);
 return flash_menu_host_bit(weapon)&&!(InterlockedCompareExchange(&hosts_ready,0,0)&flash_menu_host_bit(weapon))?NULL:view?view->root:(uint8_t*)source;
}
/* Scope of Authority r40_sightliner.c's ListDetour pattern: compact only
 * the returned temporary list, never a global definition block or owner pointer. */
static int filter_list_rows(const MenuRule* rule,uintptr_t rows_ref,uintptr_t count_ref){
 uintptr_t rows=0;uint32_t n=0;
 if(menu_api->read(rows_ref,&rows,8)||menu_api->read(count_ref,&n,4)||!rows||!n||n>512)return 0;
 unsigned char* bytes=(unsigned char*)malloc((size_t)n*88*2);if(!bytes)return 0;
 unsigned char* desired=bytes+(size_t)n*88;
 if(menu_api->read(rows,bytes,(size_t)n*88)){free(bytes);return 0;}
 uint32_t kept=0;
 for(uint32_t i=0;i<n;i++){
  uint32_t id=0;memcpy(&id,bytes+88*i+8,4);uintptr_t global=(uintptr_t)lookup_item(id);
  if(global&&rows<global+88&&rows+(size_t)n*88>global){free(bytes);return 0;}
  uint32_t child=mixed(id,rule->weapon);int valid=0;
  for(unsigned j=0;j<rule->count;j++)if(child==rule->accepted[j]){valid=1;break;}
  if(valid)memcpy(desired+88*kept++,bytes+88*i,88);
 }
 if(!kept||kept==n){free(bytes);return kept?2:0;}
 unsigned char check[88];int ok=1;
 for(uint32_t i=0;i<kept;i++)if(menu_api->write(rows+88*i,desired+88*i,88)||menu_api->read(rows+88*i,check,88)||memcmp(check,desired+88*i,88)){ok=0;break;}
 uint32_t verify=0;if(ok&&(menu_api->write(count_ref,&kept,4)||menu_api->read(count_ref,&verify,4)||verify!=kept))ok=0;
 if(!ok){menu_api->write(rows,bytes,(size_t)n*88);menu_api->write(count_ref,&n,4);}
 free(bytes);return ok?1:0;
}
static uint8_t menu_list(uintptr_t manager,uintptr_t* rows,uint32_t* count,uint32_t weapon,uint32_t subtype,uint32_t mask,uint8_t locked){
 uint8_t result=next_list(manager,rows,count,weapon,subtype,mask,locked);
 if(!result||!rows||!count)return result;
 AcquireSRWLockExclusive(&menu_lock);
 for(unsigned i=0;i<rule_count;i++)if(rules[i].weapon==weapon){extend_rule(&rules[i]);filter_list_rows(&rules[i],(uintptr_t)rows,(uintptr_t)count);break;}
 ReleaseSRWLockExclusive(&menu_lock);return result;
}
static int install_view_hook(const HfApi* api,HfMod* mod){
 if(hook_ready)return 1;
 if(!api->function||!api->module_base||!api->hook_ex||!api->read_code)return 0;
 size_t size=0;uintptr_t game=api->module_base("game.dll",&size);
 uintptr_t target=api->function(mod,"MasteryPackageOf");unsigned char code[sizeof mastery_pin];
 /* SDK marks its auto-resolved signature call-only. Use Beezle's direct
  * chained hook only after reviewing/pinning the complete supported body. */
 if(!game||size<LIST_RVA+sizeof list_pin||target!=game+MASTERY_RVA||
    api->read_code(target,code,sizeof code)||memcmp(code,mastery_pin,sizeof code)){
  if(!hook_wait_logged&&api->log){api->log(mod,"Flash menu view: mastery lookup differs from reviewed full function; no hook installed");hook_wait_logged=1;}return 0;
 }
 unsigned char list_code[sizeof list_pin];
 if(api->read_code(game+LIST_RVA,list_code,sizeof list_code)||memcmp(list_code,list_pin,sizeof list_code))return 0;
 lookup_item=(HfFn_AttachmentItemById)api->function(mod,"AttachmentItemById");if(!lookup_item)return 0;
 menu_api=api;menu_mod=mod;
 if(!next_package&&(api->hook_ex(mod,target,(void*)menu_package,(void**)&next_package,0)||!next_package))return 0;
 if(!next_list&&(api->hook_ex(mod,game+LIST_RVA,(void*)menu_list,(void**)&next_list,0)||!next_list))return 0;
 hook_ready=1;return 1;
}
void flash_menu_views_reset(void){AcquireSRWLockExclusive(&menu_lock);generation++;InterlockedExchange(&hosts_ready,0);ReleaseSRWLockExclusive(&menu_lock);}
static int flash_filter_menu_items(const HfApi* api,HfMod* mod,uint32_t weapon,uint32_t donor,uint32_t mask,const uint32_t* items,size_t n,uint32_t* removed){
 if(removed)*removed=0;
 if(!mask||!items||!n||n>MENU_ITEMS||!install_view_hook(api,mod))return 0;
 AcquireSRWLockExclusive(&menu_lock);
 unsigned index=0;for(;index<rule_count;index++)if(rules[index].weapon==weapon)break;
 if(index==rule_count){if(rule_count==MENU_RULES){ReleaseSRWLockExclusive(&menu_lock);return 0;}rule_count++;}
 MenuRule* rule=&rules[index];uint32_t accepted[MENU_ITEMS],original[MENU_ITEMS];unsigned count=0;
 for(size_t i=0;i<n;i++){
  uintptr_t row=(uintptr_t)lookup_item(items[i]),slots=0;uint64_t slot_count=0;uint32_t slot=0;
  if(!row){if(flash_attachment_editor_base(items[i])!=items[i]){ReleaseSRWLockExclusive(&menu_lock);return 0;}continue;}
  if(api->read(row+48,&slots,8)||api->read(row+56,&slot_count,8)||!slots||!slot_count||slot_count>16||api->read(slots,&slot,4)){ReleaseSRWLockExclusive(&menu_lock);return 0;}
  if(slot<=9&&(mask&(1u<<slot))){original[count]=mixed(flash_attachment_editor_base(items[i]),weapon);accepted[count++]=mixed(items[i],weapon);}
 }
 if(!count){ReleaseSRWLockExclusive(&menu_lock);return 0;}
 if(rule->base_count!=count||rule->mask!=mask||memcmp(rule->accepted,accepted,count*4)||memcmp(rule->original,original,count*4)){
  rule->base_count=count;rule->count=count;rule->mask=mask;memcpy(rule->accepted,accepted,count*4);memcpy(rule->original,original,count*4);if(rule->view)rule->view->generation=0;
 }
 rule->weapon=weapon;rule->donor=donor;
 uintptr_t source=(uintptr_t)next_package(weapon),native=(uintptr_t)next_package(donor);
 if(!source){ReleaseSRWLockExclusive(&menu_lock);return native?0:2;}
 extend_rule(rule);MenuView* before=rule->view;MenuView* view=prepare_view(rule,source);
 if(view&&removed)*removed=view->dropped;
 ReleaseSRWLockExclusive(&menu_lock);return view?(view==before?2:1):0;
}

/* Recover this weapon's existing offered choices from its original private
 * mastery. Slot membership alone is not permission to add every catalogue
 * entry. Translate only existing choices to their per-weapon SDK copies. */
int flash_filter_native_menu(const HfApi* api,HfMod* mod,uint32_t weapon,uint32_t donor,uint32_t mask,uint32_t* removed){
 if(weapon==0x6cd42552u){
  uint32_t side_items[2];if(rearmed_side_defaults(weapon,side_items,2)!=2){
   // The optional side pack is absent/refused: retain the original fixed menu.
   uint32_t bytes=0,native_bytes=0,old=0,zero=0,check=1;
   if(!api->weapon_entity||api->weapon_entity(weapon)!=0x6cd425526a5f5123ull)return 0;
   uintptr_t row=api->component_record("WeaponCustomizationComponentData",0x6cd425526a5f5123ull,&bytes),native=api->component_record("WeaponCustomizationComponentData",0x4e4a613eb9bf5c24ull,&native_bytes);
   if(!row||row==native||bytes!=4872||api->read(row+0x12fc,&old,4))return 0;
   if(!old)return 2;
   if(api->write(row+0x12fc,&zero,4)||api->read(row+0x12fc,&check,4)||check){api->write(row+0x12fc,&old,4);return 0;}return 2;
  }
 }

 if(removed)*removed=0;
 if(!mask||!install_view_hook(api,mod))return 0;
 uintptr_t root=(uintptr_t)next_package(weapon),levels=0;uint64_t count=0;
 if(!root||api->read(root+96,&levels,8)||api->read(root+104,&count,8)||!levels||!count||count>MAX_LEVELS)return 0;
 uint32_t children[MENU_ITEMS],child_count=0;
 for(uint64_t l=0;l<count;l++)for(unsigned kind=0;kind<2;kind++){
  uintptr_t rows=0;uint64_t n=0;size_t off=kind?0x838:0x828,stride=kind?48:12;
  if(api->read(levels+l*LEVEL_BYTES+off,&rows,8)||api->read(levels+l*LEVEL_BYTES+off+8,&n,8)||n>MAX_ROWS||(n&&!rows))return 0;
  for(uint64_t i=0;i<n;i++){
   uint32_t id=0;if(api->read(rows+i*stride+(kind?0:4),&id,4))return 0;
   unsigned j=0;for(;j<child_count;j++)if(children[j]==id)break;
   if(j==child_count){if(child_count==MENU_ITEMS)return 0;children[child_count++]=id;}
  }
 }
 /* SDK attachments have backend catalogue/inventory children, but are not
  * inserted into the vanilla mastery reward list (RegisteredItems.cs). Check
  * their registered descriptors here; add only our two declared SDK choices
  * to the borrowed menu below. Never wait for them in vanilla reward rows. */
 if(weapon==0xe8cf84e9u)for(unsigned i=0;i<2;i++)if(!lookup_item(crusher_attachments[i].id))return 0;
 for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++)if(flash_extra_applies(i,weapon)&&!lookup_item(flash_extras[i].id))return 0;
 size_t image_size=0;uintptr_t game=api->module_base("game.dll",&image_size);uint32_t groups=0,items[MENU_ITEMS],used=0;
 if(!game||image_size<0x37c5b58u||api->read(game+0x348da98u,&groups,4)||!groups||groups>32)return 0;
 for(uint32_t g=0;g<groups;g++){
  uintptr_t group=0,rows=0;uint32_t n=0;
  if(api->read(game+0x37c5b50u+8ull*g,&group,8))return 0;
  if(!group)continue;
  if(api->read(group,&rows,8)||api->read(group+8,&n,4)||n>40960||(n&&!rows))return 0;
  for(uint32_t i=0;i<n;i++){
   uint32_t id=0;if(api->read(rows+88ull*i+8,&id,4))return 0;
   if(flash_retired_mag(weapon,id))continue;
   uint32_t child=mixed(id,weapon);unsigned j=0;for(;j<child_count;j++)if(children[j]==child)break;
   if(j==child_count)continue;
   id=flash_attachment_editor_item(weapon,id);
   /* A refused SDK copy is a startup failure, not a silently lost option. */
   if(!lookup_item(id))return 0;
   for(j=0;j<used;j++)if(items[j]==id)break;
   if(j==used){if(used==MENU_ITEMS)return 0;items[used++]=id;}
  }
 }
 if(weapon==0xe8cf84e9u)for(unsigned i=0;i<2;i++){
  uint32_t id=crusher_attachments[i].id;unsigned j=0;for(;j<used;j++)if(items[j]==id)break;
  if(j==used){if(used==MENU_ITEMS)return 0;items[used++]=id;}
 }
 for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++)if(flash_extra_applies(i,weapon)&&!flash_retired_mag(weapon,flash_extras[i].id)){
  uint32_t id=flash_extras[i].id;unsigned j=0;for(;j<used;j++)if(items[j]==id)break;
  if(j==used){if(used==MENU_ITEMS)return 0;items[used++]=id;}
 }
 if(weapon==0x66931737u)for(unsigned i=0;i<sizeof executioner_choices/sizeof *executioner_choices;i++){
  uint32_t id=executioner_choices[i];if(!lookup_item(id))return 0;unsigned j=0;for(;j<used;j++)if(items[j]==id)break;
  if(j==used){if(used==MENU_ITEMS)return 0;items[used++]=id;}
 }
 if(weapon==0x6cd42552u){
  uint32_t choices[2];unsigned n=rearmed_side_defaults(weapon,choices,2);if(n!=2)return 0;
  for(unsigned i=0;i<n;i++){if(!lookup_item(choices[i])||used>=MENU_ITEMS)return 0;items[used++]=choices[i];}
 }
 int result=flash_filter_menu_items(api,mod,weapon,donor,mask,items,used,removed);uint32_t bit=flash_menu_host_bit(weapon);if(result)InterlockedOr(&hosts_ready,(LONG)bit);else InterlockedAnd(&hosts_ready,(LONG)~bit);return result;
}

