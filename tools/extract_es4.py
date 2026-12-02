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


ARM_FIELDS = ("path", "reason", "tag", "rc", "done", "status", "conv_field", "target", "conv_start", "iter_cap",
              "iter", "rho", "cd", "cl", "err_rho", "err_rhoe", "cf_abs_percent", "final_avg_cfl", "final_max_cfl")
PHYSICS = {"SOLVER", "KIND_TURB_MODEL", "MACH_NUMBER", "AOA", "SIDESLIP_ANGLE", "REYNOLDS_NUMBER",
           "REYNOLDS_LENGTH", "KIND_VERIFICATION_SOLUTION", "FLUID_MODEL", "GAMMA_VALUE", "GAS_CONSTANT",
           "SPECIFIC_HEAT_CP", "SA_OPTIONS"}
PHYSICS_PREFIXES = ("FREESTREAM_", "GAS_", "VISCOSITY_", "CONDUCTIVITY_", "MARKER_", "REF_")
ES4_OPTIONS = {"JST_ENTROPY_FOURTH_DIFFERENCE", "JST_ES4_VARIANT", "JST_ES4_CLOSURE_JACOBIAN"}
RESTART_SWITCHES = ("RESTART_SOL", "RESTART_FLOW")
RESIDUAL_COLUMNS = {
    "RMS_DENSITY": "rms[Rho]", "RMS_ENERGY": "rms[RhoE]",
    "RMS_MOMENTUM-X": "rms[RhoU]", "RMS_MOMENTUM-Y": "rms[RhoV]", "RMS_MOMENTUM-Z": "rms[RhoW]",
    "RMS_NU_TILDE": "rms[nu]",
}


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


def verify_arm_reference(arm, config, run, cfg, label, tag):
    if arm_mesh(arm, config) != arm_mesh(run, cfg):
        raise ValueError("mesh identity differs")
    keys = config.keys() | cfg.keys()
    physics = {key for key in keys if key in PHYSICS or key.startswith(PHYSICS_PREFIXES)}
    different = {key for key in physics if normalized(config, key) != normalized(cfg, key)}
    if different:
        raise ValueError(f"physics differs in {', '.join(sorted(different))}")
    if label == "e0" and (cfg.get("JST_ENTROPY_FOURTH_DIFFERENCE") != "YES"
                          or cfg.get("JST_ES4_VARIANT", "NONE") != "NONE"):
        raise ValueError("expected the original E0 operator")
    if label == "chord" and (cfg.get("JST_ENTROPY_FOURTH_DIFFERENCE") != "YES"
                             or cfg.get("JST_ES4_VARIANT") != "CHORD_ROW"):
        raise ValueError("expected the CHORD_ROW operator")
    if label == "ablation":
        # The archived o85/c85 ES4-off configs were pinned to the first binary in the identity chain.
        if tag != "85-c9" or cfg.get("JST_ENTROPY_FOURTH_DIFFERENCE", "NO") != "NO":
            raise ValueError("expected the pinned ES4-off ablation configuration")
        ignored = ES4_OPTIONS | {"MESH_FILENAME", "SOLUTION_FILENAME"}
        different = {key for key in keys - ignored if not key.startswith("HISTORY_")
                     and normalized(config, key) != normalized(cfg, key)}
        if different or arm_restart(arm, config) != arm_restart(run, cfg):
            raise ValueError(f"ablation inputs differ outside ES4 and history settings: {', '.join(sorted(different))}")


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


def classify_arm(info, last, log):
    if (info["rc"] != "0" or not info["done"]
            or re.search(r"\b(?:NaN|diverged)\b|Interrupt signal received", log, re.IGNORECASE)):
        return "failed"
    fields = [RESIDUAL_COLUMNS.get(field, field) for field in info["conv_field"].split()]
    if not last or not last.get("rms[Rho]") or not fields:
        return "missing"
    if finite_number(info["rho"]) is None:
        return "failed"
    iteration = info["iter"]
    if iteration >= info["iter_cap"]:
        return "stalled"
    if any(not last.get(field) for field in fields):
        return "missing"
    values = [finite_number(last[field]) for field in fields]
    if any(value is None for value in values):
        return "failed"
    if iteration - 1 >= max(1, info["conv_start"]) and all(value <= info["target"] for value in values):
        return "target"
    return "failed"


