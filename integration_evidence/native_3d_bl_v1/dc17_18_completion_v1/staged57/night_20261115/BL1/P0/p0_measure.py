#!/usr/bin/env python3
"""BL1-P0: offline, measure-only replay of the saved M6 stage-0 BL target (build 441, compared with 492).

Reads the native target checkpoints (RecordStream format of CNativeTargetCheckpoint3D.hpp) and the source mesh, and
prints the numbers of P0_PLAN.md sections a-d. Nothing here feeds a production decision.
"""
import hashlib
import json
import math
import os
import re
import struct
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
S = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
N = os.path.join(S, "night_20261115")
SEED = os.path.join(S, "cases", "curved441_ramp5_seed_stage_20261112T123956_1290282")
CK = {
    "441": os.path.join(S, "cases", "curved441_ramp5_metric_stage_20261112T124340_1300487"),
    "492": os.path.join(S, "cases", "curved492_ramp5_metric_stage_20261113T161313_3653005"),
}
MESH = os.path.join(SEED, "m6.su2")
MESH_SHA = "8c839170eb5e359f7de6a41434aa6a9c2d620053f37de6d9360bd04d2a63088b"
EULER_WALL_FACES = 38800
JOB_CAP_BYTES = 19073 * 2**20
FINAL_H0 = 2e-6

out_lines = []


def say(text=""):
    out_lines.append(text)
    print(text, flush=True)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 22), b""):
            h.update(block)
    return h.hexdigest()


def pct(values, qs=(0, 5, 25, 50, 75, 95, 99, 100)):
    v = np.asarray(values, float)
    v = v[np.isfinite(v)]
    if v.size == 0:
        return {}
    return {f"p{q}": float(np.percentile(v, q)) for q in qs}


def fmt_pct(d, scale=1.0, digits=4):
    return " ".join(f"{k}={v*scale:.{digits}g}" for k, v in d.items())


# ---------------------------------------------------------------- source mesh
def read_mesh(path):
    with open(path) as f:
        lines = f.read().split("\n")
    i = 0
    tets = points = None
    markers = {}
    while i < len(lines):
        line = lines[i].strip()
        if line.startswith("NELEM="):
            n = int(line.split("=")[1])
            rows = [l.split() for l in lines[i + 1:i + 1 + n]]
            assert all(r[0] == "10" for r in rows), "only tetrahedra expected"
            tets = np.array([r[1:5] for r in rows], dtype=np.int64)
            i += n + 1
            continue
        if line.startswith("NPOIN="):
            n = int(line.split("=")[1].split()[0])
            points = np.array([[float(x) for x in l.split()[:3]] for l in lines[i + 1:i + 1 + n]])
            i += n + 1
            continue
        if line.startswith("MARKER_TAG="):
            tag = line.split("=")[1].strip()
            n = int(lines[i + 1].split("=")[1])
            rows = [l.split() for l in lines[i + 2:i + 2 + n]]
            assert all(r[0] == "5" for r in rows), "only triangles expected on markers"
            markers[tag] = np.array([[int(x) for x in r[1:4]] for r in rows], dtype=np.int64)
            i += n + 2
            continue
        i += 1
    return points, tets, markers


# ------------------------------------------------------------ checkpoint reader
class Stream:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def u(self, n=1):
        v = struct.unpack_from(f"<{n}Q", self.d, self.p)
        self.p += 8 * n
        return v if n > 1 else v[0]

    def f(self, n=1):
        v = struct.unpack_from(f"<{n}d", self.d, self.p)
        self.p += 8 * n
        return v if n > 1 else v[0]

    def i(self):
        (b,) = struct.unpack_from("<Q", self.d, self.p)
        self.p += 8
        return b if b <= (1 << 63) - 1 else -1 - ((1 << 64) - 1 - b)


def fnv1a(data):
    h = 1469598103934665603
    mask = (1 << 64) - 1
    # Bytewise FNV-1a 64; vectorized in chunks to stay fast enough for 50 MB.
    for b in data:
        h = ((h ^ b) * 1099511628211) & mask
    return h


def read_checkpoint(path, verify_checksum):
    data = open(path, "rb").read()
    s = Stream(data)
    h = {}
    (h["magic"], h["version"], h["reference_bytes"], h["nodes"], h["owned"], h["span"], h["layers"], h["roles"]) = s.u(8)
    assert h["magic"] == 0x4E424C5441524731
    h["controls"] = s.f(8)  # hmin, hmax, armax, hgrad, complexity, budget, protect distance, outer growth max
    h["family"] = s.f(8)  # surface tolerance, angle, lower, upper, core, tangent scale, anchor, log scale
    (h["feature"], h["status"], h["trials"], h["budget_status"], h["budget_trials"], h["budget_refinements"],
     h["bracketed"]) = s.u(7)
    h["estimate"] = s.f(3)
    h["budget_estimate"] = s.f(3)
    h["budget_parameter"], h["pre"], h["final"] = s.f(3)
    h["policy"] = s.f(5)  # core, h0, outer parameter, inherited tangent scale, Option-A radius
    h["full_stamp"] = (s.u(7), s.f(8))
    h["base_stamp"] = (s.u(7), s.f(8))
    h["witness_versions"] = s.u(2)
    h["witness_policy"] = s.f(2)
    if h["version"] >= 2:
        h["stage"] = s.u(4)  # transitions, event, cycles, signature
    layers = []
    for _ in range(h["layers"]):
        n = s.u()
        name = "".join(chr(s.u()) for _ in range(n))
        layers.append((name,) + s.f(3))
    h["layer_controls"] = layers
    h["role_pairs"] = [(s.i(), s.i()) for _ in range(h["roles"])]
    hist = []
    for _ in range(2):
        n = s.u()
        hist.append([(s.u(), s.f(), s.f()) for _ in range(n)])
    h["history_full"], h["history_base"] = hist
    n, owned = h["nodes"], h["owned"]
    ids = np.empty(n, np.int64)
    local = np.empty(n, np.int64)
    xyz = np.empty((n, 3))
    sel = np.empty((n, 3, 3))
    wit = np.empty((n, 3, 3))
    is_owned = np.zeros(n, bool)
    for k in range(n):
        ids[k], local[k] = s.u(2)
        xyz[k] = s.f(3)
        sel[k] = np.array(s.f(9)).reshape(3, 3)
        wit[k] = np.array(s.f(9)).reshape(3, 3)
        if local[k] < owned:
            is_owned[k] = True
            s.p += 12 * 8  # frame + original eigenvalues (not needed here)
    assert s.p + h["reference_bytes"] + 8 == len(data), "record length mismatch"
    if verify_checksum:
        (stored,) = struct.unpack_from("<Q", data, len(data) - 8)
        h["checksum_ok"] = fnv1a(data[:-8]) == stored
    return h, ids[is_owned], xyz[is_owned], sel[is_owned], wit[is_owned]


def load_target(tag, verify_checksum):
    header = None
    parts = []
    for r in range(6):
        h, ids, xyz, sel, wit = read_checkpoint(os.path.join(CK[tag], f"target_rank{r}.bin"), verify_checksum and r == 0)
        header = header or h
        if verify_checksum and r == 0:
            header["checksums"] = [h["checksum_ok"]]
        parts.append((ids, xyz, sel, wit))
    ids = np.concatenate([p[0] for p in parts])
    order = np.argsort(ids)
    return header, ids[order], np.concatenate([p[1] for p in parts])[order], \
        np.concatenate([p[2] for p in parts])[order], np.concatenate([p[3] for p in parts])[order]


