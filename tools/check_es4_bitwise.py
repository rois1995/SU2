#!/usr/bin/env python3
"""Verify both ES4 bitwise arms at one rank count against pinned binaries.

For diagnostic runs, --activity is the offline es4diag.py replay evidence.
Keys are candidate arm paths relative to root (case/b3_variant__mesh).
Each value has restart_sha256, true_edge_max, split_pair_max and r4_max.
"""

import argparse
import csv
import filecmp
import hashlib
import json
import math
import re
from pathlib import Path


TAG = re.compile(r"binary tag p1v/(\S+)")
ES4 = "JST_ENTROPY_FOURTH_DIFFERENCE"
CASES = {
    "T2_lam_plate/b0_jst_p1l__65x65",
    "T2_lam_plate/b0_jst_p1l_orig__65x65",
    "T4_naca_a10/b0_jst_p1l__225x65",
    "T4_naca_a10/b0_jst_p1l_orig__225x65",
    "T4_naca_a10_sst/b0_jst_p1l__225x65",
    "mix_blskew_counter/b0_jst_p1l__N128",
}


def config(directory):
    path = directory / "config.cfg"
    lines = path.read_text().splitlines()
    match = TAG.search(lines[0]) if lines else None
    if not match:
        raise ValueError(f"{path}: missing binary tag")
    values, pending = {}, ""
    for line in lines:
        text = line.partition("%")[0].strip()
        if not text:
            continue
        text, continuation, _ = text.partition("\\")
        pending = f"{pending} {text}".strip()
        if continuation:
            continue
        key, separator, value = pending.partition("=")
        key = key.strip()
        if not separator or not key or key in values:
            raise ValueError(f"{path}: invalid or duplicate option {key!r}")
        values[key] = re.sub(r"\s+", " ", value.strip())
        pending = ""
    if pending:
        raise ValueError(f"{path}: unfinished option")
    return match[1], values


def fields(value):
    return value.strip("() ").replace(",", " ").split()


def output_indices(options):
    iterations = int(options["ITER"])
    if iterations != 50 or options.get("TIME_DOMAIN", "NO") != "NO":
        raise ValueError("expected a 50-iteration steady configuration")
    history_freq = int(options.get("HISTORY_WRT_FREQ_INNER", "1"))
    formats = fields(options["OUTPUT_FILES"])
    frequencies = list(map(int, fields(options["OUTPUT_WRT_FREQ"])))
    if (options.get("WRT_RESTART_OVERWRITE") != "NO" or options.get("WRT_RESTART_COMPACT") != "YES"
            or formats.count("RESTART") != 1 or len(frequencies) not in (1, len(formats))):
        raise ValueError("expected numbered compact binary restarts and matching output frequencies")
    freq = frequencies[formats.index("RESTART") if len(frequencies) > 1 else 0]
    if freq <= 0 or history_freq < 0:
        raise ValueError("invalid output frequency")
    last = iterations - 1
    restart = set(range(freq, iterations, freq)) | {last}
    history = (list(range(0, iterations, history_freq)) if history_freq else [])
    if not history or history[-1] != last:
        history.append(last)
    return restart, history


def history(path, expected):
    with path.open(newline="") as file:
        records = csv.reader(file, skipinitialspace=True)
        headers = [value.strip().strip('"') for value in next(records, [])]
        if "rms[Rho]" not in headers or "Inner_Iter" not in headers:
            raise ValueError(f"{path}: missing density residual or iteration")
        index = headers.index("Inner_Iter")
        columns = [i for i, key in enumerate(headers)
                   if key == "Inner_Iter" or key.startswith(("rms[", "max[", "rel[", "bgs[", "res[")) or
                   key in {"CL", "CD", "CMx", "CMy", "CMz", "CFx", "CFy", "CFz"}]
        rows, indices = [], []
        for row in records:
            if len(row) != len(headers):
                raise ValueError(f"{path}: malformed history row")
            indices.append(int(row[index]))
            rows.append(tuple(row[i].strip() for i in columns))
    if indices != expected:
        raise ValueError(f"{path}: history indices {indices} differ from expected {expected}")
    return tuple(headers[i] for i in columns), rows


