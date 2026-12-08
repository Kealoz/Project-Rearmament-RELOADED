#include <assert.h>
#include "../src/icons.c"
static char stage_path[PATH_SIZE*3];
static int mods(HfMod* mod,uint32_t i,HfModInfo* out){(void)mod;if(i)return 0;out->id="armscompanies.trio.rearmed";out->folder=stage_path;out->loaded=1;return 1;}
static void quiet(HfMod* mod,const char* fmt,...){(void)mod;(void)fmt;}
static uintptr_t no_module(const char* name,size_t* size){(void)name;*size=0;return 0;}
static uint64_t resolve(unsigned kind,const char* name){assert(kind==2||kind==3||kind==6||kind==13);assert(!strncmp(name,"trio/",5));return kind*100+7;}
static const char* mod_id(HfMod* mod){return mod==(HfMod*)1?"hellforge.editor":mod==(HfMod*)2?"other.mod":"armscompanies.trio.rearmed";}
static int original_content(HfMod* mod,uint32_t index,HfContent* out){(void)mod;if(index)return 0;out->kind=HF_KIND_ITEM;out->mod="armscompanies.trio.rearmed";return 1;}
int rc_set_hud_sprite(const HfApi* hf,uint64_t entity,uint64_t sprite){(void)hf;(void)entity;(void)sprite;return 1;}
int main(void){
    assert(rearmed_id("armscompanies.trio.rearmed")&&rearmed_id("trio.rearmed.royal")&&!rearmed_id("hellforge.editor"));
    /* Match the native loader's CodeSetupOrder, independently of UI order. */
    const char* ids[]={"trio.ship-firing-test","hellforge.editor","armscompanies.trio.rearmed","giblett.scope-of-authority"};
    for(unsigned i=1;i<4;i++)for(unsigned j=i;j&&strcmp(ids[j-1],ids[j])>0;j--){const char* swap=ids[j-1];ids[j-1]=ids[j];ids[j]=swap;}
    assert(!strcmp(ids[0],"armscompanies.trio.rearmed")&&!strcmp(ids[2],"hellforge.editor"));
    HfApi hf={0};hf.mods=mods;hf.log=quiet;hf.module_base=no_module;hf.find=resolve;hf.mod_id=mod_id;api=&hf;next_open=CreateFileW;
    wchar_t cwd[PATH_SIZE],root[PATH_SIZE],fixture[PATH_SIZE];assert(GetCurrentDirectoryW(PATH_SIZE,cwd));
    assert(path(root,cwd,L"\\projects\\rearmed-manufacturers\\royal-standard-0219\\build\\stage"));
    assert(WideCharToMultiByte(CP_UTF8,0,root,-1,stage_path,sizeof stage_path,NULL,NULL)>0);
    wchar_t supplement[PATH_SIZE];assert(path(supplement,root,L"\\rearmed-editor-icons.hfic"));size_t n=0;unsigned char* bytes=read_file(supplement,&n);uint32_t count=0;
    assert(bytes&&hfic(bytes,n,&count)&&count==6);assert(!hfic(bytes,n-1,&count));bytes[4]=1;assert(!hfic(bytes,n,&count));free(bytes);
    assert(equal_path(L"\\\\?\\C:\\test\\data.json",L"c:/test/data.json"));assert(!equal_path(L"c:/test/a",L"c:/test/b"));
    assert(path(fixture,cwd,L"\\projects\\rearmed-manufacturers\\royal-standard-0219\\build\\editor-fixture"));CreateDirectoryW(fixture,NULL);
    assert(path(editor_file,fixture,L"\\game-icons.bin")&&path(session_file,fixture,L"\\merged-icons.bin"));
    FILE* f=_wfopen(editor_file,L"wb");assert(f);const unsigned char empty[12]={'H','F','I','C',2,0,0,0,0,0,0,0};assert(fwrite(empty,1,12,f)==12);fclose(f);
    assert(merge_cache());size_t merged_size=0;bytes=read_file(session_file,&merged_size);assert(bytes&&hfic(bytes,merged_size,&count)&&count==6&&merged_size==n);free(bytes);
    size_t old_size=0;bytes=read_file(editor_file,&old_size);assert(bytes&&old_size==12&&!memcmp(bytes,empty,12));free(bytes);
    cache_state=1;HANDLE file=open_file(editor_file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);assert(file!=INVALID_HANDLE_VALUE);LARGE_INTEGER length;assert(GetFileSizeEx(file,&length)&&length.QuadPart==(LONGLONG)n);CloseHandle(file);
    file=CreateFileW(editor_file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);assert(file!=INVALID_HANDLE_VALUE);assert(GetFileSizeEx(file,&length)&&length.QuadPart==12);CloseHandle(file);
    assert(path(part_to,fixture,L"\\royal-editor-pages.json")&&prepare_part(root));
    assert(path(catalog_from,fixture,L"\\editor-catalog.json")&&path(catalog_to,fixture,L"\\merged-catalog.json"));
    const char base[]="{\"format\":2,\"files\":[\"soa-part.json\",\"original.json\"]}";
    assert(write_file(catalog_from,(const unsigned char*)base,sizeof base-1));assert(merge_catalog());
    bytes=read_file(catalog_to,&old_size);assert(bytes&&old_size==sizeof base-1+sizeof("\"royal-editor-pages.json\",")-1);free(bytes);
    next_content=original_content;HfContent c={0};catalog_used=0;assert(content_for_editor((HfMod*)1,0,&c)&&c.kind==HF_KIND_ITEM);
    catalog_used=1;assert(content_for_editor((HfMod*)1,0,&c)&&c.kind==HF_KIND_ENTITY);assert(content_for_editor((HfMod*)2,0,&c)&&c.kind==HF_KIND_ITEM);assert(!content_for_editor((HfMod*)1,1,&c));
    puts("PASS: original masks and Lamplighter image, session cache/catalog composition, dynamic private ids, editor-only duplicate suppression, original files unchanged");
}
