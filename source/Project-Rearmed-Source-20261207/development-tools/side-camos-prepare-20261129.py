from pathlib import Path
import shutil,sys,struct,json
W=Path.cwd();P=W/'projects/rearmed-side-camos-20261129';assert not P.exists(),'do not overwrite';P.mkdir();shutil.copytree(W/'projects/rearmed-grip-poses-20261129/attachments',P/'attachments');(P/'checks').mkdir();(P/'AGENTS.md').write_text('Side laser/flashlight paint test isolated from Attachments0.3.2.19. Preserve grip patch, all gameplay, models, emitter nodes, saved attachment IDs and bindings. Do not overwrite installed mods or Desktop BACKUPs. Changes confined to side module materials/paint propagation. Runtime and co-op unverified until tested.\n');sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read,H
D=P/'attachments/build/stage/data';a=next(D.glob('4f9d32adec64bac5.patch_*'));entries=read(a);report=[]
for (typ,key),(cpu,gpu,stream) in entries.items():
 if typ==H('material'):
  n=struct.unpack_from('<I',cpu,64)[0];slots=struct.unpack_from('<'+'I'*n,cpu,136);tex=struct.unpack_from('<'+'Q'*n,cpu,136+4*n);report.append(dict(kind='material',key=f'{key:016x}',size=len(cpu),slots=[f'{x:08x}'for x in slots],textures=[f'{x:016x}'for x in tex],paint_input=0x7e662968 in slots))
 if typ==H('unit'):
  at=struct.unpack_from('<I',cpu,112)[0];n=struct.unpack_from('<I',cpu,at)[0];slots=struct.unpack_from('<'+'I'*n,cpu,at+4);mats=struct.unpack_from('<'+'Q'*n,cpu,at+4+4*n);report.append(dict(kind='unit',key=f'{key:016x}',materials={f'{s:08x}':f'{m:016x}'for s,m in zip(slots,mats)}))
(P/'checks/material-audit.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
