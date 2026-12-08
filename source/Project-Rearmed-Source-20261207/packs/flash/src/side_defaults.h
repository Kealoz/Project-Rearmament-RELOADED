#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
static inline unsigned rearmed_side_defaults(uint32_t weapon,uint32_t* out,unsigned capacity){
 typedef unsigned (*Defaults)(uint32_t,uint32_t*,unsigned);
 HMODULE module=GetModuleHandleW(L"rearmed_attachments.dll");
 Defaults fn=module?(Defaults)(void*)GetProcAddress(module,"rearmed_side_defaults_v1"):NULL;
 if(!fn)return 0;unsigned count=fn(weapon,out,capacity);return count<=capacity?count:0;
}
