"""Evaluate preserved serial stage output against the adopted FP2-P3 cases."""
from pathlib import Path
from collections import Counter
import hashlib
import json
import math
import re
import runpy
import sys

here = Path(__file__).resolve().parent
night = here.parent
assert len(sys.argv) <= 2
if len(sys.argv) == 2:
    here = here / sys.argv[1]
data = here / "bl-capture"
baseline = json.loads((night / "FP2_P3/accepted_reference.json").read_text())
assert __debug__ and baseline["accepted"]
assert (data / "checks.log").read_text().splitlines() == ["checked g3", "checked current"]
assert (here / "bl-inputs.sha256").read_bytes() == (data / "bl-inputs.sha256").read_bytes()


def pins(path):
    return {name: h for h, name in (line.split() for line in path.read_text().splitlines())}


def verify(case, source):
    cmd = json.loads((source / "command.json").read_text())
    actual = dict(item.split("=", 1) for item in (case / "inputs.env").read_text().splitlines())
    assert {k for k in actual if k.startswith("SU2_NATIVE_")} == {
        k for k in cmd["environment"] if k.startswith("SU2_NATIVE_")}
    frozen = json.loads((source / "pins.json").read_text())
    files = pins(data / "bl-inputs.sha256")
    timeout, binary, tag = (case / "args").read_text().splitlines()
    assert cmd["ranks"] == 1 and cmd["timeout_seconds"] == int(timeout)
    assert tag == cmd["argv"][-3] and Path(binary).name == "test_driver"
    root = Path(binary).parent
    for k, v in cmd["environment"].items():
        if k in ("TMPDIR", "OMPI_MCA_orte_tmpdir_base"):
            continue
        if not v.startswith("/"):
            assert actual[k] == v
            continue
        names = ("trajectory_working_owned.bin", "trajectory_working_parameters.bin") if k.endswith("_CAPTURE") else ("",)
        for name in names:
            ref = Path(v) / name
            digest = frozen.get(str(ref), frozen.get(str(ref.resolve())))
            local = (Path(actual[k]) / name).relative_to(root)
            assert files[str(local)] == digest, (k, name)
    status = int((case / "exit.code").read_text())
    assert status == 0
    log = (case / "run.log").read_text()
    assert "All tests passed" in log
    peak = max(map(int, re.findall(r"Maximum resident set size \(kbytes\):\s*(\d+)", log))) * 1024
    assert 0 < peak <= 19073*2**20
    return peak, status


def g3():
    test = data / "g3"
    source = Path(baseline["G3"]["case"])
    peak, status = verify(test, source)
    identity = runpy.run_path(str(night / "N9/section6_6/drafts/check_g3_identity_66.py"))
    edits, observer, stages, *_ = identity["records"](test)
    old, obs, base, *_ = identity["records"](source)
    count, row = identity["accepted_count"](test, stages)
    assert count == len(edits) and len(old) == identity["accepted_count"](source, base)[0]
    guard = runpy.run_path(str(night.parent / "purpose_query_fix_20261114/check_bl_regression.py"))
    checks = guard["conditions"]({"state":"terminal", "exit_code":status, "pins_verified":True},
                                 json.loads((source / "command.json").read_text()), row, {})
    # The FP2-P3 timeout is 900 s, verified above. The identity rule compares edits through the shorter run.
    for key in ["same_bounded_output", "serial_bounded_command"]:
        del checks[key]
    checks["splits_336"] = count >= 336
    exits = [r for r in stages if r["stage"] == "exit" and r["rank"] == "0"]
    checks["no_upper_refinements"] = bool(exits) and all(int(r["upper_refinements"]) == 0 for r in exits)
    work = [identity["observer_adjusted_work"](rows, ob)["observer_adjusted_entry_work"]
            for rows, ob in [(base, obs), (stages, observer)]]
    mismatch = next(((i, a, b) for i, (a, b) in enumerate(zip(old, edits)) if a != b), None)
    counts = Counter(k for a, b in zip(old, edits) for k in ("edge", "point") if a[k] != b[k])
    first_edge = next(((i, a["edge"], b["edge"]) for i, (a, b) in enumerate(zip(old, edits))
                       if a["edge"] != b["edge"]), None)
    offsets = [(v-u) / math.ulp(u) for u, v in zip(mismatch[1]["point"], mismatch[2]["point"])] if mismatch else []
    assert bool(counts) == bool(mismatch)
    return dict(passed=all(checks.values()) and work[0] == work[1] and mismatch is None, splits=count,
                reference=len(old), physical=checks, job_peak_bytes=peak, work=work, first_difference=mismatch,
                first_offset_ulp=offsets, first_edge=first_edge, changed=counts)


def current():
    test = data / "current"
    ref = baseline["saved_current"]["trials"][0]
    peak, _ = verify(test, Path(ref["case"]))
    output = pins(test / "outputs.sha256")
    bad = [name for name, h in ref["payload_hashes"].items() if output.get(name) != h]
    path = Path(ref["planning_projection"]["path"])
    assert hashlib.sha256(path.read_bytes()).hexdigest() == ref["planning_projection"]["sha256"]
    expected = json.loads(path.read_text())
    rows = [{k: v for k, v in json.loads(line).items() if k not in ("seconds", "cpu_seconds")}
            for line in (test / "actual_bl_cavity_planning.jsonl").read_text().splitlines()]
    first = next((i for i, (a, b) in enumerate(zip(expected, rows)) if a != b), None)
    counts = Counter(k for a, b in zip(expected, rows) for k in a.keys() | b.keys() if a.get(k) != b.get(k))
    examples = [] if first is None else [expected[first], rows[first]]
    return dict(passed=not bad and rows == expected, bad_hashes=bad, job_peak_bytes=peak,
                lengths=[len(expected), len(rows)], first_difference=first, example=examples, changed=counts)


report = {"G3": g3(), "saved_current": current()}
print(report)
(here / "bl-results.json").write_text(json.dumps(report, indent=2) + "\n")
assert all(r["passed"] for r in report.values())
