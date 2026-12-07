"""PREP1: the staged-file table for the python scripts, read from staged_files.txt (the one table of the harness;
staged_files.sh reads the same file for the bash scripts).

  staged.table()   {file name: destination folder}, exactly eight rows, in table order
  staged.paths()   the eight repository paths (destination/name)
  python3 -B staged.py            prints "name destination" per row (exit 2 on a malformed table)
  python3 -B staged.py --self-check
"""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
TABLE = HERE / 'staged_files.txt'
COUNT = 8
ROOTS = ('Common/', 'UnitTests/')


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


def self_check():
    rows = table()
    for bad in ('a.cpp Common/x\n' * 2, 'a.cpp SU2_CFD/x\n', 'a.cpp\n', ''):
        try:
            parse(bad)
        except AssertionError:
            continue
        raise AssertionError(f'a malformed table was accepted: {bad!r}')
    print(f'staged table self-check passed: {len(rows)} files ({", ".join(rows)}); duplicate, foreign root, '
          'one-column and empty tables refused.')


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['--self-check']:
            self_check()
        else:
            for name, destination in table().items():
                print(name, destination)
    except AssertionError as error:
        print(f'STAGED TABLE REFUSED: {error}', file=sys.stderr)
        raise SystemExit(2)
