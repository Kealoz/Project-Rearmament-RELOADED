#include <assert.h>
#include <stdio.h>
#include "../src/preview.c"
__attribute__((used)) static uint64_t observed[20];
__attribute__((used)) static unsigned native_calls;
__attribute__((used)) static unsigned char composed[4872];
__attribute__((used)) static const uint64_t vector[2]={0x1122334455667788ull,0x8877665544332211ull};
__attribute__((naked,noinline)) static void* original(uint64_t key __attribute__((unused))){__asm__ volatile("incl native_calls(%rip)\nmov $0x12345678,%eax\nret\n");}
/* Exercise the real production assembly, not a C mirror. Set every volatile
 * argument/scratch register and XMM0..5 before entering it; record on return. */
__attribute__((naked,noinline)) static void probe(uint64_t key __attribute__((unused)),unsigned mode __attribute__((unused))){
 __asm__ volatile(
 "push %rbp\nsub $32,%rsp\n"
 "lea 1f(%rip),%rax\n"
 "cmp $1,%edx\nje 2f\ncmp $2,%edx\nje 3f\njmp 4f\n"
 "2: mov %rax,preview_queue_return(%rip)\nlea composed+0x10(%rip),%rbp\njmp 4f\n"
 "3: mov %rax,preview_replace_return(%rip)\nlea composed+0xb0(%rip),%rbp\n"
 "4: mov $0x1234,%edx\nmov $0x2345,%r8d\nmov $0x3456,%r9d\nmov $0x4567,%r10d\nmov $0x5678,%r11d\n"
 "movdqu vector(%rip),%xmm0\nmovdqa %xmm0,%xmm1\nmovdqa %xmm0,%xmm2\nmovdqa %xmm0,%xmm3\nmovdqa %xmm0,%xmm4\nmovdqa %xmm0,%xmm5\n"
 "call preview_lookup\n"
 "1: mov %rax,observed(%rip)\nmov %rcx,observed+8(%rip)\nmov %rdx,observed+16(%rip)\nmov %r8,observed+24(%rip)\nmov %r9,observed+32(%rip)\nmov %r10,observed+40(%rip)\nmov %r11,observed+48(%rip)\n"
 "movdqu %xmm0,observed+64(%rip)\nmovdqu %xmm1,observed+80(%rip)\nmovdqu %xmm2,observed+96(%rip)\nmovdqu %xmm3,observed+112(%rip)\nmovdqu %xmm4,observed+128(%rip)\nmovdqu %xmm5,observed+144(%rip)\n"
 "add $32,%rsp\npop %rbp\nret\n");
}
static int bad_pin,bad_model,hooks;
static uint64_t composed_original(const void* l,uint64_t b,void* o){(void)l;(void)b;(void)o;return 1;}static uint64_t model=0x0cef9da5f925bfc1ull;
static uintptr_t module(const char* name,size_t* n){assert(!strcmp(name,"game.dll"));*n=0x4000000;return 0x10000000;}
static int read_mem(uintptr_t p,void* out,size_t n){
 for(unsigned i=0;i<2;i++)if(p==(uintptr_t)&fixed_models[i].model){memcpy(out,&fixed_models[i].model,n);return 0;}
 if(p==(uintptr_t)&preview_models[1].model){memcpy(out,&preview_models[1].model,n);return 0;}
 if(p==(uintptr_t)&model){memcpy(out,&model,n);return 0;}
 static const unsigned char lookup[]={0x48,0x85,0xc9,0x74,0x5c,0x48,0x8b,0x05,0x6c,0x8e,0xf7,0x02,0x44,0x8b,0xc1,0x4c,0x8b,0x90,0x80,0x24,0xf1,0};
 static const unsigned char queue[]={0xe8,0x17,0x8a,0x15,0xff,0x48,0x85,0xc0,0x48,0x0f,0x44};
 static const unsigned char replace[]={0xe8,0xea,0x76,0x15,0xff,0x48,0x85,0xc0,0x74,0x2b,0x4c,0x39,0x38};
 if(p==0x1050eee0){const unsigned char head[32]={0x40,0x53,0x55,0x48,0x81,0xec,0xf8,0,0,0,0x48,0x8b,0x05,0,0,0,0,0x48,0x33,0xc4,0x48,0x89,0x84,0x24,0xe0,0,0,0,0x48,0x8b,0xd9,0x49};memcpy(out,head,n);return 0;}
 static const unsigned char calls[3][8]={{0xe8,0xec,0x47,0x17,0xff,0x48,0x8b,0x8d},{0xe8,0x29,0x40,0x17,0xff,0x8b,0xbd,0xa8},{0xe8,0x30,0x37,0x17,0xff,0x41,0x8b,0xc5}};
 const uintptr_t sites[]={0x1139a6ef,0x1139aeb2,0x1139b7ab};for(unsigned i=0;i<3;i++)if(p==sites[i]){memcpy(out,calls[i],n);return 0;}
 const void* b=p==0x104f3120?lookup:p==0x1139a704?queue:p==0x1139ba31?replace:NULL;assert(b);memcpy(out,b,n);if(bad_pin)((unsigned char*)out)[0]^=1;return 0;
}
static uintptr_t record(const char* name,uint64_t key,uint32_t* n){assert(!strcmp(name,"UnitComponentData"));for(unsigned i=0;i<2;i++)if(key==fixed_models[i].model){*n=136;return(uintptr_t)&fixed_models[i].model;}assert(key==0x219c835d6ab0ca92ull||key==0x776c8ab4b7e7f0d4ull);*n=bad_model?135:136;return(uintptr_t)(key==0x776c8ab4b7e7f0d4ull?&preview_models[1].model:&model);}
static int hook(HfMod* m,uintptr_t p,void* detour,void** next,int32_t priority){(void)m;hooks++;if(p==0x1050eee0){assert(detour==(void*)preview_compose&&priority==200);*next=(void*)composed_original;return 0;}assert(p==0x104f3120&&detour==(void*)preview_lookup&&priority==100);*next=(void*)original;return 0;}

