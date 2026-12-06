"""SURF1 D1 prototype: dry apply and syntax check without touching the source tree or the build tree.
1. Export the HEAD copies of Common, SU2_CFD and UnitTests (git archive) into <dry>, link externals.
2. Run apply_s1d1.py --root <dry> (the same anchors and HEAD asserts as the chain).
3. Compile with -fsyntax-only (nice 19, one at a time) every translation unit that the build-697 ninja deps list as
   depending on an edited file, with its exact compile command and the source path replaced by the dry copy.
Usage: s1d1_syntax.py <dry folder (new or empty)>. Exit 0 only when every unit compiles. Read-only for the repository."""
import json, shlex, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
B = REPO / 'integration_evidence/build-integrated-v3-p5-20261114'
NINJA = REPO / 'integration_evidence/build-integrated-v2/tools/ninja'
APPLY = HERE / 'apply_s1d1.py'

dry = Path(sys.argv[1]).resolve()
dry.mkdir(parents=True, exist_ok=True)
assert not any(dry.iterdir()), f'{dry} is not empty'
archive = subprocess.run(['git', '-C', str(REPO), 'archive', 'HEAD', 'Common', 'SU2_CFD', 'UnitTests'],
                         capture_output=True, check=True).stdout
subprocess.run(['tar', '-x', '-C', str(dry)], input=archive, check=True)
(dry / 'externals').symlink_to(REPO / 'externals')
subprocess.run([sys.executable, '-B', str(APPLY), '--root', str(dry)], check=True)
edited = subprocess.run([sys.executable, '-B', str(APPLY), '--list'], capture_output=True, text=True,
                        check=True).stdout.split()
edited.append(subprocess.run([sys.executable, '-B', str(APPLY), '--new'], capture_output=True, text=True,
                             check=True).stdout.strip())
# Objects that depend on an edited file (the new include is reached through CNativeLocalCore3DSurface.cpp; NativeRemeshRun.inc through its host units).
deps = subprocess.run([str(NINJA), '-C', str(B), '-t', 'deps'], capture_output=True, text=True, check=True).stdout
names = [Path(p).name for p in edited if not p.endswith('SURF1D1.inc')]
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
        warnings = [l for l in r.stderr.splitlines() if 'warning' in l and any(n in l for n in names + ['SURF1D1.inc'])]
        if warnings:
            print('\n'.join(warnings[:20]))
sys.exit(0 if ok else 1)
