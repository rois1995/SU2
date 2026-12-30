"""Re-use the archived frame reader and the frame definition used for the signed geometry forecast."""
from pathlib import Path
import tempfile
import shlex
import subprocess
from build_h8 import build,compile_copy
assert __debug__
control=Path('../goal_direction1')
plan=(control/'plan.cpp').read_text()
assert plan.count('model=SU2NativeCAD::CADModel3D::Load(file,unit);')==1
plan=plan.replace('model=SU2NativeCAD::CADModel3D::Load(file,unit);','')
plan=plan.replace('if(!model || !n || !m)','if(!n || !m)').replace('if(!model) return;','if(data.empty()) return;')
assert 'if(!model)' not in plan
wall=(control/'CNativeLocalBL3D.cpp').read_text()
wall=wall[:wall.index('  // 5b. Isotropic-transition')]+wall[wall.index('  // 7. Smooth each neighbourhood'):]
wall=wall.replace('offer = bound(w, value,','offer = bound(u, w, value,')
wall=wall.replace('propagate(frame.h0_loc, [&](uint32_t w,','propagate(frame.h0_loc, [&](uint32_t, uint32_t w,')
begin=wall.index('    const auto& sp = specs[frame.vertex_spec[v]];',wall.index('    frame.miter_scale[v] = std::clamp'))
end=wall.index('  return frame;',begin)
assert 'frame.rows[v] = AnalyticBLRows' in wall[begin:end] and end-begin < 200
wall=wall[:begin]+'  }\n'+Path('allowance.inc').read_text()+wall[end:]
Path('wall.cpp').write_text(wall)
Path('frame.cpp').write_text(plan)
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
    cwd=build,universal_newlines=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
    tmp=Path(temp)
    objects=[compile_copy('native_local/'+path+'.cpp',code,tmp) for path,code in
             [('CNativeLocalCore3DMeasures',plan),('CNativeLocalBL3D',wall)]]
    subprocess.run([link[0],"-o",str(Path.cwd()/"frame"),*objects,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
