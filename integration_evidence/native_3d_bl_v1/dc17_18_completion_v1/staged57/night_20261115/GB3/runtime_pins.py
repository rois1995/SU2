"""GB3: this file is PREP1/runtime_pins.py with NEW, RECORD_NAME and the NEW / RECORD digests changed and this first
paragraph added. The unattended upgrade of 2026-12-09 06:34-06:35 replaced libc6 (2.39-0ubuntu8.12 -> 8.13:
ld-linux-x86-64.so.2, libc.so.6, libdl.so.2, libm.so.6, libpthread.so.0), and the GB3 gate chain stopped in G5 OFF at
`verify` (gate_chain.log 06:52:09). NEW and RECORD now name the cumulative manifest GB3/runtime_20261209 (the PREP1
manifest with the five glibc digests of the files on disk now); the PREP1 / QC1 / CO1 / ZR1 manifests and records and
PREP1/runtime_pins.py stay sealed evidence. Test-script change only, as PREP1 (libicu, 2026-12-08), QC1 (libuuid,
2026-12-04) and CO1 (libevent, libicu, 2026-12-02); see runtime_20261209/NOTE.txt. The text below is PREP1's.

PREP1: this file is SURF1A/runtime_pins.py with NEW, RECORD_NAME and the NEW / RECORD digests changed and this
first paragraph added. The unattended upgrade of 2026-12-08 06:41 replaced libicu74 (74.2-1ubuntu3.2 -> 3.3:
libicudata.so.74.2, libicuuc.so.74.2), and the PREP1 gate-chain preflight stopped at `verify`. NEW and RECORD now
name the cumulative manifest PREP1/runtime_20261208 (the QC1 manifest with the two libicu digests of the file on
disk now); the QC1 / CO1 / ZR1 manifests and records and SURF1A/runtime_pins.py stay sealed evidence. Test-script
change only, as QC1 (libuuid, 2026-12-04) and CO1 (libevent, libicu, 2026-12-02). The text below is SURF1A's.

SURF1A: this file is PORT1A/runtime_pins.py unchanged except this first paragraph (PORT1A's is QC1's unchanged);
the manifest in force is still QC1/runtime_20261204 (read by path, not copied). A host library change after
2026-12-04 fails `verify` and needs a new manifest first.

QC1: bind the inherited run controllers to the runtime-library manifest in force since 2026-12-04 06:32.

QC1 (2026-12-04): the unattended upgrade of 2026-12-04 06:32 replaced libuuid1 (2.39.3-9ubuntu6.6 -> 6.7). NEW and
RECORD now name the cumulative manifest QC1/runtime_20261204 (the four CO1 changes plus libuuid); the CO1 files stay
sealed evidence. The checks that ran before the upgrade are kept as controls/build696_pre_libuuid and run again.
The text below is CO1's.

CO1: bind the inherited run controllers to the runtime-library manifest in force since 2026-12-02 06:15.

This file is ZR1/runtime_pins.py with the manifest and record of CO1/runtime_20261202b (cumulative: libudev1 of
2026-11-30 plus libevent and libicu of the unattended upgrade of 2026-12-02 06:15) in place of ZR1/runtime_20261202.
CO1 loads it under the module name `runtime_pins`, so every inherited user (the ZR1 run_controls_runtime and its G3
rebinding) reads this manifest and its cumulative change list. The text below is ZR1's.


Every inherited controller (G5 full controller and isolated restart, the N4 prefix controller of G2 / GQ, the
first-collapse, BL, merit, 2D and saved-current safeguards, G3) pins
R / "runtime_20261113_474/loaded_runtime_pins.json" (R = staged57) and asserts that every pinned library is unchanged.
A system update on 2026-11-30 replaced one pinned library (libudev1 255.4-1ubuntu8.18 -> 8.19, see change_record.json).
The historical manifest is sealed evidence and is not edited. ZR1 instead binds each generated controller source to the
new manifest by one exact text replacement of the relative literal OLD -> NEW: both files live under R, so every
`R / ...` or `STAGED / ...` expression keeps its base, and a wrong base fails loudly (missing file). The new manifest
equals the old one except for the digests listed in the change record; `verify` proves that before any use.
"""

from hashlib import sha256
import json
from pathlib import Path

SELF = Path(__file__).resolve()
R = SELF.parents[2]  # staged57
OLD = 'runtime_20261113_474/loaded_runtime_pins.json'
NEW = 'night_20261115/GB3/runtime_20261209/loaded_runtime_pins.json'
RECORD_NAME = 'night_20261115/GB3/runtime_20261209/change_record.json'
OLD_PATH, NEW_PATH, RECORD = R / OLD, R / NEW, R / RECORD_NAME
OLD_SHA = 'e2daaed3b3b33a648db277ce13f2172d51eb919f5f36e1c95456fe42af6357d7'
NEW_SHA = '9e4d6339b930e3f8ab497b6cfcafe149e5891a6704e53c7c2f84a1dac805ac47'
RECORD_SHA = '2ccf6f7ceeed8574271a177fa07825e2d5d32acc953adccb29faee549cc27cd9'
# Pinned in every ZR1 receipt that uses the new manifest.
PINNED = (SELF, NEW_PATH, RECORD)

