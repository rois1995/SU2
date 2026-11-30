#!/usr/bin/env python3
"""Summarize ES4 pairs and MMS orders. Full history stays in each run directory."""

import argparse
import csv
from functools import lru_cache
import math
from pathlib import Path
import re
import sys

try:
    from statistics import fmean
except ImportError:  # Python 3.7
    def fmean(samples):
        return math.fsum(samples) / len(samples)


def options(path):
    return dict((key.strip(), value.strip()) for line in path.read_text().splitlines()
                if not line.lstrip().startswith("%")
                for key, sep, value in [line.partition("%")[0].partition("=")] if sep)


def table(path):
    with path.open(newline="") as stream:
        return [{key.strip().strip('"'): value.strip() for key, value in row.items()}
                for row in csv.DictReader(stream, skipinitialspace=True)]


def wall_metrics(run, cfg):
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
    if run.parent.name == "T2_lam_plate" and rows:
        # The campaign plate leading edge is x=0. Sample the same Re_x interval as the paper.
        reynolds_grad = float(cfg["REYNOLDS_NUMBER"]) / float(cfg.get("REYNOLDS_LENGTH", 1.0))
        samples = [(float(row["x"]) * reynolds_grad, float(row[cf_key])) for row in rows if "x" in row]
        error = [abs(cf / (0.664 / math.sqrt(re_x)) - 1) for re_x, cf in samples if 1e5 < re_x < 8e5]
        if error:
            wall["cf_abs_percent"] = 100 * sum(error) / len(error)
    return wall


def final(run, diagnostic=False):
    cfg = options(run / "config.cfg")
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
    error_blocks = log.split("Global Error Analysis")[1:]
    if error_blocks:
        fields = ("Rho", "RhoE")
        errors = [dict(re.findall(r"RMS Error\s*\[(\w+)\]:\s*([0-9.eE+-]+)", block)) for block in error_blocks]
        h = re.search(r"hEff\s*:\s*([0-9.eE+-]+)", error_blocks[-1])
        if h and all(key in errors[-1] for key in fields):
            info.update(h=float(h[1]), err_rho=float(errors[-1]["Rho"]), err_rhoe=float(errors[-1]["RhoE"]))
        # MMS error settling requires more than a single error evaluation.
        if len(errors) >= 2 and all(key in error for error in errors[-2:] for key in fields):
            info["errors_settled"] = all(math.isclose(float(errors[-2][key]), float(errors[-1][key]), rel_tol=0.001)
                                         for key in fields)
    cap = int(cfg.get("ITER", "999999"))
    if not diagnostic and run.parent.name.startswith(("T2_", "T4_")):
        info.update(wall_metrics(run, cfg))
    if rc == 124:
        state = "timeout"
    elif re.search(r"diverged|divergence detected|\bNaN\b", log, re.IGNORECASE):
        state = "diverged"
    elif rc or not rows or not math.isfinite(info["rho"]):
        state = "failed"
    elif info["rho"] <= info["target"]:
        state = "target"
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
    return (a["status"] == b["status"] == "target" and a["target"] == b["target"]
            and a.get(field, False) and b.get(field, False))


def relative(a, b, key):
    if a.get(key) in (None, "", 0) or b.get(key) in (None, ""):
        return ""
    x, y = float(a[key]), float(b[key])
    return (y - x) / abs(x) if x else ""


def same_job(a, b):
    return all(a.get(key) and a.get(key) == b.get(key) for key in ("job", "ranks", "binary_sha256"))


def export(root, out):
    out.mkdir(parents=True, exist_ok=True)
    mms = {}
    fields = ("status", "iter", "rho", "cd", "cl", "seconds", "h", "err_rho", "err_rhoe",
              "cf_abs_percent", "wall_slip_rms", "wall_slip_max")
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
            a, b = final(run.with_name(f"{variant}__{mesh}")), final(run)
            is_mms = mesh.startswith("N")
            matched = paired(a, b, is_mms)
            delta_cd = relative(a, b, "cd") if matched else ""
            delta_cl = float(b["cl"]) - float(a["cl"]) if matched and a.get("cl") and b.get("cl") else ""
            ratio_iter = b["iter"] / a["iter"] if matched else ""
            timed = case == "T2_lam_plate" or (case == "T4_naca_a10" and mesh == "449x129") or mesh == "N256"
            ratio_time = ""
            if timed and matched and same_job(a, b) and float(a["seconds"]) > 0:
                ratio_time = (float(b["seconds"]) / b["iter"]) / (float(a["seconds"]) / a["iter"])
            if not timed or not same_job(a, b):
                a.pop("seconds", None)
                b.pop("seconds", None)
            gate = "pending"
            if b["status"] in ("stall", "diverged") and a["status"] != b["status"]:
                gate = "new " + b["status"]
            elif matched:
                gate = "pass"
                if ratio_iter > 1.25:
                    gate = "iteration limit exceeded"
                elif case.startswith("T4_") and delta_cd != "" and abs(delta_cd) > 0.01:
                    gate = "drag tolerance exceeded"
                elif case == "T2_lam_plate":
                    if "cf_abs_percent" not in a or "cf_abs_percent" not in b:
                        gate = "Cf pending"
                    elif b["cf_abs_percent"] > a["cf_abs_percent"] + 1.0:
                        gate = "Cf tolerance exceeded"
                elif is_mms and mesh == "N512" and any((relative(a, b, key) or 0.0) > 0.10
                                                       for key in ("err_rho", "err_rhoe")):
                    gate = "MMS error tolerance exceeded"
            row = [case, mesh, variant, matched, "" if delta_cd == "" else 100 * delta_cd,
                   delta_cl, ratio_iter, ratio_time, gate]
            writer.writerow(row + [res.get(field, "") for res in (a, b) for field in fields])
            if is_mms:
                mms[case, int(mesh[1:])] = (matched, a, b)
    with (out / "mms_orders.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("family", "levels", "matched", "base_rho", "es4_rho", "base_rhoe", "es4_rhoe", "gate"))
        for case in sorted({case for case, _ in mms}):
            for coarse, fine in ((128, 256), (256, 512)):
                ca, fa = mms.get((case, coarse)), mms.get((case, fine))
                if ca is None or fa is None:
                    continue
                order = [math.log(c[key] / f[key]) / math.log(c["h"] / f["h"]) if c.get(key) and f.get(key) else ""
                         for key in ("err_rho", "err_rhoe") for c, f in zip(ca[1:], fa[1:])]
                matched = ca[0] and fa[0]
                gate = "pending"
                if matched and all(value != "" for value in order):
                    gate = "order tolerance exceeded" if max(order[0] - order[1], order[2] - order[3]) > 0.15 else "pass"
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if not args.cases.is_dir():
        sys.exit(f"Missing case tree {args.cases}")
    diagnostic = re.fullmatch(r"cases_es4_diagpairs(_[a-z0-9]+)?", args.cases.name)
    if diagnostic:
        try:
            export_diagnostic_pairs(args.cases, args.output, diagnostic[1] or "")
        except ModuleNotFoundError as error:
            parser.exit(1, f"diagnostic metrics require es4diag.py and numpy on PYTHONPATH: {error}\n")
    else:
        export(args.cases, args.output)


if __name__ == "__main__":
    main()
