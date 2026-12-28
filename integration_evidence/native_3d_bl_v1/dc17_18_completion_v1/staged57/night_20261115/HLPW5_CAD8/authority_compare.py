"""Audit canonical support identity in two independent SU2 processes on the original HLPW5 mesh."""
from collections import Counter
import csv
import filecmp
import math
import sys


def load(path, reference):
    tables = {tag: {} for tag in "FBVR"}
    with open(path) as stream:
        for record in csv.DictReader(stream):
            tag = record["kind"]
            key = int(record["id"])
            assert key not in tables[tag]
            if tag != "F":
                assert all(math.isfinite(float(record[k])) for k in ("u", "v"))
            tables[tag][key] = record
    with open(reference) as stream:
        assert stream.readline().startswith("SU2_NATIVE_REFERENCE_3D ")
        counts = stream.readline().split()
        assert int(counts[1]) == int(counts[6]) == 85104
        assert len(tables["B"]) == int(counts[5]) == 42554
    assert len(tables["F"]) == 77264 and all(int(f["feature"]) >= 0 for f in tables["F"].values())
    assert Counter(f["marker"] for f in tables["F"].values()) == dict(
        WingLower=33183, Fuselage=8424, WingTEOB=1647, WingUpper=33078, WingTEIB=638, WingTip=294)
    assert tables["R"] and tables["V"]
    return tables


def compare():
    assert __debug__
    source = load("initial.csv", "HLPW5_TC1_Adapt.su2.native_ref")
    restart = load("reloaded.csv", "roundtrip.native_ref")
    identical = filecmp.cmp("HLPW5_TC1_Adapt.su2.native_ref", "roundtrip.native_ref", shallow=False)
    print("native_ref bytes identical", identical)
    for tag in "FBVR":
        a, b = source[tag], restart[tag]
        old, new = set(a), set(b)
        common = old & new
        diff = sorted(i for i in common if a[i] != b[i])
        print(tag, "initial", len(old), "restored", len(new), "missing", len(old-new), "extra", len(new-old),
              "changed", len(diff))
        if old-new or new-old or diff:
            identical = False
        for key in ("marker", "dim", "feature", "mobility", "u", "v"):
            changed = [i for i in diff if a[i][key] != b[i][key]]
            if changed:
                i = changed[0]
                print(" ", key, len(changed), "first", i, a[i][key], b[i][key])
        if tag in ("V","R"):
            print("  dimension transitions", sorted(Counter(
                  (a[i]["dim"], b[i]["dim"]) for i in diff if a[i]["dim"] != b[i]["dim"]).items()))
            if new-old:
                print("  extra dimensions", sorted(Counter(b[i]["dim"] for i in new-old).items()))
        if tag == "F":
            print("  markers with changes", sorted(Counter(a[i]["marker"] for i in diff).items()))
            for label, rows in (("initial", a), ("restored", b)):
                active = sorted(set(int(t["feature"]) for t in rows.values()))
                assert -1 not in active
                print(" ", label, "active", len(active), active)
    return identical


if __name__ == "__main__":
    sys.exit(0 if compare() else 1)
