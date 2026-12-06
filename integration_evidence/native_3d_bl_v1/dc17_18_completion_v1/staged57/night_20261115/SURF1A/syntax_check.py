"""SURF1A: dry apply of the staged code and syntax check, without touching the source tree or the build tree
(SURF1/d1/s1d1_syntax.py adapted: the staged files are copied instead of the prototype edits).
1. Export the HEAD copies of Common, SU2_CFD and UnitTests (git archive) into <dry>, link externals.
2. Copy the staged files (rev 6: eleven; rev 9: thirteen; rev 10: fourteen) to their destinations in <dry>: all but the new include
   must exist at HEAD, the new include must not.
3. Compile with -fsyntax-only (nice 19, one at a time) every translation unit that the build-697 ninja deps list as
   depending on a changed file (the new include is reached through CNativeLocalCore3DSurface.cpp), with its exact
   compile command and the source path replaced by the dry copy.
Usage: syntax_check.py <dry folder (new or empty)>. Exit 0 only when every unit compiles. Read-only for the repository."""
import json, shlex, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
B = REPO / 'integration_evidence/build-integrated-v3-p5-20261114'
NINJA = REPO / 'integration_evidence/build-integrated-v2/tools/ninja'
TARGET = {'CNativeLocalCore3D.hpp': 'Common/include/adaptation',
          'CNativeLocalCore3DPass.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalCore3DPatch.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalContact3D.hpp': 'Common/include/adaptation',
          'CNativeLocalContact3D.cpp': 'Common/src/adaptation/native_local',
          'CNativeMarkerTolerance3D.hpp': 'Common/include/adaptation',
          'CNativeLocalCore3DSurface.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalCore3DSurfaceFlips.inc': 'Common/src/adaptation/native_local',
          'NativeRemeshRun.inc': 'Common/src/adaptation/native_engine3d',
          'CNativeLocalCore3DSurface_tests.cpp': 'UnitTests/Common/adaptation',
          'native_local_fixture_access.hpp': 'UnitTests/Common/adaptation',
          'EngineControl.cpp': 'Common/src/adaptation/native_engine3d',  # rev 9 (ORD1)
          'CNativeDistributed3D_tests.cpp': 'UnitTests/Common/adaptation',  # rev 9 (ORD1 test)
          'EngineRound.hpp': 'Common/src/adaptation/native_engine3d'}  # rev 10 (ORD1 migration wait)
NEW = {'CNativeLocalCore3DSurfaceFlips.inc'}

dry = Path(sys.argv[1]).resolve()
dry.mkdir(parents=True, exist_ok=True)
assert not any(dry.iterdir()), f'{dry} is not empty'
archive = subprocess.run(['git', '-C', str(REPO), 'archive', 'HEAD', 'Common', 'SU2_CFD', 'UnitTests'],
                         capture_output=True, check=True).stdout
subprocess.run(['tar', '-x', '-C', str(dry)], input=archive, check=True)
(dry / 'externals').symlink_to(REPO / 'externals')
for name, folder in TARGET.items():
    destination = dry / folder / name
    assert destination.exists() == (name not in NEW), f'{destination}: existence at HEAD is not as staged'
    destination.write_bytes((HERE / 'staged_code' / name).read_bytes())
print(f'staged code applied to {dry} ({len(TARGET)} files, new: {sorted(NEW)})', flush=True)
deps = subprocess.run([str(NINJA), '-C', str(B), '-t', 'deps'], capture_output=True, text=True, check=True).stdout
names = [name for name in TARGET if name not in NEW]
objects, current = set(), None
for line in deps.splitlines():
    if line and not line.startswith(' '):
        current = line.split(':')[0]
    elif current and any(line.strip().endswith('/' + n) or line.strip() == n for n in names):
        objects.add(current)
commands = {e['output']: e for e in json.load(open(B / 'compile_commands.json'))}
ok = True
print(f'{len(objects)} translation units depend on {names}', flush=True)
for obj in sorted(objects):
    entry = commands[obj]
    source = Path(entry['file'])
    if not source.is_absolute():
        source = (Path(entry['directory']) / source).resolve()
    relative = source.relative_to(REPO)
    argv = shlex.split(entry['command'])
    out = argv.index('-o')
    del argv[out:out + 2]
    clean, skip = ['nice', '-n', '19'], False
    for a in argv:
        if skip:
            skip = False
            continue
        if a in ('-MQ', '-MF'):
            skip = True
            continue
        if a == '-MD' or a == '-c' or Path(a).name == source.name:
            continue
        clean.append(a)
    clean += ['-fsyntax-only', str(dry / relative)]
    r = subprocess.run(clean, cwd=entry['directory'], capture_output=True, text=True)
    print(('ok   ' if r.returncode == 0 else 'FAIL ') + str(relative), flush=True)
    if r.returncode:
        ok = False
        print(r.stderr[-8000:])
    else:
        warnings = [l for l in r.stderr.splitlines() if 'warning' in l and any(n in l for n in TARGET)]
        if warnings:
            print('\n'.join(warnings[:20]))
sys.exit(0 if ok else 1)