# ------------------------------------------------------------- geometry helpers
def unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def closest_on_triangles(p, a, b, c):
    """Closest points on triangles (Ericson), vectorized over rows."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = np.einsum("ij,ij->i", ab, ap), np.einsum("ij,ij->i", ac, ap)
    bp = p - b
    d3, d4 = np.einsum("ij,ij->i", ab, bp), np.einsum("ij,ij->i", ac, bp)
    cp = p - c
    d5, d6 = np.einsum("ij,ij->i", ab, cp), np.einsum("ij,ij->i", ac, cp)
    va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2
    denom = va + vb + vc
    with np.errstate(divide="ignore", invalid="ignore"):
        v = vb / denom
        w = vc / denom
    res = a + ab * v[:, None] + ac * w[:, None]
    # Regions (ordered so later masks override earlier ones only where they apply).
    m = (va <= 0) & (d4 - d3 >= 0) & (d5 - d6 >= 0)
    t = np.where(m, (d4 - d3) / np.where(m, (d4 - d3) + (d5 - d6), 1), 0)
    res[m] = (b + (c - b) * t[:, None])[m]
    m = (vb <= 0) & (d2 >= 0) & (d6 <= 0)
    t = np.where(m, d2 / np.where(m, d2 - d6, 1), 0)
    res[m] = (a + ac * t[:, None])[m]
    m = (vc <= 0) & (d1 >= 0) & (d3 <= 0)
    t = np.where(m, d1 / np.where(m, d1 - d3, 1), 0)
    res[m] = (a + ab * t[:, None])[m]
    m = (d6 >= 0) & (d5 <= d6)
    res[m] = c[m]
    m = (d3 >= 0) & (d4 <= d3)
    res[m] = b[m]
    m = (d1 <= 0) & (d2 <= 0)
    res[m] = a[m]
    return res


def restrict(M, e1, e2):
    """2x2 restriction of 3x3 tensors M (n,3,3) to the planes spanned by e1, e2 (n,3)."""
    Me1, Me2 = np.einsum("nij,nj->ni", M, e1), np.einsum("nij,nj->ni", M, e2)
    out = np.empty((len(M), 2, 2))
    out[:, 0, 0] = np.einsum("ni,ni->n", e1, Me1)
    out[:, 0, 1] = out[:, 1, 0] = np.einsum("ni,ni->n", e1, Me2)
    out[:, 1, 1] = np.einsum("ni,ni->n", e2, Me2)
    return out


def sizes2(M2):
    lam = np.linalg.eigvalsh(M2)
    lam = np.maximum(lam, 1e-300)
    return 1 / np.sqrt(lam[:, 1]), 1 / np.sqrt(lam[:, 0])  # small, large


def intersect2(A, B):
    """Metric intersection of two 2x2 SPD tensors (simultaneous reduction)."""
    w, V = np.linalg.eigh(A)
    Ah = V @ np.diag(1 / np.sqrt(w)) @ V.T
    C = Ah @ B @ Ah
    mu, Q = np.linalg.eigh(C)
    P = Ah @ Q  # columns: A-orthonormal directions
    lam = np.maximum(1.0, mu)  # in the A-normalized frame A has eigenvalue 1
    Pinv = np.linalg.inv(P)
    return Pinv.T @ np.diag(lam) @ Pinv


def tangential_part(M, normals):
    """Drop the eigenpair whose direction is closest to the wall normal (the BL normal row 1/h0^2), keep the other two.
    Restricting the full tensor to a face plane that tilts by theta from the vertex normal would leak h0/sin(theta)."""
    w, V = np.linalg.eigh(M)
    j = np.argmax(np.abs(np.einsum("nik,ni->nk", V, normals)), axis=1)
    keep = np.ones_like(w, bool)
    keep[np.arange(len(w)), j] = False
    return np.einsum("nik,nk,njk->nij", V, np.where(keep, w, 0.0), V)


def transport_ratio(a, b, x, y, slope):
    """Same formula as the composed nodal audit in CSolver.cpp (transportRatio)."""
    w, V = np.linalg.eigh(a)
    inv = V / np.sqrt(np.maximum(w, 1e-300))[:, None, :]
    dxy = x - y
    d2 = np.einsum("ni,nij,nj->n", dxy, b, dxy)
    factor = 1 / (1 + slope * np.sqrt(np.maximum(d2, 0))) ** 2
    T = np.einsum("nki,nkl,nlj->nij", inv, b, inv) * factor[:, None, None]
    return np.linalg.eigvalsh(T)[:, -1]


def hn_profile(d, h0, g, protected, max_growth, parameter):
    """Wall-normal size of CBoundaryLayerMetric::EvaluateImpl inside the full band (profile distance d)."""
    hn = np.maximum(h0, 2 * (h0 + (g - 1) * d) / (g + 1))
    if parameter > 0:
        p = protected
        anchor = max(h0, 2 * (h0 + (g - 1) * p) / (g + 1))
        slope = 2 * (1 - 2 / (g + 1))
        limit = 2 * (1 - 2 / (max_growth + 1))
        hn = np.where(d > p, np.maximum(hn, anchor + (slope + parameter * (limit - slope)) * (d - p)), hn)
    return hn


def rows_to(dist, h0, g, protected, max_growth, parameter, n=200000):
    d = np.linspace(0, dist, n + 1)
    f = 1 / hn_profile(d, h0, g, protected, max_growth, parameter)
    return float(np.trapz(f, d))


# ----------------------------------------------------------------------- main
def main():
    started = time.time()
    results = {"item": "BL1-P0", "measure_only": True}
    say("BL1-P0 offline measurement of the saved M6 stage-0 BL target (measure only; no decision reads these numbers)")
    say(f"date {time.strftime('%Y-%m-%d %H:%M:%S')}  python numpy {np.__version__}")

    # ---------------- inputs and provenance
    mesh_sha = sha256(MESH)
    assert mesh_sha == MESH_SHA, "mesh hash differs"
    prod = json.load(open(os.path.join(S, "target_checkpoint441_producer.json")))
    inputs = {"mesh": {"path": os.path.relpath(MESH, S), "sha256": mesh_sha}}
    for tag in CK:
        files = {}
        for r in range(6):
            p = os.path.join(CK[tag], f"target_rank{r}.bin")
            files[f"target_rank{r}.bin"] = sha256(p)
            if tag == "441":
                assert files[f"target_rank{r}.bin"] == prod["files"][f"target_rank{r}.bin"]["sha256"], "441 hash differs"
        inputs[f"checkpoint{tag}"] = {"dir": os.path.relpath(CK[tag], S), "sha256": files}
    results["inputs"] = inputs
    say("inputs: mesh sha256 OK; 441 checkpoint hashes equal to target_checkpoint441_producer.json")

    points, tets, markers = read_mesh(MESH)
    wall = markers["WING3D"]
    say(f"mesh: {len(points)} points, {len(tets)} tets, WING3D {len(wall)} triangles, "
        f"SYMMETRY {len(markers['SYMMETRY'])}, FARFIELD {len(markers['FARFIELD'])}")

    targets = {}
    for tag in CK:
        h, ids, xyz, sel, wit = load_target(tag, verify_checksum=(tag == "441"))
        assert len(ids) == len(points) and np.all(ids == np.arange(len(points))), "owned ids must cover the mesh"
        assert np.array_equal(xyz, points), "checkpoint coordinates differ from mesh"
        targets[tag] = (h, sel, wit)
        say(f"checkpoint {tag}: version {h['version']}, owned nodes {len(ids)} (all mesh points, coordinates identical)"
            + (f", FNV-1a checksum of rank 0 {'OK' if all(h['checksums']) else 'FAILED'} (all six SHA256 equal to the producer record)" if tag == "441" else ""))
    h, SEL, WIT = targets["441"]
    hgrad = h["controls"][3]
    slope = math.log(hgrad)
    core, h0 = h["policy"][0], h["policy"][1]
    marker, h0_cfg, g, T = h["layer_controls"][0]
    protected = max_growth = 0.0
    parameter = 0.0
    transition = None
    for op, a, b in h["history_full"]:
        if op == 1:
            protected, max_growth = a, b
        elif op == 2:
            parameter = a
        elif op == 5:
            transition = (a, b)
    full = max(h0, 0.9 * T)
    hdr = {
        "version": h["version"], "stage": h.get("stage"), "controls(hmin,hmax,armax,hgrad,complexity,budget,protect,outer_growth_max)":
        h["controls"], "policy(core,h0,outer_parameter,tangent_scale,optionA_radius)": h["policy"],
        "layer": h["layer_controls"], "history_full(op,first,second)": h["history_full"],
        "history_base": h["history_base"], "pre_complexity": h["pre"], "final_complexity": h["final"],
        "estimate(value,uncertainty,minimum)": h["estimate"]}
    results["checkpoint441_header"] = hdr
    say(f"441 header: marker {marker} h0(stage)={h0:g} (configured final {h0_cfg:g}) g={g:g} T={T:g} full=0.9T={full:g} "
        f"hgrad={hgrad:g} core eigenvalue={core:.6g} (isotropic size {1/math.sqrt(core):.4g})")
    say(f"441 profile history: {h['history_full']}  (1=outer normal(protect,max growth) 2=select(parameter) "
        "3=freeze 4=tangent scale 5=outer transition(core,hgrad))")
    say(f"441 complexity pre {h['pre']:.6g} final {h['final']:.6g}; Option-A radius {h['policy'][4]:.6g}")

    # ---------------- wall geometry
    P = points
    A, B, C = P[wall[:, 0]], P[wall[:, 1]], P[wall[:, 2]]
    fn = np.cross(B - A, C - A)
    area = 0.5 * np.linalg.norm(fn, axis=1)
    fn = fn / (2 * area)[:, None]
    # Orient the face normals into the fluid: the opposite vertex of the adjacent tet is on the fluid side.
    key = lambda f: (lambda s: (s[:, 0] * len(P) + s[:, 1]) * len(P) + s[:, 2])(np.sort(f, axis=1))
    tf = np.concatenate([tets[:, [1, 2, 3]], tets[:, [0, 2, 3]], tets[:, [0, 1, 3]], tets[:, [0, 1, 2]]])
    topp = np.concatenate([tets[:, 0], tets[:, 1], tets[:, 2], tets[:, 3]])
    tk = key(tf)
    order = np.argsort(tk)
    tk, topp = tk[order], topp[order]
    wk = key(wall)
    pos = np.searchsorted(tk, wk)
    assert np.all(tk[pos] == wk), "wall face without a tet"
    side = np.einsum("ij,ij->i", P[topp[pos]] - A, fn)
    fn[side < 0] *= -1
    flipped = int(np.sum(side < 0))
    wv = np.unique(wall)
    nv = len(wv)
    vindex = -np.ones(len(P), np.int64)
    vindex[wv] = np.arange(nv)
    # Angle-weighted vertex normals.
    vn = np.zeros((nv, 3))
    for k in range(3):
        a, b, c = P[wall[:, k]], P[wall[:, (k + 1) % 3]], P[wall[:, (k + 2) % 3]]
        ang = np.arccos(np.clip(np.einsum("ij,ij->i", unit(b - a), unit(c - a)), -1, 1))
        np.add.at(vn, vindex[wall[:, k]], fn * ang[:, None])
    vn = unit(vn)
    wall_area = float(area.sum())
    say(f"wall: {nv} vertices, {len(wall)} triangles, area {wall_area:.6g}; normals flipped into the fluid: {flipped}")

    # Spanwise chord stations (LE/TE lines) and regions.
    span = P[wv, 1].max()
    nb = 200
    yb = np.clip((P[wv, 1] / span * nb).astype(int), 0, nb - 1)
    xle = np.full(nb, np.inf)
    xte = np.full(nb, -np.inf)
    np.minimum.at(xle, yb, P[wv, 0])
    np.maximum.at(xte, yb, P[wv, 0])
    for arr in (xle, xte):  # fill empty bins
        good = np.isfinite(arr)
        arr[~good] = np.interp(np.flatnonzero(~good), np.flatnonzero(good), arr[good])
    centroid = (A + B + C) / 3

    def chord_pos(x, y):
        b = np.clip((y / span * nb).astype(int), 0, nb - 1)
        return (x - xle[b]) / np.maximum(xte[b] - xle[b], 1e-12)

    xi = chord_pos(centroid[:, 0], centroid[:, 1])
    region = np.full(len(wall), "", dtype=object)
    rules = [
        ("tip", (fn[:, 1] > 0.7) | (centroid[:, 1] > 0.985 * span)),
        ("te_base", (fn[:, 0] > 0.7) & (xi > 0.9)),
        ("root", centroid[:, 1] < 0.05 * span),
        ("le", xi < 0.05),
        ("upper", fn[:, 2] >= 0),
        ("lower", fn[:, 2] < 0),
    ]
    for name, mask in rules:
        region[(region == "") & mask] = name
    regions = [r for r, _ in rules]
    say("regions (faces): " + ", ".join(f"{r} {int(np.sum(region == r))}" for r in regions))

    # ---------------- crease edges (convex, turning angle > ADAP_ANGLE)
    angle_deg = h["family"][1]
    edges = np.concatenate([wall[:, [0, 1]], wall[:, [1, 2]], wall[:, [2, 0]]])
    opp = np.concatenate([wall[:, 2], wall[:, 0], wall[:, 1]])
    efaces = np.tile(np.arange(len(wall)), 3)
    ekey = np.sort(edges, axis=1)
    ek = ekey[:, 0] * len(P) + ekey[:, 1]
    order = np.argsort(ek, kind="stable")
    ek_s = ek[order]
    first = np.flatnonzero(np.r_[True, ek_s[1:] != ek_s[:-1]])
    counts = np.diff(np.r_[first, len(ek_s)])
    pair = first[counts == 2]
    f1, f2 = efaces[order[pair]], efaces[order[pair + 1]]
    o1, o2 = opp[order[pair]], opp[order[pair + 1]]
    e_ab = ekey[order[pair]]
    turn = np.degrees(np.arccos(np.clip(np.einsum("ij,ij->i", fn[f1], fn[f2]), -1, 1)))
    convex = np.einsum("ij,ij->i", P[o2] - P[e_ab[:, 0]], fn[f1]) < 0
    crease = (turn > angle_deg) & convex
    concave_sharp = int(np.sum((turn > angle_deg) & ~convex))
    ce = e_ab[crease]
    cf = np.stack([f1[crease], f2[crease]], 1)
    co = np.stack([o1[crease], o2[crease]], 1)
    clen = np.linalg.norm(P[ce[:, 1]] - P[ce[:, 0]], axis=1)
    crease_vertex = np.zeros(len(P), bool)
    crease_vertex[ce.ravel()] = True
    say(f"crease edges (convex, turn > {angle_deg:g} deg): {int(crease.sum())}, length {clen.sum():.5g}; "
        f"sharp concave edges {concave_sharp}; crease vertices {int(crease_vertex.sum())}")
    cregion = region[cf[:, 0]]
    results["creases"] = {"edges": int(crease.sum()), "length": float(clen.sum()), "vertices": int(crease_vertex.sum()),
                          "sharp_concave_edges": concave_sharp,
                          "by_region_of_first_face": {r: int(np.sum(cregion == r)) for r in regions}}

    # ---------------- wall distance of the source nodes near the wing (exact point-triangle on candidates)
    lo, hi = P[wv].min(0) - 0.1, P[wv].max(0) + 0.1
    near = np.flatnonzero(np.all((P >= lo) & (P <= hi), axis=1))
    WP = P[wv]
    nearest_v = np.empty(len(near), np.int64)
    for s0 in range(0, len(near), 1000):
        q = P[near[s0:s0 + 1000]]
        d2 = (q * q).sum(1)[:, None] - 2 * q @ WP.T + (WP * WP).sum(1)[None, :]
        nearest_v[s0:s0 + 1000] = np.argmin(d2, axis=1)
    # vertex -> incident faces (CSR)
    vf = np.concatenate([vindex[wall[:, k]] for k in range(3)])
    ff = np.tile(np.arange(len(wall)), 3)
    o = np.argsort(vf, kind="stable")
    vf_ptr = np.r_[0, np.cumsum(np.bincount(vf, minlength=nv))]
    vf_faces = ff[o]
    # wall-vertex adjacency (1-ring) for a 2-ring candidate set
    vv = {}
    for k in range(3):
        a, b = vindex[wall[:, k]], vindex[wall[:, (k + 1) % 3]]
        for x, y in zip(a, b):
            vv.setdefault(x, set()).add(y)
            vv.setdefault(y, set()).add(x)
    cand_ptr = [0]
    cand = []
    for vtx in range(nv):
        fs = set(vf_faces[vf_ptr[vtx]:vf_ptr[vtx + 1]])
        for nb_v in vv[vtx]:
            fs.update(vf_faces[vf_ptr[nb_v]:vf_ptr[nb_v + 1]])
        cand.extend(sorted(fs))
        cand_ptr.append(len(cand))
    cand = np.array(cand)
    cand_ptr = np.array(cand_ptr)
    q_idx = np.repeat(np.arange(len(near)), cand_ptr[nearest_v + 1] - cand_ptr[nearest_v])
    q_face = np.concatenate([cand[cand_ptr[v]:cand_ptr[v + 1]] for v in nearest_v])
    cp = closest_on_triangles(P[near[q_idx]], A[q_face], B[q_face], C[q_face])
    dq = np.linalg.norm(P[near[q_idx]] - cp, axis=1)
    best = np.full(len(near), np.inf)
    np.minimum.at(best, q_idx, dq)
    dist = np.full(len(P), np.inf)
    dist[near] = best
    dist[wv] = 0.0
    foot_v = -np.ones(len(P), np.int64)
    foot_v[near] = nearest_v
    foot_v[wv] = np.arange(nv)
    say(f"source nodes within 0.1 of the wing box: {len(near)}; with distance <= T: {int(np.sum((dist <= T) & (dist > 0)))}, "
        f"<= 2T: {int(np.sum((dist <= 2*T) & (dist > 0)))}, <= 5T: {int(np.sum((dist <= 5*T) & (dist > 0)))}")
    off = dist[(dist > 0) & np.isfinite(dist)]
    results["source_near_wall_spacing"] = {"first_off_wall_node_distance": pct(off[off < 0.1], (0, 5, 50)),
                                           "nodes_within_T": int(np.sum((dist <= T) & (dist > 0)))}

    # ================= a. H1 wall surface target
    say("")
    say("== a. H1 wall surface target (per triangle: vertex tensors restricted to the triangle plane)")
    e1 = unit(B - A)
    e2 = unit(np.cross(fn, e1))
    a_res = {}
    # Tangential part of the composed witness at the wall vertices; crease vertices keep the full tensor (the D1 law is
    # isotropic h0 in the plane normal to the crease, so the normal row there is also an along-face row).
    smooth = ~crease_vertex[wv]
    WIT_T = WIT.copy()
    WIT_T[wv[smooth]] = tangential_part(WIT[wv[smooth]], vn[smooth])
    variants = {"composed_witness": WIT_T, "composed_witness_raw_face_plane": WIT, "sensor_selected": SEL}
    face_dens = {}
    for vname, M in variants.items():
        dens = np.zeros(len(wall))
        hs_all, hl_all = [], []
        for k in range(3):
            M2 = restrict(M[wall[:, k]], e1, e2)
            hs, hl = sizes2(M2)
            dens += 1 / (hs * hl) / 3
            hs_all.append(hs)
            hl_all.append(hl)
        face_dens[vname] = dens
        hs_all, hl_all = np.concatenate(hs_all), np.concatenate(hl_all)
        cmpl = area * dens
        total = float(cmpl.sum())
        tri = total * 4 / math.sqrt(3)
        by = {}
        for r in regions:
            m = region == r
            by[r] = {"faces_now": int(m.sum()), "area": float(area[m].sum()), "complexity": float(cmpl[m].sum()),
                     "expected_triangles": float(cmpl[m].sum() * 4 / math.sqrt(3)),
                     "h_small": pct(np.concatenate([1 / np.sqrt(np.maximum(np.linalg.eigvalsh(
                         restrict(M[wall[m][:, k]], e1[m], e2[m]))[:, 1], 1e-300)) for k in range(3)]), (0, 5, 50, 95)),
                     "h_large": pct(np.concatenate([1 / np.sqrt(np.maximum(np.linalg.eigvalsh(
                         restrict(M[wall[m][:, k]], e1[m], e2[m]))[:, 0], 1e-300)) for k in range(3)]), (5, 50, 95, 100))}
        a_res[vname] = {"surface_complexity": total, "expected_triangles": tri, "expected_vertices": tri / 2,
                        "ratio_to_euler_wall_faces": tri / EULER_WALL_FACES,
                        "h_small_all": pct(hs_all), "h_large_all": pct(hl_all), "by_region": by}
        say(f"[{vname}] surface complexity {total:.6g} -> expected triangles {tri:.6g} (x{tri/EULER_WALL_FACES:.3g} the "
            f"Euler wall {EULER_WALL_FACES}), vertices {tri/2:.6g}")
        say(f"   h_small {fmt_pct(pct(hs_all, (0, 5, 50, 95)))}   h_large {fmt_pct(pct(hl_all, (5, 50, 95, 100)))}")
        for r in regions:
            b = by[r]
            say(f"   {r:8s} faces now {b['faces_now']:6d} area {b['area']:.4g} expected tri {b['expected_triangles']:9.0f} "
                f"h_small p5/p50 {b['h_small'].get('p5', 0):.3g}/{b['h_small'].get('p50', 0):.3g} "
                f"h_large p50/p95 {b['h_large'].get('p50', 0):.3g}/{b['h_large'].get('p95', 0):.3g}")
    # Composed witness at crease vertices, across the crease (check of the D1 law h0 + ln(hgrad) rho at rho = 0).
    t_c = unit(P[ce[:, 1]] - P[ce[:, 0]])
    across = []
    for k in range(2):
        m_dir = unit(np.cross(fn[cf[:, k]], t_c))
        for end in range(2):
            Mv = WIT[ce[:, end]]
            across.append(1 / np.sqrt(np.einsum("ni,nij,nj->n", m_dir, Mv, m_dir)))
    across = np.concatenate(across)
    along = 1 / np.sqrt(np.einsum("ni,nij,nj->n", t_c, 0.5 * (WIT[ce[:, 0]] + WIT[ce[:, 1]]), t_c))
    say(f"   crease vertices, composed size across the crease in each face plane: {fmt_pct(pct(across, (0, 50, 100)))} "
        f"(stage h0 {h0:g}); along: {fmt_pct(pct(along, (0, 50, 100)))}")

    # Decision 6 variant: column minimum of the sensor along the wall (source nodes whose nearest wall vertex is v, d <= T).
    col = np.flatnonzero((dist > 0) & (dist <= T) & (foot_v >= 0))
    say(f"[decision 6 column variant] source nodes inside T: {len(col)} (in {len(np.unique(foot_v[col]))} of {nv} columns)")
    sel_col = SEL.copy()
    for node in col:
        vtx = wv[foot_v[node]]
        n = vn[foot_v[node]]
        t1 = unit(np.cross(n, [1.0, 0, 0] if abs(n[0]) < 0.9 else [0, 1.0, 0]))
        t2 = np.cross(n, t1)
        E = np.stack([t1, t2], 1)
        a2 = E.T @ sel_col[vtx] @ E
        b2 = E.T @ SEL[node] @ E
        m2 = intersect2(a2, b2)
        # write back as the tangential block, keep the normal row of the wall-node tensor
        Mv = sel_col[vtx]
        nn = n @ Mv @ n
        sel_col[vtx] = E @ m2 @ E.T + nn * np.outer(n, n)
    dens6 = np.zeros(len(wall))
    for k in range(3):
        hs, hl = sizes2(restrict(sel_col[wall[:, k]], e1, e2))
        dens6 += 1 / (hs * hl) / 3
    c6 = float((area * dens6).sum())
    a_res["sensor_column_min_decision6"] = {"surface_complexity": c6, "expected_triangles": c6 * 4 / math.sqrt(3),
                                            "columns_with_nodes": int(len(np.unique(foot_v[col]))), "nodes": int(len(col))}
    say(f"   sensor + column minimum: surface complexity {c6:.6g} -> triangles {c6*4/math.sqrt(3):.6g}")

    # Crease band (analytic D1 law), added separately.
    rows_c, pts_c = [], []
    for k in range(2):
        m_dir = unit(np.cross(fn[cf[:, k]], t_c))
        W = np.abs(np.einsum("ni,ni->n", P[co[:, k]] - P[ce[:, 0]], m_dir))  # triangle height over the crease edge
        M_far = WIT[co[:, k]]  # composed far value (it already contains the crease law where the vertex is close)
        h_far = 1 / np.sqrt(np.einsum("ni,nij,nj->n", m_dir, M_far, m_dir))
        rho_end = np.minimum(W / 2, np.maximum(h_far - h0, 0) / slope)  # half the triangle height, or where the law meets
        rows = np.log(1 + slope * rho_end / h0) / slope
        rows_c.append(rows)
        pts_c.append(clen / along * rows)
    rows_c = np.concatenate(rows_c)
    crease_points = float(np.sum(pts_c))
    a_res["crease_band"] = {"rows_across_per_side": pct(rows_c, (0, 50, 95, 100)), "points": crease_points,
                            "triangles": 2 * crease_points, "along_size": pct(along, (0, 50, 100))}
    say(f"   crease band (D1 across = h0 + ln(hgrad) rho; rows to min(half face height, sensor size)): rows/side "
        f"{fmt_pct(pct(rows_c, (0, 50, 95, 100)), digits=3)}; +{crease_points:.5g} points, ~{2*crease_points:.5g} triangles")
    # Same band at the final h0.
    rows_f = []
    pts_f = 0.0
    for k in range(2):
        m_dir = unit(np.cross(fn[cf[:, k]], t_c))
        W = np.abs(np.einsum("ni,ni->n", P[co[:, k]] - P[ce[:, 0]], m_dir))
        h_far = 1 / np.sqrt(np.einsum("ni,nij,nj->n", m_dir, WIT[co[:, k]], m_dir))
        rho_end = np.minimum(W / 2, np.maximum(h_far - FINAL_H0, 0) / slope)
        r = np.log(1 + slope * rho_end / FINAL_H0) / slope
        rows_f.append(r)
        pts_f += float(np.sum(clen / along * r))
    a_res["crease_band_final_h0"] = {"rows_across_per_side_p50": float(np.median(np.concatenate(rows_f))), "points": pts_f}
    say(f"   same band at the final h0 {FINAL_H0:g}: rows/side p50 {np.median(np.concatenate(rows_f)):.3g}, +{pts_f:.5g} points "
        "(along size kept)")
    results["a_H1_surface"] = a_res

    # 492 comparison (version 3, directional curvature sizing)
    h92, SEL92, WIT92 = targets["492"]
    d92 = np.zeros(len(wall))
    WIT92_T = WIT92.copy()
    WIT92_T[wv[smooth]] = tangential_part(WIT92[wv[smooth]], vn[smooth])
    for k in range(3):
        hs, hl = sizes2(restrict(WIT92_T[wall[:, k]], e1, e2))
        d92 += 1 / (hs * hl) / 3
    c92 = float((area * d92).sum())
    by92 = {r: float((area * d92)[region == r].sum() * 4 / math.sqrt(3)) for r in regions}
    results["a_H1_surface_492"] = {"surface_complexity": c92, "expected_triangles": c92 * 4 / math.sqrt(3),
                                   "by_region_expected_triangles": by92, "final_complexity": h92["final"],
                                   "policy": h92["policy"]}
    say(f"[492 composed witness, with curvature sizing] surface complexity {c92:.6g} -> triangles {c92*4/math.sqrt(3):.6g}; "
        + ", ".join(f"{r} {v:.0f}" for r, v in by92.items()))

    # ================= b. H2 volume tensor along the normal
    say("")
    say("== b. H2 volume tensor along the normal (analytic profile of CBoundaryLayerMetric with the checkpoint parameters)")
    hn_full = float(hn_profile(np.array([full]), h0, g, protected, max_growth, parameter)[0])
    hn_T_plain = float(hn_profile(np.array([T]), h0, g, 0, 0, 0)[0])
    n_full = rows_to(full, h0, g, protected, max_growth, parameter)
    n_T_plain = rows_to(T, h0, g, 0, 0, 0)
    geo_rows = math.log(1 + T * (g - 1) / h0) / math.log(g)
    n_T_final = math.log(1 + T * (g - 1) / FINAL_H0) / math.log(g)
    b_res = {"h0_stage": h0, "g": g, "T": T, "full": full, "protected_distance": protected,
             "outer_growth_max": max_growth, "outer_parameter": parameter, "transition(core,hgrad)": transition,
             "hn_at_full": hn_full, "hn_at_T_without_outer_normal": hn_T_plain,
             "rows_to_full": n_full, "rows_to_T_plain": n_T_plain, "geometric_rows_to_T": geo_rows,
             "geometric_rows_to_T_final_h0": n_T_final}
    say(f"h0 {h0:g}, g {g:g}, T {T:g}; outer normal: protected {protected:g}, max growth {max_growth:g}, parameter "
        f"{parameter:g}; transition {transition}")
    say(f"hn(0.9T) = {hn_full:.5g} (plain profile at T: {hn_T_plain:.5g}); rows to 0.9T {n_full:.2f}; "
        f"plain rows to T {n_T_plain:.2f}; ideal geometric rows to T {geo_rows:.2f}; at final h0 {FINAL_H0:g}: {n_T_final:.2f}")
    # Normal size actually stored at the wall nodes.
    hn_wall = 1 / np.sqrt(np.einsum("ni,nij,nj->n", vn, WIT[wv], vn))
    say(f"composed witness at wall vertices, size along the vertex normal: {fmt_pct(pct(hn_wall, (0, 5, 50, 95, 100)))}")
    b_res["witness_normal_size_at_wall"] = pct(hn_wall)

    # Sensor size along the normal at the band end (point location in the source tets, linear interpolation).
    tet_ptr = np.r_[0, np.cumsum(np.bincount(tets.ravel(), minlength=len(P)))]
    tet_of = np.argsort(tets.ravel(), kind="stable") // 4
    nodes_box = near
    NBP = P[nodes_box]

    def sample_sensor(q, M_field):
        out = np.empty((len(q), 3, 3))
        located = 0
        for s0 in range(0, len(q), 1000):
            qq = q[s0:s0 + 1000]
            d2 = (qq * qq).sum(1)[:, None] - 2 * qq @ NBP.T + (NBP * NBP).sum(1)[None, :]
            nn = nodes_box[np.argmin(d2, axis=1)]
            for j, (x, node) in enumerate(zip(qq, nn)):
                val = M_field[node]
                for t in tet_of[tet_ptr[node]:tet_ptr[node + 1]]:
                    v = P[tets[t]]
                    Mb = np.stack([v[1] - v[0], v[2] - v[0], v[3] - v[0]], 1)
                    lam = np.linalg.solve(Mb, x - v[0])
                    bc = np.r_[1 - lam.sum(), lam]
                    if np.all(bc >= -1e-9):
                        val = np.einsum("k,kij->ij", bc, M_field[tets[t]])
                        located += 1
                        break
                out[s0 + j] = val
        return out, located

    qpts = P[wv] + T * vn
    S_T, located = sample_sensor(qpts, SEL)
    h_sensor_n = 1 / np.sqrt(np.einsum("ni,nij,nj->n", vn, S_T, vn))
    R = h_sensor_n / hn_full
    vreg = np.full(nv, "", dtype=object)
    for k in range(3):  # region of a vertex = region of one incident face (last wins; regions are contiguous)
        vreg[vindex[wall[:, k]]] = region
    trans_len = np.maximum(R - 1, 0) * hn_full / slope
    trans_rows = np.log(np.maximum(R, 1)) / slope
    say(f"band-end jump R = sensor size along the normal at x_wall + T n / hn(0.9T) ({located}/{nv} located in a tet):")
    say(f"   R {fmt_pct(pct(R), digits=4)}")
    imax = int(np.argmax(R))
    say(f"   max R {R[imax]:.4g} at wall vertex {wv[imax]} x={P[wv[imax]].round(4).tolist()} region {vreg[imax]}")
    say(f"   fraction of wall vertices with R > 2 / 5 / 10 / 20: {np.mean(R > 2):.3f} / {np.mean(R > 5):.3f} / "
        f"{np.mean(R > 10):.3f} / {np.mean(R > 20):.3f}")
    say(f"   native transition (normal-ray transport at slope ln(hgrad) {slope:.4f}): length {fmt_pct(pct(trans_len, (50, 95, 100)))}, "
        f"rows {fmt_pct(pct(trans_rows, (50, 95, 100)), digits=3)}")
    by_r = {}
    for r in regions:
        m = vreg == r
        if m.any():
            by_r[r] = {"vertices": int(m.sum()), "R": pct(R[m], (5, 50, 95, 100)), "transition_rows_p50": float(np.median(trans_rows[m]))}
            say(f"   {r:8s} R p5 {by_r[r]['R']['p5']:.3g} p50 {by_r[r]['R']['p50']:.3g} p95 {by_r[r]['R']['p95']:.3g} "
                f"max {by_r[r]['R']['p100']:.3g}; transition rows p50 {by_r[r]['transition_rows_p50']:.2f}")
    # Volume complexity of the band and of the native transition, per wall vertex (wall frame: normal n, tangential
    # eigen-directions t1, t2 of the composed tangential part). In the band: normal size hn(d), tangential h1, h2. Beyond
    # 0.9T the native transport multiplies ALL sizes by f = 1 + ln(hgrad) s / hn(0.9T); each direction meets the sensor
    # (sampled at x + T n) and keeps the sensor size from there (componentwise in the wall frame: an approximation of the
    # intersection). Complexity counted = excess over the sensor alone.
    vt = WIT_T[wv]
    wt, Vt = np.linalg.eigh(vt)
    t1, t2 = Vt[:, :, 2], Vt[:, :, 1]  # the two largest eigenvalues = tangential (the dropped one is ~0)
    crease_v = ~smooth
    h1 = 1 / np.sqrt(np.maximum(wt[:, 2], 1e-300))
    h2 = 1 / np.sqrt(np.maximum(wt[:, 1], 1e-300))
    S1 = 1 / np.sqrt(np.einsum("ni,nij,nj->n", t1, S_T, t1))
    S2 = 1 / np.sqrt(np.einsum("ni,nij,nj->n", t2, S_T, t2))
    Sn = h_sensor_n
    Rt = np.maximum(S1 / h1, S2 / h2)
    vA = np.zeros(nv)
    for k in range(3):
        np.add.at(vA, vindex[wall[:, k]], area / 3)
    band_c = vA * n_full / (h1 * h2)
    fmax = np.maximum(np.maximum(R, Rt), 1.0)
    fgrid = 1 + (fmax[:, None] - 1) * np.linspace(0, 1, 801)[None, :] ** 2
    hs_n = np.minimum(hn_full * fgrid, Sn[:, None])
    hs_1 = np.minimum(h1[:, None] * fgrid, S1[:, None])
    hs_2 = np.minimum(h2[:, None] * fgrid, S2[:, None])
    excess = 1 / (hs_n * hs_1 * hs_2) - 1 / (Sn * S1 * S2)[:, None]
    trans_c = vA * np.trapz(np.maximum(excess, 0), fgrid, axis=1) * hn_full / slope
    trans_end = (fmax - 1) * hn_full / slope
    m_ok = ~crease_v
    say(f"tangential ratio sensor/composed at the band end Rt: {fmt_pct(pct(Rt[m_ok], (5, 50, 95, 100)), digits=4)}; "
        f"transport ends at s = (max(R, Rt) - 1) hn(0.9T) / ln(hgrad) beyond 0.9T: {fmt_pct(pct(trans_end[m_ok], (5, 50, 95, 100)))} "
        f"(in T: p50 {np.median(trans_end[m_ok])/T:.3g})")
    say(f"volume complexity (smooth wall vertices): band to 0.9T {band_c[m_ok].sum():.5g}, transition excess over the sensor "
        f"{trans_c[m_ok].sum():.5g}, sum {band_c[m_ok].sum() + trans_c[m_ok].sum():.5g} (solver total {h['final']:.6g}, "
        f"sensor-only after gradation 192,876 from run.log)")
    by_c = {}
    for r in regions:
        m = (vreg == r) & m_ok
        by_c[r] = {"band": float(band_c[m].sum()), "transition": float(trans_c[m].sum()),
                   "transport_end_p50": float(np.median(trans_end[m])) if m.any() else None}
    say("   by region (band / transition): " + ", ".join(f"{r} {v['band']:.4g}/{v['transition']:.4g}" for r, v in by_c.items()))
    b_res["volume_complexity_band_transition"] = {"band": float(band_c[m_ok].sum()), "transition": float(trans_c[m_ok].sum()),
                                                  "Rt": pct(Rt[m_ok]), "transport_end": pct(trans_end[m_ok]), "by_region": by_c,
                                                  "crease_vertices_excluded": int(crease_v.sum())}
    b_res.update({"band_end_jump_R": pct(R), "R_max_vertex": {"node": int(wv[imax]), "x": P[wv[imax]].tolist(),
                  "region": vreg[imax]}, "R_fractions(>2,>5,>10,>20)": [float(np.mean(R > t)) for t in (2, 5, 10, 20)],
                  "transition_length": pct(trans_len), "transition_rows": pct(trans_rows), "by_region": by_r,
                  "located_in_tet": located})

    # Discrete gradation of the composed field on the source mesh edges (same formula as the solver audit).
    E = np.concatenate([tets[:, [i, j]] for i, j in ((0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3))])
    E = np.unique(np.sort(E, axis=1), axis=0)
    ratio = np.empty(2 * len(E))
    for s0 in range(0, len(E), 50000):
        e = E[s0:s0 + 50000]
        ratio[2 * s0:2 * s0 + 2 * len(e):2] = transport_ratio(WIT[e[:, 0]], WIT[e[:, 1]], P[e[:, 0]], P[e[:, 1]], slope)
        ratio[2 * s0 + 1:2 * s0 + 2 * len(e):2] = transport_ratio(WIT[e[:, 1]], WIT[e[:, 0]], P[e[:, 1]], P[e[:, 0]], slope)
    bad = ratio > 1 + 1e-5
    say(f"composed nodal gradation audit (re-computed offline): edges {len(E)}, max ratio {ratio.max():.6g}, directed "
        f"edges > 1+1e-5: {int(bad.sum())} (solver run.log: 9477.72 and 104622)")
    edist = np.repeat(np.minimum(dist[E[:, 0]], dist[E[:, 1]]), 2)
    bins = [0, 1e-12, 0.5 * T, 0.9 * T, T, 1.5 * T, 3 * T, 10 * T, np.inf]
    names = ["on wall", "(0,0.5T]", "(0.5T,0.9T]", "(0.9T,T]", "(T,1.5T]", "(1.5T,3T]", "(3T,10T]", ">10T"]
    grad = {}
    for k, nm in enumerate(names):
        lo_, hi_ = bins[k], bins[k + 1]
        m = (edist <= 1e-12) if k == 0 else (edist > lo_) & (edist <= hi_)
        if m.any():
            grad[nm] = {"directed_edges": int(m.sum()), "bad": int(bad[m].sum()), "max_ratio": float(ratio[m].max()),
                        "p95_ratio": float(np.percentile(ratio[m], 95))}
            say(f"   min end distance {nm:12s}: directed edges {m.sum():7d} bad {bad[m].sum():7d} p95 ratio "
                f"{grad[nm]['p95_ratio']:.4g} max {grad[nm]['max_ratio']:.5g}")
    b_res["composed_gradation_audit"] = {"edges": int(len(E)), "max_ratio": float(ratio.max()),
                                         "directed_bad": int(bad.sum()), "by_min_end_distance": grad}
    worst = int(np.argmax(ratio))
    we = E[worst // 2]
    b_res["composed_gradation_audit"]["worst_edge"] = {"nodes": we.tolist(), "x": P[we].tolist(),
                                                       "distances": [float(dist[we[0]]), float(dist[we[1]])]}
    say(f"   worst edge nodes {we.tolist()} distances {dist[we[0]]:.3g}/{dist[we[1]]:.3g} at x={P[we[0]].round(4).tolist()}")

    # BL band counts (structured and complexity form), with the H1 variants.
    tri_w = a_res["composed_witness"]["expected_triangles"] + a_res["crease_band"]["triangles"]
    vert_w = tri_w / 2
    rows_band = n_full
    rows_tr = float(np.median(trans_rows))
    band = {"wall_triangles_used": tri_w, "wall_vertices_used": vert_w, "rows_to_full": rows_band,
            "transition_rows_p50": rows_tr,
            "points_band": vert_w * rows_band, "tets_band": 3 * tri_w * rows_band,
            "points_band_plus_transition": vert_w * (rows_band + rows_tr),
            "tets_band_plus_transition": 3 * tri_w * (rows_band + rows_tr),
            "points_band_final_h0": vert_w * n_T_final, "tets_band_final_h0": 3 * tri_w * n_T_final}
    b_res["bl_band_counts"] = band
    say(f"BL band (structured: points = wall vertices x rows, tets = 3 x wall triangles x rows; wall = composed H1 + crease band "
        f"{tri_w:.6g} triangles): points {band['points_band']:.4g}, tets {band['tets_band']:.4g}; with the median transition "
        f"({rows_tr:.2f} rows): points {band['points_band_plus_transition']:.4g}, tets {band['tets_band_plus_transition']:.4g}; "
        f"final h0: points {band['points_band_final_h0']:.4g}, tets {band['tets_band_final_h0']:.4g}")
    results["b_H2_normal"] = b_res

    # ================= c. TE base and wake
    say("")
    say("== c. TE base and wake")
    base = region == "te_base"
    c_res = {"faces": int(base.sum()), "area": float(area[base].sum())}
    bv = np.unique(wall[base])
    ybins = np.linspace(0, span, 21)
    Hs = []
    for k in range(20):
        m = (P[bv, 1] >= ybins[k]) & (P[bv, 1] < ybins[k + 1])
        if m.sum() >= 2:
            Hs.append((0.5 * (ybins[k] + ybins[k + 1]), float(np.ptp(P[bv[m], 2])), float(P[bv[m], 0].mean()),
                       float(P[bv[m], 2].mean())))
    Hs = np.array(Hs)
    c_res["base_height_by_station(y,H,x,zmid)"] = Hs.tolist()
    say(f"TE base: {base.sum()} faces, area {area[base].sum():.4g}, {len(bv)} vertices; base height H: "
        f"root {Hs[0,1]:.4g} mid {Hs[len(Hs)//2,1]:.4g} outboard {Hs[-1,1]:.4g} (in units of stage h0: "
        f"{Hs[0,1]/h0:.0f} / {Hs[len(Hs)//2,1]/h0:.0f} / {Hs[-1,1]/h0:.0f})")
    # Sizes on the base: across (z) and along (y) from the composed witness at base vertices.
    zdir = np.tile([0, 0, 1.0], (len(bv), 1))
    ydir = np.tile([0, 1.0, 0], (len(bv), 1))
    h_z = 1 / np.sqrt(np.einsum("ni,nij,nj->n", zdir, WIT[bv], zdir))
    h_y = 1 / np.sqrt(np.einsum("ni,nij,nj->n", ydir, WIT[bv], ydir))
    hs_z = 1 / np.sqrt(np.einsum("ni,nij,nj->n", zdir, SEL[bv], zdir))
    c_res.update({"witness_size_across_z": pct(h_z, (0, 50, 100)), "witness_size_along_y": pct(h_y, (0, 50, 100)),
                  "sensor_size_across_z": pct(hs_z, (0, 50, 100))})
    say(f"base vertices, composed size across (z) {fmt_pct(pct(h_z, (0, 50, 100)))}; along (y) {fmt_pct(pct(h_y, (0, 50, 100)))}; "
        f"sensor across {fmt_pct(pct(hs_z, (0, 50, 100)))}")
    Hmid = Hs[:, 1]
    rows_base = 2 * np.log(1 + slope * (Hmid / 2) / h0) / slope
    h_mid = h0 + slope * Hmid / 2
    rows_base_f = 2 * np.log(1 + slope * (Hmid / 2) / FINAL_H0) / slope
    c_res.update({"rows_across_base_D1(stage)": pct(rows_base, (0, 50, 100)), "size_at_mid_base_D1": pct(h_mid, (0, 50, 100)),
                  "rows_across_base_D1(final)": pct(rows_base_f, (0, 50, 100))})
    say(f"D1 crease bands of the two TE edges meet at mid-base: across size there h0 + ln(hgrad) H/2 = "
        f"{fmt_pct(pct(h_mid, (0, 50, 100)))}; rows across the base (stage) {fmt_pct(pct(rows_base, (0, 50, 100)), digits=3)}; "
        f"(final h0) {fmt_pct(pct(rows_base_f, (0, 50, 100)), digits=3)}")
    # Base BL normal = +x: the first row of the base is h0 in x; the upper/lower first rows are h0 in z: corner overlap.
    # Wake block nodes.
    yq = P[:, 1]
    bidx = np.clip(np.searchsorted(Hs[:, 0], yq), 0, len(Hs) - 1)
    xte_y = np.interp(yq, Hs[:, 0], Hs[:, 2])
    zte_y = np.interp(yq, Hs[:, 0], Hs[:, 3])
    H_y = np.interp(yq, Hs[:, 0], Hs[:, 1])
    wake = np.flatnonzero((P[:, 0] > xte_y) & (np.abs(P[:, 2] - zte_y) < 2 * H_y + 0.5 * T) & (dist <= 3 * T)
                          & (yq > 0) & (yq < 0.98 * span))
    c_res["wake_nodes"] = int(len(wake))
    if len(wake):
        w_, V_ = np.linalg.eigh(WIT[wake])
        hmin = 1 / np.sqrt(w_[:, -1])
        hmax = 1 / np.sqrt(w_[:, 0])
        align_x = np.abs(V_[:, 0, -1])
        # mean incident edge length of the wake nodes
        el = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1)
        s_len = np.bincount(E.ravel(), weights=np.repeat(el, 2), minlength=len(P))
        cnt = np.bincount(E.ravel(), minlength=len(P))
        mean_edge = s_len / np.maximum(cnt, 1)
        under = mean_edge[wake] / hmin
        c_res.update({"wake_h_min": pct(hmin, (0, 50, 100)), "wake_h_max": pct(hmax, (0, 50, 100)),
                      "wake_anisotropy": pct(hmax / hmin, (50, 95, 100)), "wake_smallest_size_alignment_with_x":
                      pct(align_x, (5, 50, 95)), "wake_source_edge_over_hmin": pct(under, (5, 50, 95, 100))})
        say(f"wake block ({len(wake)} source nodes behind the base, |z - z_TE| < 2H + T/2, d <= 3T): h_min "
            f"{fmt_pct(pct(hmin, (0, 50, 100)))}; anisotropy p50/p95 {np.median(hmax/hmin):.3g}/{np.percentile(hmax/hmin, 95):.3g}; "
            f"|e_min . x| p50 {np.median(align_x):.3f}; source edge / h_min p50 {np.median(under):.3g} max {under.max():.3g}")
        # conflicting demands: base BL normal (x) and upper/lower BL normals (z) both at h0-level in the corner region
        both = np.mean((1 / np.sqrt(np.einsum("i,nij,j->n", np.array([1.0, 0, 0]), WIT[wake], np.array([1.0, 0, 0])))
                        < 10 * h0) & (1 / np.sqrt(np.einsum("i,nij,j->n", np.array([0, 0, 1.0]), WIT[wake],
                                                            np.array([0, 0, 1.0]))) < 10 * h0))
        c_res["wake_fraction_fine_in_both_x_and_z(<10h0)"] = float(both)
        say(f"   fraction of wake nodes fine (< 10 h0) in both x and z: {both:.3f}")
    results["c_TE_base_wake"] = c_res

    # ================= d. totals and memory
    say("")
    say("== d. totals and memory (build-701 receipts)")

    def peaks(run):
        best = {}
        for k in range(6):
            pth = os.path.join(N, "GB3", "run_" + run, "rank_output", "1", f"rank.{k}", "stdout")
            for line in open(pth, errors="replace"):
                m = re.search(r"\brank=(\d+) ranks=6", line)
                if not m:
                    continue
                vals = [int(v) for v in re.findall(r"process_peak_rss=(\d+)", line)]
                if vals:
                    r = int(m.group(1))
                    best[r] = max(best.get(r, 0), max(vals))
        return sum(best.values()), best

    runs = {"GAB2B": 371184, "GCB2B": 545708}
    pk = {r: peaks(r) for r in runs}
    (p1, _), (p2, _) = pk["GAB2B"], pk["GCB2B"]
    c1, c2 = runs["GAB2B"], runs["GCB2B"]
    marginal = (p2 - p1) / (c2 - c1)
    fixed = p1 - marginal * c1
    s1 = json.load(open(os.path.join(N, "GB3", "G5", "build701", "S1", "trial1", "run_receipt.json")))
    ev = s1["events"][0]
    pts_per_c = ev["actual_mesh_counts"]["points"] / 50000
    cells_per_c = ev["actual_mesh_counts"]["cells"] / 50000
    full_job = ev["job_peak_rss_bytes"]
    C0 = h["final"]
    est_pts, est_cells = C0 * pts_per_c, C0 * cells_per_c
    mem_est = fixed + marginal * est_cells
    max_cells = (JOB_CAP_BYTES - fixed) / marginal
    d_res = {"frozen_volume_701_peak_sum_bytes": {r: pk[r][0] for r in runs}, "frozen_volume_701_cells": runs,
             "marginal_bytes_per_cell": marginal, "fixed_bytes": fixed,
             "full_workflow_S1_701": {"job_peak_bytes": full_job, "points": ev["actual_mesh_counts"]["points"],
                                      "cells": ev["actual_mesh_counts"]["cells"], "complexity": 50000,
                                      "bytes_per_cell_average": full_job / ev["actual_mesh_counts"]["cells"]},
             "points_per_complexity": pts_per_c, "cells_per_complexity": cells_per_c,
             "stage0_complexity": C0, "stage0_points_est": est_pts, "stage0_cells_est": est_cells,
             "stage0_memory_est_bytes": mem_est, "job_cap_bytes": JOB_CAP_BYTES, "cells_under_cap": max_cells}
    say(f"build-701 frozen-volume peak sums: {pk['GAB2B'][0]} B at {c1} cells, {pk['GCB2B'][0]} B at {c2} cells -> "
        f"marginal {marginal:.0f} B/cell, fixed {fixed/2**20:.0f} MiB")
    say(f"build-701 full workflow S1 event 1: job peak {full_job} B, {ev['actual_mesh_counts']['points']} points, "
        f"{ev['actual_mesh_counts']['cells']} cells at complexity 50,000 -> {pts_per_c:.3f} points and {cells_per_c:.3f} "
        f"cells per unit complexity; {full_job/ev['actual_mesh_counts']['cells']:.0f} B/cell average")
    say(f"stage 0 (complexity {C0:.6g}): expected points {est_pts:.4g}, cells {est_cells:.4g}; memory "
        f"{mem_est/2**20:.0f} MiB vs cap 19,073 MiB (x{mem_est/JOB_CAP_BYTES:.2f}); cells that fit under the cap "
        f"{max_cells:.4g} (complexity {max_cells/cells_per_c:.4g})")
    # Structured alternative: BL band + outer region from the sensor-only complexity of the solver log.
    sensor_only = 192876.0  # "Sensor-only donor complexity after gradation" (441 run.log line 236)
    alt_cells = band["tets_band_plus_transition"] + sensor_only * cells_per_c
    alt_pts = band["points_band_plus_transition"] + sensor_only * pts_per_c
    alt_mem = fixed + marginal * alt_cells
    d_res.update({"structured_alternative": {"cells": alt_cells, "points": alt_pts, "memory_bytes": alt_mem,
                                             "sensor_only_complexity_from_log": sensor_only}})
    say(f"structured alternative (BL band + transition as columns, outer region from the sensor-only complexity "
        f"{sensor_only:.0f}): points {alt_pts:.4g}, cells {alt_cells:.4g}, memory {alt_mem/2**20:.0f} MiB "
        f"(x{alt_mem/JOB_CAP_BYTES:.2f} the cap)")
    fin_cells = band["tets_band_final_h0"] + sensor_only * cells_per_c
    d_res["final_h0_structured_cells"] = fin_cells
    d_res["final_h0_memory_bytes"] = fixed + marginal * fin_cells
    say(f"final h0 {FINAL_H0:g} (same wall, {n_T_final:.1f} rows): cells {fin_cells:.4g}, memory "
        f"{(fixed + marginal*fin_cells)/2**20:.0f} MiB (x{(fixed + marginal*fin_cells)/JOB_CAP_BYTES:.2f} the cap)")
    results["d_totals_memory"] = d_res
    results["seconds"] = time.time() - started
    say(f"\nseconds {results['seconds']:.1f}")

    with open(os.path.join(HERE, "results.txt"), "w") as f:
        f.write("\n".join(out_lines) + "\n")
    with open(os.path.join(HERE, "results.json"), "w") as f:
        json.dump(results, f, indent=1, default=lambda o: o.tolist() if hasattr(o, "tolist") else str(o))


if __name__ == "__main__":
    main()
