#include "side_defaults.h"
#include "menus.h"
#include "menu_filter.h"
#include "attachment_editor.h"
#include <string.h>
#include "menu_policies.h"
#define N(a) (sizeof(a)/sizeof(*(a)))
static const MarlonMenuPolicy* policy(uint32_t id){for(unsigned i=0;i<N(menu_policies);i++)if(menu_policies[i].weapon==id)return &menu_policies[i];return NULL;}
int marlon_menus_init(const HfApi* api,HfMod* mod){return marlon_attachment_editor_init(api,mod);}
void marlon_menus_reset(void){marlon_menu_views_reset();}
void marlon_menus_prepare(uint32_t item,HfSet* rows,size_t count){
 const MarlonMenuPolicy* p=policy(item);if(!p||!p->mask)return;
 for(size_t i=0;i<count;i++){
  HfSet* f=&rows[i];if(strcmp(f->field.component,"WeaponCustomizationComponentData"))continue;
  if(f->field.offset<80)f->value.number=p->defaults[f->field.offset/4];
  else if(f->field.offset<120)f->value.number=p->slots[(f->field.offset-80)/4];
 }
}
int marlon_menu_ready(const HfApi* api,HfMod* mod,uint32_t item,uint64_t entity,uint64_t donor){
 const MarlonMenuPolicy* p=policy(item);if(!p||!entity)return 0;
 uint32_t size=0,ns=0;uintptr_t row=api->component_record("WeaponCustomizationComponentData",entity,&size),native=api->component_record("WeaponCustomizationComponentData",donor,&ns);
 if(!row||row==native||size!=4872)return 0;
 if(!p->mask&&(item==0xdd643a42u||item==0x6e3e3751u)){
  uint32_t choices[2];unsigned n=rearmed_side_defaults(item,choices,2);
  if(n==2){uint32_t removed=0;return marlon_filter_native_menu(api,mod,item,p->donor,0x240u,choices,n,&removed)!=0;}
 }
 if(!p->mask){uint32_t old=0,zero=0,check=1;if(api->read(row+0x12fc,&old,4))return 0;if(!old)return 1;if(api->write(row+0x12fc,&zero,4)||api->read(row+0x12fc,&check,4)||check){api->write(row+0x12fc,&old,4);return 0;}return 1;}
 uint32_t removed=0;return marlon_filter_native_menu(api,mod,item,p->donor,p->mask,p->allowed,p->count,&removed)!=0;
}
