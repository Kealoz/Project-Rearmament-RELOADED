#include <assert.h>
#include <stdio.h>
#include "../src/deltas.c"
static uint64_t weapon(uint32_t id){return id==0xaa035309u?0:(uint64_t)id<<32;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static int mods(HfMod* m,uint32_t i,HfModInfo* info){(void)m;if(i)return 0;info->id="armscompanies.marinkunzie.rearmed";info->folder="work/nightly-migration-20261123/attachments-registry-fixture";return 1;}
static void file(const char* text){FILE* f=fopen("work/nightly-migration-20261123/attachments-registry-fixture/rearmed-attachment-registry.tsv","wb");assert(f);assert(fwrite(text,1,strlen(text),f)==strlen(text));assert(!fclose(f));}
int main(void){
 HfApi hf={0};hf.weapon_entity=weapon;hf.log=quiet;api=&hf;
 assert(load_registry());unsigned mags=0,launchers=0;for(unsigned i=0;i<binding_count;i++){unsigned slot=attachment_defs[bindings[i].definition].slot;mags+=slot==5;launchers+=slot==1;}
 assert(mags==36&&launchers==48&&definition_hosts(31)==13&&definition_hosts(36)==15);uint32_t ids[32];for(unsigned i=0;i<N(active);i++)active[i]=1;
 assert(pack_choices(0xffa15058u,0x3feu,ids,32)==13);assert(!pack_choices(0xaa035309u,0x3feu,ids,32));
 assert(pack_choices(0x8c743a94u,1u<<5,ids,32)==0&&pack_choices(0x21dc68bbu,1u<<5,ids,32)==0);
 /* Real factory choices alone do not turn a DMR or SMG into an AR. */
 assert(pack_choices(0xca6c090fu,1u<<1,ids,32)==5&&pack_choices(0x40f31143u,1u<<1,ids,32)==5);
 assert(pack_choices(0xd34c1be9u,1u<<5,ids,32)==4&&pack_choices(0xd34c1be9u,1u<<1,ids,32)==7);
 HostRegistry invalid={0,1,1,0xdead,0};assert(!valid_host(&invalid));invalid.drum=0;invalid.angled=0xacc1561cu;assert(!valid_host(&invalid));
 /* An owning manufacturer's file supersedes its fallback, enabling new
  * eligible rifles without editing the attachment DLL or old whitelist. */
 hf.mods=mods;file("# id class native-drum native-angled\n12345678 1 b71e1c41 bf35eff8\n12345679 0 df4f1322 bf35eff8\naa035309 1 df4f1322 bf35eff8\n");assert(load_registry());
 assert(pack_choices(0x12345678u,1u<<5,ids,32)==4&&pack_choices(0x12345678u,1u<<1,ids,32)==7);
 assert(pack_choices(0x12345679u,0x3feu,ids,32)==5&&!pack_choices(0xaa035309u,0x3feu,ids,32));
 assert(!pack_choices(0x086b94e6u,1u<<1,ids,32));
 file("12345678 1 b71e1c41 bf35eff8\n12345678 1 b71e1c41 bf35eff8\n");assert(!load_registry());
 file("12345678 1 12345678 bf35eff8\n");assert(!load_registry());
 file("12345678 1 b71e1c41 bf35eff8 trailing\n");assert(!load_registry());
 file("");assert(load_registry());assert(!pack_choices(0x086b94e6u,1u<<1,ids,32));
 assert(!remove("work/nightly-migration-20261123/attachments-registry-fixture/rearmed-attachment-registry.tsv"));
 /* SDK batches are bounded: never hand a 17th host to add_attachment. */
 hf.mods=NULL;binding_count=0;for(unsigned i=0;i<32;i++){HostRegistry r={0,0x11110000u+i,1,0,0xbf35eff8u};assert(offer_host(&r,0));}
 unsigned before=binding_count;HostRegistry extra={0,0x11110020u,1,0,0xbf35eff8u};assert(!offer_host(&extra,0)&&binding_count==before);
 puts("PASS: exact drum/angled predicates and AR class; 9 magazine/24 launcher hosts; BR36/DMR/SMG/vanilla exclusions; manufacturer-file override, future carbine host, duplicate/invalid rejection and 16-host SDK batch bounds");return 0;
}
