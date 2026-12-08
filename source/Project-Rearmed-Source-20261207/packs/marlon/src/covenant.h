#pragma once
#include "hellforge_mod.h"
#define COVENANT_UNIT "trio/rearmed/marlon/covenant/weapon"
#define COVENANT_ENTITY 0xd34c1be9c9a032e5ull
#define COVENANT_ITEM 0xd34c1be9u
#define COVENANT_SHORT_MAGAZINE 0xe74267424b5fc4fdull
#define COVENANT_STANDARD_MAGAZINE 0x678e5a85184be5c9ull
#define COVENANT_DRUM_MAGAZINE 0x8afaa0758b40b89full
#define COVENANT_SCOPE_2X 0xe370746eb647bf1eull
int marlon_covenant_init(const HfApi*,HfMod*);

#define COVENANT_HELLDIVER_PAINT 0x07116e01u

int marlon_covenant_side_ready(void);
