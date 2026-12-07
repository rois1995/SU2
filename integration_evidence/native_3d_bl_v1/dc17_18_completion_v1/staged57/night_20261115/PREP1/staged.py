"""PREP1: the staged-file table for the python scripts, read from staged_files.txt (the one table of the harness;
staged_files.sh reads the same file for the bash scripts).

  staged.table()   {file name: destination folder}, exactly eight rows, in table order
  staged.paths()   the eight repository paths (destination/name)
  staged.manifest_rows(path, kind=None)   {file name: digest} of the eight staged files of a manifest (below)
  staged.production_diff_digest(path)     the production.diff digest of a review manifest
  python3 -B staged.py            prints "name destination" per row (exit 2 on a malformed table)
  python3 -B staged.py --manifest review|scratch PATH   prints "digest  name" for the eight staged files (exit 2 when
                                                        the manifest is not exactly that format)
  python3 -B staged.py --production-diff PATH           prints the production.diff digest of a review manifest
  python3 -B staged.py --self-check

(Codex PREP1 pass 1, blocker 5) The two manifest formats, and no other:
  review   reviews/staged_code_passN.sha256: exactly nine sha256sum rows with repository-relative paths, the eight
           staged files `<this folder>/staged_code/<name>` and `<this folder>/production.diff` (this folder = the PREP1
           folder of this script, relative to the repository root); `sha256sum -c` runs from the repository root;
  scratch  reviews/staged_code_scratchN.sha256: exactly eight sha256sum rows with bare file names (`sha256sum -c` runs
           in staged_code/).
In both, the eight names must be exactly the names of staged.table(); every digest is 64 lowercase hex digits; no name
twice. The normalized form of both is {file name: digest} of the eight staged files.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
TABLE = HERE / 'staged_files.txt'
COUNT = 8
ROOTS = ('Common/', 'UnitTests/')
REVIEW, SCRATCH = 'review', 'scratch'
DIGEST = re.compile(r'[0-9a-f]{64}')
PATCH_NAME = 'production.diff'


def parse(text):
    rows = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        words = line.split()
        assert len(words) == 2, f'staged_files.txt: {line!r} is not "name destination"'
        name, destination = words
        assert name not in rows, f'staged_files.txt: duplicate {name}'
        assert destination.startswith(ROOTS) and '/' not in name, f'staged_files.txt: {line!r}'
        rows[name] = destination
    assert len(rows) == COUNT, f'staged_files.txt must name exactly {COUNT} files, found {len(rows)}'
    return rows


def table():
    return parse(TABLE.read_text())


def paths():
    return [f'{destination}/{name}' for name, destination in table().items()]


def folder_prefix():
    """This PREP1 folder relative to the repository root (the path prefix of every review manifest row)."""
    root = subprocess.check_output(['git', 'rev-parse', '--show-toplevel'], cwd=HERE, text=True).strip()
    return HERE.relative_to(Path(root).resolve()).as_posix()


def parse_manifest(text, names, prefix, kind=None):
    """(Codex PREP1 pass 1, blocker 5) One manifest text -> (kind, {name: digest} of the eight staged files,
    production.diff digest or None). `names`: the staged names (staged.table()); `prefix`: this folder relative to the
    repository root; `kind`: REVIEW or SCRATCH to require that format, None to accept either."""
    assert kind in (None, REVIEW, SCRATCH), kind
    entries = []
    for line in text.splitlines():
        if not line.strip():
            continue
        words = line.split()
        assert len(words) == 2, f'manifest row {line!r} is not "digest  path"'
        digest, path = words
        assert DIGEST.fullmatch(digest), f'manifest row {line!r}: not a sha256 digest'
        entries.append((path, digest))
    paths_seen = [path for path, _ in entries]
    assert len(paths_seen) == len(set(paths_seen)), f'manifest names a path twice: {sorted(paths_seen)}'
    bare = all('/' not in path for path in paths_seen)
    found = SCRATCH if bare else REVIEW
    assert kind is None or found == kind, f'a {kind} manifest was required, the rows are of the {found} format'
    rows, patch = {}, None
    if found == SCRATCH:
        assert len(entries) == COUNT, f'a scratch manifest holds exactly {COUNT} rows, found {len(entries)}'
        rows = dict(entries)
    else:
        assert len(entries) == COUNT + 1, f'a review manifest holds exactly {COUNT + 1} rows, found {len(entries)}'
        staged_dir = f'{prefix}/staged_code/'
        for path, digest in entries:
            if path == f'{prefix}/{PATCH_NAME}':
                patch = digest
            elif path.startswith(staged_dir) and '/' not in path[len(staged_dir):]:
                rows[path[len(staged_dir):]] = digest
            else:
                raise AssertionError(f'review manifest row {path!r} is neither {staged_dir}<name> nor '
                                     f'{prefix}/{PATCH_NAME}')
        assert patch is not None, f'the review manifest has no {prefix}/{PATCH_NAME} row'
    assert sorted(rows) == sorted(names), f'the manifest names {sorted(rows)}, the table {sorted(names)}'
    return found, rows, patch


def read_manifest(path, kind=None):
    return parse_manifest(Path(path).read_text(), list(table()), folder_prefix(), kind)


def manifest_rows(path, kind=None):
    """{file name: digest} of the eight staged files of a review or scratch manifest (kind: require that format)."""
    return read_manifest(path, kind)[1]


def production_diff_digest(path):
    """The production.diff digest of a review manifest (checked only before the release copy: release_steps.sh step 3
    writes production.diff again after the production commit)."""
    return read_manifest(path, REVIEW)[2]


def self_check():
    rows = table()
    for bad in ('a.cpp Common/x\n' * 2, 'a.cpp SU2_CFD/x\n', 'a.cpp\n', ''):
        try:
            parse(bad)
        except AssertionError:
            continue
        raise AssertionError(f'a malformed table was accepted: {bad!r}')
    # (Codex PREP1 pass 1, blocker 5) The two manifest formats on synthetic texts with this folder's prefix.
    names = list(rows)
    prefix = folder_prefix()
    digest = lambda index: f'{index:064x}'
    review_rows = [f'{digest(9)}  {prefix}/{PATCH_NAME}'] + [f'{digest(i)}  {prefix}/staged_code/{name}'
                                                            for i, name in enumerate(names)]
    scratch_rows = [f'{digest(i)}  {name}' for i, name in enumerate(names)]
    expected = {name: digest(i) for i, name in enumerate(names)}
    joined = lambda lines: '\n'.join(lines) + '\n'
    assert parse_manifest(joined(review_rows), names, prefix) == (REVIEW, expected, digest(9))
    assert parse_manifest(joined(review_rows), names, prefix, REVIEW)[1] == expected
    assert parse_manifest(joined(scratch_rows), names, prefix, SCRATCH) == (SCRATCH, expected, None)
    other = 'integration_evidence/other/PREP1'
    negatives = {
        'review without production.diff': (review_rows[1:], None),
        'review with a tenth row': (review_rows + [f'{digest(10)}  {prefix}/staged_code/extra.cpp'], None),
        'review with a staged file of another folder': (review_rows[:1] + [review_rows[1].replace(prefix, other)]
                                                        + review_rows[2:], None),
        'review with production.diff of another folder': ([review_rows[0].replace(prefix, other)] + review_rows[1:],
                                                          None),
        'review with a staged file in a subfolder': (review_rows[:1] + [review_rows[1].replace('staged_code/',
                                                                                               'staged_code/x/')]
                                                     + review_rows[2:], None),
        'review with one row twice': (review_rows + review_rows[-1:], None),
        'review read as scratch': (review_rows, SCRATCH),
        'scratch read as review': (scratch_rows, REVIEW),
        'scratch with seven rows': (scratch_rows[:-1], None),
        'scratch with a name outside the table': (scratch_rows[:-1] + [f'{digest(7)}  other.cpp'], None),
        'scratch with a ninth row': (scratch_rows + [f'{digest(9)}  {PATCH_NAME}'], None),
        'mixed bare and path rows': (scratch_rows[:-1] + [review_rows[-1]], None),
        'a short digest': ([scratch_rows[0][1:]] + scratch_rows[1:], None),
        'a three-column row': ([scratch_rows[0] + ' extra'] + scratch_rows[1:], None),
        'an empty manifest': ([], None),
    }
    for name, (lines, kind) in negatives.items():
        try:
            parse_manifest(joined(lines), names, prefix, kind)
        except AssertionError:
            continue
        raise AssertionError(f'a malformed manifest was accepted: {name}')
    # The file readers on the same texts (the CLI paths of release_steps.sh).
    with tempfile.TemporaryDirectory(prefix='prep1-staged-') as temp:
        review_path, scratch_path = Path(temp) / 'review.sha256', Path(temp) / 'scratch.sha256'
        review_path.write_text(joined(review_rows))
        scratch_path.write_text(joined(scratch_rows))
        assert manifest_rows(review_path, REVIEW) == manifest_rows(scratch_path, SCRATCH) == expected
        assert production_diff_digest(review_path) == digest(9)
        try:
            production_diff_digest(scratch_path)
            raise AssertionError('a scratch manifest has no production.diff row')
        except AssertionError as error:
            assert 'review manifest was required' in str(error), error
    print(f'staged table self-check passed: {len(rows)} files ({", ".join(rows)}); duplicate, foreign root, '
          'one-column and empty tables refused. Manifests: the review (9 rows under '
          f'{prefix}) and scratch (8 bare names) formats normalize to the same rows; {len(negatives)} malformed '
          'manifests refused.')


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['--self-check']:
            self_check()
        elif len(sys.argv) == 4 and sys.argv[1] == '--manifest' and sys.argv[2] in (REVIEW, SCRATCH):
            for name, digest in manifest_rows(sys.argv[3], sys.argv[2]).items():
                print(f'{digest}  {name}')
        elif len(sys.argv) == 3 and sys.argv[1] == '--production-diff':
            print(production_diff_digest(sys.argv[2]))
        elif len(sys.argv) == 1:
            for name, destination in table().items():
                print(name, destination)
        else:
            print(__doc__, file=sys.stderr)
            raise SystemExit(2)
    except (AssertionError, OSError, subprocess.CalledProcessError) as error:
        print(f'STAGED TABLE REFUSED: {error}', file=sys.stderr)
        raise SystemExit(2)
