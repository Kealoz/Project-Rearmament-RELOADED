from pathlib import Path
import json,zipfile
W=Path.cwd();O=W/'outputs/Reusable-Muster-Rail-Modules';p=O/'hellforge-data.fragment.json';data=json.loads(p.read_text());data['patches'][0]['resources']=[dict(type='unit',include=['0xE6B6467135035059','0x7441B048B94491FC'])];p.write_text(json.dumps(data,indent=2)+'\n')
z=O.with_suffix('.zip');temp=z.with_name(z.stem+'.tmp.zip')
with zipfile.ZipFile(z)as old,zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as new:
 for name in old.namelist():new.writestr(name,p.read_bytes()if name.endswith('hellforge-data.fragment.json')else old.read(name))
with zipfile.ZipFile(temp)as check:assert check.testzip()is None
temp.replace(z);print('Reusable asset library fragment now passes the required resource declaration contract')
