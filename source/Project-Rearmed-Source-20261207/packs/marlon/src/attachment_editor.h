#pragma once
#include "hellforge_mod.h"
int marlon_attachment_editor_init(const HfApi*,HfMod*);
int marlon_attachment_editor_ready(void);

uint32_t marlon_attachment_editor_item(uint32_t weapon,uint32_t original);

uint32_t marlon_attachment_editor_base(uint32_t item);
