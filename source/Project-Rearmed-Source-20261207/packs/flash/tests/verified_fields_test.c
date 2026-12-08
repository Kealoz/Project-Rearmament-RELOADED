#include <assert.h>
#include <stdio.h>
#include "../src/verified_fields.h"
static unsigned char row[1024],new_row[1024];static unsigned lookups,reads;static int relocated,fail_read;
static uintptr_t record(const char* name,uint64_t id,uint32_t* size){assert(!strcmp(name,"WeaponDataComponentData")&&id==123);*size=1024;lookups++;return (uintptr_t)(relocated?new_row:row);}
static int read_memory(uintptr_t at,void* out,size_t n){reads++;if(fail_read)return 1;assert(n<=1024);memcpy(out,(void*)at,n);return 0;}
static void adjust(HfRef id,const HfSet* field,unsigned char expected[8]){assert(id==123&&field->field.offset==0);uint32_t v=999;memcpy(expected,&v,4);}
int main(void){
 HfApi hf={0};hf.component_record=record;hf.read=read_memory;HfSet fields[200];
 for(unsigned i=0;i<200;i++){uint32_t v=i+5;memcpy(row+4*i,&v,4);fields[i]=(HfSet){{"WeaponDataComponentData",25480438u,(uint16_t)(4*i),4,HF_TYPE_U32,0},{HF_TYPE_U32,(double)v,0}};}
 assert(rc_verify_fields(&hf,123,fields,200,NULL)&&lookups==1&&reads==1);
 row[44]^=1;assert(!rc_verify_fields(&hf,123,fields,200,NULL));row[44]^=1;
 memcpy(new_row,row,sizeof row);relocated=1;memset(row,0,sizeof row);assert(rc_verify_fields(&hf,123,fields,200,NULL)); /* No stale pointer between passes. */
 uint32_t v=999;memcpy(new_row,&v,4);assert(rc_verify_fields(&hf,123,fields,1,adjust));assert(!rc_verify_fields(&hf,123,fields,1,NULL));
 fields[0].field.offset=1022;assert(!rc_verify_fields(&hf,123,fields,1,NULL));fields[0].field.offset=0;
 fields[0].field.type=HF_TYPE_U8;assert(!rc_verify_fields(&hf,123,fields,1,NULL));fields[0].field.type=HF_TYPE_U32;
 fail_read=1;assert(!rc_verify_fields(&hf,123,fields,1,adjust));
 assert(rc_verify_fields(&hf,123,NULL,0,NULL));
 puts("PASS: 200 fields need one lookup/read instead of 200; mismatches/bounds/types/read failures rejected; relocated rows re-resolved each pass; expected-value adapter retained");return 0;
}
