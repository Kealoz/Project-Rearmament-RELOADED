from pathlib import Path
import sys,json,hashlib
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read,write
W=Path.cwd();OLD=W/'projects/rearmed-rifle-side-rollout-20261129';P=W/'projects/rearmed-side-followup-20261129';report=[]
for pack in ['marin','marlon']:
 for p in(P/pack/'build/stage/data').iterdir():
  if p.suffix in ['.gpu_resources','.stream']:continue
  source=OLD/pack/'build/stage/data'/p.name
  if not source.exists():continue # BR14/70 duplicate override has a complete GPU sidecar already.
  before=read(source);current=read(p);assert set(before)==set(current)
  rebuilt={key:(current[key][0],before[key][1],before[key][2])for key in before}
  write(p,rebuilt,deduplicate_sidecars=True);assert read(p)==rebuilt
  assert all(read(p)[key][1:]==before[key][1:]for key in before)
  report.append(dict(pack=pack,archive=p.name,resources=len(rebuilt),gpu_bytes=Path(str(p)+'.gpu_resources').stat().st_size,all_gpu_and_stream_payloads_exact_to_working_baseline=True,cpu_positions_retained=True))
(P/'checks/gpu-sidecar-repair.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
