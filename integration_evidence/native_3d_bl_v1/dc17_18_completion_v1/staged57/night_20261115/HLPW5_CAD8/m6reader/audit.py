"""Cross-check the 688983 single-owner split reports against the original midpoint witnesses."""
from collections import Counter
import csv
from pathlib import Path
import re

base = Path(__file__).resolve().parent


def read(name, key):
    with (base / name).open() as stream:
        entries = list(csv.DictReader(stream))
    data = {key(r): r for r in entries}
    assert len(entries) == len(data)
    return data


def tri(row):
    return int(row["tri"])


def edge(row):
    return tuple(sorted(map(int, (row["a"], row["b"]))))


witness = read("../m6-angle-witness.csv", tri)
samples = read("ms1/support.csv", tri)
results = read("ms1/split.csv", edge)
assert witness.keys() == samples.keys() and len(witness) == 18
assert {edge(r) for r in samples.values()} == results.keys() and len(results) == 12
assert all(int(r["short"]) == 0 and int(r["star"]) > 0 for r in results.values())
assert {int(r["unconverged"]) for r in samples.values()} == {0}
worst = {}
for i, old in witness.items():
    k = int(old["edge"])
    ends = tuple(sorted(int(old["abc"[j % 3]]) for j in (k,k+1)))
    row = samples[i]
    assert edge(row) == ends and int(old["sample"]) == k+4
    assert float(old["tol"]) == float(row["tol"])
    assert float(old["distance"]) > float(row["tol"]) and float(row["midpoint"]) > float(row["tol"])
    assert int(row["refusal"]) == (3 if int(results[ends]["result"]) == 3 else 0)
    worst[ends] = max(worst.get(ends, 0), abs(float(old["distance"])-float(row["midpoint"])))
print("SplitSurface", Counter(int(r["result"]) for r in results.values()))
print("Largest midpoint distance differences (m)", sorted(worst.items(),key=lambda x: -x[1])[:3])

for name, n in [("M6",6),("HLPW5",8)]:
    path = "required-ratio.log" if name == "M6" else "required-hlpw5.log"
    rows = (base / path).read_text().splitlines()
    assert sum(line.startswith("RATIO ") for line in rows) == n
    counts = [int(m[1]) for row in rows if (m := re.search(r" shell_ok (\d+)",row))]
    assert len(counts) == n
    print(name, "components", n, "with choice", sum(c > 0 for c in counts), "shell choices", sum(counts))
