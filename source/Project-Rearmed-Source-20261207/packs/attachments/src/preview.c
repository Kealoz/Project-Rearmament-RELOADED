#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "pack.h"
#include "side_module.h"
/* Build25480438's armoury renderer has two underbarrel paths. 139A220
 * queues an extra weapon when the CWC+C0 entity has no component1 model
 * reference. 139B4D0 only replaces/removes subunits tracked by its own
 * preview object; its slot1 branch requires that same component1 lookup.
 * GP31 is a complete weapon, unlike native grips, so it has no such row.
 * Supply a BORROWED, immutable model-reference row at ONLY those two UI
 * call sites. No table insert, entity mutation, destruction or frame hook.
 * All other callers, including gameplay, tail-call the original unchanged.
 * The native lookup preserves RCX and other registers beyond the C ABI.
 * UI paint additions affect ONLY the caller's temporary composed CWC row.
 * They copy the selected main-body paint to the existing GP31 MWeapon slot.
 * Both variants retain the accepted identical GP31 model; no added parts.
 * The assembly saves all volatile argument/scratch/XMM registers around the
 * helper; native callers and gameplay retain the original lookup contract. */
typedef struct PreviewModel {uint64_t model;float scale;uint32_t pad;} PreviewModel;
/* */
__attribute__((used)) static uintptr_t preview_native,preview_queue_return,preview_replace_return;
__attribute__((used)) static const PreviewModel preview_models[2]={{0x0cef9da5f925bfc1ull,1.0f,0},{0x0cef9da5f925bfc1ull,1.0f,0}};
__attribute__((used)) static unsigned char fixed_ready[2];
static const uint64_t fixed_hosts[]={0x5acc800c4bf09dd2ull,0xaddf5209ce78015dull};
static const PreviewModel fixed_models[]={{0x5477f55c4d894653ull,1.f,0},{0x2e5df05510a30c81ull,1.f,0}};
typedef uint64_t (*PreviewComposeFn)(const void*,uint64_t,void*);
static PreviewComposeFn preview_compose_next;
__attribute__((used)) static volatile uintptr_t preview_compose_returns[3];
static uint32_t u32(const unsigned char* p){uint32_t x;memcpy(&x,p,4);return x;}
static uint64_t u64(const unsigned char* p){uint64_t x;memcpy(&x,p,8);return x;}
static unsigned char* material(unsigned char* group,uint32_t name){
 for(unsigned i=0;i<10;i++)if(u32(group+40*i)==name)return group+40*i;
 return NULL;
}
static void paint_entry(unsigned char* group,const unsigned char* source,uint32_t name){
 if(!source)return;unsigned char* target=material(group,name);if(!target)target=material(group,0);if(!target)return;
 memcpy(target,source,40);memcpy(target,&name,4);
}
__attribute__((used,noinline)) static const PreviewModel* preview_paint(unsigned char* scratch,uint64_t key){
 for(unsigned i=0;i<2;i++)if(fixed_ready[i]&&key==fixed_models[i].model)return &fixed_models[i];
 unsigned wp=key==0x776c8ab4b7e7f0d4ull;
 if(!scratch||u64(scratch+192)!=key)return &preview_models[wp];
 unsigned char* underbarrel=NULL;unsigned char* empty=NULL;
 for(unsigned i=0;i<10;i++){
  unsigned char* group=scratch+600+408*i;
  if(u32(group)==1){underbarrel=group;break;}
  if(!u32(group)){int zero=1;for(unsigned j=4;j<408;j++)if(group[j]){zero=0;break;}if(zero&&!empty)empty=group;}
 }
 const unsigned char* body=material(scratch+200,0x7c4a4a11u);
 if(!underbarrel&&body&&empty){uint32_t slot=1;memcpy(empty,&slot,4);underbarrel=empty;}
 if(underbarrel){
  paint_entry(underbarrel+8,body,0x7c4a4a11u);
 }
 return &preview_models[wp];
}
/* The same reviewed three-argument composition function used by Royal's
 * accepted legacy_visuals.c. Paint-only updates skip the model lookup bridge,
 * so synchronize AFTER native/other-mod composition, before the UI reads its
 * temporary result. Restrict all writes to these three armory callers and GP
 * keys; gameplay, other models and the owning CWC/delta rows pass unchanged. */
