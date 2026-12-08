#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdint.h>
#include "menu_safety.h"
#include "hellforge_functions.h"
#include "mastery_pin.h"
#include "menu_safety_items.h"
/* Protect the native builder's existing NULL-mastery exit. No catalogue writes,
 * fake descriptors, attachment changes, saved-layout edits or frame callback.
 * AttachmentItemById/content enumeration are NOT backend admission checks.
 * The session's own loader log is used to detect the reviewed late-StateMoves
 * failure, not a different session's files or the existence of SDK definitions. */
static const HfApi* safety_api;
static HfMod* safety_owner;
static HfFn_MasteryPackageOf safety_next;
static wchar_t safety_log[4096];
static SRWLOCK safety_lock=SRWLOCK_INIT;
static int safety_state,safety_reported,safety_registered;
static volatile LONG safety_notice_shown;
static const char safety_xaml[]=
 "<Grid xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" IsHitTestVisible=\"False\">"
 "<Border HorizontalAlignment=\"Center\" VerticalAlignment=\"Top\" Margin=\"24,80,24,0\" MaxWidth=\"760\" Background=\"#F0101214\" BorderBrush=\"#FFFFD400\" BorderThickness=\"0,4,0,0\" Padding=\"28,20\">"
 "<TextBlock Style=\"{StaticResource Body_Medium}\" Foreground=\"White\" TextWrapping=\"Wrap\" TextAlignment=\"Center\" Text=\"Catalogue has failed to load, please restart your game\"/>"
 "</Border></Grid>";
/* Shared through the first loaded protection-enabled DLL, so all four packs
 * show one warning per process. No named global object, file or frame hook. */
HF_MOD_EXPORT int rearmed_catalogue_notice_v1(const HfApi* api,HfMod* mod){
 if(!api||!api->ui_open)return 0;
 if(InterlockedCompareExchange(&safety_notice_shown,1,0))return 1;
 if(api->ui_open(mod,safety_xaml,HF_UI_OVERLAY)<=0){InterlockedExchange(&safety_notice_shown,0);return 0;}
 return 1;
}
static void safety_notice(void){
 static const wchar_t* dlls[]={L"marin_guns.dll",L"marlon_guns.dll",L"royal_guns.dll",L"rearmed_attachments.dll"};
 typedef int(*NoticeFn)(const HfApi*,HfMod*);
 for(unsigned i=0;i<4;i++){
  HMODULE module=GetModuleHandleW(dlls[i]);NoticeFn show=module?(NoticeFn)(uintptr_t)GetProcAddress(module,"rearmed_catalogue_notice_v1"):NULL;
  if(show){show(safety_api,safety_owner);return;}
 }
 rearmed_catalogue_notice_v1(safety_api,safety_owner);
}
static int safety_line(const char* line,size_t n){
 const char* p=line;
 if(n<13||p[2]!=':'||p[5]!=':'||p[8]!='.'||p[12]!=' ')return 0;
 for(unsigned i=0;i<12;i++)if(i!=2&&i!=5&&i!=8&&(p[i]<'0'||p[i]>'9'))return 0;
 p+=13;
 if(!strncmp(p,"state moves: the game state was already allocated: its arrays stay",64))return -1;
 if(!strncmp(p,"state moves: package slots at P+",31)&&strstr(p,"room for 1024; catalogue at P+")&&strstr(p,"room for 40960 items; state "))return 1;
 return 0;
}
static int safety_read_log(void){
 HANDLE f=CreateFileW(safety_log,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return 0;
 char buffer[4096],line[4096];size_t used=0,total=0;int good=0,bad=0,ok=1,overlong=0;DWORD got=0;
 for(;;){
  if(!ReadFile(f,buffer,sizeof buffer,&got,NULL)){ok=0;break;}if(!got)break;
  total+=got;if(total>16u*1024u*1024u){ok=0;break;}
  for(DWORD i=0;i<got;i++){
   if(buffer[i]=='\n'){
    if(!overlong){line[used]=0;int state=safety_line(line,used);if(state<0)bad=1;if(state>0)good=1;}
    used=0;overlong=0;
   }else if(used+1<sizeof line)line[used++]=buffer[i];else overlong=1;
  }
 }
 CloseHandle(f);
 /* Ignore an incomplete final line; never accept a truncated success marker. */
 return bad?-1:ok&&good?1:0;
}
static uint8_t* safety_package(uint32_t weapon){
 unsigned i=0;for(;i<sizeof safety_items/sizeof *safety_items;i++)if(safety_items[i]==weapon)break;
 if(i==sizeof safety_items/sizeof *safety_items)return safety_next(weapon);
 AcquireSRWLockExclusive(&safety_lock);
 if(!safety_state)safety_state=safety_read_log();
 int ready=safety_state==1,failed=safety_state<0;
 if(!ready&&!safety_reported){
  safety_reported=1;
  safety_api->log(safety_owner,"Rearmed menu protection: customization withheld for %08x; %s. No attachment list built. This does not restore rejected items. Retain session logs and restart after the catalogue startup issue is resolved.",weapon,safety_state<0?"HellForge missed catalogue expansion":"catalogue expansion not yet confirmed in this session's loader log");
 }
 ReleaseSRWLockExclusive(&safety_lock);
 if(!ready&&failed)safety_notice();
 return ready?safety_next(weapon):NULL;
}
static int safety_install(void){
 if(safety_next)return 1;
 const HfApi* api=safety_api;HfMod* mod=safety_owner;
 size_t bytes=0;uintptr_t game=api->module_base("game.dll",&bytes),target=api->function(mod,"MasteryPackageOf");unsigned char code[sizeof mastery_pin];
 if(!game||bytes<0x11f4f00u+sizeof code||target!=game+0x11f4f00u||api->read_code(target,code,sizeof code)||memcmp(code,mastery_pin,sizeof code))return 0;
 if(api->hook_ex(mod,target,(void*)safety_package,(void**)&safety_next,1000)||!safety_next)return 0;
 api->log(mod,"Rearmed menu protection installed after GAME_LOADED: %u private loadout/host IDs; unknown or failed catalogue expansion takes the native no-mastery path; other weapons unchanged",(unsigned)(sizeof safety_items/sizeof *safety_items));return 1;
}
static void safety_game_loaded(HfMod* mod,HfEvent event,void* user){
 (void)mod;(void)user;if(event!=HF_EVENT_GAME_LOADED)return;
 if(!safety_install())safety_api->log(safety_owner,"Rearmed menu protection FAILED: reviewed native hook unavailable after GAME_LOADED; do not test customization, retain this session's logs");
}
int rearmed_menu_safety_init(const HfApi* api,HfMod* mod){
 if(safety_registered)return 1;
 if(!api||!api->on||!api->logs_folder||!api->log||!api->module_base||!api->function||!api->read_code||!api->hook_ex)return 0;
 const char* folder=api->logs_folder(mod);if(!folder||!*folder)return 0;
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,folder,-1,safety_log,4096);if(n<=0||n+16>=4096)return 0;
 wcscat(safety_log,L"/modloader.log");safety_api=api;safety_owner=mod;
 /* API callbacks exist at mod_init, but native game functions do not. This
  * event precedes ENTITIES_READY and any armoury interaction. */
 if(api->on(mod,HF_EVENT_GAME_LOADED,safety_game_loaded,NULL))return 0;
 safety_registered=1;return 1;
}
