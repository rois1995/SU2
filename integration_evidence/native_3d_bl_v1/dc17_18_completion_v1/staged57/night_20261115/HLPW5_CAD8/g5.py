"""Launch the C5 OFF case on CFDHub using the original observers and the DEF1 input."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

case = Path.cwd()
staged = case / "staged57"
source = staged / "trial1"
sys.path.insert(0,str(source))
import full_controller as old
import check_complete_events as timers
import check_connected_events as joined

old.R,old.REPO,old.FP1_ON = staged,case,False
ref = json.loads((staged/"accepted_reference.json").read_text())
hashes = ref["workflows"]["OFF"]["runs"][0]["payload_hashes"]
assert __debug__ and ref["accepted"] and len(hashes)==6
assert hashes==ref["workflows"]["OFF"]["runs"][1]["payload_hashes"]
timers.self_check()
joined.self_check()
if sys.argv[1:] == ["--check"]:
    print("C5 observers ready")
    sys.exit()

binary = Path(sys.argv[1]).resolve()
assert binary.is_file() and not (case/"rank_output").exists()
assert not any((case/name).exists() for name in hashes)
env = {k:v for k,v in os.environ.items() if not k.startswith("SU2_NATIVE_")}
env["LD_LIBRARY_PATH"]=env.pop("G5_MPI_LD")
env["SU2_NATIVE_GEOMETRY_WORK_TRACE"]="0"
argv = ["/usr/bin/time","-v","-o","outer.time.txt","timeout","14400","mpirun","-x",
        "SU2_NATIVE_GEOMETRY_WORK_TRACE","--bind-to","none","-n","6","--timestamp-output",
        "--output-filename",str(case/"rank_output"),str(binary),"run.cfg"]


def peaks():
    result = {}
    for p in Path("/proc").glob("[0-9]*"):
        try:
            if os.readlink(str(p/"exe"))!=str(binary) or os.readlink(str(p/"cwd"))!=str(case):
                continue
            status = (p/"status").read_text()
            result[p.name] = 1024*int(re.search(r"^VmHWM:\s+(\d+) kB",status,re.M)[1])
        except OSError:
            continue
    return result


def events():
    if not (case/"collapse.json").exists():
        rows = old.collapse_rows(case)
        if len(rows)==6:
            result = old.assess_p6(rows,True)
            result["passed"] &= result["count_prediction_matches"]
            result["count_difference_is_not_failure"] = False
            old.save(case/"collapse.json",result)
            if not result["passed"]:
                return "first_collapse"
    for path in case.glob("rank_output/*/rank.*/stderr"):
        if "NATIVE_SURFACE_REFINE " in path.read_text(errors="replace"):
            return "one_sided_refinement"
    summaries = old.event_summaries(case)
    completed = min((len(summaries.get(rank,[])) for rank in range(6)))
    for i in range(completed):
        if any(int(rows[i]["complete"])!=1 for rows in summaries.values()):
            return "rejected_event"
        for label,check in [("timers",timers),("joined",joined)]:
            path = case/(label+str(i+1)+".json")
            if path.exists():
                continue
            result = check.assess_event(case,i+1)
            if result is None:
                break
            old.save(path,result)
            if not result["passed"]:
                return path.name


seen = {}
started = time.monotonic()
with open("run.log","x") as stream, open("resource.jsonl","x") as receipts:
    launch = subprocess.Popen(argv,env=env,stdout=stream,stderr=subprocess.STDOUT,start_new_session=True)
    reason = "normal_exit"
    try:
        while True:
            current = peaks()
            for pid,value in current.items():
                seen[pid] = max(seen.get(pid,0),value)
            print(json.dumps([time.monotonic()-started,current,os.getloadavg()]),file=receipts,flush=True)
            if sum(seen.values())>joined.MAX_JOB_BYTES or len(seen)>6:
                reason = "memory_or_process_limit"
                break
            failure = events()
            if failure:
                reason = failure
                break
            if launch.poll() is not None:
                reason = events() or reason
                break
            time.sleep(10)
    finally:
        if launch.poll() is None:
            launch.terminate()
        launch.wait(timeout=90)
receipt = dict(argv=argv,seconds=time.monotonic()-started,reason=reason,rc=launch.returncode,
               observed_hwm=seen,alive=peaks())
old.save(case/"run.json",receipt)
print(receipt,flush=True)
assert not receipt["alive"] and len(seen)==6 and reason=="normal_exit" and launch.returncode==0
for name in ("collapse","timers1","timers2","joined1","joined2"):
    assert json.loads(Path(name+".json").read_text())["passed"]
result = old.validate_full_workflow(case)
old.save(case/"workflow.json",result)
actual = {name:old.sha(case/name) for name in hashes}
old.save(case/"identity.json",{"reference":hashes,"obtained":actual,"identical":hashes==actual})
print("workflow",result["workflow_accepted"],"identity",hashes==actual)
assert result["workflow_accepted"] and hashes==actual
