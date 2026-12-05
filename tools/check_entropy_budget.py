"""Check saved P3B bitwise outputs and/or a spatial entropy budget CSV.

Use gen_ent_p3.py --bitwise and keep each run in a separate directory. Save
candidate runs' output as solver.log with SU2_ENTROPY_BUDGET_HASH=1. Use the
same mesh, assembly strategy, rank count and thread count in every run.
"""

import argparse
import csv
import filecmp
import math
import mmap
import re
import struct
from pathlib import Path


HASH = re.compile(
    r"SU2_ENTROPY_BUDGET_HASH rank=(\d+) iter=(\d+) ((?:turb_)?(?:spatial|rhs|solution))=([0-9a-f]+)"
    r"(?: jacobian=([0-9a-f]+))?"
)
AERO = {"CD", "CL", "CSF", "CMx", "CMy", "CMz", "CFx", "CFy", "CFz", "CEff", "RefForce", "Buffet"}
BASE_FIELDS = ("Density", "Momentum_x", "Momentum_y", "Energy")
SST_FIELDS = ("Turb_Kin_Energy", "Omega")
SST_RESIDUALS = ("Residual_TKE", "Residual_Omega")
RESTART_HEADER = struct.Struct("=5i")
RESTART_FIELD_SIZE = 33
RESTART_MAGIC = 535532


def hashes(path, ranks, iterations, sst):
    result = {}
    with path.open() as log:
        for line in log:
            for rank, iteration, phase, rows, jac in HASH.findall(line):
                key = int(rank), int(iteration), phase
                if key in result or (not phase.endswith("solution") and not jac):
                    raise ValueError(f"{path}: malformed or repeated hash {key}")
                result[key] = rows, jac
    expected = {(rank, i, prefix + phase) for rank in range(ranks) for i in range(iterations)
                for prefix in ("", "turb_")[:2 if sst else 1]
                for phase in ("spatial", "rhs", "solution")}
    if result.keys() != expected:
        missing = sorted(expected - result.keys())[:3]
        extra = sorted(result.keys() - expected)[:3]
        raise ValueError(f"{path}: missing hashes {missing}, unexpected hashes {extra}")
    return result


def history(path, iterations, sst):
    with path.open(newline="") as file:
        reader = csv.DictReader(file, skipinitialspace=True)
        # SU2 pads the quoted names, so the csv module keeps the trailing blanks.
        reader.fieldnames = [name.strip() for name in reader.fieldnames or []]
        fields = [field for field in reader.fieldnames
                  if field.startswith(("rms[", "max[", "bgs[")) or field in AERO]
        required = {"rms[Rho]", "rms[RhoU]", "rms[RhoV]", "rms[RhoE]", "CD", "CL"}
        if sst:
            required.update(("rms[k]", "rms[w]"))
        if not required.issubset(fields) or "Inner_Iter" not in reader.fieldnames:
            raise ValueError(f"{path}: expected RMS_RES and AERO_COEFF columns")
        rows = []
        for i, row in enumerate(reader):
            if int(row["Inner_Iter"]) != i:
                raise ValueError(f"{path}: missing or repeated history iteration {i}")
            rows.append(tuple(row[field].strip() for field in fields))
    if len(rows) != iterations:
        raise ValueError(f"{path}: expected {iterations} history rows, read {len(rows)}")
    return fields, rows


def restart_layout(data):
    magic, fields, points, width, _ = RESTART_HEADER.unpack_from(data)
    width = width or 8
    offset = RESTART_HEADER.size + fields * RESTART_FIELD_SIZE
    if (magic != RESTART_MAGIC or fields <= 0 or points <= 0 or width not in (4, 8)
            or len(data) < offset + fields * points * width):
        raise ValueError("invalid SU2 binary restart")
    names = []
    for start in range(RESTART_HEADER.size, offset, RESTART_FIELD_SIZE):
        names.append(data[start:start + RESTART_FIELD_SIZE].split(b"\0", 1)[0].decode())
    return names, points, width, offset


def solution_fields(names, sst, residual):
    fields = BASE_FIELDS + (("Momentum_z",) if "Momentum_z" in names else ())
    required = fields + (SST_FIELDS if sst else ())
    if residual:
        required += tuple("Residual_" + field for field in fields)
        if sst:
            required += SST_RESIDUALS
    missing = set(required) - set(names)
    if missing:
        raise ValueError(f"missing restart fields {sorted(missing)}")
    return required


