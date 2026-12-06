#!/usr/bin/env python3
"""Summarize ES4 pairs and MMS orders. Full history stays in each run directory."""

import argparse
import csv
from decimal import Decimal
from functools import lru_cache
import hashlib
import math
from pathlib import Path
import re
import subprocess
import sys
import time

try:
    from statistics import fmean
except ImportError:  # Python 3.7
    def fmean(samples):
        return math.fsum(samples) / len(samples)


MMS_WINDOW = 5000
MMS_WINDOW_FIELDS = ("err_window_rel_rho", "err_window_rel_rhoe")
MMS_ACCURACY_STATUSES = {"target", "error-converged"}
ERROR_BLOCK = re.compile(r"Global\s+Error\s+Analysis")
ERROR_NORM = re.compile(r"\bRMS\s+Error\s*\[\s*(RhoE?)\s*\](?:\s*:\s*([^\r\n|]*))?")
MMS_SPACING = re.compile(r"\bhEff\s*:\s*([^\s|]+)")
ERROR_NUMBER = re.compile(r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?")
MMS_SCREEN_HEADER = re.compile(r"^[ \t]*\|([^\r\n]*\bInner_Iter\b[^\r\n]*)\|[ \t]*$", re.M)
INTERRUPT_LOG = re.compile(r"Interrupt signal(?: \(\d+\))? received", re.I)
# A NaN printed as an error norm is an invalid sample. SU2 reports divergence separately.
MMS_DIVERGENCE = re.compile(
    r"diverged|divergence detected|^(?![ \t]*(?:RMS[ \t]+Error|hEff)\b)[^\r\n]*\bNaN\b", re.I | re.M)


def options(path):
    return dict((key.strip(), value.strip()) for line in path.read_text().splitlines()
                if not line.lstrip().startswith("%")
                for key, sep, value in [line.partition("%")[0].partition("=")] if sep)


def table(path):
    with path.open(newline="") as stream:
        # Some runner status files have a wrapped line (a lone checksum): DictReader then gives None for the
        # missing fields or a None key for extra ones. Keep only complete rows.
        return [{key.strip().strip('"'): value.strip() for key, value in row.items()}
                for row in csv.DictReader(stream, skipinitialspace=True)
                if None not in row and None not in row.values()]


def wall_metrics(run, cfg, case=None):
    name = cfg.get("SURFACE_FILENAME", "surface")
    surface = run / (name if name.endswith(".csv") else name + ".csv")
    if not surface.is_file():
        return {}
    cf_key = "Skin_Friction_Coefficient_x"
    rows = [row for row in table(surface)
            if row.get(cf_key) and math.isfinite(float(row[cf_key])) and float(row[cf_key]) != 0.0]
    wall = {}
    speeds = [math.hypot(float(row["Velocity_x"]), float(row["Velocity_y"])) for row in rows
              if row.get("Velocity_x") and row.get("Velocity_y")]
    if speeds:
        wall.update(wall_slip_rms=math.sqrt(sum(v * v for v in speeds) / len(speeds)), wall_slip_max=max(speeds))
    if (case or run.parent.name) == "T2_lam_plate" and rows:
        # The campaign plate leading edge is x=0. Sample the same Re_x interval as the paper.
        reynolds_grad = float(cfg["REYNOLDS_NUMBER"]) / float(cfg.get("REYNOLDS_LENGTH", 1.0))
        samples = [(float(row["x"]) * reynolds_grad, float(row[cf_key])) for row in rows if "x" in row]
        error = [abs(cf / (0.664 / math.sqrt(re_x)) - 1) for re_x, cf in samples if 1e5 < re_x < 8e5]
        if error:
            wall["cf_abs_percent"] = 100 * sum(error) / len(error)
    return wall


def mms_errors(block):
    values = {}
    for norm, value in ERROR_NORM.findall(block):
        value = value.strip()
        number = finite_number(value) if ERROR_NUMBER.fullmatch(value) else None
        values[norm] = value if norm not in values and number is not None and number >= 0 else None
    return values.get("Rho"), values.get("RhoE")


def mms_window(blocks, rows, cap):
    if cap < MMS_WINDOW or len(blocks) <= MMS_WINDOW:
        return {}
    expected = range(cap - MMS_WINDOW, cap)
    if [row.get("Inner_Iter") for row in rows[-MMS_WINDOW:]] != [str(i) for i in expected]:
        return {}

    tail = blocks[-MMS_WINDOW:]
    # SU2 prints each block before its convergence table row. Use the row index when logged.
    header = next(filter(None, map(MMS_SCREEN_HEADER.search, blocks)), None)
    columns = [name.strip() for name in header[1].split("|")] if header else []
    if "Inner_Iter" in columns:
        column = columns.index("Inner_Iter")
        following = len(columns) - column - 1
        screen_row = re.compile(
            r"^[ \t]*\|(?:[^|\r\n]*\|){%d}[ \t]*([0-9]+)[ \t]*\|(?:[^|\r\n]*\|){%d}[ \t]*$"
            % (column, following), re.M)
        if len(blocks) > MMS_WINDOW + 1:
            before_window = screen_row.findall(blocks[-MMS_WINDOW - 1])
            if before_window[-1:] != [str(expected.start - 1)]:
                return {}
        if any(screen_row.findall(block) != [str(i)] for i, block in zip(expected, tail)):
            return {}
    elif len(blocks) != cap + 1 or len(rows) != cap:
        # Without screen indices, only a complete one-block-per-iteration log can be aligned.
        return {}
    elif any(row.get("Inner_Iter") != str(i) for i, row in enumerate(rows)):
        return {}

    samples = [mms_errors(block) for block in tail]
    if any(None in values for values in samples):
        return {}
    # Compare the printed decimal values so roundoff cannot move the inclusive cutoff.
    deviations = []
    for values in zip(*samples):
        series = [Decimal(str(float(value))) for value in values]
        final_error = series[-1]
        if not final_error:
            return {}
        deviations.append(max(abs(value - final_error) for value in series) / final_error)
    return dict(zip(MMS_WINDOW_FIELDS, deviations))


def mms_cap_status(info, blocks, rows, cap):
    window = mms_window(blocks, rows, cap)
    info.update({key: float(value) for key, value in window.items()})
    return "error-converged" if window and max(window.values()) <= Decimal("1e-4") else "stalled"


def final(run, diagnostic=False):
    cfg = options(run / "config.cfg")
    if is_staged_t4(run):
        return ramp_endpoint(run, cfg)
    info = {"status": "pending", "target": float(cfg.get("CONV_RESIDUAL_MINVAL", "-14"))}
    status = run / "es4_status.csv"
    if not status.is_file():
        return info
    metadata, = table(status)
    info.update({key: metadata[key] for key in ("seconds", "job", "ranks", "binary_sha256")})
    rc = int(metadata["rc"])
    name = cfg.get("CONV_FILENAME", "history")
    history = run / (name if name.endswith(".csv") else name + ".csv")
    log = (run / "run.log").read_text(errors="replace")
    rows = table(history) if history.is_file() else []
    if rows:
        last = rows[-1]
        info.update(iter=int(last["Inner_Iter"]) + 1, rho=float(last["rms[Rho]"]),
                    cd=last.get("CD", ""), cl=last.get("CL", ""))
        settled = [row for row in rows if int(row["Inner_Iter"]) >= info["iter"] - 200]
        if len(settled) >= 3:
            info["forces_settled"] = all(force_settled(settled, key) for key in ("CD", "CL"))
        tail = [float(row["rms[Rho]"]) for row in rows if int(row["Inner_Iter"]) >= info["iter"] - 2000]
        span = int(last["Inner_Iter"]) - int(rows[0]["Inner_Iter"])
        info["stall"] = span >= 1999 and max(tail) - min(tail) < 0.2 and info["rho"] > info["target"]
    mms = not diagnostic and run.name.split("__", 1)[-1].startswith("N")
    blocks = ERROR_BLOCK.split(log)
    if len(blocks) > 1:
        errors = mms_errors(blocks[-1])
        h = MMS_SPACING.search(blocks[-1])
        if h and finite_number(h[1]) is not None:
            info["h"] = float(h[1])
        if None not in errors:
            info.update(err_rho=float(errors[0]), err_rhoe=float(errors[1]))
        # MMS error settling requires more than a single error evaluation.
        if len(blocks) > 2 and None not in errors:
            previous = mms_errors(blocks[-2])
            info["errors_settled"] = None not in previous and all(
                math.isclose(float(a), float(b), rel_tol=0.001) for a, b in zip(previous, errors))
    cap = int(cfg.get("ITER", "999999"))
    if not diagnostic and run.parent.name.startswith(("T2_", "T4_")):
        info.update(wall_metrics(run, cfg))
    if rc == 124:
        state = "timeout"
    elif (MMS_DIVERGENCE.search(log) if mms else re.search(r"diverged|divergence detected|\bNaN\b", log, re.I)):
        state = "diverged"
    elif rc or INTERRUPT_LOG.search(log) or not rows or not math.isfinite(info["rho"]):
        state = "failed"
    elif info["rho"] <= info["target"]:
        state = "target"
    elif mms and info["iter"] == cap:
        info["iter_cap"] = cap
        state = mms_cap_status(info, blocks, rows, cap)
    elif info["stall"]:
        state = "stall"
    elif info["iter"] >= cap:
        state = "cap"
    else:
        state = "early exit"
    info["status"] = state
    return info


def force_settled(rows, key):
    if not rows[-1].get(key):
        return False
    vals = [float(row[key]) for row in rows]
    return all(math.isfinite(v) for v in vals) and max(vals) - min(vals) <= max(1e-6, 1e-3 * abs(vals[-1]))


def paired(a, b, mms):
    field = "errors_settled" if mms else "forces_settled"
    eligible = MMS_ACCURACY_STATUSES if mms else {"target"}
    return (a["status"] in eligible and b["status"] in eligible and a["target"] == b["target"]
            and all(res["status"] == "error-converged" or res.get(field, False) for res in (a, b)))


def relative(a, b, key):
    if a.get(key) in (None, "", 0) or b.get(key) in (None, ""):
        return ""
    x, y = float(a[key]), float(b[key])
    return (y - x) / abs(x) if x else ""


def same_job(a, b):
    return all(a.get(key) and a.get(key) == b.get(key) for key in ("job", "ranks", "binary_sha256"))


def reported_iteration(endpoint):
    count = endpoint.get("iter", "")
    if endpoint["status"] in {"stalled", "error-converged"} and count == endpoint.get("iter_cap"):
        return f">= {count}"
    return count


def mms_order(coarse, fine, key):
    c, f, hc, hf = (finite_number(value) for value in (coarse.get(key), fine.get(key), coarse.get("h"), fine.get("h")))
    if any(value is None or value <= 0 for value in (c, f, hc, hf)):
        return ""
    error_ratio, mesh_ratio = c / f, hc / hf
    if not error_ratio or mesh_ratio in (0, 1) or not all(map(math.isfinite, (error_ratio, mesh_ratio))):
        return ""
    return math.log(error_ratio) / math.log(mesh_ratio)


def export(root, out):
    out.mkdir(parents=True, exist_ok=True)
    mms, pair_rows, staged_rows = {}, [], []
    fields = ("status", "iter", "rho", "cd", "cl", "seconds", "h", "err_rho", "err_rhoe",
              "cf_abs_percent", "wall_slip_rms", "wall_slip_max", *MMS_WINDOW_FIELDS)
    columns = ["case", "mesh", "variant", "matched", "cd_percent", "cl_delta", "iteration_ratio",
               "sec_iter_ratio", "gate"]
    columns += [f"{label}_{field}" for label in ("base", "es4") for field in fields]
    with (out / "pairs.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(columns)
        for exp in sorted(root.glob("*/*_es4__*/config.cfg")):
            run = exp.parent
            variant, mesh = run.name.split("__")
            variant = variant[:-4]
            case = run.parent.name
            base = run.with_name(f"{variant}__{mesh}")
            a, b = final(base), final(run)
            is_mms = mesh.startswith("N")
            staged = case == SA_CASE and (run / "s1" / "config.cfg").is_file()
            if staged:
                _, cfg = arm_config(run)
                refs = ramp_references(run, cfg, variant, b)
                a = {**a, **refs["ablation"]}
                matched = (a["status"] == b["status"] == "target" and
                           arm_settled(base, a, case) and arm_settled(run, b, case))
            else:
                matched = case != SA_CASE and paired(a, b, is_mms)
            delta_cd = relative(a, b, "cd") if matched else ""
            delta_cl = float(b["cl"]) - float(a["cl"]) if matched and a.get("cl") and b.get("cl") else ""
            iteration_matched = matched and a["status"] == b["status"] == "target"
            ratio_iter = b["iter"] / a["iter"] if iteration_matched else ""
            timed = case == "T2_lam_plate" or (case == "T4_naca_a10" and mesh == "449x129") or mesh == "N256"
            ratio_time = ""
            if timed and iteration_matched and same_job(a, b) and float(a["seconds"]) > 0:
                ratio_time = (float(b["seconds"]) / b["iter"]) / (float(a["seconds"]) / a["iter"])
            if not staged and (not timed or not same_job(a, b)):
                a.pop("seconds", None)
                b.pop("seconds", None)
            gate = "pending"
            if staged:
                if a["status"] == "target" and b["status"] == "failed":
                    gate = "fail: arm not at target"
                elif not matched or refs["plain"]["status"] == "missing":
                    gate = "unresolved"
                elif ratio_iter > 1.25:
                    gate = "iteration limit exceeded"
                else:
                    gate = "reported"
            elif case == SA_CASE:
                gate = "unresolved"
            elif b["status"] in ("stall", "stalled", "diverged") and a["status"] != b["status"]:
                gate = "new " + b["status"]
            elif is_mms and mesh == "N512" and all(res["status"] in MMS_ACCURACY_STATUSES for res in (a, b)) and any(
                    key not in res for res in (a, b) for key in ("err_rho", "err_rhoe")):
                gate = "unresolved"
            elif matched:
                gate = "pass"
                if ratio_iter != "" and ratio_iter > 1.25:
                    gate = "iteration limit exceeded"
                elif case.startswith("T4_") and delta_cd != "" and abs(delta_cd) > 0.01:
                    gate = "drag tolerance exceeded"
                elif case == "T2_lam_plate":
                    if "cf_abs_percent" not in a or "cf_abs_percent" not in b:
                        gate = "Cf pending"
                    elif b["cf_abs_percent"] > a["cf_abs_percent"] + 1.0:
                        gate = "Cf tolerance exceeded"
                elif is_mms and mesh == "N512" and any(b[key] > 1.10 * a[key] for key in ("err_rho", "err_rhoe")):
                    gate = "MMS error tolerance exceeded"
            row = [case, mesh, variant, matched, "" if delta_cd == "" else 100 * delta_cd,
                   delta_cl, ratio_iter, ratio_time, gate]
            pair_rows.append(row + [reported_iteration(res) if field == "iter" else res.get(field, "")
                                    for res in (a, b) for field in fields])
            if staged:
                staged_rows.append(dict(case=case, mesh=mesh, variant=variant, staged=True, gate=gate,
                                        topology="original" if variant.endswith("_orig") else "simplex",
                                        level=int(mesh.split("x", 1)[0]), pair_index=len(pair_rows) - 1,
                                        sources={"arm": b, **refs}))
            if is_mms:
                mms[case, int(mesh[1:])] = (matched, a, b)
        if staged_rows:
            labels = apply_closed_drag_gate(staged_rows)
            for row in staged_rows:
                pair_rows[row["pair_index"]][8] = row["gate"]
            with (out / "t4_drag.csv").open("w", newline="") as drag:
                report = csv.DictWriter(drag, ("case", "mesh", "topology", "variant", "gate", *drag_columns(labels)),
                                        extrasaction="ignore")
                report.writeheader()
                report.writerows(row for row in staged_rows if "arm_drag_status" in row)
        writer.writerows(pair_rows)
    with (out / "mms_orders.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("family", "levels", "matched", "base_rho", "es4_rho", "base_rhoe", "es4_rhoe", "gate"))
        for case in sorted({case for case, _ in mms}):
            for coarse, fine in ((128, 256), (256, 512)):
                ca, fa = mms.get((case, coarse)), mms.get((case, fine))
                if ca is None or fa is None:
                    continue
                order = [mms_order(c, f, key)
                         for key in ("err_rho", "err_rhoe") for c, f in zip(ca[1:], fa[1:])]
                matched = ca[0] and fa[0]
                gate = "pending"
                if matched and all(value != "" for value in order):
                    gate = "order tolerance exceeded" if max(order[0] - order[1], order[2] - order[3]) > 0.15 else "pass"
                elif "" in order and all(res["status"] in MMS_ACCURACY_STATUSES for res in ca[1:] + fa[1:]):
                    gate = "unresolved"
                writer.writerow((case, f"{coarse}-{fine}", matched, *order, gate))


@lru_cache(maxsize=3)
def diagnostic_mesh(path):
    from es4diag import Mesh
    return Mesh(path)


def restart_errors(run, cfg):
    name = cfg.get("RESTART_FILENAME", "restart")
    restart = run / ((name[:-4] if name.endswith(".dat") else name) + ".dat")  # no str.removesuffix: cluster Python < 3.9
    if not restart.is_file():
        return {}
    from es4diag import cons, mms_exact, np, read_restart
    if (cfg.get("KIND_VERIFICATION_SOLUTION") != "MMS_NS_UNIT_QUAD"
            or cfg.get("REF_DIMENSIONALIZATION", "DIMENSIONAL") != "DIMENSIONAL"
            or float(cfg.get("GAMMA_VALUE", "1.4")) != 1.4):
        raise ValueError(f"{run}: expected dimensional MMS_NS_UNIT_QUAD with gamma 1.4")
    mesh = diagnostic_mesh(run / cfg["MESH_FILENAME"])
    data = read_restart(restart)
    if len(data["x"]) != mesh.n or not np.allclose(
            np.column_stack((data["x"], data["y"])), mesh.X, rtol=0, atol=1e-12):
        raise ValueError(f"{restart}: restart points do not match the mesh in global order")
    exact = cons(mms_exact(mesh.X))
    error = np.column_stack((data["Density"], data["Energy"])) - exact[:, [0, 3]]
    rho, rhoe = np.sqrt(np.average(error**2, weights=mesh.vol, axis=0))
    return {"err_rho": rho, "err_rhoe": rhoe}


def diagnostic_wall(run, cfg):
    surface = run / f"{Path(cfg.get('SURFACE_FILENAME', 'surface')).stem}.csv"
    if not surface.is_file():
        return {}, []
    mesh = diagnostic_mesh(run / cfg["MESH_FILENAME"])
    gradient = float(cfg["REYNOLDS_NUMBER"]) / float(cfg.get("REYNOLDS_LENGTH", "1"))
    sample = {int(point): mesh.X[point, 0] * gradient for point in mesh.markers["wall"].ravel()
              if 1e5 < mesh.X[point, 0] * gradient < 8e5}
    rows = {int(row["PointID"]): row for row in table(surface)}
    if not sample or not sample.keys() <= rows.keys():
        raise ValueError(f"{surface}: incomplete fixed wall sample")
    cf = [float(rows[point]["Skin_Friction_Coefficient_x"]) for point in sorted(sample)]
    cf_error = [abs(value / (0.664 / math.sqrt(sample[point])) - 1)
                for point, value in zip(sorted(sample), cf)]
    slip2 = [float(rows[point]["Velocity_x"])**2 + float(rows[point]["Velocity_y"])**2 for point in sample]
    return {"cf_abs_percent": 100 * fmean(cf_error), "wall_slip_rms": math.sqrt(fmean(slip2))}, cf


def diagnostic_history(run, cfg):
    history = run / f"{Path(cfg.get('CONV_FILENAME', 'history')).stem}.csv"
    return table(history) if history.is_file() else []


def diagnostic_row(run, pair):
    cfg = options(run / "config.cfg")
    info = final(run, diagnostic=True)
    if info["status"] == "pending":
        return info
    is_wall = pair == "P-W2"
    info.pop("err_rho", None)
    info.pop("err_rhoe", None)
    metrics, cf = diagnostic_wall(run, cfg) if is_wall else (restart_errors(run, cfg), [])
    info.update(metrics)
    rows = diagnostic_history(run, cfg)
    first = next((int(row["Inner_Iter"]) + 1 for row in rows if float(row["rms[Rho]"]) <= info["target"]), "")
    info["first_crossing_iter"] = first
    if info["status"] == "target" and info["iter"] >= int(cfg["ITER"]):
        info["status"] = "cap"
    settle = run / "settle"
    info["settled"] = False
    if info["status"] == "target" and (settle / "DONE").is_file():
        check = diagnostic_history(settle, cfg)
        if [int(row["Inner_Iter"]) for row in check] == list(range(100)):
            later, later_cf = diagnostic_wall(settle, cfg) if is_wall else (restart_errors(settle, cfg), [])
            if metrics and later:
                if is_wall:
                    a = cf + [metrics["wall_slip_rms"]]
                    b = later_cf + [later["wall_slip_rms"]]
                else:
                    a, b = list(metrics.values()), list(later.values())
                info["settled"] = all(math.isfinite(x) and math.isfinite(y) and
                                      (x == y or abs(y - x) < abs(x) * 1e-4)
                                      for x, y in zip(a, b))
    if pair in {"P-J1", "P-L1", "P-X3", "P-D"} and rows:
        for field, column in (("mean_linsol_res", "LinSolRes"), ("mean_krylov_iter", "LinSolIter")):
            samples = [float(row[column]) for row in rows if row.get(column)]
            if samples and all(map(math.isfinite, samples)):
                info[field] = fmean(samples)
                if column == "LinSolIter":
                    info["total_krylov_iter"] = int(sum(samples))
        for label in ("Min", "Avg", "Max"):
            info[f"final_{label.lower()}_cfl"] = rows[-1].get(f"{label} CFL", "")
    return info


def export_diagnostic_pairs(root, out, suffix=""):
    out.mkdir(parents=True, exist_ok=True)
    columns = ("pair", "arm", "case_dir", "status", "iter", "first_crossing_iter", "seconds", "rho",
               "err_rho", "err_rhoe", "cf_abs_percent", "wall_slip_rms", "settled",
               "mean_linsol_res", "mean_krylov_iter", "total_krylov_iter", "final_min_cfl",
               "final_avg_cfl", "final_max_cfl")
    chord = {}
    with (out / f"diag_pairs{suffix}.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, columns, extrasaction="ignore")
        writer.writeheader()
        for config in sorted(root.glob("*/*/config.cfg")):
            run = config.parent
            name, _, mesh = run.name.partition("__")
            pair, arm = name.split("_", 1)
            info = diagnostic_row(run, pair)
            writer.writerow(dict(info, pair=pair, arm=arm, case_dir=run.relative_to(root)))
            if pair == "P-D":
                chord.setdefault((run.parent.name, mesh), {})[arm] = info
    if chord:
        fields = ("iter", "first_crossing_iter", "seconds", "rho", "err_rho", "err_rhoe",
                  "mean_linsol_res", "mean_krylov_iter", "total_krylov_iter",
                  "final_min_cfl", "final_avg_cfl", "final_max_cfl")
        with (out / f"diag_pairs{suffix}_deltas.csv").open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(("pair", "case", "mesh", "arm", "reference", *(f"delta_{field}" for field in fields)))
            for (case, mesh), arms in sorted(chord.items()):
                base = arms.get("J1", {})
                for arm in ("X3", "D"):
                    if arm not in arms:
                        continue
                    deltas = []
                    for field in fields:
                        a, b = base.get(field, ""), arms[arm].get(field, "")
                        deltas.append(float(b) - float(a) if a != "" and b != "" and
                                      math.isfinite(float(a)) and math.isfinite(float(b)) else "")
                    writer.writerow(("P-D", case, mesh, arm, "J1", *deltas))


ARM_FIELDS = ("path", "reason", "tag", "rc", "done", "status", "conv_field", "target", "conv_start", "iter_cap",
              "iter", "rho", "cd", "cl", "err_rho", "err_rhoe", "cf_abs_percent", "final_avg_cfl", "final_max_cfl",
              *MMS_WINDOW_FIELDS)
PHYSICS = {"SOLVER", "KIND_TURB_MODEL", "MACH_NUMBER", "AOA", "SIDESLIP_ANGLE", "REYNOLDS_NUMBER",
           "REYNOLDS_LENGTH", "KIND_VERIFICATION_SOLUTION", "FLUID_MODEL", "GAMMA_VALUE", "GAS_CONSTANT",
           "SPECIFIC_HEAT_CP", "SA_OPTIONS"}
PHYSICS_PREFIXES = ("FREESTREAM_", "GAS_", "VISCOSITY_", "CONDUCTIVITY_", "MARKER_", "REF_")
ES4_OPTIONS = {"JST_ENTROPY_FOURTH_DIFFERENCE", "JST_ES4_VARIANT", "JST_ES4_CLOSURE_JACOBIAN",
               "JST_ES4_CLOSURE_RECORDS"}
RESTART_SWITCHES = ("RESTART_SOL", "RESTART_FLOW")
RESIDUAL_COLUMNS = {
    "RMS_DENSITY": "rms[Rho]", "RMS_ENERGY": "rms[RhoE]",
    "RMS_MOMENTUM-X": "rms[RhoU]", "RMS_MOMENTUM-Y": "rms[RhoV]", "RMS_MOMENTUM-Z": "rms[RhoW]",
    "RMS_NU_TILDE": "rms[nu]", "RMS_TKE": "rms[k]", "RMS_DISSIPATION": "rms[w]",
}
RAMP_STAGES = ("s1", "s2", "s3")
SA_CASE = "T4_naca_a10"
SST_CASE = "T4_naca_a10_sst"
T4_MODELS = {SA_CASE: "SA", SST_CASE: "SST"}
ARM_REFERENCES = ("plain", "ablation")
RAMP_SETTLE_SECONDS = 3600
RAMP_STATUS = ("variant", "tag", "rc", "seconds", "ranks", "job", "binary_sha256",
               "iterations", "outcome", "terminal_stage", "started_ns", "reason")
COEFFICIENT_COLUMNS = {
    "DRAG": "CD", "LIFT": "CL", "SIDEFORCE": "CSF", "EFFICIENCY": "CEff", "REFERENCE_FORCE": "RefForce",
    "MOMENT_X": "CMx", "MOMENT_Y": "CMy", "MOMENT_Z": "CMz", "FORCE_X": "CFx", "FORCE_Y": "CFy", "FORCE_Z": "CFz",
}
BAD_RAMP_LOG = re.compile(r"\b(?:NaN|diverged|divergence detected)\b|Interrupt signal(?: \(\d+\))? received", re.I)
P3_PHASE = "arm_finalp3"
P3_ROOT = f"cases_es4_{P3_PHASE}"
P3_RETRY_ROOT = f"{P3_ROOT}_retry"
P3_TAG = "99-es4-sst"
P3_SHA = "91e85bdc2496bc7421bf064b1de4d9b7d14ace941f1817172194bc7a6887dde0"
RAE_LEVELS = ("Coarse", "Medium", "Fine", "VeryFine")
# Case -> effective turbulence model, ranks and ordered mesh levels.
P3_CASES = {
    "T3_turb_plate_sa": ("SA", 10, ("137x97", "545x385")),
    "T3_turb_plate_sst": ("SST", 10, ("137x97", "545x385")),
    "T4_naca_a0": ("SA", 10, ("225x65", "449x129", "897x257")),
    "T5_rae2822": ("SA", 10, RAE_LEVELS),
    "T5E_rae2822": ("NONE", 10, RAE_LEVELS),
    "T6_m6": ("SA", 20, ("hybrid259k",)),
    "T6E_m6": ("NONE", 20, ("hybrid259k",)),
}
P3_ROLES = ("arm", *ARM_REFERENCES)
P3_DIVERGENCE = re.compile(
    r"\b(?:SU2 has diverged|the solver has diverged|divergence detected|NaN detected|"
    r"non[- ]?finite (?:flow |conservative )?state)\b|\bES4 CHORD_ROW[^\n]*\bmidpoint\b", re.I)
P3_NONFINITE = re.compile(r"[+-]?(?:s?nan|inf(?:inity)?)", re.I)


def p3_triplets():
    for case, (_, slots, meshes) in P3_CASES.items():
        for mesh in meshes:
            for suffix in ("", "_orig"):
                arm = f"jst_p1l{suffix}"
                yield (case, mesh, arm), (arm, f"jst_std{suffix}", f"{arm}_off"), slots


def p3_model(cfg):
    # CConfig clears KIND_TURB_MODEL for Euler, including the inherited SA setting in these sources.
    return "NONE" if cfg.get("SOLVER") == "EULER" else cfg.get("KIND_TURB_MODEL", "NONE")


def p3_checkpoint(cfg):
    restart = "RESTART" if cfg.get("READ_BINARY_RESTART", "YES") == "YES" else "RESTART_ASCII"
    if (int(cfg["ITER"]) <= 800 or restart not in (normalized(cfg, "OUTPUT_FILES") or ("RESTART",))
            or cfg.get("WRT_RESTART_OVERWRITE", "YES") != "YES"):
        raise ValueError(f"P3 staged start needs ITER > 800 and an unnumbered {restart} checkpoint")
    ramp_checkpoint(cfg)


def p3_config_checks(case, cfg, role):
    model, _, _ = P3_CASES[case]
    required = {
        "SOLVER": "EULER" if model == "NONE" else "RANS", "RCM_NUM_SEEDS": "10",
        "CONV_NUM_METHOD_FLOW": "JST", "CFL_ADAPT": "YES", "TABULAR_FORMAT": "CSV",
        "HISTORY_WRT_FREQ_INNER": "1",
        "JST_ENTROPY_FOURTH_DIFFERENCE": "YES" if role == "arm" else "NO",
        "JST_ES4_VARIANT": "CHORD_ROW_CLOSED" if role == "arm" else "NONE",
    }
    defaults = {"JST_ES4_CLOSURE_JACOBIAN": "NO", "RESTART_SOL": "NO", "RESTART_FLOW": "NO",
                "RESTART_CFL": "NO", "TIME_DOMAIN": "NO", "MGLEVEL": "0"}
    for key, value in {**required, **defaults}.items():
        if cfg.get(key, defaults.get(key)) != value:
            raise ValueError(f"{case} {role}: expected {key}= {value}")
    if "JST_ES4_CLOSURE_RECORDS" in cfg:
        raise ValueError(f"{case} {role}: P3 uses the default ES4 closure records")
    if p3_model(cfg) != model:
        raise ValueError(f"{case} {role}: expected effective turbulence model {model}")
    params = tuple(map(float, normalized(cfg, "CFL_ADAPT_PARAM")))
    if len(params) != 5 or params[3] != 1000 or not all(math.isfinite(x) for x in params):
        raise ValueError(f"{case} {role}: expected five CFL_ADAPT_PARAM values with maximum 1000")
    p3_checkpoint(cfg)
    options = ("EDGE_FORM_P1", "EDGE_DISS_PROJECTED", "BC_ENTROPY_P1", "SPLIT_EDGE_FLUX")
    edge, projected, entropy_bc, split = (cfg.get(key, "NO") == "YES" for key in options)
    if role == "plain" and (edge or projected or entropy_bc or split):
        raise ValueError(f"{case}: expected plain JST without P1 operators")
    if role != "arm":
        return
    if not (edge or projected):
        raise ValueError(f"{case}: ES4 needs EDGE_FORM_P1 or EDGE_DISS_PROJECTED")
    if (cfg.get("EDGE_FORM_P1_MIXED_DISS") == "YES"
            and cfg.get("EDGE_FORM_P1_MIXED_DISS_MEAN") != "YES"):
        raise ValueError(f"{case}: ES4 split-pair dissipation needs EDGE_FORM_P1_MIXED_DISS_MEAN")
    if (cfg.get("GRID_MOVEMENT", "NONE") != "NONE" or normalized(cfg, "MARKER_PERIODIC") not in ((), ("NONE",))
            or cfg.get("FLUID_MODEL", "STANDARD_AIR") not in {"STANDARD_AIR", "IDEAL_GAS"}):
        raise ValueError(f"{case}: ES4 needs a stationary, nonperiodic mesh and STANDARD_AIR or IDEAL_GAS")
    if edge and (cfg.get("MOD_CENTROIDS") != "YES" or cfg.get("FLUX_CORRECTION", "NO") != "NO"):
        raise ValueError(f"{case}: EDGE_FORM_P1 needs MOD_CENTROIDS and no FLUX_CORRECTION")
    if model == "SST":
        # GetTke_Matched_P1 uses the four P1 switches above. ES4 also needs the entropy boundary.
        if not (edge or projected or entropy_bc or split) or not entropy_bc:
            raise ValueError(f"{case}: SST closure needs matched P1 k and BC_ENTROPY_P1")
        for key in ("BC_ENTROPY_P1_STANDARD_FARFIELD", "NEWTON_KRYLOV"):
            if cfg.get(key, "NO") != "NO":
                raise ValueError(f"{case}: SST closure needs {key}= NO")
        roughness = normalized(cfg, "WALL_ROUGHNESS")
        if roughness not in ((), ("NONE",)) and (
                len(roughness) % 2 or any(not math.isfinite(float(x)) or float(x) > 0 for x in roughness[1::2])):
            raise ValueError(f"{case}: SST closure needs smooth walls (WALL_ROUGHNESS)")
        if cfg.get("CONV_NUM_METHOD_TURB") == "BOUNDED_SCALAR":
            raise ValueError(f"{case}: matched SST k replaces BOUNDED_SCALAR")


def p3_compare_configs(case, configs):
    for role, cfg in zip(P3_ROLES, configs):
        p3_config_checks(case, cfg, role)
    arm, plain, off = configs
    for cfg in (plain, off):
        keys = arm.keys() | cfg.keys()
        common = {key for key in keys if key == "ITER" or key in PHYSICS
                  or key.startswith(("CFL_", "CONV_FIELD", "CONV_START", "CONV_RESIDUAL",
                                     "CONV_CAUCHY", "CONV_WINDOW_", *PHYSICS_PREFIXES))}
        different = sorted(key for key in common if normalized(arm, key) != normalized(cfg, key))
        if different or cfg["MESH_FILENAME"] != arm["MESH_FILENAME"]:
            raise ValueError(f"{case}: triplet settings differ (mesh or {', '.join(different)})")
    if any(normalized(arm, key) != normalized(off, key) for key in (arm.keys() | off.keys()) - ES4_OPTIONS):
        raise ValueError(f"{case}: ablation differs outside the ES4 options")


def is_staged_t4(run):
    return run.parent.name in T4_MODELS and (run / "s1" / "config.cfg").is_file()


def arm_config(run):
    lines = (run / "config.cfg").read_text().splitlines()
    tags = re.findall(r"binary tag p1v/(\S+)", lines[0]) if lines else []
    if len(tags) != 1:
        raise ValueError("expected a recorded config binary tag")
    cfg, pending = {}, ""
    for line in lines:
        text = line.partition("%")[0].strip()
        if not text:
            continue
        text, continuation, _ = text.partition("\\")
        pending = (pending + " " + text).strip()
        if continuation:
            continue
        key, sep, value = pending.partition("=")
        key = key.strip()
        if not sep or not key or key in cfg:
            raise ValueError(f"invalid or duplicate config key {key!r}")
        cfg[key] = value.strip()
        pending = ""
    if pending:
        raise ValueError("unfinished config continuation")
    return tags[0], cfg


def arm_mesh(run, cfg):
    mesh = (run / cfg["MESH_FILENAME"]).resolve(strict=True)
    if not mesh.is_file():
        raise ValueError(f"{mesh}: mesh input is not a file")
    return mesh, mesh.stat().st_size


def arm_restart(run, cfg):
    if not any(cfg.get(key) == "YES" for key in RESTART_SWITCHES):
        return None
    name = cfg.get("SOLUTION_FILENAME", "solution")
    ext = ".dat" if cfg.get("READ_BINARY_RESTART", "YES") == "YES" else ".csv"
    return (run / (name if name.endswith(ext) else name + ext)).resolve(strict=True)


def normalized(cfg, key):
    defaults = {"KIND_TURB_MODEL": "NONE", "KIND_VERIFICATION_SOLUTION": "NONE"}
    return tuple(re.findall(r"[^\s,()]+", cfg.get(key, defaults.get(key, ""))))


def verify_arm_reference(arm, config, run, cfg, label, tag, archived=True):
    if arm_mesh(arm, config) != arm_mesh(run, cfg):
        raise ValueError("mesh identity differs")
    keys = config.keys() | cfg.keys()
    physics = {key for key in keys if key in PHYSICS or key.startswith(PHYSICS_PREFIXES)}
    different = {key for key in physics if normalized(config, key) != normalized(cfg, key)}
    if different:
        raise ValueError(f"physics differs in {', '.join(sorted(different))}")
    if label == "ablation":
        # The archived o85/c85 ES4-off configs were pinned to the first binary in the identity chain.
        if (archived and tag != "85-c9") or cfg.get("JST_ENTROPY_FOURTH_DIFFERENCE", "NO") != "NO":
            raise ValueError("expected the pinned ES4-off ablation configuration")
        ignored = ES4_OPTIONS | {"MESH_FILENAME", "SOLUTION_FILENAME"}
        different = {key for key in keys - ignored if not key.startswith("HISTORY_")
                     and normalized(config, key) != normalized(cfg, key)}
        if different or arm_restart(arm, config) != arm_restart(run, cfg):
            raise ValueError(f"{label} inputs differ outside ES4 and history settings: {', '.join(sorted(different))}")
    if not archived and label == "plain" and (cfg.get("CONV_NUM_METHOD_FLOW") != "JST"
            or cfg.get("EDGE_FORM_P1", "NO") != "NO" or cfg.get("JST_ENTROPY_FOURTH_DIFFERENCE", "NO") != "NO"):
        raise ValueError("expected the plain JST operator")


def arm_metadata(run, campaign, mesh, variant):
    if campaign in {"arm", "es4"}:
        rows = table(run / "es4_status.csv")
    else:
        # run_case_np.sh names its shared status CSV with the exact manifest mesh spelling.
        original_mesh = run.name.split("__", 1)[1]
        results = run.parents[3] / f"results_{campaign}"
        paths = [results / f"{run.parent.name}__{name}.csv"
                 for name in dict.fromkeys((original_mesh, mesh, mesh.replace("x", "-")))]
        rows = [row for path in paths if path.is_file() for row in table(path)]
    matching = [row for row in rows if row["variant"] == variant]
    if not matching:
        raise ValueError("missing runner status")
    return matching[-1]


def finite_number(value):
    try:
        number = float(value)
        return number if math.isfinite(number) else None
    except (ValueError, TypeError):
        return None


def ramp_checkpoint(cfg):
    ext = ".dat" if cfg.get("READ_BINARY_RESTART", "YES") == "YES" else ".csv"
    name = cfg.get("RESTART_FILENAME", "restart")
    if not name or Path(name).name != name or name in (".", ".."):
        raise ValueError(f"invalid staged restart filename {name!r}")
    return name if name.endswith(ext) else name + ext


def ramp_settings(run):
    """Validate the stage table before launching or comparing a staged run."""
    root_tag, root = arm_config(run)
    if run.parents[1].name == P3_RETRY_ROOT:
        expected_model, _, _ = P3_CASES[run.parent.name]
        if p3_model(root) != expected_model or root.get("SOLVER") != ("EULER" if expected_model == "NONE" else "RANS"):
            raise ValueError(f"{run}: staged P3 start has the wrong solver or turbulence model")
        p3_checkpoint(root)
    else:
        expected_model = T4_MODELS.get(run.parent.name)
        if expected_model is None or root.get("KIND_TURB_MODEL") != expected_model or root.get("SOLVER") != "RANS":
            raise ValueError(f"{run}: staged start requires matching T4 SA or SST RANS")
    total = int(root["ITER"])
    if total <= 800:
        raise ValueError(f"{run}: chain ITER must exceed 800")
    stages = []
    variable = {"CFL_NUMBER", "CFL_ADAPT_PARAM", "ITER", "RESTART_SOL", "SOLUTION_FILENAME"}
    shared = {"CFL_ADAPT", "RESTART_CFL", "TABULAR_FORMAT", "HISTORY_WRT_FREQ_INNER", "HISTORY_OUTPUT"}
    for i, stage in enumerate(RAMP_STAGES):
        tag, cfg = arm_config(run / stage)
        expected = (10, 50, 200)[i], (50, 200, 1000)[i], (400, 400, total - 800)[i]
        actual = float(cfg["CFL_NUMBER"]), int(cfg["ITER"])
        params = tuple(map(float, normalized(cfg, "CFL_ADAPT_PARAM")))
        if (tag != root_tag or actual != (expected[0], expected[2]) or params != (0.5, 1.1, 1, expected[1], 0.01)
                or cfg.get("CFL_ADAPT") != "YES" or cfg.get("RESTART_CFL") != "NO"
                or cfg.get("TABULAR_FORMAT") != "CSV" or cfg.get("HISTORY_WRT_FREQ_INNER") != "1"):
            raise ValueError(f"{run / stage}: invalid staged CFL, history or ITER settings")
        baseline = stages[0] if i else root
        ignored = variable if i else variable | shared
        if ({k: v for k, v in cfg.items() if k not in ignored}
                != {k: v for k, v in baseline.items() if k not in ignored}):
            raise ValueError(f"{run / stage}: settings differ outside the staged options")
        restart = "RESTART" if cfg.get("READ_BINARY_RESTART", "YES") == "YES" else "RESTART_ASCII"
        if (restart not in (normalized(cfg, "OUTPUT_FILES") or ("RESTART",))
                or cfg.get("WRT_RESTART_OVERWRITE", "YES") != "YES"
                or cfg.get("RESTART_FLOW", "NO") != "NO"
                or cfg.get("RESTART_SOL") != ("YES" if i else "NO")
                or (i and cfg.get("SOLUTION_FILENAME") != f"../{RAMP_STAGES[i-1]}/{ramp_checkpoint(stages[-1])}")):
            raise ValueError(f"{run / stage}: invalid restart handoff settings")
        stages.append(cfg)
    return stages


def ramp_history(run, cfg):
    # Keep the actual last CSV record, even when it is malformed or incomplete.
    name = cfg.get("CONV_FILENAME", "history")
    path = run / (re.sub(r"\.(?:dat|csv)$", "", name) + ".csv")
    with path.open(newline="") as stream:
        # SU2 pads the header outside the closing quotes.
        header = [field.strip().strip('"').strip() for field in stream.readline().split(",")]
        reader = csv.reader(stream, skipinitialspace=True, strict=True)
        last, iterations = {}, 0
        try:
            for row in reader:
                if not row:
                    continue
                last = {}
                if len(row) == len(header):
                    fields = header[:-1] if header[-1] == "" and not row[-1].strip() else header
                    last = dict(zip(fields, row))
                if "Inner_Iter" in last:
                    try:
                        iterations = max(0, int(last["Inner_Iter"]) + 1)
                    except ValueError:
                        pass
        except csv.Error:
            last = {}
    return last, iterations


def ramp_column(field):
    residual = field[4:] if field.startswith("REL_") else field
    group, _, name = residual.partition("_")
    if group in {"RMS", "MAX", "BGS"}:
        rms = RESIDUAL_COLUMNS.get("RMS_" + name)
        if rms:
            return ("rel" if residual != field else "") + group.lower() + rms[3:]
    return COEFFICIENT_COLUMNS.get(field, field)


def ramp_result(run, cfg, rc):
    """Use one terminal-history rule for stage transitions and reporting."""
    if run.parents[2].name == P3_RETRY_ROOT:
        return p3_result(run, cfg, rc)
    result = {"iterations": 0, "outcome": "failed", "reason": "", "last": {}}
    try:
        last, count = ramp_history(run, cfg)
        result.update(last=last, iterations=count)
        iterations = int(last["Inner_Iter"]) + 1
        cap = int(cfg["ITER"])
        if rc:
            raise ValueError(f"solver exit {rc}")
        if BAD_RAMP_LOG.search((run / "run.log").read_text(errors="replace")):
            raise ValueError("solver interrupted or diverged")
        if not 0 < iterations <= cap:
            raise ValueError("invalid terminal iteration")
        fields = normalized(cfg, "CONV_FIELD") or ("RMS_DENSITY",)
        meets = []
        for field in fields:
            column = ramp_column(field)
            cauchy = f"Cauchy[{column}]"
            value = finite_number(last.get(column))
            if field in COEFFICIENT_COLUMNS or cauchy in last:
                eps = float(cfg.get("CONV_CAUCHY_EPS", "1e-10"))
                estimate = finite_number(last.get(cauchy))
                if estimate is None:
                    raise ValueError(f"invalid Cauchy history for {field}")
                meets.append(estimate < eps
                             and iterations - 1 >= int(cfg.get("CONV_CAUCHY_ELEMS", "100")))
            else:
                meets.append(value is not None and value <= float(cfg.get("CONV_RESIDUAL_MINVAL", "-14")))
            if value is None:
                raise ValueError(f"invalid convergence field {field}")
        turbulence = ("rms[k]", "rms[w]") if cfg.get("KIND_TURB_MODEL") == "SST" else ()
        if any(finite_number(last.get(key)) is None for key in ("rms[Rho]", "CD", "CL", *turbulence)):
            raise ValueError("invalid residual or force history")
        if all(meets) and iterations - 1 >= max(1, int(cfg.get("CONV_STARTITER", "5"))):
            result["outcome"] = "target"
        elif iterations == cap:
            result["outcome"] = "cap"
        else:
            raise ValueError("solver exited before cap without reaching target")
    except (OSError, ValueError, KeyError, csv.Error) as error:
        result["reason"] = f"solver exit {rc}" if rc else str(error)
    return result


def p3_result(run, cfg, rc):
    log_path = run / "run.log"
    log = log_path.read_text(errors="replace") if log_path.is_file() else ""
    try:
        last, iterations = ramp_history(run, cfg)
    except FileNotFoundError:
        last, iterations = {}, 0
    result = dict(last=last, iterations=iterations)
    fields = normalized(cfg, "CONV_FIELD") or ("RMS_DENSITY",)
    columns = [ramp_column(field) for field in fields]
    required = ("rms[Rho]", "CD", "CL", *columns)
    if p3_model(cfg) == "SST":
        required += ("rms[k]", "rms[w]")
    numbers = {key: finite_number(last.get(key)) for key in required}
    if rc == 124 or (rc == 137 and "timeout: sending signal TERM to command" in log):
        outcome, reason = "timeout", "wall-time limit reached"
    elif P3_DIVERGENCE.search(log) or any(P3_NONFINITE.fullmatch(value.strip()) for key, value in last.items()
                                         if key in required or key.startswith(("rms[", "max[", "bgs["))):
        outcome, reason = "diverged", "numerical divergence in solver log or terminal history"
    elif rc or INTERRUPT_LOG.search(log):
        outcome, reason = "failed", f"solver exit {rc}" if rc else "solver interrupted"
    elif (not log_path.is_file() or finite_number(last.get("Inner_Iter")) != iterations - 1
          or not 0 < iterations <= int(cfg["ITER"])
          or any(value is None for value in numbers.values())):
        outcome, reason = "missing", "missing or invalid terminal history or run log"
    else:
        meets = []
        for field, column in zip(fields, columns):
            if field in COEFFICIENT_COLUMNS:
                estimate = finite_number(last.get(f"Cauchy[{column}]"))
                if estimate is None:
                    return dict(result, outcome="missing", reason=f"missing Cauchy history for {field}")
                meets.append(estimate < float(cfg.get("CONV_CAUCHY_EPS", "1e-10"))
                             and iterations - 1 >= int(cfg.get("CONV_CAUCHY_ELEMS", "100")))
            else:
                meets.append(numbers[column] <= float(cfg.get("CONV_RESIDUAL_MINVAL", "-14")))
        if all(meets) and iterations - 1 >= max(1, int(cfg.get("CONV_STARTITER", "5"))):
            outcome, reason = "target", ""
        elif iterations == int(cfg["ITER"]):
            outcome, reason = "cap", "iteration cap reached without target"
        else:
            outcome, reason = "failed", "solver exited before cap without reaching target"
    return dict(result, outcome=outcome, reason=reason)


def fresh_checkpoint(run, cfg, started_ns):
    path = run / ramp_checkpoint(cfg)
    try:
        stat = path.stat()
        if path.is_file() and not path.is_symlink() and stat.st_size and stat.st_mtime_ns > started_ns:
            return path
    except FileNotFoundError:
        pass
    raise ValueError(f"{path}: missing or stale checkpoint")


def ramp_preflight(run):
    stages = ramp_settings(run)
    for name in (*RAMP_STAGES, "settle"):
        directory = run / name
        if directory.is_symlink() or set(path.name for path in directory.iterdir()) != {"config.cfg"}:
            raise ValueError(f"{directory}: expected a fresh stage directory")
        if not (directory / "config.cfg").is_file() or (directory / "config.cfg").is_symlink():
            raise ValueError(f"{directory}: missing regular stage config")
    for name in ("run.log", "es4_status.csv", "DONE", "ENDED"):
        if (run / name).exists() or (run / name).is_symlink():
            raise ValueError(f"{run}: existing ramp results")
    tag, cfg = arm_config(run / "settle")
    if tag != arm_config(run)[0] or any(cfg.get(key) != value for key, value in {
            "ITER": "100", "CONV_STARTITER": "100", "RESTART_SOL": "YES",
            "SOLUTION_FILENAME": f"../s3/{ramp_checkpoint(stages[-1])}"}.items()):
        raise ValueError(f"{run / 'settle'}: invalid continuation config")
    if run.parents[1].name == P3_RETRY_ROOT:
        _, root = arm_config(run)
        variable = {"ITER", "CONV_STARTITER", "RESTART_SOL", "SOLUTION_FILENAME"}
        expected = {**root, **{key: stages[0][key] for key in ("RESTART_CFL", "HISTORY_OUTPUT")}}
        if {key: value for key, value in cfg.items() if key not in variable} != {
                key: value for key, value in expected.items() if key not in variable}:
            raise ValueError(f"{run / 'settle'}: settings differ outside the staged continuation options")
    return stages


def write_ramp_status(run, metadata):
    with (run / "es4_status.csv").open("x", newline="") as stream:
        writer = csv.DictWriter(stream, RAMP_STATUS, extrasaction="ignore", lineterminator="\n")
        writer.writeheader()
        writer.writerow(metadata)
    (run / ("DONE" if metadata["outcome"] in {"target", "cap"} else "ENDED")).touch()


def launch_ramp_solver(run, command, seconds):
    with (run / "run.log").open("x") as log:
        if seconds < 0.000001:
            return 124
        timeout = ["env", "LC_ALL=C", "timeout", "--verbose"] if run.parents[2].name == P3_RETRY_ROOT else ["timeout"]
        rc = subprocess.run([*timeout, "--kill-after=5", f"{seconds:.6f}", *command], cwd=run,
                            stdout=log, stderr=subprocess.STDOUT).returncode
        # Python reports a signal exit as -N; record it as the shell does (128 + N), e.g. SIGKILL -> 137.
        return 128 - rc if rc < 0 else rc


def run_ramp(run, command, limit, metadata):
    stages = ramp_preflight(run)
    if stages[0].get("JST_ES4_CLOSURE_JACOBIAN") == "YES" and metadata["ranks"] != "1":
        raise ValueError("JST_ES4_CLOSURE_JACOBIAN requires one rank")
    deadline = time.monotonic() + limit
    counts, elapsed = [], []
    terminal = {}
    for stage, cfg in zip(RAMP_STAGES, stages):
        if terminal:
            try:
                previous = RAMP_STAGES.index(terminal["terminal_stage"])
                fresh_checkpoint(run / RAMP_STAGES[previous], stages[previous], terminal["started_ns"])
            except ValueError as error:
                terminal.update(outcome="failed", reason=str(error))
                break
        directory = run / stage
        started_ns, start = time.time_ns(), time.monotonic()
        if terminal and start >= deadline and run.parents[1].name != P3_RETRY_ROOT:
            terminal.update(outcome="failed", reason="chain wall-time budget exhausted")
            break
        rc = launch_ramp_solver(directory, command, deadline - start)
        seconds = round(time.monotonic() - start, 6)
        result = ramp_result(directory, cfg, rc)
        if result["outcome"] in {"target", "cap"}:
            try:
                fresh_checkpoint(directory, cfg, started_ns)
            except ValueError as error:
                result.update(outcome="failed", reason=str(error))
        if stage == RAMP_STAGES[-1] and result["outcome"] == "cap":
            result.update(outcome="miss", reason="chain cap reached without target")
        terminal = dict(metadata, **result, rc=rc, seconds=f"{seconds:.6f}",
                        terminal_stage=stage, started_ns=started_ns)
        write_ramp_status(directory, terminal)
        counts.append(result["iterations"])
        elapsed.append(seconds)
        if result["outcome"] != "cap":
            break
    write_ramp_status(run, dict(terminal, seconds=f"{math.fsum(elapsed):.6f}", iterations=sum(counts)))
    if terminal["outcome"] != "target":
        print(f"{run / terminal['terminal_stage']}: {terminal['reason']}", file=sys.stderr)
    return terminal["outcome"] == "target"


def settle_ramp(run, command):
    status, = table(run / "es4_status.csv")
    stage = status["terminal_stage"]
    if stage not in RAMP_STAGES or status["outcome"] != "target":
        raise ValueError(f"{run}: no terminal target for settle")
    directory = run / "settle"
    _, cfg = arm_config(run / stage)
    try:
        checkpoint = fresh_checkpoint(run / stage, cfg, int(status["started_ns"]))
        config = directory / "config.cfg"
        text, count = re.subn(r"(?m)^[ \t]*SOLUTION_FILENAME[ \t]*=.*$",
                              lambda _: f"SOLUTION_FILENAME= ../{stage}/{checkpoint.name}", config.read_text())
        if count != 1:
            raise ValueError(f"{config}: expected one SOLUTION_FILENAME")
        config.write_text(text)
        rc = launch_ramp_solver(directory, command, RAMP_SETTLE_SECONDS)
        _, settle_cfg = arm_config(directory)
        result = ramp_result(directory, settle_cfg, rc)
        complete = result["outcome"] == "cap"
        if not complete:
            print(f"{directory}: {result['reason']}", file=sys.stderr)
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        complete = False
    (directory / ("DONE" if complete else "ENDED")).touch()
    return complete


def ramp_endpoint(run, cfg):
    info = {"status": "pending", "target": float(cfg.get("CONV_RESIDUAL_MINVAL", "-14"))}
    path = run / "es4_status.csv"
    if not path.is_file():
        return info
    try:
        root, = table(path)
        terminal = root["terminal_stage"]
        end = RAMP_STAGES.index(terminal)
        configs = ramp_settings(run)
        p3 = run.parents[1].name == P3_RETRY_ROOT
        counts, seconds = [], []
        state = "failed"
        for stage, stage_cfg in zip(RAMP_STAGES[:end + 1], configs):
            directory = run / stage
            metadata, = table(directory / "es4_status.csv")
            for key in ("variant", "tag", "ranks", "job", "binary_sha256"):
                if not root[key] or metadata[key] != root[key]:
                    raise ValueError(f"{directory}: inconsistent runner metadata")
            result = ramp_result(directory, stage_cfg, int(metadata["rc"]))
            elapsed = float(metadata["seconds"])
            counts.append(result["iterations"])
            seconds.append(elapsed)
            if not math.isfinite(elapsed) or elapsed < 0 or int(metadata["iterations"]) != counts[-1]:
                raise ValueError(f"{directory}: inconsistent stage accounting")
            if stage != terminal:
                if result["outcome"] != "cap" or metadata["outcome"] != "cap" or not (directory / "DONE").is_file():
                    raise ValueError(f"{directory}: chain advanced without a valid cap exit")
            elif (root["outcome"] == metadata["outcome"] == result["outcome"] == "target"
                  and (run / "DONE").is_file() and (directory / "DONE").is_file()):
                state = "target"
            elif p3:
                recorded = metadata["outcome"]
                if root["outcome"] != recorded or not (run / "ENDED").is_file() or not (directory / "ENDED").is_file():
                    raise ValueError(f"{directory}: inconsistent terminal stage outcome")
                if recorded == "miss" and result["outcome"] == "cap" and stage == RAMP_STAGES[-1]:
                    state = "cap"
                elif recorded == result["outcome"] and recorded in {"diverged", "timeout", "missing", "failed"}:
                    state = recorded
                elif recorded != "failed" or result["outcome"] not in {"target", "cap"}:
                    raise ValueError(f"{directory}: inconsistent terminal history")
        tag, _ = arm_config(run)
        if (root["tag"] != tag or root["variant"] != run.name.split("__", 1)[0]
                or root["rc"] != metadata["rc"] or root["started_ns"] != metadata["started_ns"]
                or sum(counts) != int(root["iterations"])
                or not math.isclose(math.fsum(seconds), float(root["seconds"]), abs_tol=0.000001)):
            raise ValueError(f"{run}: inconsistent aggregate status")
        last = result["last"]
        info.update(root, status=state, iter=sum(counts), iter_cap=int(cfg["ITER"]), tag=tag,
                    done=state == "target", **{key: last.get(column, "") for key, column in (
                        ("rho", "rms[Rho]"), ("cd", "CD"), ("cl", "CL"),
                        ("final_avg_cfl", "Avg CFL"), ("final_max_cfl", "Max CFL"))})
        if cfg.get("KIND_TURB_MODEL") == "SST":
            info.update(tke=last.get("rms[k]", ""), omega=last.get("rms[w]", ""))
        info["conv_field"] = " ".join(normalized(stage_cfg, "CONV_FIELD") or ("RMS_DENSITY",))
        info["conv_start"] = int(stage_cfg.get("CONV_STARTITER", "5"))
        info["target"] = float(stage_cfg.get("CONV_RESIDUAL_MINVAL", "-14"))
    except (OSError, ValueError, KeyError, IndexError, csv.Error) as error:
        info.update(status="missing", reason=str(error))
    return info


def classify_arm(info, last, log, mms=False):
    if mms and MMS_DIVERGENCE.search(log):
        return "diverged"
    if (info["rc"] != "0" or not info["done"]
            or INTERRUPT_LOG.search(log) or (not mms and re.search(r"\b(?:NaN|diverged)\b", log, re.I))):
        return "failed"
    fields = [RESIDUAL_COLUMNS.get(field, field) for field in info["conv_field"].split()]
    if not last or not last.get("rms[Rho]") or not fields:
        return "missing"
    if finite_number(info["rho"]) is None:
        return "failed"
    iteration = info["iter"]
    if not mms and iteration >= info["iter_cap"]:
        return "stalled"
    if any(not last.get(field) for field in fields):
        return "missing"
    values = [finite_number(last[field]) for field in fields]
    if any(value is None for value in values):
        return "failed"
    if iteration - 1 >= max(1, info["conv_start"]) and all(value <= info["target"] for value in values):
        return "target"
    return "stalled" if iteration >= info["iter_cap"] else "failed"


def arm_endpoint(run, cfg, info):
    mms = run.name.split("__", 1)[-1].startswith("N")
    fields = cfg.get("CONV_FIELD", "RMS_DENSITY")
    info.update(conv_field=" ".join(re.findall(r"[^\s,()]+", fields)),
                target=float(cfg.get("CONV_RESIDUAL_MINVAL", "-14")),
                conv_start=int(cfg.get("CONV_STARTITER", "5")), iter_cap=int(cfg.get("ITER", "999999")))
    try:
        rows = diagnostic_history(run, cfg)
        last = rows[-1] if rows else {}
        if last:
            info.update(iter=int(last["Inner_Iter"]) + 1, rho=last.get("rms[Rho]", ""),
                        cd=last.get("CD", ""), cl=last.get("CL", ""), final_avg_cfl=last.get("Avg CFL", ""),
                        final_max_cfl=last.get("Max CFL", ""))
        log_path = run / "run.log"
        log = log_path.read_text(errors="replace") if log_path.is_file() else ""
        info["status"] = classify_arm(info, last, log, mms)
        if info["status"] == "missing":
            info["reason"] = "missing convergence history evidence"
    except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
        info.update(status="missing" if info["rc"] == "0" and info["done"] else "failed", reason=str(error))
        return
    blocks = ERROR_BLOCK.split(log)
    if len(blocks) > 1:
        rho, rhoe = mms_errors(blocks[-1])
        info.update(err_rho=rho or "", err_rhoe=rhoe or "")
        h = MMS_SPACING.search(blocks[-1])
        if h:
            info["h"] = finite_number(h[1])
    if mms and info["status"] == "stalled" and info["iter"] == info["iter_cap"]:
        info["status"] = mms_cap_status(info, blocks, rows, info["iter_cap"])
    if run.parent.name == "T2_lam_plate":
        try:
            info.update(wall_metrics(run, cfg))
        except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
            info["reason"] = f"plate metric unavailable: {error}"


def arm_row(run, campaign, mesh, variant, arm=None, config=None, label=None):
    info = {"path": str(run.resolve()), "status": "missing"}
    try:
        tag, cfg = arm_config(run)
        if is_staged_t4(run):
            return {**info, **ramp_endpoint(run, cfg)}
        if arm is not None:
            verify_arm_reference(arm, config, run, cfg, label, tag)
        metadata = arm_metadata(run, campaign, mesh, variant)
        if metadata.get("tag") != tag or not metadata.get("rc"):
            raise ValueError("runner tag or return code does not match the config record")
        # The closure runs on any rank count since bin 97; only the opt-in closure Jacobian (J1C) is one-rank.
        if (cfg.get("JST_ES4_VARIANT") == "CHORD_ROW_CLOSED" and cfg.get("JST_ES4_CLOSURE_JACOBIAN") == "YES"
                and metadata.get("ranks") != "1"):
            raise ValueError("JST_ES4_CLOSURE_JACOBIAN requires a one-rank runner record")
        info.update(tag=tag, rc=metadata["rc"], done=(run / "DONE").is_file(),
                    ranks=metadata.get("ranks"), binary_sha256=metadata.get("binary_sha256"))
        arm_endpoint(run, cfg, info)
    except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
        info["reason"] = str(error)
    return info


def arm_manifest_path(root):
    family = root.name
    phase = "P2" if family == "cases_es4" else family[len("cases_es4_"):]
    return root.parents[1] / "jobs" / f"es4_runs_{phase}.txt"


def arm_manifest_row(run, variant, check_tag=True):
    root = run.parents[1]
    manifest = arm_manifest_path(root)
    mesh = run.name.split("__", 1)[1]
    key = [run.parent.name, mesh, variant]
    rows = [row for row in map(str.split, manifest.read_text().splitlines()) if row[:3] == key]
    if len(rows) != 1 or len(rows[0]) < 6:
        raise ValueError(f"{manifest}: expected one manifest row for {' '.join(key)}")
    ranks, limit, *pins = rows[0][3:]
    if root.name != "cases_es4":
        tag, pins = pins[0], pins[1:]
        if check_tag and tag != arm_config(run)[0]:
            raise ValueError(f"{manifest}: tag differs from {run}/config.cfg")
    return ranks, limit, pins


def arm_reference_pins(tokens, arm_name):
    pins = dict(token.split("=", 1) for token in tokens if "=" in token)
    if (set(pins) != set(ARM_REFERENCES) or len(tokens) != len(pins)
            or len({arm_name, *pins.values()}) != len(pins) + 1
            or any(not re.fullmatch(r"[A-Za-z0-9_-]+", name) for name in pins.values())):
        raise ValueError("expected distinct plain and ablation reference pins")
    return pins


def p3_manifest(root):
    staged = root.name == P3_RETRY_ROOT
    archive = root / "manifest.txt"
    contents = archive.read_text()
    live = arm_manifest_path(root)
    if live.is_file() and live.read_text() != contents:
        raise ValueError(f"{live}: differs from archived P3 manifest")
    rows = {}
    for line in contents.splitlines():
        case, mesh, name, slots, limit, tag, sha, mode, *pins = line.split()
        key = case, mesh, name
        if (key in rows or tag != P3_TAG or sha != P3_SHA or mode != ("staged" if staged else "adaptive")
                or not re.fullmatch(r"[1-9][0-9]*", limit)):
            raise ValueError(f"{archive}: invalid or duplicate row {line}")
        rows[key] = slots, limit, pins

    triplets = {}
    for key, names, expected_slots in p3_triplets():
        case, mesh, arm = key
        keys = [(case, mesh, name) for name in names]
        if staged and not any(member in rows for member in keys):
            continue
        if any(member not in rows for member in keys):
            raise ValueError(f"{archive}: incomplete triplet {key}")
        specs = {}
        for role, member in zip(P3_ROLES, keys):
            slots, limit, pins = rows.pop(member)
            if slots != str(expected_slots):
                raise ValueError(f"{archive}: wrong allocation for {member}")
            if role == "arm":
                if arm_reference_pins(pins, arm) != dict(zip(ARM_REFERENCES, names[1:])):
                    raise ValueError(f"{archive}: pins cross triplets for {key}")
            elif pins != ["reference"]:
                raise ValueError(f"{archive}: invalid reference row for {member}")
            specs[role] = (member[2], slots, limit)
        triplets[key] = specs
    if rows or not triplets:
        raise ValueError(f"{archive}: unexpected P3 manifest rows")
    return triplets


def p3_configs(root, key, specs, fresh=()):
    case, mesh, _ = key
    staged = root.name == P3_RETRY_ROOT
    runs, configs = {}, {}
    for role, (name, _, _) in specs.items():
        run = root / case / f"{name}__{mesh}"
        tag, cfg = arm_config(run)
        if tag != P3_TAG or not Path(cfg["MESH_FILENAME"]).is_absolute():
            raise ValueError(f"{run}: expected pinned tag and relocated mesh path")
        if name in fresh:
            arm_mesh(run, cfg)
            if staged:
                ramp_preflight(run)
            elif any((run / name).exists() for name in ("s1", "s2", "s3", "settle")):
                raise ValueError(f"{run}: adaptive run has stage or settle directories")
            if any((run / name).exists() for name in ("es4_status.csv", "run.log", "DONE", "ENDED", "p3_job_finished")):
                raise ValueError(f"{run}: existing P3 results")
        runs[role], configs[role] = run, cfg
    p3_compare_configs(case, tuple(configs.values()))
    return runs, configs


def p3_endpoint(run, cfg, spec):
    name, slots, _ = spec
    staged = run.parents[1].name == P3_RETRY_ROOT
    status_path = run / "es4_status.csv"
    receipt = run / "p3_job_finished"
    info = {"path": str(run), "status": "pending", "attempt": "staged" if staged else "adaptive",
            "iter_cap": int(cfg["ITER"]), "conv_start": int(cfg.get("CONV_STARTITER", "5")),
            "conv_field": " ".join(normalized(cfg, "CONV_FIELD") or ("RMS_DENSITY",)),
            "target": float(cfg.get("CONV_RESIDUAL_MINVAL", "-14"))}
    try:
        terminal = (run / "DONE").is_file() or (run / "ENDED").is_file()
        if not status_path.is_file() or not terminal:
            if receipt.is_file():
                job, failed = receipt.read_text().split()
                if not job.isdigit() or not failed.isdigit():
                    raise ValueError("invalid scheduler receipt")
                info.update(job=job, status="scheduler" if int(failed) else "missing",
                            reason=f"job ended without a complete runner record (SGE failed={failed})")
            elif terminal:
                info.update(status="missing", reason="terminal marker without a runner record")
            return info
        metadata, = table(status_path)
        expected = {"variant": name, "tag": P3_TAG, "ranks": slots, "binary_sha256": P3_SHA}
        if any(metadata.get(key) != value for key, value in expected.items()):
            raise ValueError("runner record has the wrong variant, tag, ranks or SHA-256")
        if not metadata["job"] or int(metadata["rc"]) < 0 or finite_number(metadata["seconds"]) is None or float(metadata["seconds"]) < 0:
            raise ValueError("invalid runner metadata")
        info.update(metadata)
        if staged:
            result = ramp_endpoint(run, cfg)
            if result["status"] in {"missing", "pending"} and result.get("outcome") != "missing":
                raise ValueError(result.get("reason", "missing staged status"))
            info.update(result)
            info["settle"] = ("complete" if (run / "settle" / "DONE").is_file() else
                              "failed" if (run / "settle" / "ENDED").is_file() else "")
        else:
            marker = run / ("DONE" if metadata["rc"] == "0" else "ENDED")
            if not marker.is_file():
                raise ValueError("runner return code disagrees with the terminal marker")
            result = p3_result(run, cfg, int(metadata["rc"]))
            last = result["last"]
            info.update(status=result["outcome"], outcome=result["outcome"], reason=result["reason"],
                        done=marker.name == "DONE", iter=result["iterations"])
            info.update({key: last.get(column, "") for key, column in (
                ("rho", "rms[Rho]"), ("cd", "CD"), ("cl", "CL"), ("tke", "rms[k]"), ("omega", "rms[w]"),
                ("final_avg_cfl", "Avg CFL"), ("final_max_cfl", "Max CFL"))})
    except (OSError, ValueError, KeyError, csv.Error) as error:
        info.update(status="invalid", reason=str(error))
    return info


def p3_attempt(root, key, specs):
    runs, configs = p3_configs(root, key, specs)
    return {role: p3_endpoint(runs[role], configs[role], spec) for role, spec in specs.items()}


def p3_check_retry(key, specs, configs, adaptive, adaptive_specs):
    if specs != adaptive_specs.get(key):
        raise ValueError(f"{key}: staged retry must use the adaptive triplet allocations and limits")
    runs, originals = p3_configs(adaptive, key, specs)
    if configs != originals or not any(
            p3_endpoint(runs[role], originals[role], spec)["status"] == "diverged" for role, spec in specs.items()):
        raise ValueError(f"{key}: staged retry needs unchanged root configs and confirmed adaptive divergence")


def p3_check_execution(root, *selection):
    triplets = p3_manifest(root)
    staged = root.name == P3_RETRY_ROOT
    adaptive = root.with_name(P3_ROOT)
    originals = p3_manifest(adaptive) if staged else {}
    binary = root.parents[1] / "bin" / P3_TAG / "bin" / "SU2_CFD"
    with binary.open("rb") as stream:
        digest = hashlib.sha256()
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    if digest.hexdigest() != P3_SHA or not binary.stat().st_mode & 0o111:
        raise ValueError(f"{binary}: expected executable with SHA-256 {P3_SHA}")
    submitted = set()
    if not selection:
        job_log = arm_manifest_path(root).with_name(f"es4_{root.name[len('cases_es4_'):]}.jobs")
        if job_log.is_file():
            submitted = {tuple(line.split()[1:]) for line in job_log.read_text().splitlines()}
    matched = False
    for key, specs in triplets.items():
        case, mesh, _ = key
        if selection and (list(key[:2]) != list(selection[:2])
                          or all(selection[2] != spec[0] for spec in specs.values())):
            continue
        fresh = selection[2:] if selection else [spec[0] for spec in specs.values() if (case, mesh, spec[0]) not in submitted]
        _, configs = p3_configs(root, key, specs, fresh)
        if staged:
            p3_check_retry(key, specs, configs, adaptive, originals)
        matched = True
    if not matched:
        raise ValueError(f"{root}: requested run is outside the P3 manifest")
    print(P3_SHA)


def export_p3(root, out):
    root = root.resolve()
    adaptive = p3_manifest(root)
    retry_root = root.with_name(P3_RETRY_ROOT)
    retries = p3_manifest(retry_root) if (retry_root / "manifest.txt").is_file() else {}
    rows, gates = [], []
    for key, specs in adaptive.items():
        case, mesh, name = key
        _, _, levels = P3_CASES[case]
        topology = "original" if name.endswith("_orig") else "simplex"
        attempts = [("adaptive", p3_attempt(root, key, specs))]
        if key in retries:
            runs, configs = p3_configs(retry_root, key, retries[key])
            p3_check_retry(key, retries[key], configs, root, adaptive)
            attempts.append(("staged", {role: p3_endpoint(runs[role], configs[role], spec)
                                         for role, spec in retries[key].items()}))
        for attempt, sources in attempts:
            states = {source["status"] for source in sources.values()}
            if states == {"target"}:
                settle = {source.get("settle") for source in sources.values()}
                gate = ("complete" if attempt == "adaptive" or settle == {"complete"}
                        else "incomplete" if "failed" in settle else "unresolved")
            elif "diverged" in states and attempt == "adaptive":
                gate = "retried" if key in retries else "retry-required"
            elif states & {"pending", "missing", "invalid"}:
                gate = "unresolved"
            else:
                gate = "incomplete"
            row = dict(case=case, mesh=mesh, mesh_level=levels.index(mesh) + 1, topology=topology,
                       attempt=attempt, gate=gate)
            for role in ARM_REFERENCES:
                if sources["arm"]["status"] == sources[role]["status"] == "target":
                    row.update({f"{role}_{metric}": value
                                for metric, value in arm_comparison(sources["arm"], sources[role]).items()})
            row.update({f"{role}_{field}": value for role, source in sources.items() for field, value in source.items()})
            row.update({f"{role}_outcome": source.get("outcome", source["status"])
                        for role, source in sources.items()})
            rows.append(row)
        gates.append(rows[-1]["gate"])
    fields = (*ARM_FIELDS, "variant", "attempt", "outcome", "seconds", "ranks", "job", "binary_sha256",
              "tke", "omega", "terminal_stage", "settle")
    columns = ("case", "mesh", "mesh_level", "topology", "attempt", "gate",
               *(f"{role}_{metric}" for role in ARM_REFERENCES for metric in ("iteration_ratio", "cd_relative_error", "cl_delta")),
               *(f"{role}_{field}" for role in P3_ROLES for field in fields))
    out.mkdir(parents=True, exist_ok=True)
    dest = out / "campaign_arm.csv"
    with dest.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, columns, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)
    print(f"{dest}: {len(adaptive)} P3 triplets, {len(retries)} staged, {gates.count('complete')} complete")


def ramp_references(run, cfg, variant, info):
    missing = {role: {"status": "missing"} for role in ARM_REFERENCES}
    try:
        ranks, limit, tokens = arm_manifest_row(run, variant)
        pins = arm_reference_pins(tokens, run.name.split("__", 1)[0])
        if info.get("ranks") != ranks:
            raise ValueError("staged arm ranks differ from the manifest or are unavailable")
        if run.parents[1].name == "cases_es4" and pins["ablation"] != variant:
            raise ValueError("P2 ablation pin must name the ES4-off twin")
        arm_table = ramp_settings(run)
    except (OSError, ValueError, KeyError) as error:
        return {role: dict(endpoint, reason=str(error)) for role, endpoint in missing.items()}

    mesh = run.name.split("__", 1)[1]
    for role, name in pins.items():
        ref = run.with_name(f"{name}__{mesh}")
        source = missing[role]
        source["path"] = str(ref)
        try:
            tag, ref_cfg = arm_config(ref)
            verify_arm_reference(run, cfg, ref, ref_cfg, role, tag, archived=False)
            conv_defaults = {"RCM_NUM_SEEDS": "1", "CONV_STARTITER": "5",
                             "CONV_CAUCHY_ELEMS": "100", "CONV_CAUCHY_EPS": "1e-10"}
            if (tag != info["tag"]
                    or any(float(cfg.get(k, d)) != float(ref_cfg.get(k, d)) for k, d in conv_defaults.items())
                    or [(s["CFL_NUMBER"], s["CFL_ADAPT_PARAM"], s["ITER"]) for s in ramp_settings(ref)]
                    != [(s["CFL_NUMBER"], s["CFL_ADAPT_PARAM"], s["ITER"]) for s in arm_table]):
                raise ValueError("reference campaign settings differ")
            ref_ranks, ref_limit, ref_pins = arm_manifest_row(ref, name)
            # The ablation in an ordinary P2 pair shares its manifest row with the ES4 twin.
            if (ref_ranks, ref_limit) != (ranks, limit) or (ref_pins != ["reference"] and
                    (run.parents[1].name != "cases_es4" or role != "ablation" or name != variant)):
                raise ValueError("reference manifest allocation or role differs")
            endpoint = ramp_endpoint(ref, ref_cfg)
            if endpoint["status"] in {"pending", "missing"}:
                raise ValueError(endpoint.get("reason", "staged reference results unavailable"))
            if (endpoint["variant"] != name or endpoint["ranks"] != ranks
                    or endpoint["binary_sha256"] != info["binary_sha256"] or not same_arm_target(info, endpoint)):
                raise ValueError("reference runner metadata or convergence criteria differ")
            source.update(endpoint)
        except (OSError, ValueError, KeyError, IndexError, csv.Error) as error:
            source["reason"] = str(error)
    return missing


def p1_closed_references(run, cfg, mesh, variant, arm):
    refs = {role: {"status": "missing"} for role in ARM_REFERENCES}
    try:
        ranks, limit, tokens = arm_manifest_row(run, variant)
        pins = arm_reference_pins(tokens, variant)
        if arm.get("ranks") != ranks or not arm.get("binary_sha256"):
            raise ValueError("arm runner ranks or binary checksum unavailable or different")
    except (OSError, ValueError, KeyError) as error:
        return {role: dict(endpoint, reason=str(error)) for role, endpoint in refs.items()}

    convergence = ("ITER", "RCM_NUM_SEEDS", "CONV_STARTITER", "CONV_FIELD", "CONV_RESIDUAL_MINVAL",
                   "CONV_CAUCHY_ELEMS", "CONV_CAUCHY_EPS")
    for role, name in pins.items():
        ref = run.with_name(f"{name}__{mesh}")
        source = refs[role]
        source["path"] = str(ref)
        try:
            if arm_manifest_row(ref, name) != (ranks, limit, ["reference"]):
                raise ValueError("reference manifest allocation or role differs")
            tag, ref_cfg = arm_config(ref)
            if tag != arm["tag"] or any(normalized(cfg, key) != normalized(ref_cfg, key) for key in convergence):
                raise ValueError("reference binary tag or convergence settings differ")
            verify_arm_reference(run, cfg, ref, ref_cfg, role, tag, archived=False)
            if (ref_cfg.get("JST_ES4_VARIANT", "NONE") != "NONE"
                    or (ES4_OPTIONS - {"JST_ENTROPY_FOURTH_DIFFERENCE", "JST_ES4_VARIANT"}) & ref_cfg.keys()):
                raise ValueError("unexpected ES4 closure options in reference")
            endpoint = arm_row(ref, "arm", mesh, name)
            if endpoint["status"] == "missing":
                raise ValueError(endpoint.get("reason", "reference results unavailable"))
            if endpoint["ranks"] != ranks or endpoint["binary_sha256"] != arm["binary_sha256"]:
                raise ValueError("reference runner ranks or binary checksum differs")
            source.update(endpoint)
        except (OSError, ValueError, KeyError, csv.Error) as error:
            source["reason"] = str(error)
    return refs


def arm_references(arm, config, mesh, variant):
    case = arm.parent.name
    mms, orig = mesh.startswith("N"), variant.endswith("_orig")
    plain_campaign, plain_variant = ("o85" if mms else "j85"), ("jst_std_orig" if orig else "jst_std")
    references = (("plain", plain_campaign, plain_variant), ("ablation", "o85" if mms else "c85", variant))
    for label, campaign, scheme in references:
        family = arm.parents[2] / f"cases_{campaign}" / case
        paths = [family / f"{scheme}__{name}" for name in dict.fromkeys((mesh, mesh.replace("x", "-")))]
        found = [path for path in paths if (path / "config.cfg").is_file()]
        if len(found) != 1:
            reason = "ambiguous reference" if found else "reference config missing"
            yield label, {"path": str(paths[0].resolve()), "status": "missing", "reason": reason}
        else:
            yield label, arm_row(found[0], campaign, mesh, scheme, arm, config, label)


def arm_settled(run, arm, case):
    if not case.startswith(("T2_", "T4_")):
        return ""
    settle = run / "settle"
    if not (settle / "DONE").is_file():
        return False
    try:
        _, cfg = arm_config(settle)
        rows = diagnostic_history(settle, cfg)
        if [int(row["Inner_Iter"]) for row in rows] != list(range(100)):
            return False
        if case.startswith("T2_"):
            old = [arm.get("cf_abs_percent")]
            new = [wall_metrics(settle, cfg, case).get("cf_abs_percent")]
        else:
            old = [arm.get("cd"), arm.get("cl")]
            new = [rows[-1].get("CD"), rows[-1].get("CL")]
        pairs = [(finite_number(a), finite_number(b)) for a, b in zip(old, new)]
        return all(a is not None and b is not None and (a == b or abs(b - a) < 1e-4 * abs(a)) for a, b in pairs)
    except (OSError, ValueError, KeyError, AttributeError, csv.Error):
        return False


def arm_ratio(arm, plain, key):
    a, p = finite_number(arm.get(key)), finite_number(plain.get(key))
    return None if a is None or p in (None, 0.0) else a / p


def arm_delta(arm, reference, key):
    a, b = finite_number(arm.get(key)), finite_number(reference.get(key))
    return None if a is None or b is None else a - b


def arm_comparison(arm, reference):
    drag = arm_ratio(arm, reference, "cd")
    return dict(cd_relative_error=None if drag is None else abs(drag - 1),
                cl_delta=arm_delta(arm, reference, "cl"),
                iteration_ratio=arm_ratio(arm, reference, "iter")
                if arm["status"] == reference["status"] == "target" else None)


def same_arm_target(arm, reference):
    return (arm.get("target") is not None and arm["target"] == reference.get("target")
            and set(arm.get("conv_field", "").split()) == set(reference.get("conv_field", "").split()))


def closed_arm_gate(row):
    arm, plain, ablation = (row["sources"][name] for name in ("arm", "plain", "ablation"))
    if row["case"] == "T2_lam_plate":
        if arm["status"] != "target" or ablation["status"] != "target" or not same_arm_target(arm, ablation):
            return "unresolved"
        cf, cf_off = (finite_number(source.get("cf_abs_percent")) for source in (arm, ablation))
        iterations = arm_ratio(arm, ablation, "iter")
        if cf is None or cf_off is None or iterations is None:
            return "unresolved"
        failures = [field for field, worse in (("cf", cf > cf_off), ("iter", iterations > 1.25)) if worse]
        if failures:
            return "fail: " + ", ".join(failures)
        return "pass" if row["cf_ratio"] is not None and row["iteration_ratio"] is not None else "unresolved"

    if any(source["status"] == "diverged" for source in (plain, ablation)):
        return "unresolved"
    if plain["status"] in MMS_ACCURACY_STATUSES and arm["status"] in {"failed", "stalled", "diverged"}:
        return "fail: arm not at target"
    if any(source["status"] not in MMS_ACCURACY_STATUSES for source in (arm, plain, ablation)):
        return "unresolved"
    if row["mesh"] != "N512":
        return "reported"

    failures = []
    unresolved = False
    for field in ("err_rho", "err_rhoe"):
        actual, jst, p1 = (finite_number(source.get(field)) for source in (arm, plain, ablation))
        if any(value is None or value < 0 for value in (actual, jst, p1)):
            unresolved = True
        elif actual > 1.10 * min(jst, p1):
            failures.append(field)
    if failures:
        return "fail: " + ", ".join(failures)
    return "unresolved" if unresolved else "pass"


T4_DRAG_MESHES = ("225x65", "449x129", "897x257")


def drag_triplet(rows, source):
    if not all(mesh in rows for mesh in T4_DRAG_MESHES):
        return {"drag_status": "unresolved"}
    endpoints = [rows[mesh]["sources"].get(source, {"status": "missing"}) for mesh in T4_DRAG_MESHES]
    values = [finite_number(endpoint.get("cd")) for endpoint in endpoints]
    if any(endpoint["status"] != "target" for endpoint in endpoints) or None in values:
        return {"drag_status": "unresolved"}
    coarse, middle, fine = values
    dc, df = coarse - middle, middle - fine
    floor = 1e-5
    if max(abs(dc), abs(df)) <= floor:
        return {"drag_status": "flat"}
    if dc * df <= 0 or abs(df) <= floor or abs(dc) <= abs(df):
        return {"drag_status": "unresolved"}
    ratio = abs(dc / df)
    limit = fine - df / (ratio - 1)
    return dict(drag_status="valid", drag_order=math.log2(ratio), drag_limit=limit, drag_error=abs(fine - limit))


def drag_columns(labels):
    return (tuple(f"{label}_drag_{metric}" for label in labels for metric in ("status", "order", "limit", "error"))
            + tuple(f"{label}_drag_spread" for label in labels))


def apply_closed_drag_gate(rows):
    labels = ("arm", *ARM_REFERENCES) if rows else ()
    for case in {row["case"] for row in rows}:
        groups = {topology: {row["mesh"]: row for row in rows
                            if row["case"] == case and row["topology"] == topology}
                  for topology in ("simplex", "original")}
        reports = {topology: {label: drag_triplet(group, label) for label in labels}
                   for topology, group in groups.items()}
        spread = {}
        fine = [group.get(T4_DRAG_MESHES[-1]) for group in groups.values()]
        if all(fine):
            for label in labels:
                endpoints = [row["sources"].get(label, {"status": "missing"}) for row in fine]
                cds = [finite_number(endpoint.get("cd")) for endpoint in endpoints]
                if None not in cds and all(endpoint["status"] == "target" for endpoint in endpoints):
                    spread[label] = abs(cds[0] - cds[1])

        for topology, group in groups.items():
            if not group:
                continue
            row = max(group.values(), key=lambda row: row["level"])
            report = reports[topology]
            for label, fields in report.items():
                row.update({f"{label}_{key}": value for key, value in fields.items()})
            row.update({f"{label}_drag_spread": value for label, value in spread.items()})
            if row["gate"] != "reported" or case == SST_CASE:
                continue
            arm, off = (report[label] for label in ("arm", "ablation"))
            if (arm["drag_status"] != "valid" or off["drag_status"] != "valid"
                    or not {"arm", "ablation"} <= spread.keys()):
                row["gate"] = "unresolved"
            else:
                failures = [field for field, actual, reference in (
                    ("drag_error", arm["drag_error"], off["drag_error"]),
                    ("drag_spread", spread["arm"], spread["ablation"])) if actual > 1.10 * reference]
                row["gate"] = "fail: " + ", ".join(failures) if failures else "pass"
    return labels


def arm_gate(row, finest):
    if row["es4_variant"] == "CHORD_ROW_CLOSED":
        return closed_arm_gate(row)
    arm, plain = row["sources"]["arm"], row["sources"]["plain"]
    mms = row["mesh"].startswith("N")
    eligible = MMS_ACCURACY_STATUSES if mms else {"target"}
    if plain["status"] in {"missing", "diverged"}:
        return "unresolved"
    if plain["status"] not in eligible:
        return "unresolved" if arm["status"] == "missing" else "robustness"
    if arm["status"] not in eligible:
        return "fail: arm not at target"
    if not finest:
        return "reported"

    tests = {"iter": (row["iteration_ratio"], 1.10)}
    if mms:
        tests.update(rho=(row["rho_ratio"], 1.10), rhoe=(row["rhoe_ratio"], 1.10))
        failures = [field for field, (value, limit) in tests.items() if value is not None and value > limit]
        if failures:
            return "fail: " + ", ".join(failures)
        return "unresolved" if any(finite_number(value) is None for value, _ in tests.values()) else "pass"
    elif row["case"] == "T2_lam_plate":
        tests["cf"] = row["cf_ratio"], 1.10
    elif row["case"].startswith("T4_"):
        tests["cd"] = row["cd_relative_error"], 0.01
    failures = [field for field, (value, limit) in tests.items()
                if value is None or not math.isfinite(value) or value > limit]
    return "fail: " + ", ".join(failures) if failures else "pass"


def arm_record(run):
    variant, mesh = run.name.split("__", 1)
    case = run.parent.name
    topology = ("original" if variant.endswith("_orig") else "simplex")
    _, config = arm_config(run)
    closed = config.get("JST_ES4_VARIANT") == "CHORD_ROW_CLOSED"
    if closed:
        mesh = re.sub(r"^(\d+)-(\d+)$", r"\1x\2", mesh)
    arm = arm_row(run, "arm", mesh, variant)
    staged = is_staged_t4(run)
    if case in T4_MODELS:
        references = (ramp_references(run, config, variant, arm) if staged else
                      {role: {"status": "missing", "reason": "staged T4 reference required"} for role in ARM_REFERENCES})
    elif closed:
        references = p1_closed_references(run, config, mesh, variant, arm)
    else:
        references = dict(arm_references(run, config, mesh, variant))
    plain = references["plain"]
    ratio_fields = {"rho_ratio": "err_rho", "rhoe_ratio": "err_rhoe", "cf_ratio": "cf_abs_percent"}
    metrics = {field: arm_ratio(arm, plain, metric) for field, metric in ratio_fields.items()}
    if "diverged" in (arm["status"], plain["status"]):
        metrics.update(rho_ratio=None, rhoe_ratio=None)
    metrics.update(arm_comparison(arm, plain))
    if case in T4_MODELS:
        metrics.update({f"ablation_{key}": value
                        for key, value in arm_comparison(arm, references["ablation"]).items()})
    elif closed:
        ablation = references["ablation"]
        metrics["ablation_iteration_ratio"] = arm_comparison(arm, ablation)["iteration_ratio"]
        eligible = MMS_ACCURACY_STATUSES if mesh.startswith("N") else {"target"}
        for prefix, ref in (("", plain), ("ablation_", ablation)):
            metrics.update({prefix + field: arm_ratio(arm, ref, metric)
                            if arm["status"] in eligible and ref["status"] in eligible else None
                            for field, metric in ratio_fields.items()})
    if case == SST_CASE:
        metrics.update({f"{label}_{field}_delta": arm_delta(arm, references[label], field)
                        for label in ARM_REFERENCES for field in ("tke", "omega")})
    return dict(case=case, mesh=mesh, topology=topology, variant=variant,
                es4_variant=config.get("JST_ES4_VARIANT", "NONE"), settled=arm_settled(run, arm, case),
                staged=staged, sources={"arm": arm, **references}, **metrics)


def staged_arm_gate(row, finest):
    sources = row["sources"]
    arm = sources["arm"]
    closed = row["es4_variant"] == "CHORD_ROW_CLOSED"
    sst = row["case"] == SST_CASE
    references = [sources[label] for label in ARM_REFERENCES]
    if arm["status"] in {"missing", "pending"} or any(s["status"] == "missing" for s in references):
        return "unresolved"
    if arm["status"] != "target" and any(s["status"] == "target" for s in references):
        return "fail: arm not at target"
    if arm["status"] != "target" or any(s["status"] != "target" for s in references):
        return "unresolved"
    if not sst and not closed and finest and row["iteration_ratio"] > 1.10:
        return "fail: iter"
    return "reported"


def closed_mms_orders(rows):
    mms = {(row["key"], row["level"]): row for row in rows
           if row["es4_variant"] == "CHORD_ROW_CLOSED" and row["mesh"].startswith("N")}
    norms = ("rho", "rhoe")
    labels = ("arm", *ARM_REFERENCES)
    for (key, level), fine in mms.items():
        coarse = mms.get((key, level // 2))
        if coarse is None:
            continue
        fine["order_levels"] = f"{level // 2}-{level}"
        for label in labels:
            c, f = coarse["sources"][label], fine["sources"][label]
            eligible = c["status"] in MMS_ACCURACY_STATUSES and f["status"] in MMS_ACCURACY_STATUSES
            for norm in norms:
                fine[f"{label}_{norm}_order"] = mms_order(c, f, f"err_{norm}") if eligible else ""
        compared = [(fine[f"arm_{norm}_order"], fine[f"{label}_{norm}_order"])
                    for label in ARM_REFERENCES for norm in norms]
        fine["order_gate"] = ("fail: order" if any("" not in pair and pair[1] - pair[0] > 0.15 for pair in compared)
                              else "unresolved" if any("" in pair for pair in compared) else "pass")
    return ("order_levels", "order_gate", *(f"{label}_{norm}_order" for label in labels for norm in norms)) if mms else ()


def export_campaign_arm(root, out):
    root = root.resolve()
    rows = []
    scheduled = root.name.startswith("cases_es4_arm_") and arm_manifest_path(root).is_file()
    for config in sorted(root.glob("*/*/config.cfg")):
        run = config.parent
        staged = is_staged_t4(run)
        if scheduled or staged:
            variant = run.name.split("__", 1)[0]
            try:
                _, _, pins = arm_manifest_row(run, variant, check_tag=staged)
            except (OSError, ValueError):
                # Only rows scheduled in this manifest can contribute to promotion.
                continue
            if pins == ["reference"]:
                continue
        rows.append(arm_record(run))
    if not rows:
        raise ValueError(f"{root}: no campaign arm configs")
    finest = {}
    for row in rows:
        key = row["case"], row["topology"]
        level = int(re.search(r"\d+", row["mesh"])[0])
        eligible = MMS_ACCURACY_STATUSES if row["mesh"].startswith("N") else {"target"}
        if (row["case"] != SST_CASE and row["es4_variant"] != "CHORD_ROW_CLOSED"
                and row["sources"]["plain"]["status"] in eligible):
            finest[key] = max(finest.get(key, 0), level)
        row["key"], row["level"] = key, level
    for row in rows:
        finest_row = row["level"] == finest.get(row["key"])
        row["gate"] = (staged_arm_gate(row, finest_row) if row["staged"] else
                       "unresolved" if row["case"] in T4_MODELS else arm_gate(row, finest_row))
    staged_rows = [row for row in rows if row["staged"]]
    drag_labels = apply_closed_drag_gate(staged_rows)
    columns = ("case", "mesh", "topology", "variant", "es4_variant", "settled", "gate", "iteration_ratio", "rho_ratio",
               "rhoe_ratio", "cf_ratio", "cd_relative_error", "cl_delta")
    labels = ("arm", *ARM_REFERENCES)
    fields = ARM_FIELDS
    if any(row["case"] == "T2_lam_plate" and row["es4_variant"] == "CHORD_ROW_CLOSED" for row in rows):
        fields += ("wall_slip_rms",)
    if any("ablation_rho_ratio" in row for row in rows):
        columns += ("ablation_rho_ratio", "ablation_rhoe_ratio", "ablation_cf_ratio")
    if any(row["case"] in T4_MODELS for row in rows):
        columns += ("ablation_cd_relative_error", "ablation_cl_delta")
        fields += ("seconds", "terminal_stage", "outcome")
    if any("ablation_iteration_ratio" in row for row in rows):
        columns += ("ablation_iteration_ratio",)
    if any(row["case"] == SST_CASE for row in rows):
        columns += tuple(f"{label}_{field}_delta" for label in ARM_REFERENCES for field in ("tke", "omega"))
        fields += ("tke", "omega")
    columns += drag_columns(drag_labels) + closed_mms_orders(rows)
    out.mkdir(parents=True, exist_ok=True)
    dest = out / "campaign_arm.csv"
    with dest.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, (*columns, *(f"{label}_{field}" for label in labels for field in fields)),
                                extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            endpoints = {
                f"{label}_{field}": reported_iteration(source) if field == "iter" and row["mesh"].startswith("N") else value
                for label, source in row["sources"].items() for field, value in source.items()
            }
            writer.writerow({**row, **endpoints})
    gates = [row[field] for row in rows for field in ("gate", "order_gate") if field in row]
    # A partial tree can show a failure, but needs every planned arm to support promotion.
    phase = "P2" if all(row["case"] in T4_MODELS for row in rows) else "P1"
    t4_cases = {row["case"] for row in rows if row["case"] in T4_MODELS}
    cases = {(row["key"], row["level"]) for row in rows}
    if all(row["es4_variant"] == "CHORD_ROW_CLOSED" for row in rows):
        closed_cases = {(row["key"], row["mesh"]) for row in rows}
        families = ("tri_blskew_counter", "tri_blcurved_aligned", "mix_blskew_counter", "mix_blcurved_aligned")
        mms = {((family, "simplex"), f"N{level}") for family in families for level in (128, 256, 512)}
        plate = {(("T2_lam_plate", topology), "65x65") for topology in ("simplex", "original")}
        drag = {((case, topology), mesh) for case in t4_cases for topology in ("simplex", "original")
                for mesh in T4_DRAG_MESHES}
        p1, p2 = closed_cases - drag, closed_cases & drag
        complete_p1 = p1 in (set(), mms, plate, mms | plate)
        complete = len(closed_cases) == len(rows) and complete_p1 and (not p2 or p2 == drag)
    else:
        expected_count = 6 * len(t4_cases) if phase == "P2" else 14
        complete = len(cases) == len(rows) == expected_count
    verdict = ("fail" if any(gate.startswith("fail") for gate in gates) else
               "unresolved" if not complete or "unresolved" in gates or "pass" not in gates else "pass")
    print(f"{dest}: {len(rows)} {phase} rows, promotion {verdict}")


def main():
    if sys.argv[1:2] == ["--ramp"]:
        ramp_cli(sys.argv[2:])
        return
    if sys.argv[1:2] == ["--p3-check"]:
        try:
            root, *selection = sys.argv[2:]
            path = Path(root).resolve()
            if path.name not in {P3_ROOT, P3_RETRY_ROOT} or len(selection) not in (0, 3):
                raise ValueError("--p3-check requires the P3 case root and optionally CASE MESH VARIANT")
            p3_check_execution(path, *selection)
        except (OSError, ValueError, KeyError) as error:
            sys.exit(f"extract_es4.py: {error}")
        return
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--arm", action="store_true", help="join a campaign arm to its references")
    args = parser.parse_args()
    if not args.cases.is_dir():
        sys.exit(f"Missing case tree {args.cases}")
    diagnostic = re.fullmatch(r"cases_es4_diagpairs(_[a-z0-9]+)?", args.cases.name)
    if args.arm:
        try:
            if args.cases.name == P3_ROOT:
                export_p3(args.cases, args.output)
            elif args.cases.name == P3_RETRY_ROOT:
                raise ValueError(f"extract the adaptive {P3_ROOT} root to include both attempts")
            else:
                export_campaign_arm(args.cases, args.output)
        except (OSError, ValueError, KeyError, csv.Error) as error:
            parser.exit(1, f"extract_es4.py: {error}\n")
    elif diagnostic:
        try:
            export_diagnostic_pairs(args.cases, args.output, diagnostic[1] or "")
        except ModuleNotFoundError as error:
            parser.exit(1, f"diagnostic metrics require es4diag.py and numpy on PYTHONPATH: {error}\n")
    else:
        export(args.cases, args.output)


def ramp_cli(args):
    action, path, *parameters = args
    run = Path(path).resolve()
    try:
        if action == "check":
            if run.parents[1].name.startswith("cases_es4_arm_"):
                name = run.name.split("__", 1)[0]
                _, _, pins = arm_manifest_row(run, name)
                if run.parents[1].name == P3_RETRY_ROOT:
                    if pins[:2] != [P3_SHA, "staged"]:
                        raise ValueError(f"{run}: expected the pinned P3 staged run specification")
                    pins = pins[2:]
                if pins != ["reference"]:
                    arm_reference_pins(pins, name)
            ramp_preflight(run)
            return
        if action == "run":
            binary, limit, variant, tag, ranks, job, sha = parameters
            metadata = dict(variant=variant, tag=tag, ranks=ranks, job=job, binary_sha256=sha)
        else:
            binary, ranks = parameters
        command = ["mpirun", "-n", ranks, "--bind-to", "none", str(Path(binary).resolve()), "config.cfg"]
        if action == "run":
            success = run_ramp(run, command, int(limit), metadata)
        elif action == "settle":
            success = settle_ramp(run, command)
        else:
            raise ValueError(f"unknown staged runner action {action}")
        sys.exit(0 if success else 1)
    except (OSError, ValueError, KeyError, IndexError, csv.Error) as error:
        sys.exit(f"extract_es4.py: {error}")


if __name__ == "__main__":
    main()
