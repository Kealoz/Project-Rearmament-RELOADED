#pragma once
#include <stdint.h>
#include <string.h>
/* Exact private material aliases; the lens/emitter aliases are deliberately absent. */
static unsigned side_paint_slots(uint64_t model,uint32_t* out){
 const uint32_t flash[]={0x103d6a47,0x2456901e,0x0868edb9,0xfc609a0c,0x803411d8};
 const uint32_t laser[]={0x37cb1ebd,0x0fa25644,0x48c5896a,0xfc609a0c,0x803411d8};
 if(model==0x098d37dfa9b3f957ull||model==0x1edb27a44ac2de20ull){out[0]=0x32090dd1;return 1;}
 const uint32_t* a=model==0x762a710b5e6136afull?flash:model==0xcaeb2bed8fdb2744ull?laser:0;
 if(!a)return 0;memcpy(out,a,sizeof flash);return 5;
}
static void side_body_paint(const unsigned char* row,unsigned char* paint){
 memset(paint,0,40);for(unsigned i=0;i<10;i++){uint32_t name=0;memcpy(&name,row+200+40*i,4);if(name==0x7c4a4a11){memcpy(paint,row+200+40*i,40);break;}}
}
/* Atomic temporary-preview update. Keep the native magazine's own entries. */
static int side_preview_paint(unsigned char* row){
 uint64_t models[2];memcpy(models,row+144,16);uint32_t aliases[10]={0},count=0;
 for(unsigned side=0;side<2;side++){uint32_t a[5];unsigned n=side_paint_slots(models[side],a);for(unsigned j=0;j<n;j++){unsigned k=0;for(;k<count&&aliases[k]!=a[j];k++){}if(k==count)aliases[count++]=a[j];}}
 if(!count)return 0;
 unsigned char* group=0;unsigned char* empty=0;
 for(unsigned i=0;i<10;i++){unsigned char* g=row+600+408*i;uint32_t slot;memcpy(&slot,g,4);if(slot==5){group=g;break;}if(!slot&&!empty)empty=g;}
 if(!group)group=empty;if(!group)return 0;
 unsigned char copy[408];memcpy(copy,group,408);uint32_t slot=5;memcpy(copy,&slot,4);unsigned char body[40];side_body_paint(row,body);
 for(unsigned i=0;i<count;i++){unsigned char* dest=0;unsigned char* free=0;for(unsigned j=0;j<10;j++){unsigned char* e=copy+8+40*j;uint32_t name;memcpy(&name,e,4);if(name==aliases[i]){dest=e;break;}if(!name&&!free)free=e;}if(!dest)dest=free;if(!dest)return 0;memcpy(dest,body,40);memcpy(dest,&aliases[i],4);}
 memcpy(group,copy,408);return 1;
}
