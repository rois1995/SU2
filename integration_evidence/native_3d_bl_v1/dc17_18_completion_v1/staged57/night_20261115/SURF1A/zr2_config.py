"""ZR2 design 2.3: historical S controls keep ADAP_NATIVE_LOCAL_PATCH= NO.

ZR2 makes an omitted ADAP_NATIVE_LOCAL_PATCH follow ADAP_NATIVE_LOCAL_SURFACE. A derived configuration of a historical
S control (every lab probe value, the witness-off control, any S control compared with a reference older than ZR2)
must keep its old behaviour, so it gets the line `ADAP_NATIVE_LOCAL_PATCH= NO` when it enables the surface option and
does not name the patch key. Its switches and comparators stay as they are.

The standing controls derive their launch configurations through DEF1's `legacy_config.derived` (called by
`legacy_config.prepared` before a launch and by `legacy_config.verify_case` when the launch is authenticated). `install`
wraps that one function: the DEF1 lines first, unchanged, then the ZR2 line. Every insertion is part of the returned
`inserted` list (so `prepared` seals it in the case's legacy_config.json) and is appended to LEDGER.

This module never applies to the new-default G5 S runs or to CL10 (their configurations must NOT name the key).
"""

from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re

KEY = 'ADAP_NATIVE_LOCAL_PATCH'
LINE = b'ADAP_NATIVE_LOCAL_PATCH= NO'
# Active (uncommented) option lines; SU2 option names and YES/NO values are matched without regard to case.
SURFACE_YES = re.compile(rb'(?im)^[ \t]*ADAP_NATIVE_LOCAL_SURFACE[ \t]*=[ \t]*YES[ \t]*(?:%[^\r\n]*)?\r?$')
PATCH_ANY = re.compile(rb'(?im)^[ \t]*ADAP_NATIVE_LOCAL_PATCH[ \t]*=')
LEDGER = None  # set by the entry point; one JSON line per insertion


def digest(data):
    return hashlib.sha256(data).hexdigest()


def needs_patch_no(blob):
    """True when the configuration enables the surface option and does not name the patch key."""
    return bool(SURFACE_YES.search(blob)) and not PATCH_ANY.search(blob)


def append_line(blob, line):
    """Append one option line with DEF1's separator rule (keep every existing byte)."""
    separator = b'\r\n' if b'\r\n' in blob else b'\n'
    prefix = b'' if not blob or blob.endswith(b'\n') else separator
    return blob + prefix + line + separator


def record(before, after, inserted):
    if LEDGER is None:
        return
    row = {'utc': datetime.now(timezone.utc).isoformat(), 'pid': os.getpid(), 'input_sha256': digest(before),
           'output_sha256': digest(after), 'inserted_lines': inserted}
    Path(LEDGER).parent.mkdir(parents=True, exist_ok=True)
    with open(LEDGER, 'a') as out:
        out.write(json.dumps(row, sort_keys=True) + '\n')


def wrap(legacy_derived):
    """DEF1's derivation followed by the ZR2 rule (idempotent: a wrapped function is returned unchanged)."""
    if getattr(legacy_derived, 'zr2_legacy', None) is not None:
        return legacy_derived

    def derived(blob):
        data, inserted = legacy_derived(blob)
        if not needs_patch_no(data):
            return data, inserted
        final = append_line(data, LINE)
        lines = [*inserted, LINE.decode()]
        record(blob, final, lines)
        return final, lines

    derived.zr2_legacy = legacy_derived
    derived.__doc__ = 'DEF1 legacy derivation plus the ZR2 2.3 line ADAP_NATIVE_LOCAL_PATCH= NO.'
    return derived


def install(module, *scopes):
    """Wrap `module.derived` (DEF1 legacy_config) and rebind every scope that imported the name directly."""
    wrapped = wrap(module.derived)
    module.derived = wrapped
    for scope in scopes:
        if 'derived' in scope:
            scope['derived'] = wrapped
    return wrapped


def installed(module, *scopes):
    """The hook is live in the module (so prepared / verify_case use it) and in each given scope."""
    wrapped = module.derived
    if getattr(wrapped, 'zr2_legacy', None) is None:
        return False
    return (module.prepared.__globals__['derived'] is wrapped and module.verify_case.__globals__['derived'] is wrapped
            and all(scope.get('derived') is wrapped for scope in scopes))


