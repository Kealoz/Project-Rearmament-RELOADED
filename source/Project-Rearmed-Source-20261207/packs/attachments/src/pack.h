#pragma once

#include "hellforge_mod.h"
int pack_label_ready(const HfApi*,HfMod*);
void pack_label_refresh(uint32_t);
void pack_label_assembled(uint32_t,uint64_t,unsigned);
int pack_delta_init(const HfApi*,HfMod*);
int pack_delta_ready(void);
unsigned pack_choices(uint32_t,uint32_t,uint32_t*,unsigned);
int pack_menu_init(const HfApi*,HfMod*);
void pack_menu_reset(void);
int pack_published(void);

int pack_behavior_ready(const HfApi*,HfMod*);

typedef struct RearmedEffectHost {uint32_t item;uint64_t key;unsigned slot;int profile;} RearmedEffectHost;
unsigned pack_effect_hosts(RearmedEffectHost*,unsigned);

int pack_preview_ready(const HfApi*,HfMod*);

int pack_delta_ergo(const uint64_t*,unsigned,float,float*);
int pack_delta_horizontal(const uint64_t*,unsigned,float,float*);

int pack_child_guard_ready(const HfApi*,HfMod*);
int pack_flashlight_guard_ready(const HfApi*,HfMod*);

int pack_delta_fast_reload(const uint64_t*,unsigned,float*);
