#include <assert.h>
#include <stdio.h>
#include "../src/preview.c"
__attribute__((used)) static unsigned char result_row[4872];
static unsigned compose_calls;static int failed_compose;
__attribute__((used)) static uint64_t fixture_base=0xabcdef;
static uint64_t compose_original(const void* list,uint64_t base,void* out){assert(list==(const void*)0x1234&&base==fixture_base&&out==result_row);compose_calls++;return failed_compose?0x1122334455667700ull:0x1122334455667701ull;}
/* Actual compiled detour and return-site selection, including the native call's
 * full return value and all three arguments. No C mirror of the paint logic. */
__attribute__((naked,noinline)) static uint64_t run_compose(unsigned mode __attribute__((unused))){
 __asm__ volatile(
 "sub $40,%rsp\nlea 1f(%rip),%rax\n"
 "cmp $1,%ecx\nje 2f\ncmp $2,%ecx\nje 3f\ncmp $3,%ecx\nje 4f\njmp 5f\n"
 "2: mov %rax,preview_compose_returns(%rip)\njmp 5f\n"
 "3: mov %rax,preview_compose_returns+8(%rip)\njmp 5f\n"
 "4: mov %rax,preview_compose_returns+16(%rip)\n"
 "5: mov $0x1234,%ecx\nmov fixture_base(%rip),%rdx\nlea result_row(%rip),%r8\ncall preview_compose\n"
 "1: add $40,%rsp\nret\n");
}
static void setup(uint64_t key,uint64_t lut){
 memset(result_row,0,sizeof result_row);memcpy(result_row+192,&key,8);uint32_t tag=0x7c4a4a11u;memcpy(result_row+200,&tag,4);memcpy(result_row+208,&lut,8);
 preview_compose_returns[0]=1;preview_compose_returns[1]=2;preview_compose_returns[2]=3;
}
int main(void){
 preview_compose_next=compose_original;uint64_t keys[]={0x219c835d6ab0ca92ull,0x776c8ab4b7e7f0d4ull,0x123456789};
 for(unsigned k=0;k<3;k++)for(unsigned mode=0;mode<4;mode++){
  setup(keys[k],0x8899);unsigned char saved[4872];memcpy(saved,result_row,sizeof saved);unsigned before=compose_calls;
  assert(run_compose(mode)==0x1122334455667701ull&&compose_calls==before+1);
  if(k<2&&mode){assert(u32(result_row+600)==1&&u32(result_row+608)==0x7c4a4a11u&&u64(result_row+616)==0x8899);assert(!memcmp(saved,result_row,600)&&!memcmp(saved+648,result_row+648,sizeof saved-648));}
  else assert(!memcmp(saved,result_row,sizeof saved));
 }
 /* Paint-only update: same GP key and existing group, new body LUT; no model
  * lookup is invoked. Then selecting default clears the old copied value. */
 setup(keys[0],123);run_compose(1);uint64_t second=456;memcpy(result_row+208,&second,8);run_compose(2);assert(u64(result_row+616)==456);second=0;memcpy(result_row+208,&second,8);run_compose(3);assert(!u64(result_row+616));
 setup(keys[1],789);unsigned char saved[4872];memcpy(saved,result_row,sizeof saved);failed_compose=1;assert(run_compose(1)==0x1122334455667700ull&&!memcmp(saved,result_row,sizeof saved));failed_compose=0;
 /* Preserve occupied non-GP materials, do not grow a full group table. */
 setup(keys[0],10);for(unsigned i=0;i<10;i++){uint32_t slot=i+10;memcpy(result_row+600+408*i,&slot,4);}memcpy(saved,result_row,sizeof saved);run_compose(1);assert(!memcmp(saved,result_row,sizeof saved));
 for(unsigned host=0;host<2;host++)for(unsigned mode=0;mode<4;mode++){
  setup(0x02cd7321cd8445f5ull,123);fixture_base=fixed_hosts[host];memcpy(saved,result_row,sizeof saved);
  fixed_ready[host]=0;run_compose(mode);assert(!memcmp(saved,result_row,sizeof saved));
  fixed_ready[host]=1;run_compose(mode);assert(u64(result_row+192)==fixed_models[host].model&&u32(result_row+4852)==2);
  unsigned char expected[4872];memcpy(expected,saved,sizeof expected);memcpy(expected+192,&fixed_models[host].model,8);const uint32_t kind=2;memcpy(expected+4852,&kind,4);assert(!memcmp(expected,result_row,sizeof expected));
  memcpy(result_row,saved,sizeof saved);failed_compose=1;run_compose(mode);assert(!memcmp(saved,result_row,sizeof saved));failed_compose=0;
 }
 puts("PASS: actual composition hook; GP paint preserved; two exact fixed hosts retain private GL after native deltas; only temporary model/kind bytes change; absent models and failed compositions unchanged");return 0;
}
