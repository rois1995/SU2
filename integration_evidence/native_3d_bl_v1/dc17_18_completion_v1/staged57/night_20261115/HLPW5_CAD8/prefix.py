"""Collect the two FP2-P3 prefixes on one six-slot compute node. Run the N22 comparator separately."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

root = Path.cwd()
binary = Path(sys.argv[1]).resolve()
assert __debug__ and binary.is_file() and not Path("rank_output").exists()
env = {k: v for k, v in os.environ.items() if not k.startswith("SU2_NATIVE_")}
env["SU2_NATIVE_GEOMETRY_WORK_TRACE"] = "0"
argv = ["mpirun", "-x", "SU2_NATIVE_GEOMETRY_WORK_TRACE", "--bind-to", "none", "-n", "6",
        "--timestamp-output", "--output-filename", str(root / "rank_output"), str(binary), "run.cfg"]


def peaks():
    current = {}
    for p in Path("/proc").glob("[0-9]*"):
        try:
            if os.readlink(str(p / "exe")) != str(binary) or os.readlink(str(p / "cwd")) != str(root):
                continue
            status = (p / "status").read_text()
            current[p.name] = 1024 * int(re.search(r"^VmHWM:\s+(\d+) kB", status, re.M)[1])
        except OSError:
            continue
    return current


def window_counts():
    found = {}
    for path in root.glob("rank_output/*/rank.*/stdout"):
        rank = int(path.parent.name.split(".")[1])
        name = f"NATIVE3D_QUALITY rank={rank} stage=window "
        found[rank] = sum(name in line and line.endswith("\n") for line in path.open(errors="replace"))
    return found


seen = {}
started = time.monotonic()
with open("run.log", "x") as stream:
    launch = subprocess.Popen(argv, env=env, stdout=stream, stderr=subprocess.STDOUT, start_new_session=True)
    cause = "early_exit"
    try:
        while launch.poll() is None:
            current = peaks()
            for k, v in current.items():
                seen[k] = max(v, seen.get(k, 0))
            if len(seen) > 6 or sum(seen.values()) > 19073 * 2**20:
                cause = "memory"
                break
            if time.monotonic() - started > 6000:
                cause = "controller_watchdog"
                break
            rows = window_counts()
            if len(rows) == 6 and min(rows.values()) >= 3:
                cause = "GQ_prefix_captured"
                break
            time.sleep(2)
    finally:
        if launch.poll() is None:
            launch.terminate()
        launch.wait(timeout=90)
receipt = dict(command=argv, reason=cause, exit_code=launch.returncode, windows=window_counts(),
               seconds=time.monotonic()-started, rank_hwm_bytes=seen, sampled_job_hwm_bytes=sum(seen.values()),
               still_running=peaks())
Path("capture.json").write_text(json.dumps(receipt, indent=2) + "\n")
print(receipt)
assert cause == "GQ_prefix_captured" and len(seen) == 6 and not receipt["still_running"]
