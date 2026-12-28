"""Independent exact S -> M counterexample for the six edits. Use the same point on the seventh."""
from fractions import Fraction as F
from math import sqrt
from pathlib import Path
from nets import Q, chunks, deboor, mix

# Only a locator, from the first row of ../m6free/inverse.log in the evidence directory.
locator = (0.69173157039806032, 1.1975661142049685, 0.0017256615621122381)
tol = F(1, 10000)


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def d2(a, b):
    d = sub(a, b)
    return dot(d, d)


def segment(p, a, b):
    e = sub(b, a)
    if not dot(e, e):
        return d2(p, a)
    t = dot(sub(p, a), e) / dot(e, e)
    return d2(p, mix(a, b, max(0, min(1, t))))


def triangle(p, a, b, c):
    u, v, w = sub(b, a), sub(c, a), sub(p, a)
    uu, uv, vv, uw, vw = dot(u, u), dot(u, v), dot(v, v), dot(u, w), dot(v, w)
    det = uu * vv - uv * uv
    assert det > 0
    s, t = (vv * uw - uv * vw) / det, (uu * vw - uv * uw) / det
    if 0 <= s and 0 <= t and s + t <= 1:
        return dot(w, w) - s * uw - t * vw
    return min(segment(p, a, b), segment(p, b, c), segment(p, c, a))


def face1():
    lines = Path("charts.txt").read_text().splitlines()
    i = next(i for i, s in enumerate(lines) if s.startswith("face 1 "))
    assert lines[i + 1] == "spline 5 5 12 6"
    u, v, p = [[F(float(x)) for x in line.split()[1:]] for line in lines[i + 2:i + 5]]
    return u, v, chunks(chunks(p, 3), 6)


def evaluate(u, v, net, x, y):
    return deboor(u, [deboor(v, row, y) for row in net], x)


def locate(u, v, net):
    args = list(map(float, u)), list(map(float, v)), [[tuple(map(float, p)) for p in row] for row in net]
    x, y = 0., 0.
    for i in range(26):
        step = 2.0**(-i)
        candidates = ((x + j * step, y + k * step) for j in range(-9, 10) for k in range(-9, 10))
        x, y = min(((a, b) for a, b in candidates if u[0] < a < u[-1] and v[0] < b < v[-1]),
                   key=lambda ab: d2(locator, evaluate(*args, *ab)))
    return F(x), F(y)


def inside(x, y):
    lines = Path("nets.txt").read_text().splitlines()
    i = 1 + 7 * int(lines[0].split()[-1])
    face, n, band, _ = map(int, lines[i].split())
    assert face == 1 and n > 0
    ring = [tuple(F(int(a), Q) for a in line.split()) for line in lines[i + 1:i + 1 + n]]
    turns = 0
    closest = F(10000)
    for a, b in zip(ring, ring[1:] + ring[:1]):
        closest = min(closest, segment((x, y), a, b))
        if (a[1] > y) != (b[1] > y):
            crossing = a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1])
            if crossing > x:
                turns += 1 if b[1] > a[1] else -1
    assert turns == 1 and closest > 2 * F(band + 128, Q)**2
    print(f"face=1 u={x} v={y} winding={turns} nearest_ring_uv={sqrt(closest):.9f}")


def nearest(path, point):
    lines = Path(path).read_text().splitlines()
    assert len(lines) == 15833
    # A rejected box has one coordinate interval more than 2*tol from the point.
    lo, hi = [[p + t * tol for p in point] for t in (-2, 2)]
    best = (4 * tol**2, None)
    considered = 0
    for i, line in enumerate(lines):
        tri = chunks([F(float(x)) for x in line.split()], 3)
        assert len(tri) == 3
        if any(max(xs) < l or min(xs) > h for xs, l, h in zip(zip(*tri), lo, hi)):
            continue
        considered += 1
        value = triangle(point, *tri)
        if value < best[0]:
            best = (value, i)
    d, index = best
    assert index is not None
    print(f"{path} checked={len(lines)} exact_triangles={considered} best={index} mm={1000*sqrt(d):.12f}")
    return best


if __name__ == "__main__":
    chart = face1()
    x, y = locate(*chart)
    inside(x, y)
    point = evaluate(*chart, x, y)
    print("OCCT_polynomial_xyz_m", *map(float, point))
    d, i = nearest("m6free/changed.dat", point)
    assert i == 7380 and d > F(1002, 10**7)**2 > tol**2
    assert nearest("m6free/witness/changed.dat", point)[0] < tol**2
    print("strict_violation_six=1 same_point_within_seven=1")
