from pathlib import Path
import json,re,sys
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';plan=json.loads((P/'host-plan.json').read_text());hosts=plan['hosts']
sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from sdk_hash import resource_hash as H
byid={int(h['unit'],16)>>32:h for h in hosts}
def slots_with_sides(slots):
 out=list(slots)
 for s in [6,9]:
  if s not in out:out[out.index(0)]=s
 assert len(out)==10
 return out
def patch_array(t,name,h,base=None):
 pat=r'(static HfSet '+re.escape(name)+r'\[\]=\{)(.*?)(\};)';m=re.search(pat,t);assert m,name
 b=m[2];pat2=r'(HF_FIELD_AT\(WeaponCustomization,slots,(\d+)\),HF_U32\()([^)]+)(\))'
 original=[int(x[2].rstrip('uUlL'),0)for x in re.findall(pat2,b)];assert len(original)==10,(name,original)
 slots=slots_with_sides(base if base is not None else original)
 b=re.sub(pat2,lambda x:x[1]+str(slots[int(x[2])])+x[4],b)
 h['slots']=slots
 return t[:m.start(2)]+b+t[m.end(2):]
for pack in ['marin','marlon','royal','freelancer','flash']:
 S=P/pack/'src';policy_slots={}
 f=S/'menu_policies.h'
 if f.exists():
  t=f.read_text()
  pat=r'(\{0x([0-9a-f]+)u,0x[0-9a-f]+u,)(\d+)(u,\{[^}]*\},\{)([^}]*)(\},menu_items_\d+,\d+u\})'
  def fix(m):
   item=int(m[2],16)
   if item not in byid:return m[0]
   slots=slots_with_sides([int(v,0)for v in m[5].split(',')]);policy_slots[item]=slots
   return m[1]+str(int(m[3])|0x240)+m[4]+','.join(map(str,slots))+m[6]
  f.write_text(re.sub(pat,fix,t))
 f=S/'generated.h';t=f.read_text();tail=t[t.index('GunDef guns[]'):]
 gun_paths=re.findall(r'\{"([^"\n]+)","([^"\n]+)","([^"\n]+)",',tail)
 for i,(path,designation,name)in enumerate(gun_paths):
  item=H(path)>>32
  if item in byid:t=patch_array(t,f'weapon_{i}_WeaponCustomization',byid[item],policy_slots.get(item))
 f.write_text(t)
 # Export only this candidate's enabled side-module host IDs, and gate each
 # on the existing manufacturer's successful stats/model/menu verification.
 ids=[int(h['unit'],16)>>32 for h in hosts if h['pack']==pack]
 cond='&&'.join('item!=0x%08xu'%i for i in ids)
 f=S/'guns.c';t=f.read_text()
 if pack=='marlon':t=t.replace('if(item!=0x34d3d6e1u)return 0;',f'if({cond})return 0;')
 else:
  extra=('extern int marin_side_addition_ready(uint32_t);'if pack=='marin'else'extern int flash_side_executioner_ready(uint32_t);'if pack=='flash'else'')
  fallback='marin_side_addition_ready(item)'if pack=='marin'else'flash_side_executioner_ready(item)'if pack=='flash'else'0'
  marker=next(x for x in t.splitlines()if x.startswith('static unsigned char done['))
  t=t.replace(marker,marker+'\n'+extra+f'\nHF_MOD_EXPORT int rearmed_side_host_ready_v1(uint32_t item){{if({cond})return 0;for(unsigned i=0;i<GUN_COUNT;i++)if(guns[i].item==item)return done[i]!=0;return {fallback};}}\n')
 if pack=='flash':
  # Preserve all original dynamic menu normalizers, appending only new slots.
  t=t.replace('static uint32_t menu_mask(','static uint32_t base_menu_mask(',1).replace('static unsigned menu_slot(','static unsigned base_menu_slot(',1)
  at=t.index('static void normalize_customization')
  wrapper='''static int side_rifle(uint32_t item){return item==0x703760d5u||item==0x4ba32610u;}
static uint32_t menu_mask(uint32_t item){return base_menu_mask(item)|(side_rifle(item)?0x240u:0u);}
static unsigned menu_slot(uint32_t item,unsigned index){unsigned slots[10];for(unsigned i=0;i<10;i++)slots[i]=base_menu_slot(item,i);if(side_rifle(item)){for(unsigned s=6;s<=9;s+=3){unsigned i=0;for(;i<10&&slots[i]!=s;i++){}if(i==10)for(i=0;i<10;i++)if(!slots[i]){slots[i]=s;break;}}}return index<10?slots[index]:0;}
'''
  t=t[:at]+wrapper+t[at:]
 f.write_text(t)

