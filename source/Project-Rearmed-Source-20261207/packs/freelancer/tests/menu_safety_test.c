#include <assert.h>
#include <stdio.h>
#include "menu_safety.c"
static unsigned calls,opens,logs,hooks;static int bad_pin,refuse,ui_refuse;static HfApi test_api;
static uint8_t root[112];static int game_loaded;static unsigned events,native_lookups;static HfEventCallback loaded_callback;
static int onfn(HfMod* m,HfEvent e,HfEventCallback cb,void* user){(void)m;assert(e==HF_EVENT_GAME_LOADED&&cb&&!user);events++;loaded_callback=cb;return 0;}
static const char good[]="09:45:21.974 state moves: package slots at P+0x4d9cde4, room for 1024; catalogue at P+0x4da2df0, room for 40960 items; state 8508 KB larger, 1824 sites\n";
static const char bad[]="09:45:49.033 state moves: the game state was already allocated: its arrays stay\n";
static uint8_t* original(uint32_t weapon){assert(weapon);calls++;return root;}
static const char* folder(HfMod* mod){(void)mod;return "work/freelancer-standard-20261126/test-log";}
static void logfn(HfMod* mod,const char* text,...){(void)mod;assert(text);logs++;}
static uintptr_t modulefn(const char* name,size_t* bytes){assert(game_loaded);assert(!strcmp(name,"game.dll"));*bytes=0x4000000;return 0x10000000;}
static uintptr_t functionfn(HfMod* mod,const char* name){(void)mod;assert(game_loaded);native_lookups++;assert(!strcmp(name,"MasteryPackageOf"));return 0x111f4f00;}
static int readfn(uintptr_t address,void* bytes,size_t n){assert(address==0x111f4f00&&n==sizeof mastery_pin);memcpy(bytes,mastery_pin,n);if(bad_pin)((unsigned char*)bytes)[0]^=1;return 0;}
static int hookfn(HfMod* mod,uintptr_t at,void* detour,void** next,int32_t priority){(void)mod;assert(at==0x111f4f00&&detour==(void*)safety_package&&priority==1000);hooks++;if(refuse)return 1;*next=(void*)original;return 0;}
static int openfn(HfMod* mod,const char* xaml,uint32_t kind){(void)mod;assert(kind==HF_UI_OVERLAY&&strstr(xaml,"Catalogue has failed to load, please restart your game")&&strstr(xaml,"IsHitTestVisible=\"False\""));opens++;return ui_refuse?0:1;}
static void text(const char* s){FILE* f=fopen("work/freelancer-standard-20261126/test-log/modloader.log","wb");assert(f);assert(fwrite(s,1,strlen(s),f)==strlen(s));fclose(f);}
static void reset(void){safety_state=0;safety_reported=0;InterlockedExchange(&safety_notice_shown,0);calls=opens=0;}
int main(void){
 CreateDirectoryA("work/freelancer-standard-20261126/test-log",NULL);test_api.on=onfn;test_api.logs_folder=folder;test_api.log=logfn;test_api.module_base=modulefn;test_api.function=functionfn;test_api.read_code=readfn;test_api.hook_ex=hookfn;test_api.ui_open=openfn;
 assert(!rearmed_menu_safety_init(NULL,NULL));bad_pin=1;
 assert(rearmed_menu_safety_init(&test_api,NULL)&&events==1&&!hooks&&!native_lookups&&!game_loaded);
 assert(rearmed_menu_safety_init(&test_api,NULL)&&events==1);game_loaded=1;loaded_callback(NULL,HF_EVENT_GAME_LOADED,NULL);assert(!hooks&&!safety_next);
 bad_pin=0;refuse=1;loaded_callback(NULL,HF_EVENT_GAME_LOADED,NULL);assert(hooks==1&&!safety_next);
 refuse=0;loaded_callback(NULL,HF_EVENT_GAME_LOADED,NULL);assert(hooks==2&&safety_next);loaded_callback(NULL,HF_EVENT_GAME_LOADED,NULL);assert(hooks==2);

 assert(safety_line(good,strlen(good))==1&&safety_line(bad,strlen(bad))==-1);assert(!safety_line("mod: state moves: room for 40960 items",37));
 reset();DeleteFileW(safety_log);assert(!safety_package(safety_items[0])&&!calls&&!opens);assert(safety_package(0xaa035309)==root&&calls==1);assert(!safety_package(safety_items[0])&&!opens);
 /* A transient unreadable/unconfirmed log may recover, rather than latching an error. */
 text(good);assert(safety_package(safety_items[0])==root&&calls==2&&safety_state==1);
 reset();text(bad);for(unsigned i=0;i<sizeof safety_items/sizeof *safety_items;i++)assert(!safety_package(safety_items[i]));assert(!calls&&opens==1&&safety_state==-1);text(good);assert(!safety_package(safety_items[0]));
 reset();text("09:45:00.000 some-mod: state moves: package slots at P+0, room for 1024; catalogue at P+0, room for 40960 items; state whatever\n");assert(!safety_package(safety_items[0])&&safety_state==0);
 reset();text(good);assert(safety_package(safety_items[0])==root&&!opens&&calls==1);
 reset();char both[1024];snprintf(both,sizeof both,"%s%s",good,bad);text(both);assert(!safety_package(safety_items[0])&&safety_state==-1);
 reset();FILE* f=fopen("work/freelancer-standard-20261126/test-log/modloader.log","wb");assert(f);for(unsigned i=0;i<4088;i++)fputc('x',f);fputc('\n',f);fputs(good,f);fclose(f);assert(safety_package(safety_items[0])==root);
 reset();f=fopen("work/freelancer-standard-20261126/test-log/modloader.log","wb");assert(f);for(unsigned i=0;i<8192;i++)fputc('x',f);fputc('\n',f);fputs(bad,f);fclose(f);assert(!safety_package(safety_items[0])&&safety_state==-1);
 reset();text(bad);ui_refuse=1;assert(!safety_package(safety_items[0])&&opens==1);ui_refuse=0;assert(!safety_package(safety_items[0])&&opens==2);assert(!safety_package(safety_items[0])&&opens==2);
 printf("PASS: %u private IDs blocked on late expansion, native/foreign pass-through, healthy pointer preserved, unknown recovery, failure latch, once-only native UI, retry, malformed/split/overlong logs, pinned hook and init refusal\n",(unsigned)(sizeof safety_items/sizeof *safety_items));return 0;
}
