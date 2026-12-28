"""Restore boundary bindings for untouched physical faces of the larger test cavity."""
from pathlib import Path
import shutil
import numpy as np
from stars import sidecar
from supports import atlas

assert __debug__
source = Path("prebl.bin")
_, nodes, cells = sidecar(source)
skin, _ = atlas(source,nodes,cells)
out = Path("vol6p")
out.mkdir()
for name in ("aft.dat","proposals.dat"):
    shutil.copyfile(Path("vol6")/name,out/name)
for name in ("m6_rim.inc","m6_rim_build.py"):
    shutil.copyfile(Path("vol7")/name,out/name)

with (out/"aft.dat").open() as f:
    nv,nc,nf,ng,_ = map(int,next(f).split())
    vertices = {int(next(f).split()[0]) for _ in range(nv)}
    tets = [list(map(int,next(f).split())) for _ in range(nc)]
    for _ in range(nf+ng):
        next(f)
    count,*labels = map(int,next(f).split())
    assert len(labels)==count and not f.read().strip()
with (out/"proposals.dat").open() as f:
    assert int(next(f))==1
    _,_,n,*_ = map(int,next(f).split())
    star = {tuple(sorted(map(int,next(f).split()))) for _ in range(n)}

fixed,active = set(),set()
for tet in tets:
    ids = tet[1:5]
    for j in range(4):
        if not (tet[5] >> j & 1):
            continue
        face = set(ids)-{ids[j]}
        if tet[6+j] in labels:
            active |= face
        elif tuple(sorted(ids)) in star:
            fixed |= face
missing = sorted(fixed-active)
assert missing and set(missing) <= vertices
rows = skin[np.searchsorted(skin["id"],missing)]
assert np.array_equal(rows["id"],missing)
with (out/"fixed.dat").open("x") as f:
    print(len(missing),file=f)
    for p in rows:
        print(int(p["id"]),int(p["feature"]),int(p["version"]),int(p["dim"]),
              *map(float,p["uv"]), *map(float,p["xyz"]),file=f)
print((out/"fixed.dat").read_text())
reader = """
  std::ifstream fixed("fixed.dat");
  fixed.exceptions(std::ios::badbit | std::ios::failbit);
  size_t records = 0;
  fixed >> records;
  Require(records > 0 && records <= nv, "fixed rows");
  for (size_t i = 0; i < records; ++i) {
    BoundaryPoint p{};
    auto& x = p.node.p;
    auto& b = p.binding;
    fixed >> p.node.id >> b.feature >> b.version >> b.dimension >> b.u >> b.v >> x.x >> x.y >> x.z;
    auto orig = vertices.at(p.node.id).first;
    Require(x.x == orig.x && x.y == orig.y && x.z == orig.z, "fixed point coordinates");
    Require(b.dimension <= 2 && g.points.emplace(p.node.id,p).second, "unexpected binding");
  }
"""
builder = Path("vol7/build.py").read_text()
site = "settings = {"
assert builder.count(site)==1
(out/"build.py").write_text(builder.replace(site,site+'\n    "  CoreOptions o;": '+repr(reader+"  CoreOptions o;")+","))
