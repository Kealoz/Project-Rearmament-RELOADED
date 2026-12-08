#pragma once
#include "hellforge_mod.h"
#ifdef __cplusplus
extern "C" {
#endif
int pack_side_preview_paint(uint64_t,void*);
int pack_side_init(const HfApi*,HfMod*);
unsigned pack_side_defaults(uint32_t,uint32_t*,unsigned);
unsigned pack_side_choices(uint32_t,uint32_t,uint32_t*,unsigned);
uint32_t pack_side_list_mask(uint32_t,uint32_t);
uint64_t pack_side_preview_queue(uint64_t,const void*,uint32_t,const void**);
#ifdef __cplusplus
}
#endif
