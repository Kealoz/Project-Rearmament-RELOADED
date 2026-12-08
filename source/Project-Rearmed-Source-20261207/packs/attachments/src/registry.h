/* Shared, declarative registry. Manufacturer packs may provide
 * rearmed-attachment-registry.tsv: weapon-id class drum-id angled-grip-id.
 * Native IDs describe actual offered choices; class 1 is Assault Rifle.
 * Read once during init. Only our mod namespace and SDK-added hosts qualify. */
#include <stdio.h>
#include <errno.h>
typedef struct HostRegistry {const char* mod;uint32_t weapon,weapon_class,drum,angled;} HostRegistry;
#include "registry_generated.h"
#include "scope_hosts.h"
#include "dune_hosts.h"
static HostRegistry registry_rows[256];static unsigned registry_count;
static int valid_host(const HostRegistry* r){
 return r->weapon&&r->weapon_class<=1&&(!r->drum||r->drum==0xdf4f1322u||r->drum==0x6af47a1du||r->drum==0xb71e1c41u)&&(!r->angled||r->angled==0xbf35eff8u||r->angled==0x000586adu||r->angled==0xfca1f6aeu);
}
static int registry_add(HostRegistry r){
 if(!valid_host(&r)||registry_count>=256)return 0;
 for(unsigned i=0;i<registry_count;i++)if(registry_rows[i].weapon==r.weapon)return 0;
 registry_rows[registry_count++]=r;return 1;
}
static unsigned definition_hosts(unsigned definition){unsigned n=0;for(unsigned i=0;i<binding_count;i++)n+=bindings[i].definition==definition;return n;}
static int binding_add(uint32_t weapon,unsigned definition){
 for(unsigned i=0;i<binding_count;i++)if(bindings[i].weapon==weapon&&bindings[i].definition==definition)return 1;
 if(binding_count>=N(bindings)||definition_hosts(definition)>=16)return 0;
 bindings[binding_count++]=(AttachmentBinding){weapon,definition};return 1;
}
static int offer_host(const HostRegistry* r,int just_gp){
 if(r->weapon_class!=1||!api->weapon_entity(r->weapon))return 1;
 if(r->drum&&!just_gp){
  unsigned family=0;for(;family<N(mag_families);family++)if(mag_families[family].base==r->drum)break;
  if(family==N(mag_families))return 0;unsigned batch=0;
  for(;batch<2;batch++)if(definition_hosts(mag_families[family].groups[batch][0])<16)break;
  if(batch==2)return 0;
  for(unsigned k=0;k<3;k++)if(!binding_add(r->weapon,mag_families[family].groups[batch][k]))return 0;
  unsigned fast=28;while(fast<30&&definition_hosts(fast)>=16)fast++;
  if(fast==30||!binding_add(r->weapon,fast))return 0;
 }
 if(r->angled){
  for(unsigned i=0;i<binding_count;i++)if(bindings[i].weapon==r->weapon&&(bindings[i].definition==gp_groups[0]||bindings[i].definition==gp_groups[1]))return 1;
  unsigned batch=0;for(;batch<2;batch++)if(definition_hosts(gp_groups[batch])<16)break;
  if(batch==2||!binding_add(r->weapon,gp_groups[batch])||!binding_add(r->weapon,wp_groups[batch]))return 0;
 }return 1;
}
/* 0 absent, 1 parsed, -1 malformed. Refuse partial/corrupt overrides instead
 * of silently restoring a stale built-in list. No profile writes occur. */
