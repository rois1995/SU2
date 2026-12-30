"""Apply the live observer to pinned sources, then route the measured stars for redistribution."""
import os
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
root=Path.cwd()
src=Path(sys.argv[1]).resolve()/'Common/src/adaptation'
case=Path(sys.argv[2]).resolve()
sys.path.insert(0,str(case))
os.chdir(case)
from paired import stage,replacement
from sections import overlay
def insert(text,a,b):
    return replacement(text,a,b+'\n'+a)
def read(name):return Path(name).read_text()
bl=read(src/'native_local/CNativeLocalBL3D.cpp')
rows=read(src/'native_local/CNativeLocalBLRows.inc')
obs=read('observe.py')
assert sha256(obs.encode()).hexdigest()=='eb55695b377d1943a0723f8c475270a7e7989c3d7765c779727c61f0b9cf72b1'
exec(obs[obs.index('# Keep before,'):obs.index('assert bl.count')])
_,_,bl,rows=overlay('void AuditExterior(','''        const auto sampled = bl::BuildBLWallFrame(wall, specs, samples);
    bl::AuditExterior(outer_cells, workers.rank, "outer-after-" + event);
    extrusion = {};''',stage(bl),rows,insert)
for name,text in [('bl',bl),('rows',rows)]:
    signature=sha256(text.encode()).hexdigest()
    assert name+' '+signature in read('template.log').splitlines(),(name,signature)
os.chdir(root)
bl=insert(bl,'#include <fstream>','#include <sstream>')
bl=insert(bl,'#include "../../../include/adaptation/CNativeLocalBL3D.hpp"','#include "../../../include/adaptation/CNativeMetric3D.hpp"')
bl=insert(bl,'#include "CNativeLocalBLRows.inc"','namespace { namespace front { Eigen::Matrix3d MatrixOf(const Tensor&); } }')
bl=insert(bl,'#include "CNativeLocalBLMerge.inc"',read('run.inc'))
bl=insert(bl,'  unsigned j, n;','  Vec3 axis;')
bl=replacement(bl,'study::Ray{j,arc.intervals,{},0.,{}}',
               'study::Ray{phase.sites.at(arc.PointId(j)).normal,j,arc.intervals,{},0.,{}}')
bl=insert(bl,'    std::ofstream phases("growth-" + tag + ".csv");','''    std::ofstream witness("obstacles-" + tag + ".bin",std::ios::binary);
    witness.exceptions(std::ios::failbit | std::ios::badbit);''')
bl=insert(bl,'      record(layer,retry,"corrected",du);',read('obstacles.inc'))
bl=insert(bl,'    std::ofstream witness("obstacles-" + tag + ".bin",std::ios::binary);','''    std::ofstream slab;
    if (world.rank == 0) {
      slab.exceptions(std::ios::failbit | std::ios::badbit);
      slab.open("slabs.csv");
      slab.precision(17);
    }''')
trigger='        if (!AdvanceTriangle(t, layer, order, height_so_far, actual_step, bot, top, act, layer_tets, cnt)) {'
bl=replacement(bl,trigger,trigger+'\n'+read('slab.inc'))
bl=insert(bl,'  phases.close();','  witness.close();\n  if (world.rank == 0) slab.close();')
rows=insert(rows,'struct Failure {',read('equilibrium.inc'))
rows=insert(rows,'struct Failure {',read('station.inc'))
rows=insert(rows,'  std::vector<uint8_t> causes;',read('route.inc'))
rows=insert(rows,'  rows::census.Start(wall,frame,extrusion,world.rank);',
            '  rows::census.stations.Init(wall.coords.size(),specs);')
rows=insert(rows,'    const auto& v = row.cell.v;\n    if (!row.sensor_present', '''    if (phase == Route) {
      Support(row,k,panel,corner,step,strip);
      return;
    }
    if (k) {
      const auto& t = wall->triangles.at(panel);
      for (unsigned j = 0; j < 4; ++j)
        if (corner[j] < 3) stations.See(*wall,*frame,*extrusion,t[corner[j]],row.cell.v[j]);
    }
    if (phase == Seed && middle)
      added.push_back({row.cell.id,row.sensor,panel,k,uint8_t(middle),corner,axis,step});''')
rows=insert(rows,'    Failure r{};', '''    if (phase == Seed) for (const auto& node : v) stars.needed.insert(node.id);''')
rows=insert(rows,'    for (const auto& source : extrusion->local_rows)',read('reinsert.inc'))
rows=insert(rows,'    data.close();','    if (phase == Route) return;')
rows=replacement(rows,'          if (t.*member != original[k]', '          if (phase == Seed && t.*member != original[k]')
Path('grow.cpp').write_text(bl)
Path('CNativeLocalBLRows.inc').write_text(rows)
cad=read(src/'CNativeCADReference3D.cpp')
cad=insert(cad,'  AssociateReference(*reference, facets, *attachment, stats, 0, 1);','''  int rank, size;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &size);''')
cad=replacement(cad,'  AssociateReference(*reference, facets, *attachment, stats, 0, 1);',
                '  AssociateReference(*reference, facets, *attachment, stats, rank, size);')
assert sha256(cad.encode()).hexdigest()=='5aaad10a9bace946c09876b99e453332c1ce66dd30ba9e63bae67eca8c26d529'
Path('collective.cpp').write_text(cad)
