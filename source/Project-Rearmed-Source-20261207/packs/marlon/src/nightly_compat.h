#pragma once
/* PR498 owns the frame and native UI bounds. Our code reads its published
 * capability instead of patching a second copy of the screen layout.
 * A missing/partial declaration always retains the original64-card bound. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "hellforge_mod.h"
static inline unsigned rc_json_uint(const char* text,const char* field){
 const char* p=strstr(text,field);if(!p)return 0;p+=strlen(field);
 while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
 if(*p++!=':')return 0;while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
 if(*p<'0'||*p>'9')return 0;unsigned v=0;
 while(*p>='0'&&*p<='9'){if(v>1000000u)return 0;v=v*10u+(unsigned)(*p++-'0');}
 while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
 return *p==','||*p=='}'?v:0;
}
static inline unsigned rc_limit_from_metadata(const char* text){return rc_json_uint(text,"\"customizeCards\"")==127u?127u:64u;}
static inline int rc_read_menu_metadata(const HfApi* hf,HfMod* mod,char* out,size_t capacity){
 if(!hf||hf->size<offsetof(HfApi,logs_folder)+sizeof hf->logs_folder||!hf->logs_folder||capacity<2)return 0;
 const char* folder=hf->logs_folder(mod);if(!folder)return 0;
 char path[4096];wchar_t wide[4096];int n=snprintf(path,sizeof path,"%s/registered-items.json",folder);
 if(n<0||(size_t)n>=sizeof path||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,4096))return 0;
 FILE* f=_wfopen(wide,L"rb");if(!f)return 0;size_t got=fread(out,1,capacity-1,f);int ok=!ferror(f)&&got>0;fclose(f);out[got]=0;return ok;
}
static inline unsigned rc_customization_limit(const HfApi* hf,HfMod* mod){
 static SRWLOCK lock=SRWLOCK_INIT;static unsigned value=64;static ULONGLONG next;
 AcquireSRWLockExclusive(&lock);
 ULONGLONG now=GetTickCount64();
 if(value!=127u&&now>=next){char text[2048];next=now+1000;if(rc_read_menu_metadata(hf,mod,text,sizeof text))value=rc_limit_from_metadata(text);}
 unsigned result=value;ReleaseSRWLockExclusive(&lock);return result;
}
static inline void rc_nightly_note(const HfApi* hf,HfMod* mod){
 char text[2048];unsigned catalogue=0,cards=rc_customization_limit(hf,mod);
 if(rc_read_menu_metadata(hf,mod,text,sizeof text)){
  const char* capacity=strstr(text,"\"capacity\"");if(capacity)catalogue=rc_json_uint(capacity,"\"items\"");
 }
 if(hf&&hf->log)hf->log(mod,"Rearmed nightly compatibility: customization limit=%u (127 only when loader declares it); catalogue capacity=%u (0=not declared at this check); models/stats/choices unchanged",cards,catalogue);
}
