#pragma once
#include "hellforge_mod.h"
int marlon_menus_init(const HfApi*,HfMod*);
void marlon_menus_reset(void);
void marlon_menus_prepare(uint32_t,HfSet*,size_t);
int marlon_menu_ready(const HfApi*,HfMod*,uint32_t,uint64_t,uint64_t);
