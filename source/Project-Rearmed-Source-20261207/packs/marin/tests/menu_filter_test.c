#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/menu_filter.c"
static unsigned char root[112],native[112],level[0x848],native_level[0x848],rewards[5][12],upgrades[2][48],items[4][88],group[16];
static uint32_t slots[4]={1,2,4,5},groups=2;static uintptr_t game=0x10000000u;static unsigned writes;static int alias,fail_once;
static uint8_t* package(uint32_t id){return id==1000?(alias?native:root):id==2000?native:NULL;}
static uint8_t* lookup(uint32_t id){return id>=10&&id<14?items[id-10]:NULL;}
static uintptr_t function(HfMod* mod,const char* name){(void)mod;return !strcmp(name,"MasteryPackageOf")?(uintptr_t)package:!strcmp(name,"AttachmentItemById")?(uintptr_t)lookup:0;}
static uintptr_t module(const char* name,size_t* n){assert(!strcmp(name,"game.dll"));*n=0x4000000;return game;}
static int read_memory(uintptr_t at,void* out,size_t n){
 if(at==game+0x348da98u){assert(n==4);memcpy(out,&groups,4);return 0;}
 if(at==game+0x37c5b50u||at==game+0x37c5b58u){assert(n==8);uintptr_t p=at==game+0x37c5b50u?(uintptr_t)group:0;memcpy(out,&p,8);return 0;}
 memcpy(out,(const void*)at,n);return 0;
}
static int write_memory(uintptr_t at,const void* in,size_t n){
 int ours=(at>=(uintptr_t)rewards&&at+n<=(uintptr_t)rewards+sizeof rewards)||(at>=(uintptr_t)upgrades&&at+n<=(uintptr_t)upgrades+sizeof upgrades)||
 ((at==(uintptr_t)level+0x830||at==(uintptr_t)level+0x840)&&n==8);
 assert(ours); /* Any replacement of an owning pointer fails this test. */
 if(fail_once&&at==(uintptr_t)level+0x830){fail_once=0;return 1;}
 memcpy((void*)at,in,n);writes++;return 0;
}
static void setup(void){
 memset(root,0,sizeof root);memset(native,0,sizeof native);memset(level,0,sizeof level);memset(native_level,0,sizeof native_level);memset(rewards,0,sizeof rewards);memset(upgrades,0,sizeof upgrades);
 uintptr_t p=(uintptr_t)level;uint64_t n=1;memcpy(root+96,&p,8);memcpy(root+104,&n,8);p=(uintptr_t)native_level;memcpy(native+96,&p,8);memcpy(native+104,&n,8);
 p=(uintptr_t)rewards;n=5;memcpy(level+0x828,&p,8);memcpy(level+0x830,&n,8);p=(uintptr_t)upgrades;n=2;memcpy(level+0x838,&p,8);memcpy(level+0x840,&n,8);
 p=(uintptr_t)items;uint32_t four=4;memcpy(group,&p,8);memcpy(group+8,&four,4);
 for(unsigned i=0;i<4;i++){uint32_t id=10+i;memcpy(items[i]+8,&id,4);p=(uintptr_t)&slots[i];memcpy(items[i]+48,&p,8);id=mixed(id,1000);memcpy(rewards[i]+4,&id,4);}
 uint32_t id=mixed(14,1000);memcpy(rewards[2]+4,&id,4);id=0xdeadbeef;memcpy(rewards[4]+4,&id,4);id=mixed(11,1000);memcpy(upgrades[0],&id,4);id=mixed(13,1000);memcpy(upgrades[1],&id,4);writes=0;alias=fail_once=0;groups=2;
}
static void simulate_game_cleanup(void){
 uintptr_t p=0;memcpy(&p,root+96,8);assert(p==(uintptr_t)level);
 memcpy(&p,level+0x828,8);assert(p==(uintptr_t)rewards);memcpy(&p,level+0x838,8);assert(p==(uintptr_t)upgrades);
}
int main(void){
 const uint32_t allowed[]={10,11,12,13};HfApi api={0};api.function=function;api.module_base=module;api.read=read_memory;api.write=write_memory;uint32_t removed=0,mask=(1u<<1)|(1u<<2)|(1u<<4);uintptr_t p=0;uint64_t n=0;uint32_t id=0;
 setup();unsigned char saved_native[112],saved_native_level[0x848];memcpy(saved_native,native,112);memcpy(saved_native_level,native_level,0x848);
 alias=1;assert(!marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed)&&!writes);alias=0;
 assert(marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed)==1&&removed==3&&writes==4);simulate_game_cleanup();
 memcpy(&p,level+0x828,8);memcpy(&n,level+0x830,8);assert(n==3);for(unsigned i=0;i<3;i++){memcpy(&id,(void*)(p+12*i+4),4);assert(id==mixed(10+i,1000));}
 memcpy(&n,level+0x840,8);assert(n==1);memcpy(&id,upgrades[0],4);assert(id==mixed(11,1000));
 assert(!memcmp(saved_native,native,112)&&!memcmp(saved_native_level,native_level,0x848));assert(marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed)==2&&writes==4);
 setup();unsigned char old_level[0x848],old_rewards[sizeof rewards],old_upgrades[sizeof upgrades];memcpy(old_level,level,sizeof level);memcpy(old_rewards,rewards,sizeof rewards);memcpy(old_upgrades,upgrades,sizeof upgrades);fail_once=1;
 assert(!marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed));assert(!memcmp(old_level,level,sizeof level)&&!memcmp(old_rewards,rewards,sizeof rewards)&&!memcmp(old_upgrades,upgrades,sizeof upgrades));simulate_game_cleanup();
 setup();p=(uintptr_t)native_level;memcpy(root+96,&p,8);assert(!marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed)&&!writes);
 setup();p=(uintptr_t)rewards;n=5;memcpy(native_level+0x828,&p,8);memcpy(native_level+0x830,&n,8);assert(!marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,4,&removed)&&!writes);
 setup();assert(!marin_filter_native_menu(&api,NULL,1000,2000,mask,allowed,2049,&removed)&&!writes);
 puts("PASS: identical menu filtering without pointer replacement; original game-owned arrays retained for shutdown; native aliases/bounds refused; rollback and repeat calls verified");return 0;
}

uint32_t marin_attachment_editor_base(uint32_t id){return id==12?14:id;}
