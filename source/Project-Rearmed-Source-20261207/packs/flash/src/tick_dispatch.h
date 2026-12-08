#pragma once
#include "hellforge_mod.h"
/* Inspired by SoA's grouped updates (Beezle). One SDK registration per pack;
 * no shared DLL ownership, process-global hub or fallback engine hook. */
int rearmed_tick_add(const HfApi*,HfMod*,HfTickCallback,void*);
int rearmed_tick_start(const HfApi*,HfMod*);
