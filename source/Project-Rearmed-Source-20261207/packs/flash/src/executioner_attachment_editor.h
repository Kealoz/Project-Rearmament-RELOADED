#pragma once
#include "hellforge_mod.h"
int executioner_attachment_editor_init(const HfApi*,HfMod*);
int executioner_attachment_editor_ready(void);

uint32_t executioner_attachment_editor_item(uint32_t weapon,uint32_t original);

uint32_t executioner_attachment_editor_base(uint32_t item);
