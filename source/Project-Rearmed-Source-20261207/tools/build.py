"""Build the seven source snapshots without changing an installed mod or game.
Usage: python tools/build.py --hellforge <installation> [--pack all|royal|...] [--tests]
The bundled SDK is used by default. The compiler comes from --zig or --hellforge.
"""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hellforge', type=Path)
    parser.add_argument('--zig', type=Path)
    parser.add_argument('--sdk', type=Path, default=ROOT / 'sdk')
    parser.add_argument('--pack', default='all')
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--tests', action='store_true')
    args = parser.parse_args()
    zig = args.zig or (args.hellforge / 'tools/zig/zig.exe' if args.hellforge else None)
    if zig is None or not zig.is_file():
        parser.error('Provide --hellforge <installation> or --zig <compiler executable>.')
    zig = zig.resolve()
    versions = json.loads((ROOT / 'versions.json').read_text(encoding='utf-8'))
    if args.pack != 'all':
        versions = [v for v in versions if v['key'] == args.pack]
        if not versions:
            parser.error('Unknown pack. Use marin, marlon, royal, attachments, freelancer, flash or ui-overhaul.')
    out = ROOT / '.build'
    out.mkdir(exist_ok=True)
    env = os.environ.copy()
    env['ZIG_LOCAL_CACHE_DIR'] = str(out / 'zig-local')
    env['ZIG_GLOBAL_CACHE_DIR'] = str(out / 'zig-global')

    def call(command, cwd=None):
        result = subprocess.run([str(x) for x in command], env=env, cwd=cwd, capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError(' '.join(str(x) for x in command) + '\n' + result.stdout + result.stderr)
        return result.stdout + result.stderr

    def flags(cpp=False):
        return [zig, 'c++' if cpp else 'cc', '-target', 'x86_64-windows-gnu',
                '-std=c++17' if cpp else '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I', args.sdk]

    def build(version):
        key = version['key']
        source = ROOT / 'packs' / key / 'src'
        dest = out / key
        dest.mkdir(exist_ok=True)
        files = sorted(source.glob('*.c')) + sorted(source.glob('*.cpp'))
        if not files:
            raise RuntimeError(f'{key}: no translation units')
        objects = []
        for file in files:
            obj = dest / (file.stem + '.o')
            call(flags(file.suffix == '.cpp') + ['-c', file, '-o', obj])
            objects.append(obj)
        dll = dest / version['dll']
        call([zig, 'c++' if any(f.suffix == '.cpp' for f in files) else 'cc',
              '-target', 'x86_64-windows-gnu', '-shared', '-s', *objects, '-o', dll])
        result = {'pack': key, 'version': version['version'], 'translation_units': len(files),
                  'compile': 'passed', 'dll': str(dll.relative_to(ROOT)),
                  'rebuilt_dll_sha256': hashlib.sha256(dll.read_bytes()).hexdigest()}
        print(f'BUILD PASS: {key} {version["version"]} ({len(files)} units)', flush=True)
        return result

    results = []
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, min(args.jobs, 7))) as pool:
            results = list(pool.map(build, versions))
        test_results = []
        if args.tests:
            # The historical fixtures create/remove these files themselves. Their parent
            # directories used to exist in the development workspace; supply an isolated
            # scratch working directory rather than touching an installation or real logs.
            test_workspace = out / 'test-workspace'
            for folder in ['attachments-capability-fixture', 'attachments-registry-fixture']:
                (test_workspace / 'work/nightly-migration-20261123' / folder).mkdir(parents=True, exist_ok=True)
            for version in versions:
                key = version['key']
                pack = ROOT / 'packs' / key
                if key == 'attachments':
                    names = ['preview_test', 'preview_compose_test', 'child_guard_test', 'delta_test',
                             'behavior_test', 'runtime_test', 'menu_test', 'registry_test',
                             'scope_rollout_test', 'native_menu_test', 'labels_test', 'dune_scope_test',
                             'side_contract_test', 'side_control_test', 'side_preview_test', 'side_rollout_test',
                             'grip_pose_test', 'side_paint_test', 'side_paint_runtime_test',
                             'side_model_records_test', 'side_startup_test']
                elif key == 'ui-overhaul':
                    names = ['layout_test']
                else:
                    names = ['tick_dispatch_test', 'verified_fields_test']
                for name in names:
                    cpp = name.startswith('side_') and key == 'attachments'
                    file = pack / 'tests' / (name + ('.cpp' if cpp else '.c'))
                    exe = out / key / (name + '.exe')
                    links = []
                    if key == 'attachments' and not cpp:
                        links = [ROOT / 'test-support/safety_stub.c', ROOT / 'test-support/side_stub.c']
                    call(flags(cpp) + ['-UNDEBUG', '-I', pack / 'src', '-I', ROOT / 'test-support/hellforge-editor',
                                       file, *links, '-o', exe])
                    runs = [[], ['partial'], ['partial', 'none']] if name == 'delta_test' else [[]]
                    for run in runs:
                        text = call([exe, *run], cwd=test_workspace)
                        test_results.append({'pack': key, 'test': name, 'args': run, 'result': 'passed', 'output': text})
                    print(f'TEST PASS: {key}/{name}', flush=True)
        report = {'builds': results, 'focused_tests': test_results,
                  'note': 'No game or co-op session is launched. Other retained historical fixtures are supplied but not run by this profile.'}
        (out / 'build-report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    except Exception as error:
        (out / 'build-failure.txt').write_text(str(error), encoding='utf-8')
        raise


if __name__ == '__main__':
    main()
