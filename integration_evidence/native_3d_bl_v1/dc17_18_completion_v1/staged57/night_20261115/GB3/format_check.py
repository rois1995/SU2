"""GB3: clang-format dry run (repository .clang-format) on the lines of the staged files that differ from HEAD; a new
file is checked whole. Copied from F1/format_check.py (table with a third column tracked | new). Read-only. Prints the
violations; exit 0 when none. Usage: format_check.py"""
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
ok = True
for line in (HERE / 'staged_files.txt').read_text().splitlines():
    if not line.strip() or line.startswith('#'):
        continue
    name, folder, kind = line.split()
    staged = HERE / 'staged_code' / name
    if kind == 'new':
        head = b''
    else:
        head = subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{folder}/{name}'], capture_output=True,
                              check=True).stdout
    diff = subprocess.run(['diff', '-U0', '-', str(staged)], input=head, capture_output=True).stdout.decode()
    ranges = []
    for match in re.finditer(r'^@@ -\S+ \+(\d+)(?:,(\d+))? @@', diff, re.M):
        start, count = int(match[1]), int(match[2] or 1)
        if count:
            ranges.append(f'--lines={start}:{start + count - 1}')
    if not ranges:
        continue
    # clang-format reads the style from the file's directory upwards: run it on a copy at the repository path's name.
    result = subprocess.run(['clang-format', '--dry-run', f'--style=file:{REPO}/.clang-format', *ranges,
                             f'--assume-filename={REPO}/{folder}/{name}'], input=staged.read_bytes(), capture_output=True)
    warnings = [l for l in result.stderr.decode().splitlines() if 'warning' in l or 'error' in l]
    print(f'{name}: {len(ranges)} changed ranges, {len(warnings)} violations')
    for w in warnings[:20]:
        print('  ' + w)
    ok = ok and not warnings
sys.exit(0 if ok else 1)