def arm_endpoint(run, cfg, info):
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
        info["status"] = classify_arm(info, last, log)
        if info["status"] == "missing":
            info["reason"] = "missing convergence history evidence"
    except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
        info.update(status="missing" if info["rc"] == "0" and info["done"] else "failed", reason=str(error))
        return
    if "Global Error Analysis" in log:
        error_block = log.rsplit("Global Error Analysis", 1)[1]
        errors = dict(re.findall(r"RMS Error\s*\[(\w+)\]:\s*(\S+)", error_block))
        info.update(err_rho=errors.get("Rho", ""), err_rhoe=errors.get("RhoE", ""))
    if run.parent.name == "T2_lam_plate":
        try:
            info.update(wall_metrics(run, cfg))
        except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
            info["reason"] = f"plate metric unavailable: {error}"


def arm_row(run, campaign, mesh, variant, arm=None, config=None, label=None):
    info = {"path": str(run.resolve()), "status": "missing"}
    try:
        tag, cfg = arm_config(run)
        if arm is not None:
            verify_arm_reference(arm, config, run, cfg, label, tag)
        metadata = arm_metadata(run, campaign, mesh, variant)
        if metadata.get("tag") != tag or not metadata.get("rc"):
            raise ValueError("runner tag or return code does not match the config record")
        # The closure runs on any rank count since bin 97; only the opt-in closure Jacobian (J1C) is one-rank.
        if (cfg.get("JST_ES4_VARIANT") == "CHORD_ROW_CLOSED" and cfg.get("JST_ES4_CLOSURE_JACOBIAN") == "YES"
                and metadata.get("ranks") != "1"):
            raise ValueError("JST_ES4_CLOSURE_JACOBIAN requires a one-rank runner record")
        info.update(tag=tag, rc=metadata["rc"], done=(run / "DONE").is_file())
        arm_endpoint(run, cfg, info)
    except (OSError, ValueError, KeyError, AttributeError, csv.Error) as error:
        info["reason"] = str(error)
    return info


def arm_references(arm, config, mesh, variant):
    case = arm.parent.name
    mms, orig = mesh.startswith("N"), variant.endswith("_orig")
    plain_campaign, plain_variant = ("o85" if mms else "j85"), ("jst_std_orig" if orig else "jst_std")
    references = [("plain", plain_campaign, plain_variant), ("ablation", "o85" if mms else "c85", variant),
                  ("e0", "es4", variant + "_es4")]
    if config.get("JST_ES4_VARIANT") == "CHORD_ROW_CLOSED" and case.startswith(("T2_", "T4_")):
        references.append(("chord", "es4_arm_chordp1" if case.startswith("T2_") else "es4_arm_chordp2", variant))
    for label, campaign, scheme in references:
        family = arm.parents[2] / f"cases_{campaign}" / case
        paths = [family / f"{scheme}__{name}" for name in dict.fromkeys((mesh, mesh.replace("x", "-")))]
        found = [path for path in paths if (path / "config.cfg").is_file()]
        if label == "chord" and not found:
            for archive in sorted(arm.parents[2].glob("cases_es4_arm_*")):
                for path in paths:
                    candidate = archive / case / path.name
                    cfg = candidate / "config.cfg"
                    if cfg.is_file() and options(cfg).get("JST_ES4_VARIANT") == "CHORD_ROW":
                        found.append(candidate)
        if len(found) != 1:
            reason = "ambiguous reference" if found else "reference config missing"
            yield label, {"path": str(paths[0].resolve()), "status": "missing", "reason": reason}
        else:
            yield label, arm_row(found[0], "arm" if label == "chord" else campaign, mesh, scheme, arm, config, label)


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


def same_arm_target(arm, reference):
    return (arm.get("target") is not None and arm["target"] == reference.get("target")
            and set(arm.get("conv_field", "").split()) == set(reference.get("conv_field", "").split()))


