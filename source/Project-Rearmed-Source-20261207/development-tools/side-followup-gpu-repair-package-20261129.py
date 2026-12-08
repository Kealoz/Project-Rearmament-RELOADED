from pathlib import Path
import zipfile,json,hashlib,struct,re,subprocess,concurrent.futures
W=Path.cwd();P=W/'projects/rearmed-side-followup-20261129';OLD=W/'projects/rearmed-rifle-side-rollout-20261129';hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');O=W/'outputs/Rearmed-GPU-Sidecar-Repair-Test';O.mkdir(exist_ok=True)
notes='''Startup GPU sidecar repair —29 November2026
Replace BOTH Marin and Marlon: Marin0.3.2.06 +Marlon0.3.2.09.
Keep Attachments0.3.2.18 andRoyal0.3.2.03. One version of each enabled.

The previous mount-position writer copied an archive CPU table without its
GPU sidecar, then repacked the missing GPU data as empty. The game crashed
copying a missing model buffer while loading9ba626afa44a3aa3 before the ship.
This repair restores every original GPU/stream payload from the working side
rollout. New CPU mount positions, UI fix and BR14L/BR70 side-node fix retained.
No manufacturer code, animation clips, stats or attachment identities changed.

Every original archived resource GPU/stream compared byte-for-byte to the
working baseline, using the finished ZIP's actual resource slices. ZIP CRC,
full payload readback and HellForge CLI mod hash checked.
Startup and in-game confirmation still required. Grip hand-pose fix remains
pending the read-only native-assignment capture; no pose changes included.
'''
def parsed(rows,name):
 b=rows[name];g=rows.get(name+'.gpu_resources',b'');s=rows.get(name+'.stream',b'');nt,n=struct.unpack_from('<II',b,4);out={}
 for i in range(n):
  at=72+nt*32+80*i;key,typ,cpu,so,go=struct.unpack_from('<5Q',b,at);nc,ns,ng=struct.unpack_from('<3I',b,at+56);assert cpu+nc<=len(b)and go+ng<=len(g)and so+ns<=len(s),(name,'resource outside sidecar')
  out[typ,key]=(b[cpu:cpu+nc],g[go:go+ng],s[so:so+ns])
 return out
specs=[('marin','MarinKunzie','0.3.2.05','Startup-Recovery','0.3.2.06'),('marlon','MarlonBRVP','0.3.2.08','Side-UI-Mount-Fixes','0.3.2.09')]
def build(spec):
 pack,label,oldver,suffix,version=spec;src=hf/f'mods/Rearmed-{label}-{oldver}-{suffix}-Test.zip';dst=O/f'Rearmed-{label}-{version}-GPU-Sidecar-Repair-Test.zip'
 with zipfile.ZipFile(src)as z:rows={n:z.read(n)for n in z.namelist()if not n.endswith('/')}
 baseline=dict(rows);stage=P/pack/'build/stage'
 for f in(stage/'data').iterdir():rows['data/'+f.name]=f.read_bytes()
 manifest=json.loads(rows['hellforge-mod.json']);manifest.update(version=version,name=manifest['name'].split(' (')[0]+' (GPU Sidecar Repair Test)',description='Restores complete working GPU/stream payloads for the mount-position patches; retains side UI, placement and BR14L/BR70 node corrections.');rows['hellforge-mod.json']=json.dumps(manifest,indent=2).encode();rows['README-GPU-SIDECAR-REPAIR.txt']=notes.encode();rows['README-RIFLE-SMG-SIDE-MODULES-TEST.txt']=notes.encode()
 for obsolete in ['README-STARTUP-RECOVERY.txt']:rows.pop(obsolete,None)
 counts=dict(archives=0,resources=0,gpu_resources=0,gpu_payload_bytes=0)
 for name in rows:
  if not re.fullmatch(r'data/[0-9a-f]{16}\.patch_\d+',name):continue
  current=parsed(rows,name);counts['archives']+=1;source=OLD/pack/'build/stage'/name
  if not source.exists():continue
  refrows={name:source.read_bytes()}
  for ext in ['.gpu_resources','.stream']:
   f=Path(str(source)+ext)
   if f.exists():refrows[name+ext]=f.read_bytes()
  expected=parsed(refrows,name);assert set(current)==set(expected),(pack,name,'resource set changed')
  for key in expected:
   assert current[key][1:]==expected[key][1:],(pack,name,key,'GPU/stream differs')
   counts['resources']+=1;counts['gpu_resources']+=bool(expected[key][1]);counts['gpu_payload_bytes']+=len(expected[key][1])
 with zipfile.ZipFile(dst,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,b in sorted(rows.items()):z.writestr(n,b)
 with zipfile.ZipFile(dst)as z:
  assert z.testzip()is None
  for n,b in rows.items():assert z.read(n)==b
  # Explicitly re-read repaired buffers from the ZIP itself.
  for f in(stage/'data').iterdir():assert z.read('data/'+f.name)==f.read_bytes()
 dll='marin_guns.dll'if pack=='marin'else'marlon_guns.dll';assert rows[dll]==baseline[dll]
 q=subprocess.run([str(hf/'app/cli/HellForge.Cli.exe'),'mod-hash','--mod',str(dst)],capture_output=True,text=True,timeout=180);assert not q.returncode,q.stdout+q.stderr
 result=dict(pack=pack,version=version,file=str(dst),bytes=dst.stat().st_size,sha256=hashlib.sha256(dst.read_bytes()).hexdigest(),all_existing_resource_gpu_and_stream_payloads_exact_to_working_baseline=True,checks=counts,dll_unchanged=True,mod_hash=json.loads(q.stdout),runtime_verified=False);print('VERIFIED',dst.name,counts,flush=True);return result
with concurrent.futures.ThreadPoolExecutor(max_workers=2)as pool:reports=list(pool.map(build,specs))
(O/'README.txt').write_text(notes);(O/'BUILD-VERIFICATION.json').write_text(json.dumps(dict(packs=reports,repair=json.loads((P/'checks/gpu-sidecar-repair.json').read_text())),indent=2));(P/'GPU-REPAIR-STATUS.json').write_text(json.dumps(reports,indent=2))
