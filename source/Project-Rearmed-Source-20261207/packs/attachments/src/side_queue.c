#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "side_module.h"
__attribute__((used)) static uintptr_t side_preview_queue_next;
__attribute__((naked,noinline,used)) static void side_preview_queue(void){
 __asm__ volatile(
  "sub $200,%rsp\n"
  "mov %rcx,32(%rsp)\nmov %rdx,40(%rsp)\nmov %r8,48(%rsp)\nmov %r9,56(%rsp)\nmov %r10,64(%rsp)\nmov %r11,72(%rsp)\n"
  "movdqu %xmm0,80(%rsp)\nmovdqu %xmm1,96(%rsp)\nmovdqu %xmm2,112(%rsp)\nmovdqu %xmm3,128(%rsp)\nmovdqu %xmm4,144(%rsp)\nmovdqu %xmm5,160(%rsp)\n"
  "mov %r8,%rcx\nmov 240(%rsp),%rdx\nmov 248(%rsp),%r8d\nlea 176(%rsp),%r9\ncall pack_side_preview_queue\nmov %rax,48(%rsp)\nmov 176(%rsp),%rax\nmov %rax,240(%rsp)\n"
  "movdqu 80(%rsp),%xmm0\nmovdqu 96(%rsp),%xmm1\nmovdqu 112(%rsp),%xmm2\nmovdqu 128(%rsp),%xmm3\nmovdqu 144(%rsp),%xmm4\nmovdqu 160(%rsp),%xmm5\n"
  "mov 32(%rsp),%rcx\nmov 40(%rsp),%rdx\nmov 48(%rsp),%r8\nmov 56(%rsp),%r9\nmov 64(%rsp),%r10\nmov 72(%rsp),%r11\n"
  "add $200,%rsp\njmp *side_preview_queue_next(%rip)\n"
 );
}

int pack_side_queue_install(const HfApi* api,HfMod* owner){if(side_preview_queue_next)return 1;size_t size=0;uintptr_t game=api->module_base("game.dll",&size);if(!game||size<0x139a240||!api->code_matches(game+0x139a220,"48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57"))return 0;return api->hook_ex(owner,game+0x139a220,(void*)side_preview_queue,(void**)&side_preview_queue_next,300)==0&&side_preview_queue_next;}
