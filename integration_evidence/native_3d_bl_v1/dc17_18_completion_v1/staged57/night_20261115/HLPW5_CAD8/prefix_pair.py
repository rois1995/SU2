"""Separate a GQ failure against FP2-P3 from the comparison with the older CFDHub binary."""
import hashlib
import json
from pathlib import Path
import runpy

here = Path(__file__).resolve().parent
compare = runpy.run_path(str(here.parent / "N22/compare_prefix.py"))["compare_cases"]
accepted = json.loads((here.parent / "FP2_P3/accepted_reference.json").read_text())
ref = Path(accepted["prefixes"]["GQ"]["reference_case"])
control = here / "control-capture"
current = here / "prefix-capture"
cfg = hashlib.sha256((current / "run.cfg").read_bytes()).hexdigest()
result = {}
for path in control, current:
    assert cfg + "  run.cfg" in (path / "inputs.sha256").read_text().splitlines()
    status = json.loads((path / "capture.json").read_text())
    assert not status["still_running"] and status["reason"] == "GQ_prefix_captured"
    assert len(status["windows"]) == len(status["rank_hwm_bytes"]) == 6 and min(status["windows"].values()) >= 3
    assert sum(status["rank_hwm_bytes"].values()) == status["sampled_job_hwm_bytes"] <= 19073 * 2**20
    result[path.name] = {p.parent.name: hashlib.sha256(p.read_bytes()).hexdigest()
                         for p in sorted(path.glob("rank_output/*/rank.*/stdout"))}
for name, source in [("FP2_P3", ref), ("cad8a_fix", control)]:
    record = compare("C", "GQ", source, control if name == "FP2_P3" else current)
    first = record.get("first_difference")
    result[name] = {k: record[k] for k in ("passed", "modeled_storage_equal", "same_decisions", "fixedstorage")}
    result[name]["difference"] = {k: first[k] for k in ("file", "row", "key")} if first else None
    print(name, record["passed"], result[name]["difference"])
(here / "prefix-pair.json").write_text(json.dumps(result, indent=2) + "\n")
assert result["cad8a_fix"]["passed"]
