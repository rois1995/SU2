"""Find the first different counters per rank without matching unsynchronized output order."""
import hashlib
from pathlib import Path
import re


def load(path):
    data = path.read_bytes()
    print(path, len(data), hashlib.sha256(data).hexdigest())
    if path.parent.name == "goal_traceends2":
        assert hashlib.sha256(data).hexdigest() == "e6788fcfdc930d531461ed69627889ed2e8a092de981d1f8d2001ea2db28f0f9"
    text = data.decode(errors="replace").split("NATIVE3D_LOCAL_BL stage=",1)[0]
    by_rank = [[] for _ in range(6)]
    for m in re.finditer(r"NATIVE3D_LOCAL_SWEEP (rank=\d+ [^\n]*?refused_exact=\d+ seconds=[-+0-9.e]+(?: border_edges=\d+ [^\n]*?refused_near=\d+)?)", text):
        d = dict(re.findall(r"(\w+)=([^\s]+)", m[1]))
        del d["seconds"]
        by_rank[int(d["rank"])].append(d)
    return by_rank


assert __debug__
previous = load(Path("../goal_traceends2/run.log"))
current = load(Path("run.log"))
for r, (a, b) in enumerate(zip(previous, current)):
    exact = 0
    for i, (left,right) in enumerate(zip(a,b)):
        if left != right:
            fields = ["stage","pass","kind","round","sweep"]
            print("rank",r,"row",i+1,[(k,left.get(k),right.get(k)) for k in fields])
            print([(k,left.get(k),right.get(k)) for k in sorted(left.keys()|right.keys()) if left.get(k)!=right.get(k)][:10])
            break
        exact += 1
    print("rank", r, "equal prefix", exact, "of",len(b),"prior",len(a))
assert all(previous) and all(current)