# Anchors in the inherited sources (each must occur exactly once where it is used).
PINS_ANCHOR = '    input_hashes.update(runtime_pins)'
RESTART_ANCHOR = '            compile(source, str(BASE), "exec")\n'
VALIDATE_ANCHOR = '    compile(source, str(BASE), "exec")\n    return helper, inherited, source\n'
RESTART_PINS = 'RUNTIME_MANIFEST, EVENTS'
MERIT_ANCHOR = " module.CASE_ROOT=HERE/'cases';"
SAVED_ANCHOR = " exec(compile(text,str(path),'exec'),{'__name__':'__main__','__file__':str(path),'CASE_ROOT'"


def sha(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def replace_once(source, old, new):
    assert source.count(old) == 1, (old, source.count(old))
    return source.replace(old, new, 1)


def verify(current=True):
    """The three files are the sealed ones, NEW equals OLD except the recorded changes (same keys, same order), and,
    with `current`, every pin of NEW holds on this host now. Returns the new manifest."""
    for path, digest in ((OLD_PATH, OLD_SHA), (NEW_PATH, NEW_SHA), (RECORD, RECORD_SHA)):
        assert sha(path) == digest, path
    old, new, record = (json.loads(path.read_text()) for path in (OLD_PATH, NEW_PATH, RECORD))
    assert record['old_manifest'] == {'path': str(OLD_PATH), 'sha256': OLD_SHA, 'entries': len(old)}, RECORD
    assert record['new_manifest'] == {'path': str(NEW_PATH), 'sha256': NEW_SHA, 'entries': len(new)}, RECORD
    assert list(old) == list(new), 'the manifests must pin the same paths in the same order'
    changed = {row['path']: row for row in record['changed']}
    assert changed and changed.keys() <= old.keys(), RECORD
    for path, digest in old.items():
        row = changed.get(path)
        if row is None:
            assert new[path] == digest, path
        else:
            assert digest == row['old_sha256'] != row['new_sha256'] == new[path], path
    if current:
        stale = [path for path, digest in new.items() if sha(path) != digest]
        if stale:
            raise RuntimeError(f'runtime dependency changed after {RECORD}: {stale}')
    return new


def bind(source, count=1):
    """Retarget an inherited source from the sealed manifest to NEW (`count` occurrences of the literal)."""
    assert source.count(OLD) == count, (OLD, source.count(OLD), count)
    return source.replace(OLD, NEW)


def bind_controller(source):
    """A controller that pins its manifest into `input_hashes`: retarget it and pin the change record beside it."""
    source = bind(source)
    record = f'    input_hashes[{str(RECORD)!r}] = sha(Path({str(RECORD)!r}))'
    return replace_once(source, PINS_ANCHOR, PINS_ANCHOR + '\n' + record)


def bind_restart(name, source):
    """A generated restart wrapper retargets its inherited runner (or validator) source at launch time: insert the same
    exact replacement before the wrapper compiles that source. The runner also pins the change record."""
    if name == 'run_restart':
        pad, anchor = ' ' * 12, RESTART_ANCHOR
        lines = (f'{pad}old_runtime, new_runtime = {RESTART_PINS!r}, '
                 f'{"RUNTIME_MANIFEST, STAGED / " + repr(RECORD_NAME) + ", EVENTS"!r}\n'
                 f'{pad}assert source.count(old_runtime) == 1, old_runtime\n'
                 f'{pad}source = source.replace(old_runtime, new_runtime, 1)\n')
    else:
        assert name == 'validate_restart', name
        pad, anchor = ' ' * 4, VALIDATE_ANCHOR
        lines = ''
    lines += (f'{pad}assert source.count({OLD!r}) == 1, {OLD!r}\n'
              f'{pad}source = source.replace({OLD!r}, {NEW!r})\n')
    return replace_once(source, anchor, lines + anchor)


def bind_remaining(source):
    """The P6c remaining-check driver (BL, 2D, merit481, saved481 / saved_current) after run_shared.other_source:
    its two direct run_cases.main calls, the merit481 module constant and the saved-surface driver text it executes."""
    source = bind(source, count=2)
    source = replace_once(source, MERIT_ANCHOR,
                          f" assert module.RUNTIME_PINS==R/{OLD!r};module.RUNTIME_PINS=R/{NEW!r};" + MERIT_ANCHOR[1:])
    return replace_once(source, SAVED_ANCHOR,
                        f" assert text.count({OLD!r})==1,{OLD!r};text=text.replace({OLD!r},{NEW!r})\n" + SAVED_ANCHOR)


def self_check():
    new = verify()
    probe = f'    runtime_manifest=R / "{OLD}"\n{PINS_ANCHOR}\n'
    bound = bind_controller(probe)
    assert OLD not in bound and NEW in bound and str(RECORD) in bound
    print(f'Runtime manifest in force: {NEW_PATH} ({len(new)} pins, all hold now; change record {RECORD_SHA[:12]}).')


if __name__ == '__main__':
    self_check()
