"""Cross-check all rank counts, test output and memory receipts after the isolated build."""
from pathlib import Path
import re
import sys

assert __debug__
directory = Path(sys.argv[1])
groups = {"serial":1, "orientation":1, "height":1, "bl-1":1, "chain":1, "chain-mpi":2, "backend":1}
groups.update({f"{name}-{r}":r for r in (2,4) for name in ("bl","mpi","focus")})
account = (directory/"account2.log").read_text()
job = re.search(r"^jobnumber\s+(\d+)",account,flags=re.M)[1]
sge = directory/f"cad3d_build.o{job}"
log = sge.read_text()
assert set(re.findall("^BEGIN (.*).log$",log,flags=re.M))==set(groups)
assert re.search(r"^exit_status\s+0\s*$",account,flags=re.M)
for group,n in groups.items():
    label = group+".log"
    test = (directory/label).read_text()
    results = [line for line in test.splitlines() if line.startswith("Passed ")]
    assert len(results)==n and not re.search("^(Failed |No test)",test,flags=re.M), (label,results)
    rss = [int((directory/f"{label}.{i}.kib").read_text()) for i in range(n)]
    assert min(rss)>0 and sum(rss)<=19073*1024
    section = log.split("BEGIN "+label+"\n")[1].split("BEGIN ")[0]
    assert int(re.search(r"RSS KiB (\d+)",section)[1]) == sum(rss)
    print(group,n,"sum KiB",sum(rss),*results)