__attribute__((noinline)) static uint64_t preview_compose(const void* list,uint64_t base,void* out){
 uintptr_t caller=(uintptr_t)__builtin_return_address(0);
 uint64_t result=preview_compose_next(list,base,out);
 // Integral launchers keep the manufacturer's private model after the native
 // donor deltas. Only the temporary composed output changes, as with MAR-10.
 if((result&0xff)&&out)for(unsigned i=0;i<2;i++)if(fixed_ready[i]&&base==fixed_hosts[i]){
  memcpy((unsigned char*)out+192,&fixed_models[i].model,8);
  const uint32_t kind=2;memcpy((unsigned char*)out+4852,&kind,4);
 }
 if((result&0xff)&&out&&(caller==preview_compose_returns[0]||caller==preview_compose_returns[1]||caller==preview_compose_returns[2])){
  pack_side_preview_paint(base,out);
  uint64_t key=u64((const unsigned char*)out+192);
  if(key==0x219c835d6ab0ca92ull||key==0x776c8ab4b7e7f0d4ull)preview_paint((unsigned char*)out,key);
 }
 return result;
}
__attribute__((naked,noinline,used)) static void* preview_lookup(uint64_t key __attribute__((unused))){
 __asm__ volatile(
  "movabs $0x219c835d6ab0ca92, %rax\n"
  "cmp %rax, %rcx\n"
  "je 1f\n"
  "movabs $0x776c8ab4b7e7f0d4, %rax\n"
  "cmp %rax, %rcx\n"
  "je 1f\n"
  "movabs $0x5477f55c4d894653, %rax\n"
  "cmp %rax, %rcx\n"
  "jne 5f\ncmpb $0,fixed_ready(%rip)\nje 3f\njmp 1f\n"
  "5: movabs $0x2e5df05510a30c81, %rax\n"
  "cmp %rax, %rcx\n"
  "jne 3f\ncmpb $0,fixed_ready+1(%rip)\nje 3f\n"
  "1: mov (%rsp), %rax\n"
  "cmp preview_queue_return(%rip), %rax\n"
  "je 2f\n"
  "cmp preview_replace_return(%rip), %rax\n"
  "jne 3f\n"
  "2: sub $200,%rsp\n"
  "mov %rcx,32(%rsp)\nmov %rdx,40(%rsp)\nmov %r8,48(%rsp)\nmov %r9,56(%rsp)\nmov %r10,64(%rsp)\nmov %r11,72(%rsp)\n"
  "movdqu %xmm0,80(%rsp)\nmovdqu %xmm1,96(%rsp)\nmovdqu %xmm2,112(%rsp)\nmovdqu %xmm3,128(%rsp)\nmovdqu %xmm4,144(%rsp)\nmovdqu %xmm5,160(%rsp)\n"
  "lea -0x10(%rbp),%rcx\n"
  "cmp preview_queue_return(%rip),%rax\n"
  "je 4f\nlea -0xb0(%rbp),%rcx\n"
  "4: mov 32(%rsp),%rdx\ncall preview_paint\n"
  "movdqu 80(%rsp),%xmm0\nmovdqu 96(%rsp),%xmm1\nmovdqu 112(%rsp),%xmm2\nmovdqu 128(%rsp),%xmm3\nmovdqu 144(%rsp),%xmm4\nmovdqu 160(%rsp),%xmm5\n"
  "mov 32(%rsp),%rcx\nmov 40(%rsp),%rdx\nmov 48(%rsp),%r8\nmov 56(%rsp),%r9\nmov 64(%rsp),%r10\nmov 72(%rsp),%r11\n"
  "add $200,%rsp\nret\n"
  "3: jmp *preview_native(%rip)\n"
 );
}
static int preview_installed;
int pack_preview_ready(const HfApi* api,HfMod* owner){
 if(preview_installed)return 1;
 size_t size=0;uintptr_t game=api->module_base("game.dll",&size);
 static const unsigned char lookup_pin[]={0x48,0x85,0xc9,0x74,0x5c,0x48,0x8b,0x05,0x6c,0x8e,0xf7,0x02,0x44,0x8b,0xc1,0x4c,0x8b,0x90,0x80,0x24,0xf1,0x00};
 static const unsigned char queue_pin[]={0xe8,0x17,0x8a,0x15,0xff,0x48,0x85,0xc0,0x48,0x0f,0x44};
 static const unsigned char replace_pin[]={0xe8,0xea,0x76,0x15,0xff,0x48,0x85,0xc0,0x74,0x2b,0x4c,0x39,0x38};
 unsigned char code[32];
 if(!game||size<0x139ba3eu||!api->hook_ex||!api->component_record||!api->read_code)return 0;
 const uintptr_t offsets[]={0x4f3120u,0x139a704u,0x139ba31u};
 const void* pins[]={lookup_pin,queue_pin,replace_pin};
 const size_t sizes[]={sizeof lookup_pin,sizeof queue_pin,sizeof replace_pin};
 for(unsigned i=0;i<3;i++)if(api->read_code(game+offsets[i],code,sizes[i])||memcmp(code,pins[i],sizes[i]))return 0;
 static const unsigned char compose_head[]={0x40,0x53,0x55,0x48,0x81,0xec,0xf8,0,0,0,0x48,0x8b,0x05};
 static const unsigned char compose_tail[]={0x48,0x33,0xc4,0x48,0x89,0x84,0x24,0xe0,0,0,0,0x48,0x8b,0xd9,0x49};
 if(api->read_code(game+0x50eee0u,code,32)||memcmp(code,compose_head,sizeof compose_head)||memcmp(code+17,compose_tail,sizeof compose_tail))return 0;
 static const uintptr_t compose_calls[]={0x139a6efu,0x139aeb2u,0x139b7abu};
 static const unsigned char compose_pins[3][8]={{0xe8,0xec,0x47,0x17,0xff,0x48,0x8b,0x8d},{0xe8,0x29,0x40,0x17,0xff,0x8b,0xbd,0xa8},{0xe8,0x30,0x37,0x17,0xff,0x41,0x8b,0xc5}};
 for(unsigned i=0;i<3;i++){
  if(api->read_code(game+compose_calls[i],code,8)||memcmp(code,compose_pins[i],8))return 0;
  preview_compose_returns[i]=game+compose_calls[i]+5;
 }
 const uint64_t entities[]={0x219c835d6ab0ca92ull,0x776c8ab4b7e7f0d4ull};
 for(unsigned i=0;i<2;i++){
  uint32_t n=0;uint64_t model=0;uintptr_t row=api->component_record("UnitComponentData",entities[i],&n);
  if(!row||n!=136||api->read(row,&model,8)||model!=preview_models[i].model)return 0;
 }
 for(unsigned i=0;i<2;i++){
  uint32_t n=0;uint64_t model=0;uintptr_t row=api->component_record("UnitComponentData",fixed_models[i].model,&n);
  fixed_ready[i]=row&&n==136&&!api->read(row,&model,8)&&model==fixed_models[i].model;
 }
 preview_queue_return=game+0x139a709u;preview_replace_return=game+0x139ba36u;
 if(!preview_compose_next&&(api->hook_ex(owner,game+0x50eee0u,(void*)preview_compose,(void**)&preview_compose_next,200)||!preview_compose_next))return 0;
 if(!preview_native&&(api->hook_ex(owner,game+0x4f3120u,(void*)preview_lookup,(void**)&preview_native,100)||!preview_native))return 0;
 preview_installed=1;api->log(owner,"GP31 preview: model/paint bridge retained; fixed Legacy Grenadier %u and Insinuator %u private-model bridges enabled; owning records unchanged",fixed_ready[0],fixed_ready[1]);return 1;
}
