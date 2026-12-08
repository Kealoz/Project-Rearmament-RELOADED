"""Overlay a rebuilt code DLL on the matching original mod ZIP's unchanged assets.
Usage: python tools/assemble.py --pack royal --asset-zip <original.zip> [--out <folder>]
This does not install or enable a mod. Build the pack first with tools/build.py.
"""
from pathlib import Path
import argparse
import hashlib
import json
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pack', required=True)
    p.add_argument('--asset-zip', required=True, type=Path)
    p.add_argument('--out', type=Path, default=ROOT / 'dist')
    args = p.parse_args()
    versions = json.loads((ROOT / 'versions.json').read_text(encoding='utf-8'))
    version = next((v for v in versions if v['key'] == args.pack), None)
    if version is None:
        p.error('Unknown pack key; see versions.json.')
    dll = ROOT / '.build' / args.pack / version['dll']
    if not dll.is_file():
        p.error('Build this pack with tools/build.py first.')
    requirements = json.loads((ROOT / 'packs' / args.pack / 'asset-requirements.json').read_text(encoding='utf-8'))
    digest = hashlib.sha256(args.asset_zip.read_bytes()).hexdigest()
    if digest != requirements['archive_sha256']:
        p.error('The input ZIP differs from the recorded matching build; see asset-requirements.json.')
    args.out.mkdir(parents=True, exist_ok=True)
    output = args.out / (args.asset_zip.stem + '-Source-Rebuilt.zip')
    if output.resolve() == args.asset_zip.resolve():
        p.error('The output must not overwrite the input archive.')
    replaced = 0
    with zipfile.ZipFile(args.asset_zip) as old, zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED) as new:
        for entry in old.infolist():
            if entry.is_dir():
                continue
            if entry.filename == version['dll']:
                new.writestr(entry.filename, dll.read_bytes())
                replaced += 1
            else:
                new.writestr(entry.filename, old.read(entry.filename))
    if replaced != 1:
        raise RuntimeError(f'Expected one DLL replacement, got {replaced}.')
    with zipfile.ZipFile(output) as z:
        if z.testzip() is not None:
            raise RuntimeError('Output ZIP verification failed.')
    print(output)


if __name__ == '__main__':
    main()
