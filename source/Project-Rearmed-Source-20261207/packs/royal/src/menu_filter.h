#pragma once
#include "hellforge_mod.h"
/* Prune one weapon's private mastery to valid definitions in its slot mask.
 * 1=filtered,2=already valid,0=unexpected/unavailable data. No hooks. */
int royal_filter_native_menu(const HfApi*,HfMod*,uint32_t,uint32_t,uint32_t,uint32_t*);
