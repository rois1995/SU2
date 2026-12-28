"""Read the same first local pass in the short and full HLPW5 diagnostic logs."""
from pathlib import Path
import hashlib
import re
import sys

here = Path(__file__).resolve().parent
old = here.parent / "HLPW5_CAD8/cad9/prefix1"
new = here / "prebl1"
log = Path(sys.argv[1])
assert __debug__ and hashlib.sha256(log.read_bytes()).hexdigest() + "  run.log" in (new / "outputs.sha256").read_text().splitlines()


def paths(directory, kind):
    return {f: h for h, f in (row.split() for row in (directory / (kind + ".sha256")).read_text().splitlines())}


for kind, count in (("inputs", 5), ("outputs", 2)):
    a, b = (paths(folder, kind) for folder in (old, new))
    same = sorted(f for f in a.keys() & b.keys() if a[f] == b[f])
    print("Identical", kind, *same)
    assert len(same) == count

# MPI stdout interleaves longer lines. Read only intact prefixes ending before the first splice.
def first(text, event, fields):
    rows = {}
    for hit in re.finditer(r"NATIVE3D_LOCAL_" + event + r" rank=(\d+) stage=0 pass=1 (.*?)(?=NATIVE3D_|\n)", text):
        rank = int(hit[1])
        values = dict(re.findall(r"(\w+)=([\d.e+-]+) ", hit[2]))
        assert rank not in rows
        rows[rank] = [float(values[k]) for k in fields]
        if len(rows) == 6:
            break
    assert set(rows) == set(range(6))
    return rows


for name, text in (("689406", (old / "stages.log").read_text()), ("689469", log.read_text())):
    core = first(text, "CORE", ["cells_in", "cells_out"])
    surface = first(text, "SURFACE", "faces_in faces_out splits_length splits_distance left_distance samples samples_unconverged seconds_distance seconds_samples".split())
    print(name, "rank cells_in cells_out faces_in faces_out length_splits distance_splits left_distance samples unconverged distance_s nested_samples_s")
    assert [core[i][0] for i in range(6)] == [216853, 203952, 199483, 198717, 197098, 208113]
    rows = [core[i] + surface[i] for i in range(6)]
    for i, row in enumerate(rows):
        print(i, *map(int, row[:-2]), *row[-2:])
    print("total counts", *[int(sum(v)) for v in list(zip(*rows))[:-2]])
    print("max rank seconds", *[max(v) for v in list(zip(*rows))[-2:]])
