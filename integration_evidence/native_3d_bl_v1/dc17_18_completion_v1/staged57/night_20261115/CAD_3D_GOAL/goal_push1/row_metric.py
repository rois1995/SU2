"""Install a private in-order quality audit in the two indexed growth drivers."""
from pathlib import Path

def instrument(code):
    def before(anchor,extra):
        nonlocal code
        assert code.count(anchor)==1,anchor
        code=code.replace(anchor,extra+anchor)
    before("  std::vector<Vertex> nodes;", """  struct Source {
    uint32_t face;
    uint8_t layer, columns;
  };
  std::vector<Source> labels;
  std::vector<Tensor> sensor;
""")
    before("  auto emit = [&](const BLExtrudedTet& et,", """  study::interior.sensor.resize(nv);
  for (size_t v=0; v<nv; ++v)
    if (wall_sensor[v]) study::interior.sensor[v]=*wall_sensor[v];

""")
    before("    if (study::interior.Add(oc,et,top_point_id_base))", """    uint8_t slots=0;
    for (unsigned j=0; j<4; ++j) {
      unsigned index=0;
      while (index<3 && t[index]!=column[j]) ++index;
      if ((index==3 && column[j]!=UINT32_MAX) || (index<3 && !wall_sensor[column[j]]))
        throw std::runtime_error("Missing column sensor at emission");
      slots|=uint8_t(index<<(2*j));
    }
    study::interior.labels.push_back({et.wall_tri,et.layer_id,slots});
""")
    before('static void receipt(World& world,const char* stage,double start)',Path("row.inc").read_text())
    before('    const auto audit=bl::VerifyBLFirstHeights(','''    bl::study::CheckLayers(workers.rank,wall,frame,specs,records,working);
    decltype(records.labels)().swap(records.labels);
    decltype(records.sensor)().swap(records.sensor);
    receipt(workers,"rows",start);
''')
    return code


def verify(check):
    import numpy as np
    import re
    # The independent evaluator checks connectivity and positions before calling this comparison.
    ranks=dict(re.findall(r"^ROW_CELLS rank=(\d+) count=(\d+)$",Path("run.log").read_text(),re.M))
    assert set(ranks)==set("012345") and sum(map(int,ranks.values()))==len(check)
    rows=[]
    for r in sorted(ranks):
        with Path(f"rows-{r}.csv").open() as stream:
            assert stream.readline().strip()=="id,panel,layer,shape,L,axial,margin,longest"
            if stream.tell()==Path(stream.name).stat().st_size:
                continue
            block=np.loadtxt(stream,delimiter=",",ndmin=2)
            assert block.shape[1]==8 and np.all(block[:,0]<2**53)
            assert np.array_equal(block[:,3],block[:,6]<1.)
            assert np.array_equal(block[:,4],block[:,7]>1.8)
            assert np.all(block[:,5]<=block[:,4]) and np.all(block[:,3]+block[:,4]>0)
            rows.append(block[:,:6].astype(np.int64))
    rows=np.vstack(rows) if rows else np.empty((0,6),dtype=np.int64)
    rows=rows[rows[:,0].argsort()]
    assert np.all(rows[1:,0]>rows[:-1,0])
    axial=rows[:,5].astype(bool)
    print("SU2 emitted, failing, axial, first failure and first axial",len(check),len(rows),axial.sum(),
          rows[:1].tolist(),rows[axial][:1].tolist())
    # Compare every failed ID, parent, layer and gate, including places where shape and length both fail.
    ref=np.vstack(check.differences) if check.differences else np.empty((0,5),dtype=np.int64)
    if not np.array_equal(ref,rows[:,:5]):
        common=min(len(rows),len(ref))
        different=np.flatnonzero((ref[:common]!=rows[:common,:5]).any(axis=1))
        i=different[0] if len(different) else common
        print("first difference",ref[i:i+1],rows[i:i+1])
        raise AssertionError("C++ and independent row measures differ")
    print("row agreement",len(check),len(ref))


class Census:
    def __init__(self):
        self.differences=[]
        self.size=0

    def __len__(self):
        return self.size

    def add(self,cells,faces,k,bad):
        import numpy as np
        mask=bad.any(axis=1)
        if mask.any():
            self.differences.append(np.column_stack((cells["id"][mask].astype(np.int64),faces[mask],
                         np.full(mask.sum(),k),bad[mask,:2].any(axis=1),bad[mask,2])))
        self.size+=len(cells)