def compare_solution(compact_path, full_path, sst, residual):
    with compact_path.open("rb") as compact_file, full_path.open("rb") as full_file:
        with mmap.mmap(compact_file.fileno(), 0, access=mmap.ACCESS_READ) as compact:
            with mmap.mmap(full_file.fileno(), 0, access=mmap.ACCESS_READ) as full:
                names, npoints, width, offset = restart_layout(compact)
                full_names, full_points, full_width, full_offset = restart_layout(full)
                if (npoints, width) != (full_points, full_width) or "ENT_DISSIP" not in full_names:
                    raise ValueError(f"{full_path}: expected a matching restart with entropy fields")
                fields = solution_fields(names, sst, residual)
                cols = [(name, names.index(name) * width, full_names.index(name) * width) for name in fields]
                for point in range(npoints):
                    for name, left, right in cols:
                        start, full_start = offset + left, full_offset + right
                        if compact[start:start + width] != full[full_start:full_start + width]:
                            raise ValueError(f"{full_path}: {name} differs at point {point}")
                    offset += len(names) * width
                    full_offset += len(full_names) * width


def compare(args):
    baseline, repeated, off, on = args.runs
    expected_history = history(baseline / "history.csv", args.iterations, args.sst)
    for run in (repeated, off, on):
        fields, rows = history(run / "history.csv", args.iterations, args.sst)
        if fields != expected_history[0]:
            raise ValueError(f"{run}: residual and aerodynamic history headers differ")
        for iteration, (actual, expected) in enumerate(zip(rows, expected_history[1])):
            if actual != expected:
                raise ValueError(f"{run}: residual or aerodynamic history differs at iteration {iteration}")

    # SU2 writes the numbered snapshots plus the standard final restart.
    names = sorted(path.name for path in baseline.glob("restart_flow_*.dat"))
    expected = {f"restart_flow_{i:06d}.dat" for i in range(1, args.iterations)}
    if set(names) not in (expected, expected | {"restart_flow_000000.dat"}):
        raise ValueError(f"{baseline}: numbered restart indices differ from the expected set")
    for run in (repeated, off, on):
        if sorted(path.name for path in run.glob("restart_flow_*.dat")) != names:
            raise ValueError(f"{run}: numbered restart files differ from the baseline")
    for name in [*names, "restart_flow.dat"]:
        with (baseline / name).open("rb") as file:
            with mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
                fields, _, _, _ = restart_layout(data)
                solution_fields(fields, args.sst, args.residual_restart)
        for run in (repeated, off, on):
            if not filecmp.cmp(baseline / name, run / name, shallow=False):
                raise ValueError(f"{run / name}: restart bytes differ")
    if args.volume:
        compare_solution(on / name, args.volume / name, args.sst, args.residual_restart)

    off_hash = hashes(off / "solver.log", args.ranks, args.iterations, args.sst)
    on_hash = hashes(on / "solver.log", args.ranks, args.iterations, args.sst)
    for key, value in off_hash.items():
        if on_hash[key] != value:
            raise ValueError(f"feature hashes differ at rank/iteration/phase {key}: {value} != {on_hash[key]}")


