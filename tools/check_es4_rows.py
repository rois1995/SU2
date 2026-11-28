#!/usr/bin/env python3
"""Compare S3's real assembled residuals, independent x rows and coupling weights."""

import argparse
import csv
import math
from pathlib import Path


def same_weights(a, b):
    return a.keys() == b.keys() and all(
        math.isclose(a[field], b[field], rel_tol=1e-12, abs_tol=1e-14) for field in a
    )


def records(directory, name, ranks, keys, variant="", locations=None, reference=None):
    out, seen = {}, {}
    suffix = f"{variant}_" if variant else ""
    for rank in range(ranks):
        path = directory / f"es4_{name}_{suffix}{ranks}_{rank}.csv"
        with path.open(newline="") as table:
            for row in csv.DictReader(table):
                key = tuple(int(row.pop(field)) for field in keys)
                if name == "weights":
                    fields = {"a_i", "a_k"} if variant else {"a"}
                    if row.keys() != fields or key[0] >= key[1]:
                        raise ValueError(f"{path}: invalid weight columns or endpoints at {key}")
                values = {field: float(value) for field, value in row.items()}
                if not all(math.isfinite(value) for value in values.values()):
                    raise ValueError(f"{path}: nonfinite data at {key}")
                if reference is not None and (key not in reference or not same_weights(reference[key], values)):
                    raise ValueError(f"{path}: coupling {key} differs from serial")
                copies = seen.setdefault(key, set())
                if rank in copies or (key in out and (name != "weights" or not same_weights(out[key], values))):
                    raise ValueError(f"{path}: inconsistent duplicate {key}")
                copies.add(rank)
                out[key] = values
    if not out:
        raise ValueError(f"no records for {name} at {ranks} ranks")
    if locations is not None:
        locations.update(seen)
    return out


def compare_rows(serial, parallel):
    if serial.keys() != parallel.keys():
        raise ValueError("serial and two-rank owned point IDs differ")
    sensor_max, second_max, error_max = 0.0, 0.0, 0.0
    for key, a in serial.items():
        b = parallel[key]
        sensor_max = max(sensor_max, abs(a["sensor"] - b["sensor"]))
        second_max = max(second_max, *(abs(a[f"eps2{v}"] - b[f"eps2{v}"]) for v in range(4)))
        for kind in ("r", "x"):
            for v in range(4):
                field = f"{kind}{v}"
                incident = max(a[f"s{field}"], b[f"s{field}"])
                diff = abs(a[field] - b[field])
                # Absolute roundoff for subtraction of the full centered residual.
                slack = 5e-15 if kind == "r" else 1e-15
                if diff > 1e-12 * incident + slack:
                    raise ValueError(f"point {key[0]} {field}: difference {diff:g}, incident scale {incident:g}")
                error_max = max(error_max, max(0.0, diff - slack) / incident if incident else 0.0)
    print(f"{len(serial)} points | maximum scaled discrepancy {error_max:.3e} | "
          f"legacy sensor max difference {sensor_max:.3e} | second difference max difference {second_max:.3e} (diagnostics)")


def compare_variant(serial_dir, parallel_dir, variant):
    owners, copies = {}, {}
    compare_rows(
        records(serial_dir, "rows", 1, ("id",), variant),
        records(parallel_dir, "rows", 2, ("id",), variant, owners),
    )
    keys = ("i", "k", "split")
    serial = records(serial_dir, "weights", 1, keys, variant)
    parallel = records(parallel_dir, "weights", 2, keys, variant, copies, serial)
    if serial.keys() != parallel.keys():
        raise ValueError("serial and two-rank global coupling IDs differ")
    for key in serial:
        if copies[key] != (owners[(key[0],)] | owners[(key[1],)]):
            raise ValueError(f"coupling {key}: missing or unexpected rank copy")
    print(f"{variant or 'NONE'}: {len(serial)} true/split coupling weights agree by global endpoint IDs")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial", type=Path)
    parser.add_argument("parallel", type=Path)
    parser.add_argument("--variant", action="append",
                        choices=("NONE", "DIAGONAL_MATCH", "TENSOR_WEIGHTS", "WALL_LINEAR_GHOST"))
    args = parser.parse_args()
    variants = args.variant
    if variants is None:
        variants = ["NONE"] if (args.serial / "es4_rows_1_0.csv").exists() else []
        if any(args.serial.glob("es4_rows_*_1_0.csv")):
            variants += ["DIAGONAL_MATCH", "TENSOR_WEIGHTS", "WALL_LINEAR_GHOST"]
    if not variants:
        parser.error("no serial ES4 rows found")
    for variant in variants:
        compare_variant(args.serial, args.parallel, "" if variant == "NONE" else variant)


if __name__ == "__main__":
    main()
