#include <assert.h>
#include <stdio.h>
#include "../src/deltas.c"
static const char* enabled;
static uint32_t absent;
static uint64_t weapon(uint32_t id){return id==absent||id==0x83970a39u?0:(uint64_t)id<<32;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static int mods(HfMod* m,uint32_t i,HfModInfo* out){(void)m;if(i)return 0;out->id=enabled;out->folder=NULL;return 1;}
int main(void){
 HfApi hf={0};hf.weapon_entity=weapon;hf.log=quiet;api=&hf;
 assert(N(attachment_defs)==41&&attachment_defs[30].slot==2&&attachment_defs[30].base==0x67e0a480u&&attachment_defs[30].unit==attachment_defs[30].key&&attachment_defs[30].model==attachment_defs[30].key);
 assert(load_registry());for(unsigned i=0;i<N(active);i++)active[i]=1;
 uint32_t ids[32];for(unsigned i=0;i<N(dune_hosts);i++){unsigned n=pack_choices(dune_hosts[i].weapon,1u<<2,ids,32),seen=0,legacy=0;for(unsigned j=0;j<n;j++)seen+=ids[j]==attachment_defs[30].id;for(unsigned j=0;j<N(scope_hosts);j++)legacy+=scope_hosts[j].weapon==dune_hosts[i].weapon;assert(n==1+legacy&&seen==1);}
 assert(pack_choices(0xcc610058u,1u<<1,ids,32)==7); for(unsigned i=31;i<36;i++){assert(definition_hosts(i)==13);assert(attachment_defs[i].unit==0); unsigned found=0; for(unsigned j=0;j<7;j++)found+=ids[j]==attachment_defs[i].id;assert(found==1);} assert(definition_hosts(30)==4);assert(!pack_choices(0x83970a39u,1u<<2,ids,32));assert(!pack_choices(0xe9326b36u,1u<<5,ids,32));assert(!pack_choices(0xca6c090fu,1u<<2,ids,32));
 hf.mods=mods;enabled="armscompanies.marlon.rearmed";assert(load_registry()&&definition_hosts(30)==3);assert(!pack_choices(0xe9326b36u,1u<<2,ids,32));
 enabled="armscompanies.marinkunzie.rearmed";assert(load_registry()&&definition_hosts(30)==1);assert(pack_choices(0xe9326b36u,1u<<2,ids,32)==2&&ids[1]==attachment_defs[30].id);assert(!pack_choices(0xe4719001u,1u<<2,ids,32));
 enabled="armscompanies.trio.rearmed";assert(load_registry()&&definition_hosts(30)==0);
 hf.mods=NULL;absent=0xe9326b36u;assert(load_registry()&&definition_hosts(30)==3);
 puts("PASS: Dune10x scope only on Lynx/Long Fuse/Overwatch/Ballista; matching pack and SDK-added host required; disabled/absent/native/DMR hosts excluded; native10x base and private unit path retained");return 0;
}

