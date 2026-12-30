"""Build a private event-2 test driver against the M6 release objects. Never edits the build or source."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

import capcheck
import numpy as np


def target():
    # Cycle 1 output is already at the end of its solve. Another iteration would change the target.
    points, fields, prec = capcheck.read_vtu('flow_adap_00001.vtu')
    xyz, restart, rprec = capcheck.read_restart('restart_flow_adap_00001.dat')
    assert prec == rprec == 'Float64' and np.array_equal(points, xyz)
    for key in ['Density', 'Energy', 'Nu_Tilde']:
        assert np.array_equal(fields[key], restart[key]), key
    names = 'Density Momentum_x Momentum_y Momentum_z Energy Nu_Tilde'.split()
    components = ['Metric_' + x for x in 'XX XY XZ YY YZ ZZ'.split()]
    data = np.column_stack([xyz, *(restart[name] for name in names), *(fields[name] for name in components),
                            fields['Y_Plus']])
    assert data.shape == (len(xyz), 16) and np.isfinite(data).all()
    yp = fields['Y_Plus']
    print('metric rows', len(data), 'nonzero Y+', np.count_nonzero(yp), 'max Y+', yp.max(), flush=True)
    data.astype('=f8', copy=False).tofile('replay/target.bin')


def build():
    build_dir = Path(os.environ['STUDY'])/'build'
    src = next(e for e in json.loads((build_dir/'compile_commands.json').read_text())
               if e['file'].endswith('/CSinglezoneDriver.cpp'))
    path = (build_dir/src['file']).resolve()
    raw = path.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == '8acbaf663a70f76b8abf84978e6b9a23610e559e80cd42c64f0a4301e529e9be'
    text = raw.decode()

    def replace(needle, code):
        nonlocal text
        assert text.count(needle) == 1, needle
        text = text.replace(needle, code)

    hook = 'void PopulateBLWallH0Samples('
    replace(hook, 'std::vector<std::array<double,16>> replay;\n' + hook)
    replace('const double yp_cur = SU2_TYPE::GetValue(flow->GetYPlus(iMarker, iVertex));',
            '''const double yp_cur = replay.at(geometry.nodes->GetGlobalIndex(iPoint))[15];
      if (!(yp_cur > 1e-9 && yp_cur <= 5.0))
        throw std::runtime_error("Need original Spalding inputs for this point");''')
    replace('    RunTimeLoop();\n    const auto adaptStart', '''
    if (iCycle == 0) {
      if (!config->GetRestart() || nCycles != 1) throw std::runtime_error("Expected one isolated remesh from disk");
      auto* geo = geometry_container[ZONE_0][INST_0][MESH_0];
      auto* nodes = solver_container[ZONE_0][INST_0][MESH_0][FLOW_SOL]->GetNodes();
      auto* turb = solver_container[ZONE_0][INST_0][MESH_0][TURB_SOL]->GetNodes();
      replay.resize(geo->GetGlobal_nPointDomain());
      std::ifstream input("target.bin", std::ios::binary);
      if (!input.read(reinterpret_cast<char*>(replay.data()), replay.size()*sizeof(replay[0])) || input.peek()!=EOF)
        throw std::runtime_error("Target length mismatch");
      double coord_diff = 0, field_diff = 0;
      for (unsigned long p=0; p<geo->GetnPoint(); ++p) {
        const auto& row = replay.at(geo->nodes->GetGlobalIndex(p));
        if (geo->nodes->GetDomain(p)) {
          for (int k=0; k<3; ++k)
            coord_diff = std::max(coord_diff,std::abs(row[k]-SU2_TYPE::GetValue(geo->nodes->GetCoord(p,k))));
          for (int k=0; k<6; ++k) {
            double val = SU2_TYPE::GetValue(k==5 ? turb->GetSolution(p,0) : nodes->GetSolution(p,k));
            if (!std::isfinite(val)) throw std::runtime_error("Nonfinite restart");
            field_diff = std::max(field_diff,std::abs(row[k+3]-val));
          }
        }
        for (int k=0; k<6; ++k) nodes->SetMetric(p,k,row[k+9]);
      }
      std::cout << "REPLAY_INPUT rank=" << rank << " owned=" << geo->GetnPointDomain() << " xyz=" << coord_diff
                << " fields=" << field_diff << std::endl;
      if (coord_diff > 1.e-12 || field_diff != 0.) throw std::runtime_error("Initial state differs");
    } else {
      replay.clear();
      RunTimeLoop();
    }
    const auto adaptStart''')
    flags = shlex.split(src['command'])
    link = shlex.split(subprocess.check_output(
        ['../src/ninja','-t','commands','SU2_CFD/src/SU2_CFD'], cwd=build_dir, text=True).splitlines()[-1])
    assert link[1:3] == ['-o', 'SU2_CFD/src/SU2_CFD']
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as tmp:
        private = Path(tmp)/path.name
        private.write_text(text)
        obj = str(private.with_suffix('.o'))
        subprocess.run(flags[:flags.index('-MD')] + ['-iquote',str(path.parent),'-c',str(private),'-o',obj],
                       cwd=build_dir,check=True)
        dest = str(Path.cwd()/'replay'/'replay_cfd')
        subprocess.run([link[0], '-o', dest, obj] + link[3:], cwd=build_dir,check=True)


if __name__ == '__main__':
    assert __debug__ and Path('replay').is_dir() and not Path('replay/run.log').exists()
    target()
    build()
