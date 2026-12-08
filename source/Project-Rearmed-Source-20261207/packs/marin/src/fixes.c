#include "fixes.h"
#include "native_compat.h"
#include <string.h>
static int complete;
void marin_fixes_reset(void){complete=0;}
int marin_fixes_ready(const HfApi* api,HfMod* mod){
 if(complete)return 1;
 if(!rc_set_weapon_class(api,0xca6c090fdc902efdull,HF_ENTITY_SMG32_REPRIMAND,4)||
    !rc_set_weapon_class(api,0xaddf5209ce78015dull,HF_ENTITY_SMG32_REPRIMAND,4)||
    !rc_set_weapon_class(api,0x4222c1f471fd2672ull,HF_ENTITY_R36_ERUPTOR,7)||
    !rc_set_weapon_class(api,0xe9326b360687d264ull,HF_ENTITY_APW1_ANTIMATERIEL_RIFLE,3)||
    !rc_remove_weapon_trait(api,0xcc610058daaed656ull,0xcc610058u,0x7337dd82u)||
    !rc_remove_weapon_trait(api,0x086b94e6f9a1ebcdull,0x086b94e6u,2097258772u)||
    !rc_add_weapon_trait(api,0x33bf067faa5f4c1bull,0x33bf067fu,1325312028u)||
    !rc_restore_round_feed_behavior(api,0x4222c1f471fd2672ull,HF_ENTITY_GL52_DEESCALATOR))return 0;
 complete=1;
 api->log(mod,"Marin fixes: Ballista classified as a sniper rifle; both Insinuators classified as SMGs; Castigator explosive category and complete native round-feed behavior restored; Reclaimer suppressed label removed. No native records edited.");
 return 1;
}
