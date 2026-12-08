#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/native_compat.c"
#ifdef NDEBUG
#error Assertions required
#endif
static HfProjectileWeapon own,native;
static HfProjectileSettings shot;
static int alias,wrong_size,fail_write,writes;
static uintptr_t component(const char* name,uint64_t entity,uint32_t* size){
 assert(!strcmp(name,"ProjectileWeaponComponentData"));
 *size=wrong_size?1:sizeof own;
 return entity==10?(uintptr_t)(alias?&native:&own):entity==20?(uintptr_t)&native:0;
}
static uintptr_t projectile(uint32_t id){return id==404?(uintptr_t)&shot:0;}
static int read_memory(uintptr_t p,void* out,size_t n){memcpy(out,(void*)p,n);return 0;}
static int write_memory(uintptr_t p,const void* in,size_t n){
 assert(p==(uintptr_t)&own&&n==4);writes++;if(fail_write)return 1;memcpy((void*)p,in,n);return 0;
}
int main(void){
 HfApi a={0};a.component_record=component;a.projectile_row=projectile;a.read=read_memory;a.write=write_memory;
 memset(&own,0xa5,sizeof own);memset(&native,0x5a,sizeof native);
 uint32_t old=263,wanted=404;memcpy(&own,&old,4);memcpy(&native,&old,4);memcpy(&shot,&wanted,4);
 HfProjectileWeapon original=own,donor=native;
 alias=1;assert(!rc_restore_private_projectile(&a,10,20,wanted)&&!writes);alias=0;
 wrong_size=1;assert(!rc_restore_private_projectile(&a,10,20,wanted)&&!writes);wrong_size=0;
 uint32_t other=999;memcpy(&own,&other,4);assert(!rc_restore_private_projectile(&a,10,20,wanted)&&!writes);memcpy(&own,&old,4);
 memcpy(&shot,&other,4);assert(!rc_restore_private_projectile(&a,10,20,wanted)&&!writes);memcpy(&shot,&wanted,4);
 fail_write=1;assert(!rc_restore_private_projectile(&a,10,20,wanted));assert(!memcmp(&own,&original,sizeof own));fail_write=0;writes=0;
 assert(rc_restore_private_projectile(&a,10,20,wanted)&&writes==1);
 assert(!memcmp((char*)&own+4,(char*)&original+4,sizeof own-4)&&!memcmp(&native,&donor,sizeof donor));
 assert(!memcmp(&own,&wanted,4));
 assert(rc_restore_private_projectile(&a,10,20,wanted)&&writes==1);
 assert(!rc_restore_private_projectile(&a,10,10,wanted));
 puts("PASS: reproduce donor263 retained instead of private404; repair only own projectile reference; donor/other bytes preserved; repeat read-only; alias, bad size, unknown value, wrong row id and write failure refused");
 return 0;
}
