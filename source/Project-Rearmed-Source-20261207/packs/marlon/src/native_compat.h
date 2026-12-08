#pragma once
#include "hellforge_mod.h"
int rc_set_penetration_trait(const HfApi*,uint64_t,uint32_t,uint32_t);
typedef struct RcFeedPatch {uint32_t offset,before,after;} RcFeedPatch;
int rc_apply_private_feed(const HfApi*,uint64_t,const char*,const RcFeedPatch*,size_t);

typedef struct RcModelRemap {uint64_t from,to;} RcModelRemap;
int rc_remap_model_records(const HfApi*,uint64_t,const RcModelRemap*,size_t);
const char* rc_model_binding_failure(void);
int rc_set_loadout_category(const HfApi*,uint64_t,uint32_t,uint32_t);

int rc_set_hud_sprite(const HfApi*,uint64_t,uint64_t);

int rc_set_weapon_class(const HfApi*,uint64_t,uint64_t,uint32_t);
int rc_fit_warden_sidearm(const HfApi*,uint64_t);
int rc_add_explosive_trait(const HfApi*,uint64_t,uint32_t);

int rc_set_incendiary_trait(const HfApi*,uint64_t,uint32_t);

int rc_clear_designation(const HfApi*,uint64_t);

int rc_fit_swp_reload_pose(const HfApi*,uint64_t);

int rc_fit_liberator_fps(const HfApi*,uint64_t);
uintptr_t rc_loadout_row(const HfApi*,uint64_t,uint32_t);
