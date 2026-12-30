"""Private paired solve from the exact same OCCT grid seed. Time the remaining fallbacks."""
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, compile_copy, insert, read, root

name = 'CNativeCADReference3D.cpp'
unit = read(name, '40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c')
read('CNativeCADCoverage3D.inc','8399e3e47896069ef7424fa1f1e53497156b9972eb212735c5880c411421d14f')
a = unit.index('inline bool NewtonProjectOnFace(')
b = unit.index('}  // namespace', a)
old = unit[a:b]
boxed = old.replace('const double du =','double du =').replace('const double dv =','double dv =')
boxed = insert(boxed,'        double alpha = 1.0;','        BoundNewtonStep(rec, u, v, a00, g01, a11, b0, b1, du, dv);')
unit = unit[:a] + Path('step.inc').read_text() + '\n' + old.replace('NewtonProjectOnFace','IndependentClip') + boxed + unit[b:]
unit = insert(unit,'inline void BoundNewtonStep(','''
struct Cost {
  uint64_t count=0, legacy=0, fallback=0, recovered=0, new_fail=0, changed=0, skipped=0;
  double start=0, forward=0, reverse=0, value=0, clipped=0, maximum=0;
};
Cost cost;
struct FaceCost {
  uint64_t count=0, legacy=0, recovered=0, fallback=0, introduced=0, observed=0;
  double value=0, probe=0;
  Point example{};
  double old_distance=0, new_distance=0, guess_distance=0;
  Handle(ShapeAnalysis_Surface) probe_surface;
};
std::map<int,FaceCost> by_face;
''')
unit = insert(unit,'    // Rare fallback to OCCT ValueOfUV only if Newton genuinely failed to reach a KKT minimum.','''
    {
      double lu=0,lv=0,ld=0;
      Point lp;
      bool lconv=false;
      const double now=MPI_Wtime();
      const bool lok=IndependentClip(rec,query,u_seed,v_seed,lu,lv,lp,ld,lconv);
      cost.clipped+=MPI_Wtime()-now;
      const bool before=!lok || (!lconv && ld>1e-4);
      const bool after=!ok || (!conv_int && dist>1e-4);
      auto& f = by_face[face_id];
      ++f.count;
      f.legacy+=before;
      f.fallback+=after;
      f.introduced+=after && !before;
      if (before && !after && (++f.recovered % 64) == 1) {
        if (f.probe_surface.IsNull()) f.probe_surface = new ShapeAnalysis_Surface(rec.surface);
        const double tick=MPI_Wtime();
        ++f.observed;
        try {
          const gp_Pnt qp(query.x,query.y,query.z);
          const auto uv=f.probe_surface->ValueOfUV(qp,1e-6);
          f.probe+=MPI_Wtime()-tick;
          const double baseline=rec.surface->Value(std::clamp(uv.X(),rec.umin,rec.umax),
                                                  std::clamp(uv.Y(),rec.vmin,rec.vmax)).Distance(qp);
          if (f.observed == 1 || dist-baseline>f.new_distance-f.old_distance) {
            f.example=query;
            f.old_distance=baseline;
            f.new_distance=dist;
            f.guess_distance=ld;
          }
        } catch (const Standard_Failure&) {
          throw std::runtime_error("Paired sample failed");
        }
      }
      ++cost.count;
      cost.legacy+=before;
      cost.fallback+=after;
      cost.recovered+=before && !after;
      cost.new_fail+=!before && after;
      if (!before && !after && lok && ok) {
        const double change=std::abs(ld-dist);
        cost.changed+=change>1e-6;
        cost.maximum=std::max(cost.maximum,change);
      }
    }''')
unit = insert(unit,'      const gp_Pnt2d uv = rec.analyzer->ValueOfUV(qp, 1e-6);','      const double started=MPI_Wtime();')
unit = insert(unit,'      const double u2 = std::clamp(uv.X(), rec.umin, rec.umax);','      const double spent=MPI_Wtime()-started; cost.value+=spent; by_face.at(face_id).value+=spent;')
hint = '      (selected.empty() || selected[size_t(hint_face)])) {'
assert unit.count(hint)==1
unit = unit.replace(hint, '''      (selected.empty() || selected[size_t(hint_face)]) &&
      (!require_in_trim || FaceInRange(query, hint_face, max_dist) || (++cost.skipped, false))) {''')
unit = insert(unit, '  int last_face_hint = -1;', '  cost.start=MPI_Wtime();')
unit = insert(unit, '  cert.mesh_exceeding_tol = size_t(glob_m_exceed);', '  cost.forward=MPI_Wtime()-cost.start;')
unit = insert(unit, '  cert.ref_deflection = glob_ref_defl;', '  cost.reverse=MPI_Wtime()-cost.start-cost.forward;')
unit += '\n'+Path('control.inc').read_text()+Path('replay.inc').read_text()
link = shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','SU2_CFD/src/SU2_CFD'],
    cwd=build,universal_newlines=True).splitlines()[-1])
assert link[1:3] == ['-o','SU2_CFD/src/SU2_CFD']
with tempfile.TemporaryDirectory(dir=root) as temp:
    Path('bounded.cpp').write_text(unit)
    obj = compile_copy(name,unit,Path(temp))
    subprocess.run([link[0],'-o',str(root/'bounded'),obj,*link[link.index('-Wl,--as-needed'):]],cwd=build,check=True)