def closed_arm_gate(row):
    arm, plain, ablation = (row["sources"][name] for name in ("arm", "plain", "ablation"))
    if row["case"] == "T2_lam_plate":
        chord = row["sources"]["chord"]
        if arm["status"] != "target" or chord["status"] != "target" or not same_arm_target(arm, chord):
            return "unresolved"
        cf, cf_chord = (finite_number(source.get("cf_abs_percent")) for source in (arm, chord))
        iterations = arm_ratio(arm, chord, "iter")
        if cf is None or cf_chord is None or iterations is None:
            return "unresolved"
        failures = [field for field, worse in (("cf", cf > cf_chord), ("iter", iterations > 1.25)) if worse]
        return "fail: " + ", ".join(failures) if failures else "pass"
    if row["case"].startswith("T4_"):
        chord = row["sources"]["chord"]
        if "missing" in (arm["status"], chord["status"]):
            return "unresolved"
        if chord["status"] == "target" and arm["status"] != "target":
            return "fail: arm not at target"
        return "reported"

    if plain["status"] == "target" and arm["status"] in {"failed", "stalled"}:
        return "fail: arm not at target"
    if row["mesh"] != "N512":
        return "reported"
    if any(source["status"] != "target" for source in (arm, plain, ablation)):
        return "unresolved"

    failures = []
    for field in ("err_rho", "err_rhoe"):
        actual, jst, p1 = (finite_number(source.get(field)) for source in (arm, plain, ablation))
        if any(value is None or value < 0 for value in (actual, jst, p1)):
            return "unresolved"
        if actual > 1.10 * min(jst, p1):
            failures.append(field)
    return "fail: " + ", ".join(failures) if failures else "pass"


T4_DRAG_MESHES = ("225x65", "449x129", "897x257")


def drag_triplet(rows, source):
    if not all(mesh in rows for mesh in T4_DRAG_MESHES):
        return {"drag_status": "unresolved"}
    endpoints = [rows[mesh]["sources"][source] for mesh in T4_DRAG_MESHES]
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


def apply_closed_drag_gate(rows):
    labels = ("arm", "ablation", "chord")
    for case in {row["case"] for row in rows if row["case"].startswith("T4_")}:
        groups = {topology: {row["mesh"]: row for row in rows
                            if row["case"] == case and row["topology"] == topology}
                  for topology in ("simplex", "original")}
        reports = {topology: {label: drag_triplet(group, label) for label in labels}
                   for topology, group in groups.items()}
        spread = {}
        fine = [group.get(T4_DRAG_MESHES[-1]) for group in groups.values()]
        if all(fine):
            for label in labels:
                endpoints = [row["sources"][label] for row in fine]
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
            if row["gate"] != "reported":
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


def arm_gate(row, finest):
    if row["es4_variant"] == "CHORD_ROW_CLOSED":
        return closed_arm_gate(row)
    arm, plain = row["sources"]["arm"], row["sources"]["plain"]
    if plain["status"] == "missing":
        return "unresolved"
    if plain["status"] != "target":
        return "unresolved" if arm["status"] == "missing" else "robustness"
    if arm["status"] != "target":
        return "fail: arm not at target"
    if not finest:
        return "reported"

    tests = {"iter": (row["iteration_ratio"], 1.10)}
    if row["mesh"].startswith("N"):
        tests.update(rho=(row["rho_ratio"], 1.10), rhoe=(row["rhoe_ratio"], 1.10))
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
    if config.get("JST_ES4_VARIANT") == "CHORD_ROW_CLOSED":
        mesh = re.sub(r"^(\d+)-(\d+)$", r"\1x\2", mesh)
    arm = arm_row(run, "arm", mesh, variant)
    references = dict(arm_references(run, config, mesh, variant))
    plain = references["plain"]
    ratio_fields = {"rho_ratio": "err_rho", "rhoe_ratio": "err_rhoe", "cf_ratio": "cf_abs_percent"}
    metrics = {field: arm_ratio(arm, plain, metric) for field, metric in ratio_fields.items()}
    drag = arm_ratio(arm, plain, "cd")
    lift_a, lift_p = (finite_number(source.get("cl")) for source in (arm, plain))
    metrics.update(
        cd_relative_error=None if drag is None else abs(drag - 1),
        cl_delta=None if lift_a is None or lift_p is None else lift_a - lift_p,
        iteration_ratio=arm_ratio(arm, plain, "iter") if arm["status"] == plain["status"] == "target" else None,
    )
    return dict(case=case, mesh=mesh, topology=topology, variant=variant,
                es4_variant=config.get("JST_ES4_VARIANT", "NONE"), settled=arm_settled(run, arm, case),
                sources={"arm": arm, **references}, **metrics)


