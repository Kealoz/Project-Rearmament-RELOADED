#pragma once
/* Optional attachment provider. No owning mastery pointers cross the ABI. */
typedef unsigned (*RearmedOptionalChoices)(uint32_t,uint32_t,uint32_t*,unsigned);
static unsigned rearmed_optional_choices(uint32_t weapon,uint32_t mask,uint32_t* items,unsigned capacity){
 HMODULE module=GetModuleHandleW(L"rearmed_attachments.dll");
 RearmedOptionalChoices fn=module?(RearmedOptionalChoices)(void*)GetProcAddress(module,"rearmed_attachment_choices_v1"):NULL;
 if(!fn)return 0;unsigned count=fn(weapon,mask,items,capacity);return count<=capacity?count:0;
}