def census(gates):
    """Per gate {name: config path}: the DEF1 lines and the ZR2 line the derivation would insert (no launch)."""
    rows = {}
    for name, path in gates.items():
        blob = Path(path).read_bytes()
        rows[name] = {'config': str(path), 'sha256': digest(blob), 'surface_yes': bool(SURFACE_YES.search(blob)),
                      'patch_key_present': bool(PATCH_ANY.search(blob)), 'zr2_insertion': needs_patch_no(blob)}
    return rows


def scan(root):
    """Every launched run.cfg under root: a surface-enabled configuration without the patch key is a violation."""
    rows, violations = [], []
    for path in sorted(Path(root).glob('**/run.cfg')):
        blob = path.read_bytes()
        row = {'path': str(path), 'sha256': digest(blob), 'surface_yes': bool(SURFACE_YES.search(blob)),
               'patch_key_present': bool(PATCH_ANY.search(blob))}
        rows.append(row)
        if row['surface_yes'] and not row['patch_key_present']:
            violations.append(row)
    return {'root': str(root), 'scanned': len(rows), 'surface_enabled': sum(row['surface_yes'] for row in rows),
            'violations': violations}


def self_check():
    """Synthetic derivations (no ledger row is written)."""
    global LEDGER
    saved, LEDGER = LEDGER, None
    try:
        return _examples()
    finally:
        LEDGER = saved


def _examples():
    def legacy(blob):  # a DEF1-like stand-in: appends ADAP_NORM when absent
        if re.search(rb'(?im)^[ \t]*ADAP_NORM[ \t]*=', blob):
            return blob, []
        return append_line(blob, b'ADAP_NORM= 1.0'), ['ADAP_NORM= 1.0']

    derived = wrap(legacy)
    assert wrap(derived) is derived
    examples = (
        # surface YES, key absent -> DEF1 line, then the ZR2 line
        (b'ADAP_NATIVE_LOCAL_SURFACE= YES\n', b'ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NORM= 1.0\n' + LINE + b'\n',
         ['ADAP_NORM= 1.0', LINE.decode()]),
        # CRLF and no trailing newline, lower case spelling
        (b'adap_native_local_surface = yes\r\nADAP_NORM= 2', b'adap_native_local_surface = yes\r\nADAP_NORM= 2\r\n' + LINE
         + b'\r\n', [LINE.decode()]),
        # key present (either value) -> nothing from ZR2
        (b'ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NATIVE_LOCAL_PATCH= YES\nADAP_NORM= 1\n',
         b'ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NATIVE_LOCAL_PATCH= YES\nADAP_NORM= 1\n', []),
        (b'ADAP_NATIVE_LOCAL_SURFACE= YES\n ADAP_NATIVE_LOCAL_PATCH=NO\nADAP_NORM= 1\n',
         b'ADAP_NATIVE_LOCAL_SURFACE= YES\n ADAP_NATIVE_LOCAL_PATCH=NO\nADAP_NORM= 1\n', []),
        # surface NO, absent, or commented out -> nothing from ZR2
        (b'ADAP_NATIVE_LOCAL_SURFACE= NO\nADAP_NORM= 1\n', b'ADAP_NATIVE_LOCAL_SURFACE= NO\nADAP_NORM= 1\n', []),
        (b'ADAP_NORM= 1\n', b'ADAP_NORM= 1\n', []),
        (b'% ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NORM= 1\n', b'% ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NORM= 1\n', []),
        # a commented patch key does not count as present
        (b'ADAP_NATIVE_LOCAL_SURFACE= YES % on\n% ADAP_NATIVE_LOCAL_PATCH= YES\nADAP_NORM= 1\n',
         b'ADAP_NATIVE_LOCAL_SURFACE= YES % on\n% ADAP_NATIVE_LOCAL_PATCH= YES\nADAP_NORM= 1\n' + LINE + b'\n',
         [LINE.decode()]),
    )
    for original, final, inserted in examples:
        assert derived(original) == (final, inserted), (original, derived(original))
        again, more = derived(final)
        assert again == final and LINE.decode() not in more  # a derived configuration is a fixed point
    return len(examples)
