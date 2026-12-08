#include "hellforge_mod.h"
/* Existing registration/animation fixtures do not mock native hook services.
 * The real hook/log/UI contract is exercised separately, for each pack. */
int rearmed_menu_safety_init(const HfApi* api,HfMod* mod){(void)api;(void)mod;return 1;}
