"""Independent M6 check. Exact polynomial conversion for these eight OCCT charts only."""
from bisect import bisect_right
from fractions import Fraction as F
from hashlib import sha256
from pathlib import Path
from math import ceil

if not __debug__:
    raise RuntimeError("Run with checks enabled")

Q = 1 << 40
D = 5


def mix(a, b, t):
    return tuple(x + t * (y - x) for x, y in zip(a, b))


def blend(points, t):
    return [mix(a, b, t) for a, b in zip(points, points[1:])]


def distance(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def deboor(k, p, x):
    r = bisect_right(k, x) - 1
    v = p[r - D:r + 1]
    for h in range(D):
        v = [mix(a, b, (x - k[i]) / (k[i + D - h] - k[i]))
             for i, (a, b) in enumerate(zip(v, v[1:]), r - D + 1 + h)]
    return v[0]


def spans(knots, poles):
    """Raise every interior multiplicity to D, compare each span against the input spline."""
    k, p = knots[:], list(poles)
    assert len(k) == len(p) + D + 1 and k == sorted(k)
    breaks = sorted(set(k))
    assert k.count(k[0]) == k.count(k[-1]) == D + 1
    for x in breaks[1:-1]:
        assert k.count(x) <= D
        while (s := k.count(x)) < D:
            r = bisect_right(k, x) - 1
            q = [mix(p[i - 1], p[i], (x - k[i]) / (k[i + D] - k[i]))
                 for i in range(r - D + 1, r - s + 1)]
            p = p[:r - D + 1] + q + p[r - s:]
            k.insert(r + 1, x)
    assert len(p) == (len(breaks) - 1) * D + 1
    for i, (a, b) in enumerate(zip(breaks, breaks[1:])):
        q = p[i * D:i * D + D + 1]
        z = q
        for _ in range(D):
            z = blend(z, F(1, 3))
        assert z[0] == deboor(knots, poles, (2 * a + b) / 3)
        yield a, b, q


def chunks(values, count):
    assert len(values) % count == 0
    return [tuple(values[i:i + count]) for i in range(0, len(values), count)]


def tensor(u, v, p):
    rows = [list(spans(v, row)) for row in p]
    for vs in zip(*rows):
        c, d = vs[0][:2]
        columns = [list(spans(u, col)) for col in zip(*(s[2] for s in vs))]
        for us in zip(*columns):
            a, b = us[0][:2]
            yield (a, b, c, d), list(zip(*(s[2] for s in us)))


def flat(q, error):
    # Convex hull of the difference from the degree-elevated chord.
    if all(distance(p, mix(q[0], q[-1], F(i, D))) <= error for i, p in enumerate(q)):
        yield q[0]
        return
    levels = [q]
    for _ in range(D):
        levels.append(blend(levels[-1], F(1, 2)))
    yield from flat([z[0] for z in levels], error)
    yield from flat([z[-1] for z in reversed(levels)], error)


def rectangle(polylines, u, v, patches):
    # The long surfaces have 4 sides, possibly split into 2 collinear pieces.
    corners = [(u[-1], v[0]), (u[-1], v[-1]), (u[0], v[-1]), (u[0], v[0])]
    eps = F(1, 10**9)
    i = 0
    for pts in polylines:
        assert len(pts) == 2 and i < 4
        a, b = corners[i], corners[(i + 1) % 4]
        j = i % 2
        assert all(abs(p[j] - a[j]) <= eps for p in pts)
        t0, t1 = [(p[1 - j] - a[1 - j]) / (b[1 - j] - a[1 - j]) for p in pts]
        assert t0 < t1
        if distance(pts[-1], b) <= eps:
            i += 1
        else:
            assert 0 < t1 < 1
    assert i == 4 and distance(polylines[0][0], corners[0]) <= eps
    for (a, b, c, d), net in patches:
        for curves, size in [(net, d - c), (zip(*net), b - a)]:
            for row in curves:
                assert all(D * distance(s, t) <= size / 100 for s, t in zip(row, row[1:]))


def plane_chart(plane, lines, guard):
    origin, ux, vy = chunks(plane, 3)

    def evaluate(p):
        return tuple(o + p[0] * x + p[1] * y for o, x, y in zip(origin, ux, vy))

    if not guard:
        assert len(lines) == 4 and all(len(e) == 2 for e in lines)
        q = [e[0] for e in lines]
        for i, p in enumerate(q):
            a, b = q[i-2], q[i-1]
            assert (b[0]-a[0]) * (p[1]-a[1]) > (b[1]-a[1]) * (p[0]-a[0])
        box = (0, 1, 0, 1)
    else:
        xs, ys = zip(*(p for line in lines for p in line))
        a, b = min(xs) - guard, max(xs) + guard
        c, d = min(ys) - guard, max(ys) + guard
        box = (a, b, c, d)
        q = [(a, c), (b, c), (b, d), (a, d)]
    net = []
    for i in range(D + 1):
        a, b = mix(q[0], q[1], F(i, D)), mix(q[3], q[2], F(i, D))
        net.append([evaluate(mix(a, b, F(j, D))) for j in range(D + 1)])
    return [(box, net)]


def emit(lines, dst, face):
    def read(name):
        tag, *items = lines.pop(0).split()
        assert name == tag
        return [F(float(x)) for x in items]

    assert read("face")[:2] == [face, 0]
    planar = face in (6, 7)
    if planar:
        plane = read("plane")
    else:
        du, dv, nu, nv = read("spline")
        assert du == dv == D
        u, v = read("u"), read("v")
        p = chunks(chunks(read("p"), 3), int(nv))
        assert len(p) == nu
        patches = list(tensor(u, v, p))
    assert not read("wire")
    guard = {1: F(4, 10**5), 4: F(4, 10**5), 7: F(1, 10**7)}.get(face, F())
    wire = []
    while lines and lines[0].startswith("edge "):
        _, orientation, a, b, _ = read("edge")
        assert orientation == 0 and a < b
        if lines[0].startswith("line "):
            x, y, dx, dy = read("line")
            wire.append([(x + t * dx, y + t * dy) for t in (a, b)])
        else:
            deg, n = read("curve")
            t, c = read("t"), chunks(read("c"), 2)
            assert deg == D and n == len(c) and a == t[0] and b == t[-1] and guard > 0
            wire.append([point for _, _, q in spans(t, c) for point in flat(q, guard / 4)] + [c[-1]])
    gap = max(distance(e[-1], wire[(i + 1) % len(wire)][0]) for i, e in enumerate(wire))
    assert gap <= (guard or F(1, 10**10)), (face, float(gap))
    if planar:
        patches = plane_chart(plane, wire, guard)
    elif not guard:
        rectangle(wire, u, v, patches)
    ring = [p for e in wire for p in e] if guard else []
    if ring and not planar:
        assert all(u[0]+guard < x < u[-1]-guard and v[0]+guard < y < v[-1]-guard for x, y in ring)
    print(face, len(ring), ceil(Q * guard), len(patches), file=dst)
    for p in ring:
        print(*(round(Q * x) for x in p), file=dst)
    for box, net in patches:
        print(*(round(Q * x) for x in box), file=dst)
        assert len(net) == 6 and all(len(row) == 6 for row in net)
        for row in net:
            print(*(round(Q * x) for p in row for x in p), file=dst)
    print(f"face={face} spans={len(patches)} ring={len(ring)} gap_uv={float(gap):.6g} guard_uv={float(guard):.6g}")


if __name__ == "__main__":
    raw = Path("charts.txt").read_bytes()
    assert sha256(raw).hexdigest() == "92c0fbfafa47b02cdffa173ccc9e45a9d434d2f429ce7996f0aa75937f8760ab"
    lines = raw.decode("ascii").splitlines()
    with Path("nets.txt").open("w") as dst:
        for face in range(8):
            emit(lines, dst, face)
        assert not lines
