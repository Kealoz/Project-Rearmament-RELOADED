#include <assert.h>
#include "../src/icons.c"
static const char* ids[]={"armscompanies.marinkunzie.rearmed","armscompanies.marlon.rearmed","armscompanies.trio.rearmed","armscompanies.zz-attachments.rearmed","armscompanies.flash.rearmed","armscompanies.freelancer.rearmed"};

static char folders[6][4096];
static int mods(HfMod* m,uint32_t i,HfModInfo* out){(void)m;if(i>=6)return 0;out->id=ids[i];out->folder=folders[i];out->loaded=1;return 1;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static uint64_t resolve(uint32_t kind,const char* name){assert(kind&&name&&*name);return 1000u+kind;}
int rc_set_hud_sprite(const HfApi* hf,uint64_t entity,uint64_t sprite){(void)hf;(void)entity;(void)sprite;return 1;}
int main(void){
 HfApi hf={0};hf.mods=mods;hf.log=quiet;hf.find=resolve;api=&hf;next_open=CreateFileW;
 char cwd[4096];assert(GetCurrentDirectoryA(sizeof cwd,cwd));
 const char* roots[]={"projects/rearmed-hud-icons-20261126/marinkunzie","projects/rearmed-hud-icons-20261126/marlon","projects/rearmed-hud-icons-20261126/trio","projects/rearmed-packaged-releases-20261126/attachments-033","projects/rearmed-packaged-releases-20261126/flash-03","projects/rearmed-freelancer-camos-024"};
 for(unsigned i=0;i<6;i++){assert(snprintf(folders[i],sizeof folders[i],"%s/%s/build/stage",cwd,roots[i])>0);assert(rearmed_id(ids[i]));}

 wchar_t fixture[PATH_SIZE];assert(wide("work/freelancer-standard-20261126/editor-fixture",fixture));CreateDirectoryW(fixture,NULL);wcscpy(editor_root,fixture);wcscpy(logs_root,fixture);
 assert(discover_parts()&&part_count==6);
 for(unsigned i=0;i<6;i++){assert(strcmp(parts[i].basename,"rearmed-rearmed-editor-pages.json"));for(unsigned j=0;j<i;j++)assert(strcmp(parts[i].basename,parts[j].basename));assert(exists(parts[i].output));}
 char small[4];assert(!editor_part_name(ids[0],small,sizeof small));assert(!editor_part_name(NULL,small,sizeof small));
 assert(path(catalog_from,fixture,L"/original-catalog.json")&&path(catalog_to,fixture,L"/merged-catalog.json"));
 const char base[]="{\"format\":2,\"files\":[\"original.json\"],\"categories\":[]}";assert(write_file(catalog_from,(const unsigned char*)base,sizeof base-1));assert(merge_catalog());size_t size;unsigned char* b=read_file(catalog_to,&size);assert(b);for(unsigned i=0;i<6;i++)assert(strstr((char*)b,parts[i].basename));assert(strstr((char*)b,"Rearmed Attachments"));free(b);
 assert(path(editor_file,fixture,L"/original-icons.hfic")&&path(session_file,fixture,L"/merged-icons.hfic"));const unsigned char empty[12]={'H','F','I','C',2,0,0,0,0,0,0,0};assert(write_file(editor_file,empty,12));assert(merge_cache());b=read_file(session_file,&size);uint32_t total=0;assert(b&&hfic(b,size,&total)&&total>0);free(b);
 unsigned expected=0;for(unsigned i=0;i<6;i++){wchar_t root[PATH_SIZE],file[PATH_SIZE];assert(wide(folders[i],root)&&path(file,root,L"/rearmed-editor-icons.hfic"));b=read_file(file,&size);uint32_t n=0;assert(b&&hfic(b,size,&n));expected+=n;free(b);}assert(total==expected);
 puts("PASS: six mod IDs discovered in load order; six distinct F8 pages generated and catalogued; attachment navigation retained; all six HFIC icon sets merged without collisions");return 0;
}
