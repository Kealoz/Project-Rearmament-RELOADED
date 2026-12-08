#pragma once
#include <stdint.h>
#include "hellforge_mod.h"
/* 0.3.2.10: F8 armory trait slots (LoadoutEntry traits_1..5) on Marlon's own weapons.
 * HellForge refuses set_live there ("the entity has no record of its own"), so Marlon
 * answers those requests itself. The player's picks are a layer over Marlon's own
 * trait setup: Marlon's writers work on the base, the picks stay on top. */
int marlon_traits_editor_init(const HfApi* hf,HfMod* mod);
void marlon_traits_own(uint64_t entity,uint32_t item);
/* For native_compat.c's trait writers, under rc_traits_lock: base_view puts Marlon's own
 * values back into the held slots of a row read from the game; overlay records the new
 * base and puts the player's held picks over it in out. Rows are the 8 u32 of a record. */
void rc_traits_lock(void);
void rc_traits_unlock(void);
void rc_traits_base_view(uint64_t entity,uint32_t row[8]);
void rc_traits_overlay(uint64_t entity,const uint32_t base[8],uint32_t out[8]);
