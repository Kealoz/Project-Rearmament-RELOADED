#include "tick_dispatch.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "icons.h"
#include "native_compat.h"
typedef struct RearmedIcon {uint64_t entity,sprite;const char* title;} RearmedIcon;
#include "icons_generated.h"
#include "legacy_tokens.h"
enum { PATH_SIZE=4096,PACK_LIMIT=8,FILE_LIMIT=64*1024*1024,ICON_COUNT=sizeof icons/sizeof *icons };
typedef HANDLE (WINAPI *RearmedOpenFile)(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
typedef struct EditorPart {char id[96],basename[160];wchar_t root[PATH_SIZE],input[PATH_SIZE],output[PATH_SIZE],redirect[PATH_SIZE];int ready;} EditorPart;
static const HfApi* api;static HfMod* owner;static RearmedOpenFile next_open;
static wchar_t editor_file[PATH_SIZE],session_file[PATH_SIZE],catalog_from[PATH_SIZE],catalog_to[PATH_SIZE],editor_root[PATH_SIZE],logs_root[PATH_SIZE];
static volatile LONG catalog_used;static int catalog_state;
static int (*next_content)(HfMod*,uint32_t,HfContent*);
static SRWLOCK cache_lock=SRWLOCK_INIT;static int cache_state;
static unsigned char bound[ICON_COUNT];static int pending;static ULONGLONG began,next_tick;
static int wide_small(const char* value,wchar_t* out,size_t count){return value&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value,-1,out,(int)count)>0;}
static int wide(const char* value,wchar_t* out){return value&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value,-1,out,PATH_SIZE)>0;}
static int path(wchar_t* out,const wchar_t* root,const wchar_t* suffix){size_t n=wcslen(root),m=wcslen(suffix);if(n+m>=PATH_SIZE)return 0;memcpy(out,root,n*sizeof *out);memcpy(out+n,suffix,(m+1)*sizeof *out);return 1;}
static const wchar_t* plain(const wchar_t* p){return !wcsncmp(p,L"\\\\?\\",4)?p+4:p;}
static int equal_path(const wchar_t* a,const wchar_t* b){
    a=plain(a);b=plain(b);
    while(*a&&*b){wchar_t x=*a++,y=*b++;if(x==L'/')x=L'\\';if(y==L'/')y=L'\\';if(x>=L'A'&&x<=L'Z')x+=32;if(y>=L'A'&&y<=L'Z')y+=32;if(x!=y)return 0;}
    return !*a&&!*b;
}
static int exists(const wchar_t* p){DWORD a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
static int rearmed_id(const char* id){return id&&(!strncmp(id,"trio.rearmed.",13)||!strncmp(id,"arsenal.rearmed.",16)||!strncmp(id,"armscompanies.",14));}
/* New IDs end in .rearmed; use the company segment for distinct F8 files. */
static int editor_part_name(const char* id,char* out,size_t capacity){
    if(!id||!out||!capacity)return 0;
    const char* suffix=strrchr(id,'.');int n;
    if(!strncmp(id,"armscompanies.",14)&&suffix&&suffix>id+14&&!strcmp(suffix,".rearmed"))
        n=snprintf(out,capacity,"rearmed-%.*s-editor-pages.json",(int)(suffix-(id+14)),id+14);
    else{suffix=suffix?suffix+1:id;n=snprintf(out,capacity,"rearmed-%s-editor-pages.json",suffix);}
    return n>=0&&(size_t)n<capacity;
}
static unsigned char* read_file(const wchar_t* filename,size_t* bytes){
    FILE* f=_wfopen(filename,L"rb");if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long n=ftell(f);rewind(f);
    if(n<2||n>FILE_LIMIT){fclose(f);return NULL;}
    unsigned char* b=(unsigned char*)malloc((size_t)n);if(!b){fclose(f);return NULL;}
    int ok=fread(b,1,(size_t)n,f)==(size_t)n;fclose(f);if(!ok){free(b);return NULL;}*bytes=(size_t)n;return b;
}
static int hfic(const unsigned char* b,size_t size,uint32_t* count){
    uint32_t version=0,n=0;if(size<12||memcmp(b,"HFIC",4))return 0;memcpy(&version,b+4,4);memcpy(&n,b+8,4);
    if(version!=2||n>100000)return 0;
    size_t at=12;
    for(uint32_t i=0;i<n;i++){
        if(at+2>size)return 0;uint8_t kind=b[at],len=b[at+1];at+=2;
        if(kind>8||at+len+5>size)return 0;at+=len;uint16_t w=0,h=0;memcpy(&w,b+at,2);memcpy(&h,b+at+2,2);uint8_t channels=b[at+4];at+=5;
        if(!w||!h||w>1024||h>1024||(channels!=1&&channels!=4))return 0;
        size_t pixels=(size_t)w*h*channels;if(pixels>size-at)return 0;at+=pixels;
    }
    if(at!=size)return 0;*count=n;return 1;
}
static unsigned char* read_next(const wchar_t* filename,size_t* bytes){
    HANDLE f=next_open(filename,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return NULL;LARGE_INTEGER length;DWORD got=0;
    if(!GetFileSizeEx(f,&length)||length.QuadPart<2||length.QuadPart>FILE_LIMIT){CloseHandle(f);return NULL;}
    unsigned char* b=(unsigned char*)calloc((size_t)length.QuadPart+1,1);if(!b){CloseHandle(f);return NULL;}
    int ok=ReadFile(f,b,(DWORD)length.QuadPart,&got,NULL)&&got==(DWORD)length.QuadPart;CloseHandle(f);
    if(!ok){free(b);return NULL;}*bytes=(size_t)length.QuadPart;return b;
}
static int write_file(const wchar_t* filename,const unsigned char* bytes,size_t size){FILE* f=_wfopen(filename,L"wb");if(!f)return 0;int ok=fwrite(bytes,1,size,f)==size;fclose(f);return ok;}
static int merge_cache(void){
    /* Read through the next hook so other icon mods' additions compose. */
    HANDLE f=next_open(editor_file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;LARGE_INTEGER length;DWORD got=0;
    if(!GetFileSizeEx(f,&length)||length.QuadPart<12||length.QuadPart>FILE_LIMIT){CloseHandle(f);return 0;}
    size_t size=(size_t)length.QuadPart;unsigned char* merged=(unsigned char*)malloc(size);if(!merged){CloseHandle(f);return 0;}
    int ok=ReadFile(f,merged,(DWORD)size,&got,NULL)&&got==size;CloseHandle(f);uint32_t count=0;
    if(!ok||!hfic(merged,size,&count)){free(merged);return 0;}
    unsigned added=0,packs=0;
    for(unsigned i=0;i<1024&&packs<PACK_LIMIT;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(owner,i,&info))break;
        if(!info.loaded||!rearmed_id(info.id))continue;
        wchar_t root[PATH_SIZE],file[PATH_SIZE];if(!wide(info.folder,root)||!path(file,root,L"\\rearmed-editor-icons.hfic"))continue;
        size_t n=0;unsigned char* b=read_file(file,&n);uint32_t entries=0;
        if(!b)continue;
        if(hfic(b,n,&entries)&&entries<=512-added&&size+n-12<=FILE_LIMIT){
            unsigned char* resized=(unsigned char*)realloc(merged,size+n-12);
            if(!resized){free(b);free(merged);return 0;}merged=resized;
            memcpy(merged+size,b+12,n-12);size+=n-12;count+=entries;added+=entries;packs++;
        }
        free(b);
    }
    if(!added){free(merged);return 0;}
    memcpy(merged+8,&count,4);FILE* out=_wfopen(session_file,L"wb");ok=out&&fwrite(merged,1,size,out)==size;if(out)fclose(out);free(merged);
    if(ok)api->log(owner,"Rearmed editor icons: %u weapon masks from %u pack(s) appended to session-local cache; installed editor unchanged",added,packs);
    return ok;
}
static EditorPart parts[PACK_LIMIT];static unsigned part_count;
static int prepare_view(EditorPart* p){
    size_t size=0;unsigned char* raw=read_file(p->input,&size);if(!raw)return 0;
    char* text=(char*)calloc(size+1,1);if(!text){free(raw);return 0;}memcpy(text,raw,size);free(raw);
    wchar_t metadata_path[PATH_SIZE];size_t meta_size=0;unsigned char* meta=NULL;
    if(path(metadata_path,p->root,L"\\rearmed-editor-tokens.tsv"))meta=read_file(metadata_path,&meta_size);
    unsigned token_count=0;char* metadata=NULL;
    if(meta){metadata=(char*)calloc(meta_size+1,1);if(metadata)memcpy(metadata,meta,meta_size);free(meta);}
    for(unsigned pass=0;pass<2;pass++){
        char* line=pass==0?metadata:NULL;
        size_t legacy_count=sizeof legacy_tokens/sizeof *legacy_tokens;
        for(size_t index=0;pass==0?line!=NULL:index<legacy_count;index++){
            const char* token=NULL;const char* name=NULL;unsigned kind=0;
            if(pass==0){
                char* next=strchr(line,'\n');if(next)*next++=0;char* tab=strchr(line,'\t');
                if(tab){*tab++=0;char* second=strchr(tab,'\t');if(second){*second++=0;token=line;kind=(unsigned)strtoul(tab,NULL,10);name=second;char* cr=strchr(second,'\r');if(cr)*cr=0;}}
                line=next;
            }else{token=legacy_tokens[index].token;kind=legacy_tokens[index].kind;name=legacy_tokens[index].name;}
            if(!token||!name||!*token||!strstr(text,token))continue;
            uint64_t id=api->find?api->find(kind,name):0;
            if(!id){api->log(owner,"Rearmed F8: %s cannot resolve %s; its automatic page stays available",p->id,name);free(metadata);free(text);return 0;}
            char value[32];snprintf(value,sizeof value,"%llu",(unsigned long long)id);size_t t=strlen(token),v=strlen(value);char* at;
            while((at=strstr(text,token))!=NULL){
                size_t prefix=(size_t)(at-text),new_size=size-t+v;if(new_size>FILE_LIMIT){free(metadata);free(text);return 0;}
                char* next=(char*)malloc(new_size+1);if(!next){free(metadata);free(text);return 0;}
                memcpy(next,text,prefix);memcpy(next+prefix,value,v);memcpy(next+prefix+v,at+t,size-prefix-t+1);free(text);text=next;size=new_size;
            }
            token_count++;
        }
    }
    int ok=!strchr(text,'@')&&write_file(p->output,(unsigned char*)text,size);free(metadata);free(text);
    if(ok)api->log(owner,"Rearmed F8: %s private view prepared (%u dynamic references)",p->id,token_count);return ok;
}
static int discover_parts(void){
    part_count=0;
    for(unsigned i=0;i<1024&&part_count<PACK_LIMIT;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(owner,i,&info))break;
        if(!info.loaded||!rearmed_id(info.id)||!info.folder)continue;
        EditorPart p={0};if(!wide(info.folder,p.root))continue;
        const wchar_t* basename=L"\\rearmed-editor-template.json";
        if(!path(p.input,p.root,basename)||!exists(p.input)){
            if(strstr(info.id,"royal"))basename=L"\\royal-editor-template.json";
            else if(strstr(info.id,"freelancer"))basename=L"\\freelancer-editor-template.json";
            else continue;
            if(!path(p.input,p.root,basename)||!exists(p.input))continue;
        }
        snprintf(p.id,sizeof p.id,"%s",info.id);
        if(!editor_part_name(info.id,p.basename,sizeof p.basename))continue;wchar_t name[160];
        if(!wide_small(p.basename,name,160))continue;
        wchar_t tail[164];tail[0]=L'\\';wcscpy(tail+1,name);
        if(!path(p.redirect,editor_root,tail)||!path(p.output,logs_root,tail))continue;
        if(!prepare_view(&p))continue;p.ready=1;parts[part_count++]=p;
    }
    return part_count!=0;
}
/* Add a navigation entry only to the session-local index when the optional
 * attachment fragment is present. Installed editor files remain unchanged. */
static int attachment_nav(unsigned char** bytes,size_t* size){
 int present=0;for(unsigned i=0;i<part_count;i++)if(!strcmp(parts[i].id,"armscompanies.zz-attachments.rearmed"))present=1;
 if(!present||strstr((char*)*bytes,"\"attachments\""))return 1;
 char* member=strstr((char*)*bytes,"\"categories\"");char* bracket=member?strchr(member,'['):NULL;
 const char nav[]="{\"id\":\"attachments\",\"label\":\"Rearmed Attachments\",\"group\":\"WEAPONS\"}";
 char add[512];size_t at=0;int n=0;
 if(bracket){char* next=bracket+1;while(*next==' '||*next=='\r'||*next=='\n'||*next=='\t')next++;at=(size_t)(bracket-(char*)*bytes)+1;n=snprintf(add,sizeof add,"%s%s",nav,*next==']'?"":",");}
 else{char* root=strchr((char*)*bytes,'{');if(!root)return 0;at=(size_t)(root-(char*)*bytes)+1;n=snprintf(add,sizeof add,"\"categories\":[%s],",nav);}
 if(n<0||(size_t)n>=sizeof add)return 0;unsigned char* out=(unsigned char*)malloc(*size+(size_t)n+1);if(!out)return 0;
 memcpy(out,*bytes,at);memcpy(out+at,add,(size_t)n);memcpy(out+at+n,*bytes+at,*size-at);*size+=(size_t)n;out[*size]=0;free(*bytes);*bytes=out;return 1;
}
static int merge_catalog(void){
    size_t size=0;unsigned char* bytes=read_next(catalog_from,&size);if(!bytes)return 0;
    char* files=strstr((char*)bytes,"\"files\"");char* bracket=files?strchr(files,'['):NULL;
    if(!bracket||!discover_parts()){free(bytes);return 0;}
    char insert[2048]={0};size_t n=0;
    for(unsigned i=0;i<part_count;i++){int add=snprintf(insert+n,sizeof insert-n,"%s\"%s\"",i?",":"",parts[i].basename);if(add<0||(size_t)add>=sizeof insert-n){free(bytes);return 0;}n+=(size_t)add;}
    char* old=bracket+1;while(*old==' '||*old=='\r'||*old=='\n'||*old=='\t')old++;
    if(*old!=']')insert[n++]=',';
    size_t at=(size_t)(bracket-(char*)bytes)+1;unsigned char* merged=(unsigned char*)malloc(size+n+1);
    if(!merged){free(bytes);return 0;}memcpy(merged,bytes,at);memcpy(merged+at,insert,n);memcpy(merged+at+n,bytes+at,size-at);
    size_t merged_size=size+n;merged[merged_size]=0;int ok=attachment_nav(&merged,&merged_size)&&write_file(catalog_to,merged,merged_size);free(merged);free(bytes);return ok;
}
static int content_for_editor(HfMod* mod,uint32_t index,HfContent* out){
    int ok=next_content(mod,index,out);if(!ok||!catalog_used||!api->mod_id||!out->mod)return ok;
    const char* id=api->mod_id(mod);if(!id||strcmp(id,"hellforge.editor")||(out->kind!=HF_KIND_ITEM&&out->kind!=HF_KIND_STRATAGEM))return ok;
    for(unsigned i=0;i<part_count;i++)if(parts[i].ready&&!strcmp(parts[i].id,out->mod)){out->kind=HF_KIND_ENTITY;break;}
    return ok;
}
static HANDLE WINAPI open_file(LPCWSTR filename,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES security,DWORD creation,DWORD flags,HANDLE template_file){
    if(filename&&(access&GENERIC_READ)&&!(access&GENERIC_WRITE)&&creation==OPEN_EXISTING){
        if(*catalog_from&&equal_path(filename,catalog_from)){
            AcquireSRWLockExclusive(&cache_lock);if(!catalog_state)catalog_state=merge_catalog()?1:-1;int redirect=catalog_state==1;ReleaseSRWLockExclusive(&cache_lock);
            if(redirect){HANDLE f=next_open(catalog_to,access,share,security,creation,flags,template_file);if(f!=INVALID_HANDLE_VALUE){InterlockedExchange(&catalog_used,1);return f;}}
        }else if(*editor_file&&equal_path(filename,editor_file)){
            AcquireSRWLockExclusive(&cache_lock);if(!cache_state)cache_state=merge_cache()?1:-1;int redirect=cache_state==1;ReleaseSRWLockExclusive(&cache_lock);
            if(redirect){HANDLE f=next_open(session_file,access,share,security,creation,flags,template_file);if(f!=INVALID_HANDLE_VALUE)return f;}
        }else for(unsigned i=0;i<part_count;i++)if(parts[i].ready&&equal_path(filename,parts[i].redirect))return next_open(parts[i].output,access,share,security,creation,flags,template_file);
    }
    return next_open(filename,access,share,security,creation,flags,template_file);
}
static void install_bridge(HfMod* mod){
    if(!api->mods||!api->mod_id||!api->logs_folder||!api->hook_ex||!api->content)return;
    const char* own=api->mod_id(mod);if(!own)return;const char* leader=own;int editor_loaded=0;
    for(unsigned i=0;i<1024;i++){
        HfModInfo info={0};info.size=sizeof info;if(!api->mods(mod,i,&info))break;if(!info.id||!info.folder)continue;
        if(!strcmp(info.id,"hellforge.editor")){wide(info.folder,editor_root);editor_loaded=info.loaded;}
        if(!rearmed_id(info.id))continue;
        wchar_t root[PATH_SIZE],file[PATH_SIZE];if(!wide(info.folder,root)||!path(file,root,L"\\rearmed-editor-icons.hfic")||!exists(file))continue;
        if(strcmp(info.id,leader)<0)leader=info.id;
    }
    if(strcmp(own,leader)){api->log(mod,"Rearmed F8: shared editor provider %s",leader);return;}
    if(!*editor_root||!wide(api->logs_folder(mod),logs_root))return;
    if(!path(editor_file,editor_root,L"\\game-icons.bin")||!path(session_file,logs_root,L"\\rearmed-game-icons.bin")||
       !path(catalog_from,editor_root,L"\\editor-catalog.json")||!path(catalog_to,logs_root,L"\\rearmed-editor-catalog.json"))return;
    if(api->hook_ex(mod,(uintptr_t)api->content,(void*)content_for_editor,(void**)&next_content,120)){*catalog_from=0;return;}
    uintptr_t target=(uintptr_t)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"CreateFileW");
    if(!target||api->hook_ex(mod,target,(void*)open_file,(void**)&next_open,120)){api->log(mod,"Rearmed F8: file bridge unavailable; automatic pages retained");return;}
    if(editor_loaded)api->log(mod,"Rearmed F8: editor initialized before provider; cold-launch with updated packs required");
    else api->log(mod,"Rearmed F8: one provider composes enabled manufacturer pages/icons; installed editor files unchanged");
}
static void ready(HfMod* mod,HfEvent event,void* user){(void)mod;(void)event;(void)user;memset(bound,0,sizeof bound);pending=1;began=GetTickCount64();next_tick=0;}
static void tick(HfMod* mod,float dt,void* user){
    (void)dt;(void)user;if(!pending)return;ULONGLONG now=GetTickCount64();if(now<next_tick)return;next_tick=now+250;
    if(now-began>90000){pending=0;api->log(mod,"Rearmed HUD: private icon binding timed out; retain session logs");return;}
    unsigned done=0;for(unsigned i=0;i<ICON_COUNT;i++){if(!bound[i])bound[i]=(unsigned char)rc_set_hud_sprite(api,icons[i].entity,icons[i].sprite);done+=bound[i]!=0;}
    if(done==ICON_COUNT){pending=0;api->log(mod,"Rearmed HUD: all %u private sprite bindings verified; polling stopped",done);}
}
int rearmed_editor_init(const HfApi* hf,HfMod* mod){api=hf;owner=mod;install_bridge(mod);return hf->on(mod,HF_EVENT_ENTITIES_READY,ready,NULL)||!rearmed_tick_add(hf,mod,tick,NULL);}
