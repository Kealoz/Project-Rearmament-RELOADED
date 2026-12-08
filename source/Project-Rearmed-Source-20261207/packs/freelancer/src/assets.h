#pragma once
#include "hellforge_mod.h"
/* Game thread only. 1=all required unit resources resident;0=still waiting.
 * Native container refusals are logged once; a stat match never substitutes
 * for resource readiness. No unit is spawned by this checker. */
int freelancer_assets_ready(const HfApi*,HfMod*);
