"""GB3: dry apply of the staged code and syntax check, without touching the source tree or the build tree
(F1/syntax_check.py relabelled; the file set is the table staged_files.txt with its third column tracked | new).
1. Export the HEAD copies of Common, SU2_CFD and UnitTests (git archive) into <dry>, link externals.
2. Copy the seven staged files to their destinations in <dry>: a tracked one must exist at HEAD, a new one must not.
3. Compile with -fsyntax-only (nice 19, one at a time) the translation units of the three staged .cpp files (default),
   or with --all every unit that the build-700 ninja deps list as depending on a changed tracked file, with its exact
   compile command and the source path replaced by the dry copy.
NOT run during the GB3 staging night (the F1 gate chain owned the machine); a cheap pre-check before scratch_chain.sh.
Usage: syntax_check.py <dry folder (new or empty)> [--all]. Exit 0 only when every unit compiles. Read-only for the
repository."""
import importlib.util, json, shlex, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
B = REPO / 'integration_evidence/build-integrated-v3-p5-20261114'
NINJA = REPO / 'integration_evidence/build-integrated-v2/tools/ninja'
TARGET, NEW = {}, set()  # file name -> destination folder; the names of the new files
for _line in (HERE / 'staged_files.txt').read_text().splitlines():
    if _line.strip() and not _line.startswith('#'):
        _name, _folder, _kind = _line.split()
        TARGET[_name] = _folder
        if _kind == 'new':
            NEW.add(_name)
assert len(TARGET) == 7, TARGET
ALL = '--all' in sys.argv[2:]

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
if not ALL:  # only the units whose source file is a staged .cpp file
    objects = {o for o in objects if Path(commands[o]['file']).name in TARGET}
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
