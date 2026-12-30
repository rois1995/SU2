"""Generate the private production diff with the existing CAD patch entry points."""
from pathlib import Path
assert __debug__
local=Path('src/Common/src/adaptation/native_local')
def once(a,b):
    global s
    assert s.count(a)==1,(a,s.count(a))
    s=s.replace(a,b)
f=local/'CNativeLocalCore3DPatch.cpp'
s=f.read_text()
for n in (28,19):
    a=' '*n+'Slot drop = NoSlot);\n'
    assert s.count('\n'+a)==1
    once('\n'+a,'\n'+' '*n+'Slot drop = NoSlot, bool preserve_metric = false);\n')
f.write_text(s)
f=local/'CNativeLocalCore3DCADDisk.inc'
s=f.read_text()
once('                                Slot drop) {','                                Slot drop, bool preserve_metric) {')
once('    if (drop == NoSlot) {','    if (drop == NoSlot && !preserve_metric) {')
once('      if (!CADCavityFill().Solve(old, shell, ratio, fresh, remove, inserted, &points[drop].node.id, allowed)) continue;',
     '''      const Id* skip = drop == NoSlot ? nullptr : &points[drop].node.id;
      if (!CADCavityFill().Solve(old, shell, ratio, fresh, remove, inserted, skip, allowed)) continue;''')
once('double minimum_ratio, Slot drop) {','double minimum_ratio, Slot drop, bool preserve_metric) {')
once('minimum_ratio, nullptr, commit, drop);','minimum_ratio, nullptr, commit, drop, preserve_metric);')
f.write_text(s)
f=local/'CNativeLocalCore3DBLFootprint.inc'
s=f.read_text()
once('const PointRow& c) {','const PointRow& c, double* diagonal = nullptr) {')
once('  double best = 0.;','''  if (diagonal) {
    // All six orders put one diagonal of the same metric length on each side.
    row.cell.v[0].p = {0., 0., 0.};
    row.cell.v[1].p = {width, 0., 0.};
    row.cell.v[2].p = third;
    *diagonal = 0.;
    for (unsigned j = 0; j < 3; ++j) {
      row.cell.v[j].p.z = 1.;
      *diagonal = std::max(*diagonal, NodalEdgeLength(row, j, (j + 1) % 3) / SU2Native3D::MaximumMetricEdge);
      row.cell.v[j].p.z = 0.;
    }
  }
  double best = 0.;''')
s=s[:s.index('bool PatchRepair::ImproveWallFan')]+Path('fan.inc').read_text()+chr(10)+s[s.index('size_t PatchRepair::ImproveBLWall'):]
once('  size_t changed = 0;', '  size_t changed = 0, removed = 0;')
once('      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker)) ++changed;',
     '''      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker)) {
        ++changed;
        removed += mesh_.points_[slot].removed;
      }''')
once(' << " removed=" << changed << " seconds="', ' << " removed=" << removed << " reconnected=" << changed - removed << " seconds="')
f.write_text(s)