def export_campaign_arm(root, out):
    rows = [arm_record(config.parent) for config in sorted(root.glob("*/*/config.cfg"))]
    if not rows:
        raise ValueError(f"{root}: no campaign arm configs")
    finest = {}
    for row in rows:
        key = row["case"], row["topology"]
        level = int(re.search(r"\d+", row["mesh"])[0])
        if row["es4_variant"] != "CHORD_ROW_CLOSED" and row["sources"]["plain"]["status"] == "target":
            finest[key] = max(finest.get(key, 0), level)
        row["key"], row["level"] = key, level
    for row in rows:
        row["gate"] = arm_gate(row, row["level"] == finest.get(row["key"]))
    closed_viscous = [row for row in rows if row["es4_variant"] == "CHORD_ROW_CLOSED" and "chord" in row["sources"]]
    apply_closed_drag_gate(closed_viscous)
    columns = ("case", "mesh", "topology", "variant", "es4_variant", "settled", "gate", "iteration_ratio", "rho_ratio",
               "rhoe_ratio", "cf_ratio", "cd_relative_error", "cl_delta")
    labels = ("arm", "plain", "ablation", "e0")
    fields = ARM_FIELDS
    if closed_viscous:
        labels += ("chord",)
        fields += ("wall_slip_rms",)
        columns += tuple(f"{label}_drag_{metric}" for label in ("arm", "ablation", "chord")
                         for metric in ("status", "order", "limit", "error"))
        columns += ("arm_drag_spread", "ablation_drag_spread", "chord_drag_spread")
    out.mkdir(parents=True, exist_ok=True)
    dest = out / "campaign_arm.csv"
    with dest.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, (*columns, *(f"{label}_{field}" for label in labels for field in fields)),
                                extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            endpoints = {f"{label}_{field}": value for label, source in row["sources"].items()
                         for field, value in source.items()}
            writer.writerow({**row, **endpoints})
    gates = [row["gate"] for row in rows]
    # A partial tree can show a failure, but needs every planned arm to support promotion.
    phase = "P2" if all(row["case"] == "T4_naca_a10" for row in rows) else "P1"
    cases = {(row["key"], row["level"]) for row in rows}
    if all(row["es4_variant"] == "CHORD_ROW_CLOSED" for row in rows):
        closed_cases = {(row["key"], row["mesh"]) for row in rows}
        mms = {((family, "simplex"), f"N{level}") for family in ("tri_blcurved_aligned", "mix_blcurved_aligned")
               for level in (128, 256, 512)}
        plate = {(("T2_lam_plate", topology), "65x65") for topology in ("simplex", "original")}
        drag = {(("T4_naca_a10", topology), mesh) for topology in ("simplex", "original")
                for mesh in T4_DRAG_MESHES}
        p1, p2 = closed_cases - drag, closed_cases & drag
        complete_p1 = p1 in (set(), mms, plate, mms | plate) or (len(p1) == 14 and (mms | plate) <= p1)
        complete = len(closed_cases) == len(rows) and complete_p1 and (not p2 or p2 == drag)
    else:
        expected_count = 6 if phase == "P2" else 14
        complete = len(cases) == len(rows) == expected_count
    verdict = ("fail" if any(gate.startswith("fail") for gate in gates) else
               "unresolved" if not complete or "unresolved" in gates or "pass" not in gates else "pass")
    print(f"{dest}: {len(rows)} {phase} rows, promotion {verdict}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--arm", action="store_true", help="join a campaign arm to its archived references")
    args = parser.parse_args()
    if not args.cases.is_dir():
        sys.exit(f"Missing case tree {args.cases}")
    diagnostic = re.fullmatch(r"cases_es4_diagpairs(_[a-z0-9]+)?", args.cases.name)
    if args.arm:
        try:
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


if __name__ == "__main__":
    main()
