#include "attachment_editor.h"
#include "crusher_attachments.h"
#include "flash_extras.h"
#include "executioner_attachment_editor.h"
uint32_t flash_attachment_editor_base(uint32_t id){for(unsigned i=0;i<2;i++)if(crusher_attachments[i].id==id)return crusher_attachments[i].base;for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++)if(flash_extras[i].id==id)return flash_extras[i].base;return executioner_attachment_editor_base(id);}
uint32_t flash_attachment_editor_item(uint32_t weapon,uint32_t id){if(weapon==0xe8cf84e9u)for(unsigned i=0;i<2;i++)if(crusher_attachments[i].base==id)return crusher_attachments[i].id;for(unsigned i=0;i<FLASH_EXTRA_COUNT;i++)if(flash_extra_applies(i,weapon)&&flash_extras[i].base==id)return flash_extras[i].id;return executioner_attachment_editor_item(weapon,id);}