static int registry_file(const char* folder){
 if(!folder)return 0;char path[4096];wchar_t wide[4096];
 int length=snprintf(path,sizeof path,"%s/rearmed-attachment-registry.tsv",folder);
 if(length<0||(size_t)length>=sizeof path||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,4096))return -1;
 FILE* f=_wfopen(wide,L"rb");if(!f)return errno==ENOENT?0:-1;
 if(fseek(f,0,SEEK_END)||ftell(f)>262144||fseek(f,0,SEEK_SET)){fclose(f);return -1;}
 char line[512];unsigned before=registry_count;
 while(fgets(line,sizeof line,f)){
  if(!strchr(line,'\n')&&!feof(f)){fclose(f);registry_count=before;return -1;}
  char* p=line;while(*p==' '||*p=='\t')p++;if(!*p||*p=='#'||*p=='\r'||*p=='\n')continue;
  HostRegistry row={0};char extra=0;
  if(sscanf(p,"%x %u %x %x %c",&row.weapon,&row.weapon_class,&row.drum,&row.angled,&extra)!=4||!registry_add(row)){fclose(f);registry_count=before;return -1;}
 }
 int failed=ferror(f);fclose(f);if(failed){registry_count=before;return -1;}return 1;
}
static int load_registry(void){
 registry_count=0;binding_count=0;
 for(unsigned i=0;i<N(suppressor_bindings);i++)if(!binding_add(suppressor_bindings[i].weapon,suppressor_bindings[i].definition))return 0;
 char enabled[128][96];unsigned enabled_count=0;
 if(api->mods){
  for(unsigned i=0;i<512;i++){
   HfModInfo info={0};info.size=sizeof info;if(!api->mods(owner,i,&info))break;
   if(!info.id||(strncmp(info.id,"armscompanies.",14)&&strncmp(info.id,"arsenal.rearmed.",16))||!strcmp(info.id,"armscompanies.zz-attachments.rearmed")||!strcmp(info.id,"arsenal.rearmed.zz-attachments"))continue;
   if(enabled_count==128||strlen(info.id)>=96)return 0;strcpy(enabled[enabled_count++],info.id);
   int file=registry_file(info.folder);if(file<0){api->log(owner,"Attachments: malformed manufacturer registry: %s",info.id);return 0;}
   if(!file)for(unsigned j=0;j<N(builtins);j++)if(!strcmp(builtins[j].mod,info.id)&&!registry_add(builtins[j]))return 0;
  }
 }else for(unsigned i=0;i<N(builtins);i++)if(!registry_add(builtins[i]))return 0;
 /* Stable preference retains existing regular-GP31 item IDs on old hosts. */
 for(unsigned i=0;i<N(preferred_gp0);i++)for(unsigned j=0;j<registry_count;j++)if(registry_rows[j].weapon==preferred_gp0[i]&&!offer_host(&registry_rows[j],1))return 0;
 for(unsigned i=0;i<registry_count;i++)if(!offer_host(&registry_rows[i],0))return 0;
 /* Only an explicitly offered optic slot in a registered rifle qualifies.
  * Fixed16-host batches keep Muster's accepted id and all saved ids stable. */
 for(unsigned i=0;i<N(scope_hosts);i++){
  const struct ScopeHost* h=&scope_hosts[i];int enabled_pack=!api->mods;
  for(unsigned j=0;j<enabled_count;j++)if(!strcmp(enabled[j],h->mod))enabled_pack=1;
  if(enabled_pack&&api->weapon_entity(h->weapon)&&!binding_add(h->weapon,h->definition))return 0;
 }
 for(unsigned i=0;i<N(dune_hosts);i++){
  int enabled_pack=!api->mods;for(unsigned j=0;j<enabled_count;j++)if(!strcmp(enabled[j],dune_hosts[i].mod))enabled_pack=1;
  if(enabled_pack&&api->weapon_entity(dune_hosts[i].weapon)&&!binding_add(dune_hosts[i].weapon,30))return 0;
 }
 /* The native angled-grip choice verifies the underbarrel mount. Keep the
  * original Reclaimer keys and stable IDs across manufacturer loadouts. */
 for(unsigned j=0;j<registry_count;j++){
  const HostRegistry* host=&registry_rows[j];
  if(!host->angled||!api->weapon_entity(host->weapon))continue;
  unsigned first=36;
  for(unsigned i=0;i<N(builtins);i++)if(builtins[i].weapon==host->weapon){
   if(!strcmp(builtins[i].mod,"armscompanies.marinkunzie.rearmed"))first=31;
   break;
  }
  if(definition_hosts(first)>=16){
   api->log(owner,"Attachments: underbarrel registration full for weapon %08x",host->weapon);
   continue;
  }
  for(unsigned i=first;i<first+5;i++)if(!binding_add(host->weapon,i))return 0;
 }
 api->log(owner,"Attachments registry: %u manufacturer rows, %u concrete offers; class and actual drum/angled-grip capability required",registry_count,binding_count);return 1;
}
