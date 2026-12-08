#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/menu_filter.c"
uint32_t freelancer_attachment_editor_item(uint32_t w,uint32_t i){(void)w;return i;}
static unsigned char global_rows[4][88],temporary[4][88],backup[4][88];
static uintptr_t rows;static uint32_t n;static unsigned writes,calls,fail_write;
uint32_t freelancer_attachment_editor_base(uint32_t id){return id;}
static uint8_t* item(uint32_t id){return id>=10&&id<14?global_rows[id-10]:NULL;}
static int rd(uintptr_t p,void* o,size_t z){memcpy(o,(void*)p,z);return 0;}
static int wr(uintptr_t p,const void* v,size_t z){assert((p>=(uintptr_t)temporary&&p+z<=(uintptr_t)temporary+sizeof temporary)||(p==(uintptr_t)&n&&z==4));writes++;if(fail_write==writes){fail_write=0;return 1;}memcpy((void*)p,v,z);return 0;}
static uint8_t next(uintptr_t m,uintptr_t* p,uint32_t* count,uint32_t w,uint32_t st,uint32_t mask,uint8_t lock){assert(m==700&&p==&rows&&count==&n&&w&&st==1&&mask==0x3f&&!lock);calls++;return 1;}
static void setup(void){for(unsigned i=0;i<4;i++){uint32_t id=10+i;memset(global_rows[i],i+1,88);memcpy(global_rows[i]+8,&id,4);}memcpy(temporary,global_rows,sizeof temporary);memcpy(backup,global_rows,sizeof backup);rows=(uintptr_t)temporary;n=4;writes=0;fail_write=0;}
int main(void){HfApi api={0};api.read=rd;api.write=wr;menu_api=&api;lookup_item=item;next_list=next;rule_count=1;rules[0].weapon=1000;rules[0].count=2;rules[0].base_count=2;rules[0].accepted[0]=mixed(11,1000);rules[0].accepted[1]=mixed(12,1000);
 setup();assert(menu_list(700,&rows,&n,1000,1,0x3f,0)&&calls==1&&n==2);uint32_t id;memcpy(&id,temporary[0]+8,4);assert(id==11);memcpy(&id,temporary[1]+8,4);assert(id==12);assert(rows==(uintptr_t)temporary&&!memcmp(global_rows,backup,sizeof backup));unsigned count=writes;assert(filter_list_rows(&rules[0],(uintptr_t)&rows,(uintptr_t)&n)==2&&writes==count);
 setup();rows=(uintptr_t)global_rows;assert(!filter_list_rows(&rules[0],(uintptr_t)&rows,(uintptr_t)&n)&&!writes&&!memcmp(global_rows,backup,sizeof backup));
 setup();assert(menu_list(700,&rows,&n,999,1,0x3f,0)&&n==4&&!writes);
 setup();fail_write=2;assert(!filter_list_rows(&rules[0],(uintptr_t)&rows,(uintptr_t)&n)&&n==4&&!memcmp(temporary,backup,sizeof backup));assert(rows==(uintptr_t)temporary&&!memcmp(global_rows,backup,sizeof backup));
 puts("PASS: SoA-style temporary list filtering, unrelated weapons unchanged, native definition alias refusal, owning pointer preservation, rollback and repeated calls");}
