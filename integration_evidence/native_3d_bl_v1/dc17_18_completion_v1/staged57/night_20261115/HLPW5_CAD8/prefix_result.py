"""Apply the adopted FP2-P3 first collapse and both exact prefix comparisons to one GQ capture."""
from pathlib import Path
import hashlib
import json
import runpy
import sys

here = Path(__file__).resolve().parent
night = here.parent
assert len(sys.argv) <= 2
if len(sys.argv) == 2:
    here = here / sys.argv[1]
case = here / "prefix-capture"
reference = json.loads((night / "FP2_P3/accepted_reference.json").read_text())
assert __debug__ and reference["accepted"]
controller = runpy.run_path(str(night / "FP2_P3/G5/build673/C5/trial1/full_controller.py"))
comparator = runpy.run_path(str(night / "N22/compare_prefix.py"))
legacy = runpy.run_path(str(night / "DEF1/legacy_config.py"))
status = json.loads((case / "capture.json").read_text())
assert not status["still_running"] and status["reason"] == "GQ_prefix_captured"
assert set(map(int, status["windows"])) == set(range(6)) and min(status["windows"].values()) >= 3
assert len(status["rank_hwm_bytes"]) == 6
assert sum(status["rank_hwm_bytes"].values()) == status["sampled_job_hwm_bytes"] <= 19073 * 2**20
rows = controller["collapse_rows"](case)
first = controller["assess_p6"](rows, True)
first_ok = first["passed"] and first["count_prediction_matches"]
report = {key: first[key] for key in ("count_prediction_matches", "zero_upper_refinements",
                                      "purpose_counter_sums_match", "upper_work_sum", "work_limit")}
report.update(first_ok=first_ok, counts=[rows[r]["length_collapses"] for r in range(6)],
              stdout_hashes={p.parent.name: hashlib.sha256(p.read_bytes()).hexdigest()
                             for p in sorted(case.glob("rank_output/*/rank.*/stdout"))})
print(report["counts"], first["upper_work_sum"], first_ok)
for gate in ("G2", "GQ"):
    baseline = Path(reference["prefixes"][gate]["reference_case"])
    cfg, inserted = legacy["derived"]((baseline / "run.cfg").read_bytes())
    assert inserted == ["ADAP_NORM= 1.0"] and (case / "run.cfg").read_bytes() == cfg
    comparison = comparator["compare_cases"]("C", gate, baseline, case)
    report[gate] = comparison
    print(gate, comparison["passed"], str(comparison.get("first_difference"))[:400])
report["passed"] = first_ok and report["G2"]["passed"] and report["GQ"]["passed"]
(here / "prefix-results.json").write_text(json.dumps(report, indent=2) + "\n")
short = dict(report)
for gate in ("G2", "GQ"):
    row = report[gate]
    short[gate] = {k: row[k] for k in ("same_decisions", "fixedstorage", "passed", "modeled_storage_equal")}
    first = row.get("first_difference")
    short[gate]["first_difference"] = {k: first[k] for k in ("file", "row", "key")} if first else None
    short[gate]["timers"] = {name: r["passed"] for name, r in row["timer_rows"].items()}
short["full_sha256"] = hashlib.sha256((here / "prefix-results.json").read_bytes()).hexdigest()
(here / "prefix-review.json").write_text(json.dumps(short, indent=2) + "\n")
assert report["passed"]
