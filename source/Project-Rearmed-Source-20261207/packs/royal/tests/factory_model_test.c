#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/factory_menu.c"
#ifdef NDEBUG
#error Assertions required
#endif
static uintptr_t game=0x10000000u,world=0x90000000u;
static uint64_t table[10],values[2];
static uint32_t components[2][3],members[2][3],entries[2][2];
static unsigned char definitions[2][88];static unsigned writes;
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static uint8_t* item(uint32_t id){return id==100?definitions[0]:id==50?definitions[1]:NULL;}
static uint8_t* delta(uint64_t key){return key==0x222?(uint8_t*)entries[1]:key==0x111?(uint8_t*)entries[0]:NULL;}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;if(!strcmp(name,"AttachmentItemById"))return (uintptr_t)item;if(!strcmp(name,"EntityDelta"))return (uintptr_t)delta;return 0;}
static int read_memory(uintptr_t p,void* out,size_t n){
 if(p==game+0x346bf98u){assert(n==8);memcpy(out,&world,8);return 0;}
 if(p==world+0xf12e98u){assert(n==8);uintptr_t at=(uintptr_t)table;memcpy(out,&at,8);return 0;}
 memcpy(out,(const void*)p,n);return 0;
}
static int write_memory(uintptr_t p,const void* in,size_t n){assert(p==(uintptr_t)&values[1]&&n==8);memcpy((void*)p,in,n);writes++;return 0;}
int main(void){
 HfApi api={0};api.function=function;api.module_base=module;api.read=read_memory;api.write=write_memory;
 uint64_t own_key=0x222,base_key=0x111;memcpy(definitions[0]+32,&own_key,8);memcpy(definitions[1]+32,&base_key,8);
 table[4]=(uintptr_t)components;table[5]=2;table[6]=(uintptr_t)members;table[7]=2;table[8]=(uintptr_t)values;table[9]=sizeof values;
 for(unsigned i=0;i<2;i++){components[i][0]=271;components[i][1]=i;components[i][2]=1;members[i][0]=120;members[i][1]=8;members[i][2]=8*i;entries[i][0]=1;entries[i][1]=i;values[i]=base_key;}
 assert(royal_factory_scope_model(&api,NULL,100,50,own_key)==1&&writes==1&&values[1]==own_key&&values[0]==base_key);
 assert(royal_factory_scope_model(&api,NULL,100,50,own_key)==2&&writes==1);
 members[1][2]=0;assert(!royal_factory_scope_model(&api,NULL,100,50,own_key)&&writes==1);members[1][2]=8;
 values[1]=0x333;assert(!royal_factory_scope_model(&api,NULL,100,50,own_key)&&writes==1);values[1]=base_key;
 members[1][0]=144;assert(!royal_factory_scope_model(&api,NULL,100,50,own_key)&&writes==1);members[1][0]=120;
 members[1][2]=16;assert(!royal_factory_scope_model(&api,NULL,100,50,own_key)&&writes==1);members[1][2]=8;
 memcpy(definitions[0]+32,&base_key,8);assert(!royal_factory_scope_model(&api,NULL,100,50,own_key)&&writes==1);
 puts("PASS: private SDK optic field120 corrected; native model preserved; repeat is read-only; alias, unexpected model, wrong field and bounds violations refused");return 0;
}
