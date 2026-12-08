from pathlib import Path
import os,subprocess,json
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';p=P/'attachments/src/side_rails.inc';original=p.read_text();needle=' // Native Configure has already updated the selection cache here.';assert needle in original
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');env=os.environ.copy();env.update(ZIG_LOCAL_CACHE_DIR=str(W/'work/zig-local'),ZIG_GLOBAL_CACHE_DIR=str(W/'work/zig-global'));exe=P/'checks/side_preview_before_fix.exe'
try:
 p.write_text(original.replace(needle,' if(view.chosen[side]==option->key)return;\n'+needle));q=subprocess.run([str(hf/'tools/zig/zig.exe'),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-Werror','-I',str(hf/'app/sdk'),'-UNDEBUG',str(P/'attachments/tests/side_preview_test.cpp'),'-o',str(exe)],env=env,capture_output=True,text=True);assert q.returncode==0,q.stderr
 q=subprocess.run([str(exe)],capture_output=True,text=True);assert q.returncode!=0 and 'refreshes==1' in q.stdout+q.stderr;(P/'checks/preview-regression-proof.json').write_text(json.dumps(dict(before_fix_exit=q.returncode,before_fix_output=q.stdout+q.stderr,after_fix='side_preview_test passes in tests.json',production_source_restored=True),indent=2));print('Verified regression: old cache guard skips required native preview rebuild; fixed path passes.')
finally:p.write_text(original)
