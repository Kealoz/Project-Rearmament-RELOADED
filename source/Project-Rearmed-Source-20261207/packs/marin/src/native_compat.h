#pragma once
#include "hellforge_mod.h"
int rc_set_weapon_class(const HfApi*,uint64_t,uint64_t,uint32_t);
int rc_remove_weapon_trait(const HfApi*,uint64_t,uint32_t,uint32_t);
int rc_restore_round_feed_behavior(const HfApi*,uint64_t,uint64_t);
#include "hellforge_mod.h"
int rc_set_penetration_trait(const HfApi*,uint64_t,uint32_t,uint32_t);
typedef struct RcFeedPatch {uint32_t offset,before,after;} RcFeedPatch;
int rc_apply_private_feed(const HfApi*,uint64_t,const char*,const RcFeedPatch*,size_t);

int rc_set_hud_sprite(const HfApi*,uint64_t,uint64_t);

int rc_add_weapon_trait(const HfApi*,uint64_t,uint32_t,uint32_t);

int rc_restore_private_projectile(const HfApi*,uint64_t,uint64_t,uint32_t);
uintptr_t rc_loadout_row(const HfApi*,uint64_t,uint32_t);
