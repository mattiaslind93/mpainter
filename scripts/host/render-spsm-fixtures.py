#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Import each .spsm onto the shaderball in an offscreen workspace and save a viewport PNG.

Every material runs in its own process and its own folder: File New on the
standard shaderball, a mesh-map bake, Shelf import and apply of the one .spsm,
then, once everything has loaded, one more draw from a fresh viewport without
EEVEE frame history (so the frame does not depend on the frames drawn before it).
That frame is written to <output>/renders/<name>.png and the import
report to <output>/work/<name>/spsm-render.json. Qt runs offscreen; no window
opens. The .spsm files are copied, never changed. Rerunning skips materials that
already have a PNG, so a crashed batch can resume.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MESH = ROOT / 'assets/meshes/Shader_Ball_JL_01.obj'


def runtime_env(runtime: Path, work: Path) -> dict:
    env = dict(os.environ)
    for key in ('BTS_SPSM_BITMAP_POLICY', 'BTS_SPSM_BITMAP_COLOR_POLICY', 'BTS_SPSM_LEVELS_POLICY',
                'BTS_SPSM_MASK_BITMAP_POLICY', 'BTS_FLATTEN_VERIFY_OUTPUT'):
        env.pop(key, None)
    for name, leaf in {'XDG_CONFIG_HOME': 'config', 'XDG_DATA_HOME': 'data', 'XDG_CACHE_HOME': 'cache',
                       'CFFIXED_USER_HOME': 'home', 'BLENDER_USER_RESOURCES': 'blender-user',
                       'BLENDER_USER_CONFIG': 'blender-config', 'BLENDER_USER_DATAFILES': 'blender-data',
                       'BLENDER_USER_SCRIPTS': 'blender-scripts', 'BLENDER_USER_EXTENSIONS': 'blender-extensions',
                       'MPAINTER_CACHE_DIR': 'blender-cache', 'BTS_RESOURCE_CACHE': 'resource-cache',
                       'BTS_RECOVERY_DIR': 'recovery', 'TMPDIR': 'tmp'}.items():
        path = work / leaf
        path.mkdir(parents=True, exist_ok=True)
        env[name] = str(path)
    env.update(QT_QPA_PLATFORM='offscreen', QT_QPA_OFFSCREEN_NO_GLX='1', BTS_HEADLESS_WORKSPACE='1',
               PYTHONDONTWRITEBYTECODE='1', BTS_SPSM_DEMO='1',
               BLENDER_SYSTEM_RESOURCES=str(runtime), BLENDER_SYSTEM_SCRIPTS=str(runtime / 'scripts'),
               BLENDER_SYSTEM_DATAFILES=str(runtime / 'datafiles'),
               BLENDER_SYSTEM_PYTHON=str(runtime / 'python'))
    # The app's own new-project default, so renders show the standard shaderball look.
    studio = runtime / 'datafiles/studiolights/world/default-studio.hdr'
    env.setdefault('BTS_ENVIRONMENT', str(studio if studio.exists() else ROOT / 'assets/environments/default-studio.hdr'))
    return env


def render(binary: Path, runtime: Path, source: Path, output: Path, timeout: int,
           export_maps: bool = False, repeats: int = 0) -> dict:
    name = source.stem
    png = output / 'renders' / (name + '.png')
    work = output / 'work' / name
    if png.exists():
        return {'material': source.name, 'status': 'skipped', 'reason': 'render exists'}
    if work.exists():
        shutil.rmtree(work)
    inputs = work / 'inputs'
    inputs.mkdir(parents=True)
    shutil.copyfile(source, inputs / source.name)
    env = runtime_env(runtime, work)
    env.update(BTS_SPSM_FIXTURES=str(inputs), BTS_SPSM_RENDER_PNG=str(png))
    if export_maps:
        env['BTS_FLATTEN_VERIFY_OUTPUT'] = '1'  # Also write the flattened channel maps.
    if repeats:
        env['BTS_SPSM_RENDER_REPEATS'] = str(repeats)
    else:
        env.pop('BTS_SPSM_RENDER_REPEATS', None)
    command = [str(binary), '--no-splash', '--workspace', '--environment', env['BTS_ENVIRONMENT'],
               '--gui-fix-demo', str(work), '--gui-fix-mesh', MESH.as_posix(),
               '--gui-fix-resolution', '512', '--library-dir', str(work / 'library'),
               '--recovery-dir', str(work / 'recovery'), '--autosave-seconds', '3600']
    start = time.monotonic()
    with (work / 'run.log').open('w') as log:
        try:
            code = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT,
                                  timeout=timeout).returncode
        except subprocess.TimeoutExpired:
            code = None
    result = {'material': source.name, 'exit_code': code, 'seconds': round(time.monotonic() - start, 1)}
    report = work / 'spsm-render.json'
    if code == 0 and png.exists() and report.exists():
        data = json.loads(report.read_text())
        result.update(status='rendered', render=str(png), report=str(report),
                      native_layers=len(data.get('spsm_native_layers') or []))
        if not data.get('history_free_frames_identical', False):
            # Frames drawn from fresh viewports in the same process differ.
            result.update(status='nondeterministic')
    else:
        tail = (work / 'run.log').read_text(errors='replace').splitlines()[-15:]
        result.update(status='failed' if code is not None else 'timeout', log_tail=tail)
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', type=Path, required=True, help='mpainter / mPainter executable')
    parser.add_argument('--runtime', type=Path, required=True,
                        help='Blender 5.2 resource folder (contains datafiles, scripts, python)')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--timeout', type=int, default=1200)
    parser.add_argument('--check-determinism', action='store_true',
                        help='Render every material a second time into <output>/repeat and fail unless both PNGs are byte-identical')
    parser.add_argument('--repeats', type=int, default=0,
                        help='Also redraw each material N more times from a fresh viewport in the same process; all frames must match')
    parser.add_argument('--export-maps', action='store_true',
                        help='Also export the flattened channel maps into work/<name>/gpu-export-0')
    parser.add_argument('fixtures', nargs='+', type=Path,
                        help='.spsm files or folders searched recursively')
    a = parser.parse_args()
    files = []
    for item in a.fixtures:
        files += sorted(item.rglob('*.spsm')) if item.is_dir() else [item]
    if not files:
        print('SKIP: no .spsm files')
        return 0
    a.output.mkdir(parents=True, exist_ok=True)
    (a.output / 'renders').mkdir(exist_ok=True)
    results = []
    for source in files:
        result = render(a.binary.resolve(), a.runtime.resolve(), source.resolve(), a.output.resolve(), a.timeout,
                        a.export_maps, a.repeats)
        print(json.dumps({k: v for k, v in result.items() if k != 'log_tail'}), flush=True)
        results.append(result)
    (a.output / 'renders.json').write_text(json.dumps(results, indent=2) + '\n')
    ok = all(r['status'] in ('rendered', 'skipped') for r in results)
    if a.check_determinism:
        repeat = a.output / 'repeat'
        (repeat / 'renders').mkdir(parents=True, exist_ok=True)
        for source in files:
            again = render(a.binary.resolve(), a.runtime.resolve(), source.resolve(), repeat.resolve(),
                           a.timeout, a.export_maps, a.repeats)
            first = a.output / 'renders' / (source.stem + '.png')
            second = repeat / 'renders' / (source.stem + '.png')
            same = first.exists() and second.exists() and first.read_bytes() == second.read_bytes()
            print(json.dumps({'material': source.name, 'deterministic': same}), flush=True)
            ok = ok and again['status'] in ('rendered', 'skipped') and same
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
