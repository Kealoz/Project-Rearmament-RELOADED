#pragma once
#include "hellforge_mod.h"
/* Link the factory 2x in the private menu; bounded 4x-template fallback.
 * No hooks/native writes.
 * 1=patched,2=already present,0=waiting or an unexpected layout. */
int royal_factory_scope_menu(const HfApi*,HfMod*,unsigned,uint32_t,uint32_t,uint32_t,uint32_t);
/* Correct the SDK-generated optic effect's model only.1=changed,2=already correct. */
int royal_factory_scope_model(const HfApi*,HfMod*,uint32_t,uint32_t,uint64_t);
