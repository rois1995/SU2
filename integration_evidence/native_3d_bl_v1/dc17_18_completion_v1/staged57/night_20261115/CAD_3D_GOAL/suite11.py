"""Reconcile each rank with the test log, SGE record and the prior native suite."""
import csv
from pathlib import Path
import re
import sys

assert __debug__
job=sys.argv[1]
account=Path("account.log").read_text()
assert re.search(r"^jobnumber\s+"+job+r"\s*$",account,flags=re.M)
for flag in ("failed","exit_status"):
    assert re.search("^"+flag+r"\s+0\s*$",account,flags=re.M)
s=Path("cad3d_build.o"+job).read_text()
with open("../goal_build9/suite.csv") as f:
    groups={row["log"]:int(row["ranks"]) for row in csv.DictReader(f)}
groups.update({f"target-{n}.log":n for n in (1,2,4)})
assert set(re.findall("^BEGIN (.*.log)$",s,flags=re.M))==set(groups)
rows=[]
for name,ranks in sorted(groups.items()):
    text=Path("tests",name).read_text()
    passed=re.findall("^Passed .*",text,flags=re.M)
    assert len(passed)==ranks and not re.search("^(Failed |No test)",text,flags=re.M),name
    elapsed=re.search(r"Elapsed .*: ([.0-9:]+)$",text,flags=re.M)[1]
    memory=[int(Path("tests",name+f".{r}.kib").read_text()) for r in range(ranks)]
    part=s.split("BEGIN "+name+"\n")[1].split("BEGIN ")[0]
    assert int(re.search(r"RSS KiB (\d+)",part)[1])==sum(memory) and min(memory)>0
    assert "Exit status: 0" in text
    if name=="mixed.log" and "[CAD9Contour]" in text:
        assert "Passed all 4 test cases" in passed[0],passed
    rows.append([name,ranks,sum(memory),elapsed," | ".join(sorted(passed))])
out=sys.argv[2] if len(sys.argv)>2 else "suite.csv"
with open(out,"w") as f:
    w=csv.writer(f,lineterminator="\n")
    w.writerow(["log","ranks","sum_peak_kib","elapsed","assertions"])
    w.writerows(rows)
print("groups",len(rows),"processes",sum(groups.values()),"largest sum KiB",max(r[2] for r in rows))