S=P/'marin/src';f=S/'additions_generated.h';t=f.read_text()
for name,slug in [('fields_6','br62h'),('fields_13','jar5c')]:t=patch_array(t,name,next(h for h in hosts if h['slug']==slug))
f.write_text(t)
f=S/'additions.c';t=f.read_text().replace('static int pending,prepared,last_stage,package_state;','static int pending,prepared,last_stage,package_state,side_verified;')
t=t.replace('pending=0;api->log(mod,"Marin additions verified:','side_verified=1;pending=0;api->log(mod,"Marin additions verified:').replace('pending=1;prepared=0;','pending=1;side_verified=0;prepared=0;')
t=t.replace('add_guns[0].base,62,br_choices','add_guns[0].base,638,br_choices').replace('add_guns[1].base,12,jar_choices','add_guns[1].base,588,jar_choices')
t+='\nint marin_side_addition_ready(uint32_t item){return side_verified&&(item==items[0]||item==items[1]);}\n';f.write_text(t)
S=P/'flash/src';f=S/'executioner.c';t=f.read_text().replace('static int pending,menu_ready,last_stage;','static int pending,menu_ready,last_stage,side_verified;')
t=t.replace('HF_ITEM_BR14_ADJUDICATOR,0x1eu','HF_ITEM_BR14_ADJUDICATOR,0x25eu').replace('pending=0;api->log(mod,"XBR-18 Executioner verified:','side_verified=1;pending=0;api->log(mod,"XBR-18 Executioner verified:').replace('pending=1;menu_ready=0;','pending=1;side_verified=0;menu_ready=0;')
t=t.replace('static const uint32_t slots[]={2,1,4,3};','static const uint32_t slots[]={2,1,4,3,6,9};').replace('i<4?slots[i]:0','i<6?slots[i]:0')
t+='\nint flash_side_executioner_ready(uint32_t candidate){return side_verified&&candidate==EXEC_ITEM;}\n';f.write_text(t)
next(h for h in hosts if h['slug']=='executioner')['slots']=[2,1,4,3,6,9,0,0,0,0]
S=P/'marlon/src';f=S/'covenant_menu.h';f.write_text(patch_array(f.read_text(),'cov_menu_fields',next(h for h in hosts if h['slug']=='covenant')))
f=S/'covenant.c';t=f.read_text().replace('static unsigned cov_pending;','static unsigned cov_pending,cov_side_verified;').replace('cov_pending=1;cov_began=','cov_pending=1;cov_side_verified=0;cov_began=').replace('cov_pending=0;cov_api->log(mod,"AR16 Covenant ready:','cov_side_verified=1;cov_pending=0;cov_api->log(mod,"AR16 Covenant ready:');t+='\nint marlon_covenant_side_ready(void){return cov_side_verified!=0;}\n';f.write_text(t)
f=S/'covenant.h';f.write_text(f.read_text()+'\nint marlon_covenant_side_ready(void);\n')
f=S/'guns.c';t=f.read_text();a=t.index('HF_MOD_EXPORT int rearmed_side_host_ready_v1');b=t.index('static int warden_armory_ready',a);part=t[a:b].replace('    return 0;','    return item==COVENANT_ITEM?marlon_covenant_side_ready():0;');f.write_text(t[:a]+part+t[b:])
assert all('slots'in h for h in hosts),[h['name']for h in hosts if'slots'not in h]
(P/'host-plan.json').write_text(json.dumps(plan,indent=2))
print('Manufacturer declarations/verification updated; original slots retained for',len(hosts),'rifles')
