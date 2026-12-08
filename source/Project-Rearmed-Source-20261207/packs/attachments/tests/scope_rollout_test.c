#include <assert.h>
#include <stdio.h>
#include "../src/deltas.c"
static const char* enabled;
static uint32_t absent;
static uint64_t weapon(uint32_t id){return id==absent?0:(uint64_t)id<<32;}
static void quiet(HfMod* m,const char* s,...){(void)m;(void)s;}
static int mods(HfMod* m,uint32_t i,HfModInfo* info){(void)m;if(i)return 0;info->id=enabled;info->folder=NULL;return 1;}
int main(void){
 HfApi hf={0};hf.weapon_entity=weapon;hf.log=quiet;api=&hf;
 assert(load_registry());for(unsigned i=0;i<N(active);i++)active[i]=1;
 assert(N(scope_hosts)==28);uint32_t out[32];
 for(unsigned i=0;i<N(scope_hosts);i++){
  const struct ScopeHost* h=&scope_hosts[i];unsigned got=pack_choices(h->weapon,1u<<2,out,32),extra=0;for(unsigned j=0;j<N(dune_hosts);j++)extra+=dune_hosts[j].weapon==h->weapon;assert(got==1+extra&&out[0]==attachment_defs[h->definition].id);
  assert(h->definition>=26&&h->definition<N(attachment_defs));
 }
 assert(attachment_defs[26].id==0xdd90a32e&&definition_hosts(26)==16&&definition_hosts(27)==12);
 assert(!pack_choices(0xaa035309u,1u<<2,out,32));
 assert(pack_choices(0xafb1008bu,1u<<2,out,32)==1);
 assert(pack_choices(0x7e98e706u,1u<<2,out,32)==1&&pack_choices(0x5acc800cu,1u<<2,out,32)==1); assert(pack_choices(0xe4719001u,1u<<2,out,32)==1&&out[0]==attachment_defs[30].id);assert(!pack_choices(0x61c1e6d1u,1u<<2,out,32));
 absent=scope_hosts[2].weapon;assert(load_registry());assert(!pack_choices(absent,1u<<2,out,32));absent=0;
 hf.mods=mods;enabled="armscompanies.marlon.rearmed";assert(load_registry());
 for(unsigned i=0;i<N(scope_hosts);i++)assert(pack_choices(scope_hosts[i].weapon,1u<<2,out,32)==(!strcmp(scope_hosts[i].mod,enabled)?1u:0u));
 puts("PASS: 28 eligible rifles/LMGs/standard2x SMGs, fixed16/12 SDK batches; Muster id retained; both Legacies and MG43C offered; sniper/native/unloaded/disabled-pack hosts excluded; saved scope ids stable across enabled pack sets");return 0;
}
