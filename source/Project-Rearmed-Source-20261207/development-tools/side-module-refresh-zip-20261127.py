from pathlib import Path
import zipfile,os,json,hashlib
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';O=W/'outputs/Rearmed-Side-Modules-Muster-Test';p=O/'Rearmed-Attachments-0.3.2.15-Muster-Side-Modules-Test.zip';tmp=p.with_suffix('.tmp.zip');dll=(P/'attachments/build/stage/rearmed_attachments.dll').read_bytes()
with zipfile.ZipFile(p)as z:rows={n:z.read(n)for n in z.namelist()}
rows['rearmed_attachments.dll']=dll
with zipfile.ZipFile(tmp,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
 for n,b in rows.items():z.writestr(n,b)
with zipfile.ZipFile(tmp)as z:assert z.testzip()is None and all(z.read(n)==b for n,b in rows.items())
os.replace(tmp,p);proof=json.loads((O/'package-proof.json').read_text());row=next(x for x in proof if x['pack']=='attachments');row.update(bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest());(O/'package-proof.json').write_text(json.dumps(proof,indent=2));print(row['sha256'])
