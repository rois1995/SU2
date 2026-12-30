"""Small positive pair and four negative controls, independent of production decisions."""
from pathlib import Path
import subprocess
import tempfile

pair = """NDIME= 3
NELEM= 2
10 0 1 2 3 0
10 0 2 1 4 1
NPOIN= 5
0 0 0 0
1 0 0 1
0 1 0 2
0 0 1 3
0 0 -1 4
NMARK= 1
MARKER_TAG= wall
MARKER_ELEMS= 6
5 0 1 3
5 0 2 3
5 1 2 3
5 0 1 4
5 0 2 4
5 1 2 4
"""
overlap = pair.replace("10 0 2 1 4 1", "10 4 5 6 7 1").replace("NPOIN= 5", "NPOIN= 8")
overlap = overlap.replace("0 0 -1 4", ".1 .1 .1 4\n1.1 .1 .1 5\n.1 1.1 .1 6\n.1 .1 1.1 7")
overlap = overlap.replace("MARKER_ELEMS= 6", "MARKER_ELEMS= 8").split("5 0 1 4")[0]
overlap += "5 0 1 2\n5 4 5 6\n5 4 5 7\n5 4 6 7\n5 5 6 7\n"
assert __debug__
with tempfile.TemporaryDirectory(dir=".") as d:
    name = Path(d)/"unit.su2"
    for mesh, result, rc in [
        (pair, "checked=2 contacts=0", 0),
        (pair.replace("0 0 -1 4", "0 0 0 4"), "nonpositive cell 1", 1),
        (pair.replace("5 1 2 4", "5 0 2 4"), "incidence", 1),
        (pair.replace("0 2 1 4 1", "0 1 2 4 1").replace("-1 4", "2 4"), "co-oriented internal face", 1),
        (overlap, "contact 0 1", 1),
    ]:
        name.write_text(mesh)
        job = subprocess.run(["./published", str(name)], stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, universal_newlines=True)
        assert job.returncode == rc and result in job.stdout, (rc, result, job.stdout)
        print(rc, result)
