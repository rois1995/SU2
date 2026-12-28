"""Check the channel's actual publication, including the distance of the omitted strip."""
from pathlib import Path
import sys
import capcheck
import numpy as np


def published(path, end):
    candidates = list(path.glob('*_adap_00001.su2'))
    assert len(candidates) == 1, candidates
    mesh = capcheck.read_su2(candidates[0])
    assert mesh.dim == 3 and np.isfinite(mesh.P).all()
    assert set(mesh.M) == {'lower', 'upper', 'side0', 'side1', 'inlet', 'outlet'}
    volume = capcheck.volumes(mesh.P, mesh.E, 3)
    assert np.isfinite(volume).all() and volume.min() > 0
    xyz, fields, _ = capcheck.read_restart(path / 'restart_flow_adap_00001.dat')
    assert xyz.shape == mesh.P.shape and np.max(np.abs(xyz - mesh.P)) < 1e-12
    assert np.isfinite(fields['Density']).all() and fields['Density'].min() > 0
    assert Path(str(candidates[0]) + '.native_ref').stat().st_size > 0
    # Linear tetrahedra and all their boundary faces are in the convex hull of these vertices.
    xmax = mesh.P[:, 0].max()
    print(path, 'vertices', len(mesh.P), 'tets', len(mesh.E), 'min_vol', volume.min(),
          'max_x', xmax, 'uncovered_lower_bound_mm', max(0., end - xmax))
    assert abs(xmax - 1.5) <= 1e-12


def check(root, before):
    assert __debug__
    for name in ('exact', 'extended'):
        case = root / name
        log = (case / 'run.log').read_text()
        rc = int((case / 'status').read_text())
        cfg = (case / 'channel.cfg').read_text()
        assert 'ADAP_HAUSD= 0.005' in cfg
        print(case, 'exit', rc, 'promotions', log.count('CAD reference promoted:'),
              'certificates', log.count('CAD3E_HAUSDORFF_CERT'))
        if not before:
            assert 'CAD reference promoted:' in log
            reports = [line for line in log.splitlines() if 'CAD3E_HAUSDORFF_CERT verdict=' in line]
            assert len(reports) == int('WRT_PERFORMANCE= YES' in cfg)
            if reports:
                report = dict(s.split('=', 1) for s in reports[0].split() if '=' in s)
                assert report['verdict'] == ('PASSED' if name == 'exact' else 'VIOLATED')
                assert report['faces_cov'] == '4/4' and float(report['tol']) == .005
                assert report['m2s_fail'] == report['m2s_unproven'] == report['s2m_unproven'] == '0'
                assert (int(report['s2m_fail']) > 0) == (name == 'extended')
                if name == 'extended':
                    assert abs(float(report['s2m_sampled_max']) - .02) < 1e-12
        if before or name == 'exact':
            assert rc == 0 and 'Exit Success' in log
            published(case, 1.5 if name == 'exact' else 1.52)
        else:
            assert rc != 0 and 'CAD Hausdorff certification VIOLATED' in log
            assert not list(case.glob('*_adap_00001*')), 'rejected event published an output'


if __name__ == '__main__':
    check(Path(sys.argv[1]), '--before' in sys.argv[2:])
