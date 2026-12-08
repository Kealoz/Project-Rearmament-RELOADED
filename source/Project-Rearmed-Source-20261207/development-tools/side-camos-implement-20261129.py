from pathlib import Path
P=Path('projects/rearmed-side-camos-20261129');S=P/'attachments/src'
(S/'side_paint.h').write_text(r'''#pragma once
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
 uint64_t models[2];memcpy(models,row+144,16);uint32_t aliases[10]{},count=0;
 for(unsigned side=0;side<2;side++){uint32_t a[5];unsigned n=side_paint_slots(models[side],a);for(unsigned j=0;j<n;j++){unsigned k=0;for(;k<count&&aliases[k]!=a[j];k++){}if(k==count)aliases[count++]=a[j];}}
 if(!count)return 0;
 unsigned char* group=0;unsigned char* empty=0;
 for(unsigned i=0;i<10;i++){unsigned char* g=row+600+408*i;uint32_t slot;memcpy(&slot,g,4);if(slot==5){group=g;break;}if(!slot&&!empty)empty=g;}
 if(!group)group=empty;if(!group)return 0;
 unsigned char copy[408];memcpy(copy,group,408);uint32_t slot=5;memcpy(copy,&slot,4);unsigned char body[40];side_body_paint(row,body);
 for(unsigned i=0;i<count;i++){unsigned char* dest=0;unsigned char* free=0;for(unsigned j=0;j<10;j++){unsigned char* e=copy+8+40*j;uint32_t name;memcpy(&name,e,4);if(name==aliases[i]){dest=e;break;}if(!name&&!free)free=e;}if(!dest)dest=free;if(!dest)return 0;memcpy(dest,body,40);memcpy(dest,&aliases[i],4);}
 memcpy(group,copy,408);return 1;
}
'''.replace('uint32_t aliases[10]{}','uint32_t aliases[10]={0}'))
f=S/'preview.c';t=f.read_text();t=t.replace('#include "pack.h"','#include "pack.h"\n#include "side_module.h"');needle='  uint64_t key=u64((const unsigned char*)out+192);';assert needle in t;t=t.replace(needle,'  pack_side_preview_paint(base,out);\n'+needle);f.write_text(t)
f=S/'side_module.h';t=f.read_text().replace('int pack_side_init','int pack_side_preview_paint(uint64_t,void*);\nint pack_side_init');f.write_text(t)
f=S/'side_module.cpp';t=f.read_text().replace('#include "side_defs.inc"','#include "side_defs.inc"\n#include "side_paint.h"');t+='\nextern "C" int pack_side_preview_paint(uint64_t host,void* row){return row&&rail_ready&&rail_host_nodes(host)&&rail_published(uint32_t(host>>32))?side_preview_paint(static_cast<unsigned char*>(row)):0;}\n';f.write_text(t)
# Equipped paint is applied only to validated children, through the native per-unit material API.
f=S/'side_runtime.inc';t=f.read_text().replace('bool waiting=false;','bool waiting=false; unsigned char paint[40]{};');needle='#include "side_controls.inc"';assert needle in t
t=t.replace(needle,r'''using RailPaintFn=void(*)(const void*,uint32_t);
RailPaintFn rail_paint_next=nullptr;
void rail_paint_child(const RailLive& fit,unsigned side){
 if(!rail_paint_next||!fit.child[side]||!fit.kind[side])return;
 const auto d=uintptr_t(rail_descriptor(fit.child[side]));uint64_t resource=0;uint32_t id=0,unit=0;
 const uint64_t expected=rail_models_for(fit.resource)[fit.kind[side]];
 if(!d||!read(d,resource)||resource!=expected||!read(d+8,id)||id!=fit.child[side]||!read(d+12,unit)||!unit||!rail_unit(unit))return;
 uint32_t aliases[5];const unsigned n=side_paint_slots(expected,aliases);
 for(unsigned i=0;i<n;i++){unsigned char paint[40];memcpy(paint,fit.paint,40);memcpy(paint,&aliases[i],4);rail_paint_next(paint,unit);}
}
void rail_paint_apply(const void* paint,uint32_t unit){
 rail_paint_next(paint,unit);unsigned char snapshot[40];uint32_t name=0;
 if(!paint||!read(uintptr_t(paint),snapshot,sizeof snapshot))return;memcpy(&name,snapshot,4);if(name!=0x7c4a4a11)return;
 for(auto& fit:rail_live)if(fit.id&&fit.unit==unit&&rail_published(uint32_t(fit.resource>>32))){
  const auto d=uintptr_t(rail_descriptor(fit.id));uint64_t resource=0;uint32_t id=0,current=0;
  if(!d||!read(d,resource)||resource!=fit.resource||!read(d+8,id)||id!=fit.id||!read(d+12,current)||current!=unit)continue;
  if(memcmp(fit.paint,snapshot,40)){memcpy(fit.paint,snapshot,40);for(unsigned side=0;side<2;side++)rail_paint_child(fit,side);}
 }
}
#include "side_controls.inc"''')
needle=' fit->id=id;fit->resource=resource;';assert needle in t;t=t.replace(needle,' unsigned char paint_row[600]{};if(read(row,paint_row,sizeof paint_row))side_body_paint(paint_row,fit->paint);\n'+needle)
t=t.replace('fit.child[side]=made;','fit.child[side]=made;rail_paint_child(fit,side);')
needle=' return install_rail_controls(owner,game);';assert needle in t;t=t.replace(needle,r''' if(api->code_matches(game+0x6eb330,"40 57 41 56 48 83 EC 28 83 39 00 8B FA 4C 8B F1")&&api->code_matches(game+0x6eb429,"48 8B 05 D8 AE C3 02 4C 8B C3 BA 68 29 66 7E")){
  if(api->hook_ex(owner,game+0x6eb330,reinterpret_cast<void*>(rail_paint_apply),reinterpret_cast<void**>(&rail_paint_next),200))rail_paint_next=nullptr;
 }
 api->log(owner,"Side module native paint bridge: %s",rail_paint_next?"installed":"unavailable");
 return install_rail_controls(owner,game);''')
f.write_text(t)
print('Implemented isolated side paint candidate')
