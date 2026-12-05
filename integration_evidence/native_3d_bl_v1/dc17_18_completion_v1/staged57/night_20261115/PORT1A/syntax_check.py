"""PORT1A: compile the changed translation units of the staged code with -fsyntax-only (nice 19), without touching the
build tree: the staged files are copied into the source tree, checked, and the tracked files restored by git checkout.
Run from the repository root. Exit 0 only when every unit compiles and the tree is clean again."""
import json, shlex, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
B = Path('integration_evidence/build-integrated-v3-p5-20261114')
TARGET = {'CNativeLocalCore3D.hpp': 'Common/include/adaptation', 'CNativeLocalCore3DMeasures.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalCore3DShift.cpp': 'Common/src/adaptation/native_local', 'CNativeLocalCore3DPass.cpp': 'Common/src/adaptation/native_local',
          'NativeRemeshRun.inc': 'Common/src/adaptation/native_engine3d', 'CNativeLocalCore3DShift_tests.cpp': 'UnitTests/Common/adaptation'}
UNITS = ('CNativeLocalCore3DMeasures.cpp', 'CNativeLocalCore3DShift.cpp', 'CNativeLocalCore3DPass.cpp', 'CNativeRemesher3D.cpp',
         'CNativeLocalCore3DShift_tests.cpp')
files = [f'{d}/{n}' for n, d in TARGET.items()]
assert subprocess.run(['git', 'diff', '--quiet', '--', 'Common', 'SU2_CFD', 'UnitTests']).returncode == 0, 'tree not clean'
ok = True
try:
    for n, d in TARGET.items():
        Path(d, n).write_bytes((HERE / 'staged_code' / n).read_bytes())
    seen = set()
    for e in json.load(open(B / 'compile_commands.json')):
        name = Path(e['file']).name
        if name not in UNITS or name in seen:
            continue
        seen.add(name)
        argv = shlex.split(e['command'])
        out = argv.index('-o'); del argv[out:out + 2]
        # Drop the dependency-file options (-MD; -MQ and -MF with their values) and add -fsyntax-only.
        clean, skip = ['nice', '-n', '19'], False
        for a in argv:
            if skip:
                skip = False
                continue
            if a in ('-MQ', '-MF'):
                skip = True
                continue
            if a != '-MD':
                clean.append(a)
        clean.append('-fsyntax-only')
        r = subprocess.run(clean, cwd=B / e['directory'] if not Path(e['directory']).is_absolute() else e['directory'],
                           capture_output=True, text=True)
        print(name, 'rc', r.returncode, flush=True)
        if r.returncode:
            ok = False
            print(r.stderr[-6000:])
        elif 'warning' in r.stderr:
            print('\n'.join(l for l in r.stderr.splitlines() if 'warning' in l)[:3000])
    assert seen == set(UNITS), seen
finally:
    subprocess.run(['git', 'checkout', '--'] + files, check=True)
    clean_tree = subprocess.run(['git', 'diff', '--quiet', '--', 'Common', 'SU2_CFD', 'UnitTests']).returncode == 0
    print('sources restored clean' if clean_tree else 'RESTORE FAILED')
    ok = ok and clean_tree
sys.exit(0 if ok else 1)
