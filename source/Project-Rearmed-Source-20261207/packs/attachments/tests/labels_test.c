#include <assert.h>
#include <stdio.h>
#include "../src/labels.c"
static unsigned char wd[1232],manager[0x2b0],rows[128];static uint32_t pairs[8][2];
static struct {uint64_t resource;uint32_t entity,pad;} parent={123456,23,0},child_desc={0x219c835d6ab0ca92ull,24,0};
static uintptr_t game=0x10000000;static unsigned writes,subscriptions;static int failure,alias,missing_child,subscribe_refused;
static int rd(uintptr_t p,void* b,size_t n){if(p==game+0x3326a38){uintptr_t m=(uintptr_t)manager;memcpy(b,&m,n);return 0;}if(!p)return 1;memcpy(b,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void* b,size_t n){assert(p==(uintptr_t)wd+180&&n==4);writes++;if(failure){failure=0;return 1;}memcpy((void*)p,b,n);return 0;}
static uint8_t* descriptor(uint32_t e){return e==23?(uint8_t*)&parent:e==24&&!missing_child?(uint8_t*)&child_desc:NULL;}
static uintptr_t record(const char* n,uint64_t e,uint32_t* size){assert(!strcmp(n,"WeaponDataComponentData")&&e==123456);*size=alias?1:sizeof wd;return(uintptr_t)wd;}
static uintptr_t module(const char* name,size_t* size){assert(!strcmp(name,"game.dll"));*size=0x4000000;return game;}
static uintptr_t function(HfMod* m,const char* n){(void)m;assert(!strcmp(n,"EntityDescriptor"));return(uintptr_t)descriptor;}
static uint64_t weapon(uint32_t id){return id==1?123456:0;}
static int subscribe(HfMod* m,uint32_t k,HfListener l,void* user,int32_t priority){(void)m;assert(k==HF_ON_WEAPON&&l==held&&!user&&priority==0);subscriptions++;return !subscribe_refused;}
uint32_t rc_private_description(const HfApi* api,uint64_t key){(void)api;assert(key==0x219c835d6ab0ca92ull||key==0x776c8ab4b7e7f0d4ull);return key==0x219c835d6ab0ca92ull?111:222;}
unsigned pack_effect_hosts(RearmedEffectHost* out,unsigned cap){assert(cap>=2);out[0]=(RearmedEffectHost){1,1,1,-1};out[1]=(RearmedEffectHost){1,2,1,-1};return 2;}
static uint32_t current(void){uint32_t v;memcpy(&v,wd+180,4);return v;}
int main(void){
 HfApi hf={0};hf.read=rd;hf.write=wr;hf.component_record=record;hf.module_base=module;hf.function=function;hf.weapon_entity=weapon;hf.subscribe=subscribe;
 uintptr_t mp=(uintptr_t)pairs,rp=(uintptr_t)rows;uint32_t n=8,empty=UINT32_MAX,mult=1,c=24;
 memcpy(manager+0x278,&mp,8);memcpy(manager+0x280,&n,4);memcpy(manager+0x284,&empty,4);memcpy(manager+0x288,&mult,4);memcpy(manager+0x2a0,&rp,8);
 for(unsigned i=0;i<8;i++)pairs[i][0]=empty;pairs[23&7][0]=23;pairs[23&7][1]=0;memcpy(rows+0x64,&c,4);
 subscribe_refused=1;assert(!pack_label_ready(&hf,NULL)&&!label_subscribed&&subscriptions==1);
 subscribe_refused=0;assert(pack_label_ready(&hf,NULL)&&pack_label_ready(&hf,NULL)&&subscriptions==2&&label_count==1);
 pack_label_refresh(23);assert(!writes);HfWeaponEvent e={0};e.info.kind=HF_ON_WEAPON;e.info.size=sizeof e;e.entity=23;
 held(NULL,&e.info,NULL);assert(current()==111&&writes==1);held(NULL,&e.info,NULL);assert(writes==1);
 child_desc.resource=0x776c8ab4b7e7f0d4ull;pack_label_refresh(99);assert(current()==111&&writes==1);pack_label_refresh(23);assert(current()==222&&writes==2);
 child_desc.resource=0x219c835d6ab0ca92ull;failure=1;pack_label_refresh(23);assert(current()==222&&writes==4);pack_label_refresh(23);assert(current()==111);
 unsigned local_writes=writes;pack_label_assembled(99,parent.resource,1);pack_label_assembled(23,999,1);assert(writes==local_writes);
 pack_label_assembled(23,parent.resource,1);assert(current()==222);pack_label_assembled(23,parent.resource,0);assert(current()==111);
 unsigned before=writes;child_desc.resource=0xdead;pack_label_refresh(23);assert(writes==before);child_desc.resource=0x776c8ab4b7e7f0d4ull;
 alias=1;pack_label_refresh(23);alias=0;assert(writes==before);missing_child=1;pack_label_refresh(23);missing_child=0;assert(writes==before);
 uint32_t custom=999;memcpy(wd+180,&custom,4);pack_label_refresh(23);assert(current()==999&&writes==before);
 e.entity=0;held(NULL,&e.info,NULL);pack_label_refresh(23);assert(writes==before);
 puts("PASS: local HE/WP labels, remote entity exclusion, unknown host/child/type protection, event size, one subscription, idempotence and failed-write rollback");return 0;
}
