"""Verify the frozen CRM-HL target and ordered driver samples against run 689905."""
import csv
from hashlib import sha256
from pathlib import Path
import struct
import sys


def digest(path):
    h = sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024**2), b""):
            h.update(chunk)
    return h.hexdigest()


assert __debug__ and sys.argv[1:] in ([], ["prebl"])
prior = Path("../goal_traceends2")
manifest = prior / "results.sha256"
assert digest(manifest) == "e21ab2903c2f9c29df3852ab1747745ee92fe94619b283659bdb0fe2bc5feed4"
hashes = {path: h for h, path in map(str.split, manifest.read_text().splitlines())}
equal = True
items = [("initial.native_ref", "initial.native_ref"), ("input-1.bin", "input.bin")]
if sys.argv[1:]:
    items.append(("prebl-1.bin", "prebl.bin"))
for name, old in items:
    observed = digest(name)
    print(name, observed, "equal", observed == hashes[old])
    equal &= observed == hashes[old]
count = 0
for rank in range(6):
    source = prior / f"height-{rank}.csv"
    assert digest(source) == hashes[source.name]
    with source.open() as stream:
        reader = csv.reader(stream)
        assert next(reader) == ["x", "y", "z", "h0"]
        expected = b"".join(struct.pack("=4d", *map(float, row)) for row in reader)
    raw = Path(f"height-1-{rank}.bin").read_bytes()
    print(rank, len(raw) // 32, sha256(raw).hexdigest(), "equal", raw == expected)
    count += len(raw) // 32
    equal &= raw == expected
print("ordered samples", count)
assert count == 41594 and equal
