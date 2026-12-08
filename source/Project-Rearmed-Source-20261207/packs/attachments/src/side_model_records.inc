// Native accessory entities render component 1, rather than the weapon's
// UnitComponentData. Change only the four independently owned model rows.
using RailModelLookup=void*(*)(uint64_t);
bool prepare_side_model_records(HfMod* owner){
 size_t size=0;const auto game=api->module_base("game.dll",&size);
 if(!game||size<0x4f3136||!api->code_matches||!api->code_matches(game+0x4f3120,"48 85 C9 74 5C 48 8B 05 6C 8E F7 02 44 8B C1 4C 8B 90 80 24 F1 00"))return false;
 const auto lookup=reinterpret_cast<RailModelLookup>(game+0x4f3120);
 const uint64_t donors[]={0xe6b6467135035059ull,0x7441b048b94491fcull};
 const uint64_t models[]={rail_models[1],rail_models[2],rail_backed_models[1],rail_backed_models[2]};
 struct Row{uintptr_t at=0;unsigned char before[16]{};uint64_t wanted=0;};Row rows[4]{};
 uintptr_t donor_rows[2]{};
 for(unsigned i=0;i<2;i++){donor_rows[i]=uintptr_t(lookup(donors[i]));uint64_t key=0;if(!donor_rows[i]||!read(donor_rows[i],key)||key!=donors[i])return false;}
 for(unsigned i=0;i<4;i++){
  auto& row=rows[i];row.at=uintptr_t(lookup(models[i]));row.wanted=models[i];
  if(!row.at||row.at==donor_rows[0]||row.at==donor_rows[1]||!read(row.at,row.before,sizeof row.before))return false;
  for(unsigned j=0;j<i;j++)if(row.at==rows[j].at)return false;
  uint64_t current=0;float scale=0;uint32_t pad=0;memcpy(&current,row.before,8);memcpy(&scale,row.before+8,4);memcpy(&pad,row.before+12,4);
  if((current!=donors[i%2]&&current!=row.wanted)||scale!=1.f||pad)return false;
  uint32_t n=0;uint64_t unit_model=0;const auto unit_row=api->component_record("UnitComponentData",row.wanted,&n);
  if(!unit_row||n!=136||!read(unit_row,unit_model)||unit_model!=row.wanted)return false;
 }
 bool changed=false;
 for(auto& row:rows){uint64_t before=0,check=0;memcpy(&before,row.before,8);if(before==row.wanted)continue;
  changed=true;if(api->write(row.at,&row.wanted,8)||!read(row.at,check)||check!=row.wanted){for(auto& undo:rows)api->write(undo.at,undo.before,8);return false;}
 }
 if(changed)api->log(owner,"Side module model references: four owned accessory rows corrected; vanilla donors unchanged");
 return true;
}
