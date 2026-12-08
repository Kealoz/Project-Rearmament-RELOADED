from pathlib import Path
import sys,json
sys.path[:0]=['work/performance-sessions-20261119','work/inspection-libs'];from read_dump import Dump;from capstone import *
d=Dump(Path('C:/Users/aydan/Documents/hellforgenightly/HellForge/logs/sessions/32e4caa03d634d15bb5d14c48f35e92a/crash-20704.dmp'));b=next(b for b,s,p in d.modules if p.endswith('game.dll'));cs=Cs(CS_ARCH_X86,CS_MODE_64);o=Path('projects/rearmed-side-camos-20261129/checks')
for at,n in[(0x139a220,0x1270),(0x139b4d0,0x1700)]:
 rows=list(cs.disasm(d.virtual(b+at,n),b+at));(o/f'code-{at:x}.txt').write_text('\n'.join(f'{x.address-b:x}: {x.mnemonic} {x.op_str}'for x in rows));print(hex(at),[(hex(x.address-b),x.op_str)for x in rows if x.mnemonic=='call' and x.op_str.startswith('0x')][:40])