static void quiet(HfMod* m,const char* text,...){(void)m;(void)text;}
int main(void){
 HfApi a={0};a.module_base=module;a.read=read_mem;a.read_code=read_mem;a.component_record=record;a.hook_ex=hook;a.log=quiet;
 bad_pin=1;assert(!pack_preview_ready(&a,NULL)&&!hooks);bad_pin=0;bad_model=1;assert(!pack_preview_ready(&a,NULL)&&!hooks);bad_model=0;
 model=9;assert(!pack_preview_ready(&a,NULL)&&!hooks);model=0x0cef9da5f925bfc1ull;
 assert(pack_preview_ready(&a,NULL)&&hooks==2);assert(pack_preview_ready(&a,NULL)&&hooks==2);
 const uint64_t keys[]={0x219c835d6ab0ca92ull,0x776c8ab4b7e7f0d4ull,0,0x411c4fd07740a7ddull,0x02cd7321cd8445f5ull};
 for(unsigned mode=0;mode<3;mode++)for(unsigned i=0;i<5;i++){
  preview_queue_return=1;preview_replace_return=2;unsigned before=native_calls;memset(composed,0,sizeof composed);memcpy(composed+192,&keys[i],8);probe(keys[i],mode);
  int own=i<2&&mode;assert(observed[0]==(own?(uintptr_t)&preview_models[i]:0x12345678));assert(native_calls==before+!own);
  assert(observed[1]==keys[i]&&observed[2]==0x1234&&observed[3]==0x2345&&observed[4]==0x3456&&observed[5]==0x4567&&observed[6]==0x5678);
  for(unsigned j=0;j<6;j++)assert(observed[8+2*j]==vector[0]&&observed[9+2*j]==vector[1]);
 }
 assert(preview_models[0].model==model&&preview_models[0].scale==1.0f&&preview_models[0].pad==0);
 for(unsigned fixed=0;fixed<2;fixed++)for(unsigned enabled=0;enabled<2;enabled++)for(unsigned mode=0;mode<3;mode++){
  fixed_ready[fixed]=(unsigned char)enabled;preview_queue_return=1;preview_replace_return=2;unsigned before=native_calls;
  memset(composed,0x57,sizeof composed);unsigned char saved[4872];memcpy(saved,composed,sizeof saved);probe(fixed_models[fixed].model,mode);
  const int own=enabled&&mode;assert(observed[0]==(own?(uintptr_t)&fixed_models[fixed]:0x12345678)&&native_calls==before+!own);
  assert(!memcmp(saved,composed,sizeof saved));assert(observed[1]==fixed_models[fixed].model&&observed[6]==0x5678);
  for(unsigned j=0;j<6;j++)assert(observed[8+2*j]==vector[0]&&observed[9+2*j]==vector[1]);
 }
 memset(composed,0,sizeof composed);uint64_t key=keys[1];memcpy(composed+192,&key,8);uint32_t main_name=0x7c4a4a11,slot=1,att=0x32090dd1;uint64_t body_lut=1234,att_lut=5678;
 memcpy(composed+200,&main_name,4);memcpy(composed+208,&body_lut,8);memcpy(composed+600,&slot,4);memcpy(composed+608,&att,4);memcpy(composed+616,&att_lut,8);
 unsigned char before_paint[4872];memcpy(before_paint,composed,sizeof composed);preview_paint(composed,key);
 assert(u64(material(composed+608,main_name)+8)==body_lut);assert(u64(material(composed+608,att)+8)==att_lut);
 assert(!memcmp(composed,before_paint,600)&&!memcmp(composed+1008,before_paint+1008,sizeof composed-1008));
 unsigned char once[4872];memcpy(once,composed,sizeof once);preview_paint(composed,key);assert(!memcmp(once,composed,sizeof once));
 puts("PASS: real assembly adapter; both private GP31 keys at both UI callers; native/zero/non-UI pass-through; RCX/RDX/R8-R11/XMM0-5 preservation; model/code gates and one-time install");return 0;
}
