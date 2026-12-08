#pragma once
typedef struct FlashExtraAttachment {uint32_t base,id;const char* name;uint32_t weapons[3];unsigned count;uint64_t unit;} FlashExtraAttachment;
static const FlashExtraAttachment flash_extras[]={
{0x4672a011u,0x7c48bd75u,"armscompanies/flash/standard/holographic",{0x703760d5u,0x4ba32610u,0x8fef7bd4u},3u,0ull},
{0xe8c28b34u,0x9a83aa82u,"armscompanies/flash/standard/reflex",{0x8fef7bd4u},1u,0ull},
{0x322a9233u,0xf6ba05c0u,"armscompanies/flash/standard/scope_2x",{0x8fef7bd4u},1u,0ull},
{0xbf35eff8u,0xb6db5c50u,"armscompanies/flash/standard/angled",{0x703760d5u,0x4ba32610u},2u,0ull},
{0xd9a3531eu,0xf7171c08u,"armscompanies/flash/standard/laser_light",{0x703760d5u,0x4ba32610u},2u,0ull},
{0xdf7e8e38u,0x4e50c937u,"armscompanies/flash/shredder/magazine/short",{0x4ba32610u},1u,0x07ba8611f7e09c4bull},
{0x73ca1b5eu,0xdd50a26cu,"armscompanies/flash/shredder/magazine/standard",{0x4ba32610u},1u,0x6a81b821ba407949ull},
{0x71fbef8cu,0xe5242973u,"armscompanies/flash/shredder/magazine/extended",{0x4ba32610u},1u,0x6ebb97af49f1a5c3ull},
{0xdf4f1322u,0xbf6b9746u,"armscompanies/flash/shredder/magazine/drum",{0x4ba32610u},1u,0xb459a97290de54c0ull},
};
#define FLASH_EXTRA_COUNT (sizeof flash_extras/sizeof flash_extras[0])
#define FLASH_HOLO_ID 0x7c48bd75u
static inline int flash_extra_applies(unsigned i,uint32_t w){for(unsigned j=0;j<flash_extras[i].count;j++)if(flash_extras[i].weapons[j]==w)return 1;return 0;}
static inline uint32_t flash_menu_host_bit(uint32_t w){return w==0x66931737u?16u:w==0xe8cf84e9u?1u:w==0x703760d5u?2u:w==0x4ba32610u?4u:w==0x8fef7bd4u?8u:0u;}

static inline int flash_retired_mag(uint32_t w,uint32_t id){return w==0x4ba32610u&&(id==0x71fbef8cu||id==0xe5242973u);}
