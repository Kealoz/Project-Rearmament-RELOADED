// Startup can validate saved categories before deferred fields are applied.
// Another mod's shared hook is then the immediate caller, so a return-address
// check would discard our guard. Supply a read-only local view for the exact
// owned host whenever its two declared slots are absent. Never edit a shared
// row or the save file; foreign hosts always receive the original pointer.
HfFn_WeaponCustomizationTypeRecord rail_next_type_record=nullptr;
uintptr_t rail_saved_slot_return=0;
void* rail_saved_type_at(uint64_t type,uintptr_t caller){
 void* original=rail_next_type_record(type);
 (void)caller;
 if(!original||!rail_saved_slot_return)return original;
 unsigned host=0;for(;host<std::size(rail_hosts);++host)if(rail_hosts[host].entity==type)break;
 if(host==std::size(rail_hosts))return original;
 thread_local std::array<HfWeaponCustomization,std::size(rail_hosts)> views{};
 HfWeaponCustomization candidate{};if(!read(uintptr_t(original),candidate))return original;
 const uint32_t required[]={6,9};const unsigned count=2;
 bool changed=false;
 for(unsigned i=0;i<count;i++){
  if(std::find(std::begin(candidate.slots),std::end(candidate.slots),required[i])!=std::end(candidate.slots))continue;
  auto empty=std::find(std::begin(candidate.slots),std::end(candidate.slots),0u);
  if(empty==std::end(candidate.slots))return original;
  *empty=required[i];changed=true;
 }
 if(!changed)return original;
 views[host]=candidate;return &views[host];
}
extern "C" __attribute__((used,noinline)) void* rail_saved_type_bridge(uint64_t type,uintptr_t caller){return rail_saved_type_at(type,caller);}
// The native leaf's caller keeps its category counter in R11 across this
// call. Preserve the volatile register contract around our C++ helper too.
__attribute__((naked,noinline,used)) void* rail_saved_type(uint64_t){
 __asm__ volatile(
  "sub $200,%rsp\n"
  "mov %rcx,32(%rsp)\nmov %rdx,40(%rsp)\nmov %r8,48(%rsp)\nmov %r9,56(%rsp)\nmov %r10,64(%rsp)\nmov %r11,72(%rsp)\n"
  "movdqu %xmm0,80(%rsp)\nmovdqu %xmm1,96(%rsp)\nmovdqu %xmm2,112(%rsp)\nmovdqu %xmm3,128(%rsp)\nmovdqu %xmm4,144(%rsp)\nmovdqu %xmm5,160(%rsp)\n"
  "mov 200(%rsp),%rdx\ncall rail_saved_type_bridge\n"
  "movdqu 80(%rsp),%xmm0\nmovdqu 96(%rsp),%xmm1\nmovdqu 112(%rsp),%xmm2\nmovdqu 128(%rsp),%xmm3\nmovdqu 144(%rsp),%xmm4\nmovdqu 160(%rsp),%xmm5\n"
  "mov 32(%rsp),%rcx\nmov 40(%rsp),%rdx\nmov 48(%rsp),%r8\nmov 56(%rsp),%r9\nmov 64(%rsp),%r10\nmov 72(%rsp),%r11\n"
  "add $200,%rsp\nret\n"
 );
}
bool install_rail_persistence(HfMod* owner){
 if(rail_next_type_record)return true;
 size_t size=0;const auto game=api->module_base("game.dll",&size);
 if(!game||size<0x1036466||
    !api->code_matches(game+0x50ed80,"48 85 C9 74 71 48 8B 05 0C D2 F5 02")||
    !api->code_matches(game+0x1036450,"48 8B 4D 08 E8 27 89 4D FF 48 85 C0 74 30"))return false;
 rail_saved_slot_return=game+0x1036459;
 if(api->hook_ex(owner,game+0x50ed80,reinterpret_cast<void*>(rail_saved_type),reinterpret_cast<void**>(&rail_next_type_record),1300)){
  rail_saved_slot_return=0;return false;
 }
 api->log(owner,"Trailblazer: saved attachment slot validation guard installed");return true;
}
