"""Use N14's exact G1 filters and N10's comparator on the current cluster build."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import json
import os
import shlex
import subprocess as sp
import sys
import time

import parse_g1_identity as identity

ROOT = Path(__file__).resolve().parent
BUILD = Path(os.environ["STUDY"]) / "build"
BINARY = ROOT / "test_driver"


def verify():
    sp.run(["sha256sum", "--quiet", "-c", str(ROOT / "g1-tests.sha256")], cwd=BUILD.parent / "src", check=True)
    sp.run(["sha256sum", "--quiet", "-c", "refs.sha256"], cwd=ROOT, check=True)


def build():
    verify()
    files = [s.split()[-1] for s in (ROOT / "g1-tests.sha256").read_text().splitlines()]
    targets = ["UnitTests/test_driver.p/" + p.split("/", 1)[1].replace("/", "_") + ".o"
               for p in files if p.endswith(".cpp")]
    assert len(targets) == 21 and not BINARY.exists()
    db = json.loads((BUILD / "compile_commands.json").read_text())
    def compile_test(target):
        entry, = (r for r in db if "-o " + target + " " in r["command"])
        flags = shlex.split(entry["command"])
        obj = ROOT / Path(target).name
        assert entry["file"].startswith("../src/UnitTests/")
        # N14 used a build directory two levels below the source root. Keep __FILE__ source-relative.
        cmd = flags[:flags.index("-MD")] + ["-fmacro-prefix-map=../src/UnitTests/=../../UnitTests/",
                                            "-c", entry["file"], "-o", str(obj)]
        sp.run(cmd, check=True, cwd=BUILD)
        print("compiled", obj.name, flush=True)

    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(compile_test, targets))
    link = shlex.split(sp.check_output(["../src/ninja", "-f", "candidate.ninja", "-t", "commands", "UnitTests/test_driver"],
                                       cwd=BUILD, universal_newlines=True).splitlines()[-1])
    selected = [s for s in link if s in targets]
    assert set(selected) == set(targets)
    objects = [str(ROOT / Path(s).name) for s in selected]
    sp.run([link[0], "-o", str(BINARY)] + objects + link[link.index("-Wl,--as-needed"):], cwd=BUILD, check=True)
    verify()
    for cohort, count in (("serial", 375), ("mpi", 57)):
        query = selection(cohort)
        result = sp.run([str(BINARY), query, "--list-test-names-only"], cwd=ROOT,
                        stdout=sp.PIPE, universal_newlines=True)
        reference = json.loads((ROOT / ("G1_candidate_" + ("serial" if cohort == "serial" else "mpi2") + ".json")).read_text())
        names = {row["name"] for row in reference["case_results"]}
        listed = result.stdout.splitlines()
        print(cohort, len(listed), "missing", sorted(names - set(listed))[:3],
              "extra", sorted(set(listed) - names)[:3], flush=True)
        assert result.returncode == count % 256 and len(listed) == len(names) == count and set(listed) == names


def selection(cohort):
    key = "serial_filter" if cohort == "serial" else "mpi_filter"
    return json.loads((ROOT / "G1_actual_selection.json").read_text())[key]


def run(cohort):
    verify()
    ranks, seconds = {"serial": (1, 1193), "mpi2": (2, 23), "mpi4": (4, 26)}[cohort]
    folder = ROOT / cohort
    folder.mkdir()
    cmd = ["nice", "-n", "19", "/usr/bin/time", "-v", "timeout", str(seconds)]
    if ranks > 1:
        cmd.extend(["mpirun", "--bind-to", "none", "-n", str(ranks), "--output-filename", str(folder / "rank_output")])
    cmd.extend([str(BINARY), selection(cohort), "--durations", "yes", "--reporter", "xml"])
    pins = {str(f): identity.sha(f) for f in (BINARY, ROOT / "g1-tests.sha256", ROOT / "refs.sha256",
                                              ROOT / "g1_check.py", BUILD / "Common/src/libSU2Common.a")}
    (folder / "command.json").write_text(json.dumps({"argv": cmd, "ranks": ranks, "timeout_seconds": seconds}))
    (folder / "pins.json").write_text(json.dumps(pins))
    start = time.monotonic()
    with (folder / "run.log").open("w") as log, (folder / "error.log").open("w") as err:
        code = sp.call(cmd, cwd=folder, stdout=log, stderr=err)
    elapsed = time.monotonic() - start
    verify()
    unchanged = all(identity.sha(Path(f)) == digest for f, digest in pins.items())
    print(cohort, "seconds", elapsed, "exit", code, "pins", unchanged, flush=True)
    (folder / "status.json").write_text(json.dumps(dict(state="terminal", pins_verified=unchanged,
                                                        seconds=elapsed, exit_code=code)))
    candidate = identity.parse_run(folder, ranks, 375 if ranks == 1 else 57)
    reference = json.loads((ROOT / ("G1_candidate_" + cohort + ".json")).read_text())
    result = identity.compare(reference, candidate, set())
    result.update(exit_code=code, seconds=elapsed, ranks=ranks, pins=pins,
                  source_logs=candidate["source_logs"], cases=len(candidate["case_results"]))
    for label in ("reference_totals", "candidate_totals"):
        result[label] = [row for row in result[label] if not row['case'] and not row['sections']]
    (ROOT / ("g1-" + cohort + ".json")).write_text(json.dumps(result, indent=2) + "\n")
    print(cohort, result["cases"], "identity", result["identity_pass"], "changes", len(result["changes"]), flush=True)
    assert 0 <= code < 124 and result["identity_pass"]


if __name__ == "__main__":
    assert __debug__ and Path.cwd() == ROOT
    if sys.argv[1] == "build":
        build()
    else:
        run(sys.argv[1])
