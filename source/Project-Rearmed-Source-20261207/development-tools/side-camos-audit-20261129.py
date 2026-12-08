from pathlib import Path
import zipfile,sys,struct,json
W=Path.cwd();P=W/'projects/rearmed-side-camos-20261129';s=P/'attachments/build/stage'
with zipfile.ZipFile('outputs/Rearmed-Attachments-Grip-Hand-Poses-Test/Rearmed-Attachments-0.3.2.19-Grip-Hand-Poses-Test.zip')as z:
 for n in z.namelist():
  assert not Path(n).is_absolute() and '..'not in Path(n).parts
  if not n.endswith('/'):
   p=s/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(z.read(n))
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read,H
exec(Path('work/side-camos-prepare-20261129.py').read_text().split("D=P/'attachments/build/stage/data';")[1].join(["D=P/'attachments/build/stage/data';",'']))