def numbered(directory, options, expected):
    base = Path(options.get("RESTART_FILENAME", "restart")).name
    pattern = re.compile(rf"{re.escape(base)}_(\d{{6}})\.dat")
    found = {}
    for path in directory.iterdir():
        match = pattern.fullmatch(path.name)
        if match:
            found[int(match[1])] = path
    if found.keys() != expected:
        raise ValueError(f"{directory}: restart indices differ from config "
                         f"(missing {sorted(expected - found.keys())}, extra {sorted(found.keys() - expected)})")
    return found


def digest(path):
    with path.open("rb") as file:
        sha = hashlib.sha256()
        for chunk in iter(lambda: file.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def check_status(directory, tag, pin, ranks):
    with (directory / "es4_status.csv").open(newline="") as file:
        rows = list(csv.DictReader(file))
    if len(rows) != 1:
        raise ValueError(f"{directory}: expected one runner status row")
    row = rows[0]
    if (row["tag"] != tag or row["rc"] != "0" or row["binary_sha256"] != pin
            or row["variant"] != directory.name.split("__", 1)[0] or int(row["ranks"]) != ranks):
        raise ValueError(f"{directory}: runner status differs from expected tag, SHA256, rank count or success")


def check_activity(case, first_restart, witness, mixed):
    if witness is None or witness.get("restart_sha256") != digest(first_restart):
        raise ValueError(f"{case}: missing replay evidence for {first_restart.name}")
    measures = ["true_edge_max", "r4_max"]
    if mixed:
        measures.append("split_pair_max")
    for key in measures:
        value = witness.get(key)
        if not isinstance(value, (int, float)) or isinstance(value, bool) or not math.isfinite(value) or value <= 0:
            raise ValueError(f"{case}: fixed-state replay has no positive finite {key}")


def compare(a, b, tags=None, pins=None, ranks=None, active=False, variant="NONE"):
    tag_a, opts_a = config(a)
    tag_b, opts_b = config(b)
    if tags is not None:
        if (tag_a, tag_b) != tags or opts_a != opts_b:
            raise ValueError(f"{a}, {b}: expected pinned tags and identical parsed settings")
        for directory, tag in ((a, tag_a), (b, tag_b)):
            check_status(directory, tag, pins[tag], ranks)
        if (opts_b.get(ES4, "NO") != ("YES" if active else "NO")
                or opts_b.get("JST_ES4_VARIANT", "NONE") != variant):
            raise ValueError(f"{b}: wrong ES4 activation or diagnostic variant for this arm")
        sensor = list(map(float, fields(opts_b.get("JST_SENSOR_COEFF", "(0.5,0.02)"))))
        if active and (len(sensor) != 2 or sensor[1] != 0.02):
            raise ValueError(f"{b}: the active arm requires kappa4=0.02")
    write_indices, history_indices = output_indices(opts_a)
    if (write_indices, history_indices) != output_indices(opts_b):
        raise ValueError(f"{a}, {b}: mismatched output schedules")
    left = numbered(a, opts_a, write_indices)
    right = numbered(b, opts_b, write_indices)
    for index in sorted(write_indices):
        if not filecmp.cmp(left[index], right[index], shallow=False):
            raise ValueError(f"{a}, {b}: restart {index} differs")
    names = (opts.get("CONV_FILENAME", "history") + ".csv" for opts in (opts_a, opts_b))
    hist_a, hist_b = names
    if history(a / hist_a, history_indices) != history(b / hist_b, history_indices):
        raise ValueError(f"{a}, {b}: history differs")
    return right[min(write_indices)], opts_b


def read_pins(specs, tags):
    pins = {}
    for spec in specs:
        tag, _, sha = spec.partition("=")
        if tag in pins or tag not in tags or not re.fullmatch(r"[0-9a-fA-F]{64}", sha):
            raise ValueError(f"invalid or duplicate SHA256 pin {spec!r}")
        pins[tag] = sha.lower()
    if pins.keys() != tags:
        raise ValueError(f"required binary SHA256 pins: {', '.join(sorted(tags))}")
    return pins


def check_labelled(root, manifest, candidate, reference, pins, ranks, activity):
    reference_version = 0
    if reference is not None:
        version = re.match(r"^(\d+)", reference)
        if not version:
            raise ValueError(f"reference tag must start with a number: {reference!r}")
        reference_version = int(version[1])
    rows = {}
    for line in manifest.read_text().splitlines():
        case, mesh, variant, slots, _, *arms = line.split()
        key = f"{case}/b0_{variant}__{mesh}"
        if key in rows or key not in CASES or slots != str(ranks):
            raise ValueError(f"{manifest}: invalid or duplicate row: {line}")
        if (len(arms) < 4 or len(arms) % 2
                or any(arm != f"b{i}_{variant}" for i, arm in enumerate(arms))):
            raise ValueError(f"{manifest}: invalid arm list for {key}")
        rows[key] = [root / case / f"{arm}__{mesh}" for arm in arms]
    if rows.keys() != CASES:
        raise ValueError(f"{manifest}: missing cases: {sorted(CASES - rows.keys())}")

    if reference_version >= 91:
        actual = sum(len(arms) // 2 for arms in rows.values())
        expected_total = 45 if reference_version >= 92 else 42
        if actual != expected_total:
            raise ValueError(f"{manifest}: expected {expected_total} comparisons at {ranks} rank(s), found {actual}")

    passed = failed = 0
    for key, arms in rows.items():
        expected = ["NONE", "NONE"]
        eligibility_error = None
        if reference:
            try:
                _, cfg = config(arms[0])
            except (OSError, ValueError) as error:
                eligibility_error = error
            else:
                expected.extend(("LEGACY_JACOBIAN", "DIAGONAL_MATCH", "TENSOR_WEIGHTS"))
                laminar = cfg.get("KIND_TURB_MODEL", "NONE") == "NONE"
                if laminar:
                    expected.append("REFERENCE_STATE_J")
                if cfg.get("JST_WEAK_WALL_DISSIPATION") == "YES":
                    expected.append("WALL_LINEAR_GHOST")
                if laminar and reference_version >= 91:
                    expected.append("LINEARIZED_STATE_MAP")
                if laminar and reference_version >= 92:
                    expected.append("CHORD_ROW")
        if eligibility_error is None and len(expected) * 2 != len(arms):
            eligibility_error = ValueError(f"{manifest}: wrong number of arms for {key} (expected {len(expected) * 2})")
        for index, (a, b) in enumerate(zip(arms[::2], arms[1::2])):
            label = f"{a.parent.name}/{a.name} vs {b.name}"
            try:
                if eligibility_error is not None:
                    raise eligibility_error
                variant = expected[index]
                pin = reference or ("89c-es4" if index else "85-c9")
                first, options = compare(a, b, (pin, candidate), pins, ranks, index > 0, variant)
                if index == 1:
                    mixed = b.parent.name == "mix_blskew_counter"
                    if mixed and any(options.get(option) != "YES" for option in
                                     ("EDGE_FORM_P1_MIXED", "EDGE_FORM_P1_MIXED_DISS", "EDGE_FORM_P1_MIXED_DISS_MEAN")):
                        raise ValueError("required mixed case lacks split-pair MEAN dissipation")
                    if activity is not None:
                        path = b.relative_to(root).as_posix()
                        check_activity(path, first, activity.get(path), mixed)
            except (KeyError, OSError, ValueError, csv.Error) as error:
                failed += 1
                print(f"FAIL {label}: {error}")
            else:
                passed += 1
                print(f"PASS {label} ({variant if index else 'ES4 off'})")
    print(f"{passed} passed, {failed} failed at {ranks} rank(s)")
    return failed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--candidate", default="90-es4-diag")
    parser.add_argument("--reference", help="reference binary for a labelled bitwise variant gate")
    parser.add_argument("--ranks", type=int, choices=(1, 2))
    parser.add_argument("--sha", action="append", default=[], metavar="TAG=SHA256")
    parser.add_argument("--activity", type=Path)
    args = parser.parse_args()
    labelled = re.fullmatch(r"cases_es4_bitwise_?diag_([a-z0-9]+)_r([12])", args.root.name)
    if labelled:
        label, rank = labelled.groups()
        ranks = int(rank)
        if args.ranks is not None and args.ranks != ranks:
            parser.error("--ranks differs from the labelled case root")
        references = {args.reference} if args.reference else {"85-c9", "89c-es4"}
        if args.candidate in references or (not args.reference and not args.activity):
            parser.error("labelled runs require distinct tags and --activity when using the old pins")
        manifest = args.root.resolve().parents[1] / "jobs" / f"es4_runs_bitwise_diag_{label}_r{rank}.txt"
        try:
            pins = read_pins(args.sha, references | {args.candidate})
            activity = json.loads(args.activity.read_text()) if args.activity else None
            if args.activity and not isinstance(activity, dict):
                raise ValueError("--activity must contain a JSON object")
            failed = check_labelled(args.root, manifest, args.candidate, args.reference, pins, ranks, activity)
        except (OSError, ValueError) as error:
            parser.exit(1, f"check_es4_bitwise.py: {error}\n")
        if failed:
            parser.exit(1)
        return
    if args.reference is not None:
        parser.error("--reference requires a labelled bitwise case root")
    cases = sorted(args.root.glob("*/b0_*"))
    paths = {path.relative_to(args.root).as_posix() for path in cases}
    if paths != CASES:
        parser.error(f"unexpected B0 cases (missing {sorted(CASES - paths)}, extra {sorted(paths - CASES)})")
    if args.root.name in ("cases_es4_bitwise_r1", "cases_es4_bitwise_r2") and not args.sha:
        for a in cases:
            base = a.name[3:]
            compare(a, a.with_name(f"b1_{base}"))
            compare(a.with_name(f"b2_{base}"), a.with_name(f"b3_{base}"))
            print(f"{a.parent.name}/{base}: archived B0/B1 and kappa4=0 off/on match")
        return
    if not args.ranks or not args.activity or args.candidate in {"85-c9", "89c-es4"}:
        parser.error("diagnostic runs require --ranks, --activity and a distinct candidate binary tag")
    pins = read_pins(args.sha, {"85-c9", "89c-es4", args.candidate})
    activity = json.loads(args.activity.read_text())
    for a in cases:
        base = a.name[3:]
        b3 = a.with_name(f"b3_{base}")
        compare(a, a.with_name(f"b1_{base}"), ("85-c9", args.candidate), pins, args.ranks)
        first, options = compare(a.with_name(f"b2_{base}"), b3, ("89c-es4", args.candidate), pins, args.ranks, True)
        mixed = a.parent.name == "mix_blskew_counter" and base.endswith("__N128")
        if mixed and any(options.get(key) != "YES" for key in
                         ("EDGE_FORM_P1_MIXED", "EDGE_FORM_P1_MIXED_DISS", "EDGE_FORM_P1_MIXED_DISS_MEAN")):
            raise ValueError(f"{b3}: required mixed case lacks split-pair MEAN dissipation")
        key = b3.relative_to(args.root).as_posix()
        check_activity(key, first, activity.get(key), mixed)
        print(f"{a.parent.name}/{base}: ES4-off and active NONE arms match at {args.ranks} rank(s)")


if __name__ == "__main__":
    main()
