"""Install station-plane degrees of freedom in the same solve as the exterior."""
from pathlib import Path
from textwrap import indent
assert __debug__

def once(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

def update(s):
    first=s.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
    head,s=s[:first],s[first:]
    s=once(s,'  std::vector<std::vector<Id>> stations;', '''  std::vector<std::vector<Id>> stations;
  std::unordered_map<Id,Point> moved;
  std::vector<unsigned> fixed_wall(nv), anchored(nv);
  for (auto v : frame.rim) fixed_wall.at(v)=1;
  for (size_t v=0; v<nv; ++v) {
    if (v<frame.crease_kind.size() && frame.crease_kind[v]) fixed_wall[v]=1;
    if (v<wall.plane_normal.size() && Norm(wall.plane_normal[v])>0.) fixed_wall[v]=1;
  }
  for (size_t i=0; i<local_pids.size(); ++i)
    if ((is_fixed[i] || has_slip[i]) && local_to_wall[i]!=UINT32_MAX) fixed_wall[local_to_wall[i]]=1;
  if (world.size>1)
    CPassiveComm::Allreduce(fixed_wall.data(), anchored.data(), nv, CPassiveComm::Op::MAX, world.comm);
  else
    anchored.swap(fixed_wall);''')
    a=s.index('    for (size_t v = 0; v < nv; ++v) {',s.index('    front_grid.Build('))
    b=s.index('      const double clearance_req',a)
    c=s.index('      if (collided) {',b)
    test=s[b:c].replace('cand_top[v]','site')
    s=s[:a]+'''    const auto collides = [&](size_t v, Point site) {
      const auto h = actual_step[v];
'''+test+'''      return collided;
    };
    for (size_t v=0; v<nv; ++v) {
      if (!step_active[v]) continue;
      if (collides(v,cand_top[v])) {
'''+s[s.index('\n',c)+1:]
    s=once(s,'    bool any_stopped = true;','''    const auto prescribed = wall_dx;
    bool any_stopped = true;''')
    s=once(s,'      // (a) Check BL tet positivity on replicated wall triangles.', '''      if (retry && layer>1)
        for (size_t v=0; v<nv; ++v)
          if (step_active[v] && wall_dx[v]!=prescribed[v]) {
            wall_dx[v]=prescribed[v];
            cand_top[v]=Add(front.coords[v],wall_dx[v]);
          }
      // (a) Check BL tet positivity on replicated wall triangles.''')
    anchor='      // Keep every constraint reached during this displacement,'
    s=once(s,anchor,indent(Path('advance.inc').read_text(),'      ')+anchor)
    s=once(s,'row.gradient[j] = Scale(tangent(i, c.gradient[j]), 1. / std::sqrt(diagonal[i]));',
           'row.gradient[j] = correction_dof(i,c.gradient[j]);')
    a=s.index('        for (const auto& [id, z] : correction) {',s.index('const auto correction = clearance::Solve(rows);'))
    b=s.index('\n        }',a)+len('\n        }')
    s=s[:a]+'        adjust(correction);'+s[b:]
    s=once(s,'        front.vertex_ids[v] = new_ids[v];','''        if (wall_dx[v]!=prescribed[v] && !frame.ridges.empty()) moved.emplace(new_ids[v],cand_top[v]);
        front.vertex_ids[v] = new_ids[v];''')
    s=once(s,'        phase.Grow(height_so_far);','        phase.Grow(height_so_far,moved);')
    return head+s