def check_budget(path, scheme, sst, tolerance):
    checks = ("ENT_CLOSURE", "ENT_CONV_CLOSURE", "ENT_CONV_ROW_CHECK",
              "ENT_ES4_ROW_CHECK", "ENT_ES4_INNER_CHECK")
    terms = ("ENT_ES4_EDGE_PAIR", "ENT_ES4_INNER", "ENT_ES4_B", "ENT_ES4_W2C", "ENT_ES4_FACTORED",
             "ENT_ES4_K_ENERGY", "ENT_ES4_K_EFFECTIVE", "ENT_ES4_TOTAL", "ENT_ES4_WALL_K")
    counts = ("ENT_ES4_NPOS_EDGE", "ENT_ES4_NPOS_PAIR", "ENT_ES4_NPOS_B", "ENT_ES4_NPOS_W2C",
              "ENT_ES4_N_ROW", "ENT_ES4_NPOS_ROW", "ENT_ES4_NBAD_ROW",
              "ENT_ES4_N_WALL_K", "ENT_ES4_NNONZERO_WALL_K", "ENT_ES4_NBAD_WALL_K")
    active = wall = smooth_wall = False
    with path.open(newline="") as file:
        reader = csv.DictReader(file, skipinitialspace=True)
        reader.fieldnames = [name.strip() for name in reader.fieldnames or []]
        for row in reader:
            values = {key: float(row[key]) for key in (*checks, *terms, *counts)}
            label = f"{path} iteration {row.get('ITER', row.get('Inner_Iter', '?'))}"
            if any(not math.isfinite(value) for value in values.values()):
                raise ValueError(f"{label}: nonfinite budget field")
            for key in checks:
                if not 0 <= values[key] <= tolerance:
                    raise ValueError(f"{label}: {key}={values[key]:.6g} exceeds {tolerance:g}")
            if any(values[key] < 0 or not values[key].is_integer() for key in counts):
                raise ValueError(f"{label}: invalid ES4 sample count")
            if scheme == "off":
                if any(values[key] != 0 for key in (*terms, *counts)):
                    raise ValueError(f"{label}: ES4 contributions with ES4 off")
                continue
            if not values["ENT_ES4_N_ROW"] or values["ENT_ES4_NBAD_ROW"] or values["ENT_ES4_FACTORED"] > 0:
                raise ValueError(f"{label}: missing or positive complete factored rows")
            active |= values["ENT_ES4_FACTORED"] < 0
            if sst:
                nwall = values["ENT_ES4_N_WALL_K"]
                nonzero = values["ENT_ES4_NNONZERO_WALL_K"]
                if nonzero > nwall:
                    raise ValueError(f"{label}: invalid count of nonzero strong-wall k samples")
                wall |= nwall > 0
                smooth_wall |= nwall > nonzero
                if values["ENT_ES4_NBAD_WALL_K"]:
                    raise ValueError(f"{label}: positive total smooth-wall SST lift")
            if not sst and any(values[key] != 0 for key in ("ENT_ES4_K_ENERGY", "ENT_ES4_K_EFFECTIVE")):
                raise ValueError(f"{label}: SST lift in a flow-only budget")
        if reader.line_num <= 1:
            raise ValueError(f"{path}: no budget data")
    if scheme == "es4" and (not active or (sst and not wall)):
        raise ValueError(f"{path}: missing active ES4 or strong-wall SST evidence")
    print(f"{path}: budget checks passed. Latest positive edge/pair/B/W2c counts "
          + "/".join(str(int(values[key])) for key in counts[:4]))
    if sst and scheme == "es4" and not smooth_wall:
        print(f"{path}: C4 sign gate had no strong-wall samples with k=0 at assembly.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", type=Path, nargs="*", metavar="RUN",
                        help="baseline, repeated baseline, feature off, feature on (in that order)")
    parser.add_argument("--ranks", type=int, default=1)
    parser.add_argument("--iterations", type=int, default=50)
    parser.add_argument("--volume", type=Path)
    parser.add_argument("--sst", action="store_true", help="require k and omega residuals, solution and hashes")
    parser.add_argument("--residual-restart", action="store_true", help="require actual residuals in binary restarts")
    parser.add_argument("--budget", type=Path, help="check the diagnostic CSV or history for production and closure")
    parser.add_argument("--scheme", choices=("off", "es4"), default="es4")
    parser.add_argument("--tolerance", type=float, default=1e-10)
    args = parser.parse_args()
    if len(args.runs) not in (0, 4) or (not args.runs and (not args.budget or args.volume)):
        parser.error("supply four run directories, a budget file, or both")
    if args.ranks < 1 or args.iterations < 1 or not 0 < args.tolerance < 1:
        parser.error("invalid ranks, iterations or budget tolerance")
    try:
        if args.runs:
            compare(args)
            print("Restart bytes, residual/aero history and candidate hashes match."
                  + (" Noncompact solution columns match." if args.volume else ""))
        if args.budget:
            check_budget(args.budget, args.scheme, args.sst, args.tolerance)
    except (KeyError, OSError, TypeError, ValueError, struct.error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
