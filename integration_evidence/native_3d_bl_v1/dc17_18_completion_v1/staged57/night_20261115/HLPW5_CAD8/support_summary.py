"""Compare static detections and cold placement on saved HLPW5 faces, without credit for a mesh edit."""
from collections import Counter
import csv
import math
from pathlib import Path
import sys


def table(path):
    with open(path) as f:
        rows = list(csv.DictReader(f))
    lookup = {int(row["tri"]): row for row in rows}
    assert len(lookup) == len(rows) == 404
    return lookup


def summary(folder):
    assert __debug__
    witness = table(folder/"witness.csv")
    samples = table(folder/"support.csv")
    assert witness.keys() == samples.keys()
    for i, row in samples.items():
        w = witness[i]
        points = [int(w[k]) for k in ("a", "b", "c")]
        k = int(w["edge"])
        pair = sorted([points[k], points[(k+1)%3]])
        assert pair == [int(row["a"]), int(row["b"])]
        assert float(row["tol"]) == float(w["tol"])
        assert int(row["cad0"]) >= 0
    for name in sorted(set(w["class"] for w in witness.values())) + ["severe"]:
        ids = [i for i, w in witness.items() if (float(w["ratio"]) > 10 if name == "severe" else w["class"] == name)]
        points = [samples[i] for i in ids]
        assert all(not math.isnan(float(r["err"])) for r in points)
        print(name, len(points), "above local target", sum(float(r["err"]) > .7 * float(r["tol"]) for r in points),
              "unconverged", sum(int(r["unconverged"]) > 0 for r in points),
              "different CAD support", sum(witness[i]["face"] != samples[i]["cad0"] for i in ids))
        print("placement (refusal,walk)", sorted(Counter((r["refusal"], r["walk"]) for r in points).items()))
        if name != "severe":
            continue
        assert len(points) == 33 and all(witness[i]["class"] == "chord" for i in ids)
        edges = {}
        for record in points:
            key = int(record["a"]), int(record["b"])
            result = tuple(record[f] for f in ("trace", "frozen", "refusal", "walk"))
            if key in edges and edges[key] != result:
                print("order difference", key, edges[key], result)
            edges[key] = result
        assert len(edges) == 25
        print("distinct severe edges (trace,frozen,refusal,walk)", sorted(Counter(edges.values()).items()))
        worst = max(ids, key=lambda i: float(witness[i]["distance"]))
        print("worst", samples[worst])


if __name__ == "__main__":
    summary(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent)
