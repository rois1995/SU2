"""Generate the private spatial search without changing forward projection or UV sampling."""
from pathlib import Path
import hashlib

def replace(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

def apply(unit):
    assert hashlib.sha256(unit.encode()).hexdigest()=='40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c'
    unit=replace(unit,'struct VertexRecord {',Path('bucket.inc').read_text()+'\nstruct VertexRecord {')
    unit=replace(unit,'std::map<uint64_t, std::vector<uint32_t>> grid;', 'std::map<uint64_t, WallBucket> grid;')
    unit=replace(unit,'grid[cell_key(ix, iy, iz)].push_back(uint32_t(i));\n  }',
                 '''grid[cell_key(ix, iy, iz)].ids.push_back(uint32_t(i));
  }
  for (auto& entry : grid) {
    auto& bucket = entry.second;
    bucket.Build(tri_boxes, 0, bucket.ids.size());
  }''')
    a=unit.index('            for (uint32_t ti : it->second) {')
    b=unit.index('\n          }\n      const double dx_lo',a)
    return unit[:a]+ '            it->second.Nearest(q, tri_boxes, mesh_tris, best_d2, best_ti);'+unit[b:]
