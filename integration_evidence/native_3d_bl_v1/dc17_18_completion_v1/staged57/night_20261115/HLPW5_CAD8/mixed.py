"""Layer only the lower CAD wall. The upper CAD face must still be audited."""
from pathlib import Path
import sys
import re
import channel
import capcheck
import numpy as np


def cut_block(meshfile):
    mesh = capcheck.read_su2(meshfile)
    centers = mesh.P[mesh.E].mean(axis=1)
    x, y, z = centers.T
    kept = mesh.E[~((abs(x) < .5) & (abs(y - .5) < .25) & (z < .5))]
    assert len(kept) == 6 * (12 * 4 * 4 - 4 * 2 * 2)
    ids, new = np.unique(kept, return_inverse=True)
    surf = {}
    cells = new.reshape(kept.shape)
    for a, b, c, d in cells:
        for face in [(b,c,d), (a,d,c), (a,b,d), (a,c,b)]:
            key = tuple(sorted(face))
            if key in surf:
                del surf[key]
            else:
                surf[key] = face
    p = mesh.P[ids]
    boundaries = [('upper',1,1.), ('floor',1,0.), ('side0',2,0.), ('side1',2,1.),
                  ('inlet',0,-1.5), ('outlet',0,1.5)]
    markers = {key: [] for key in ['lower', *mesh.M.keys(), 'floor']}
    for face in surf.values():
        name = next((name for name, axis, val in boundaries if (p[list(face),axis] == val).all()), 'lower')
        markers[name].append((5, face))
    assert len(markers['lower']) == 64 and len(markers['side0']) == 80
    channel.meshgen._write(meshfile, 3, [(10, t) for t in cells], p, markers)


def prepare(folder, mode):
    channel.make(folder, 'exact', 'uniform')
    cfg = folder / 'channel.cfg'
    conf = channel.settings(cfg)
    conf.update(MARKER_EULER='( lower, upper )', MARKER_SYM='( side0 )', MARKER_FAR='( side1, inlet, outlet )',
                ADAP_BL_MARKER='( lower )', ADAP_BL_FIRST_HEIGHT='( 0.005 )', ADAP_BL_GROWTH='( 1.2 )',
                ADAP_BL_THICKNESS='( 0.025 )', ADAP_BL_METHOD='METRIC', ADAP_NATIVE_RANKS='2', WRT_PERFORMANCE='YES')
    if mode != 'open':
        cut_block(folder / 'mesh.su2')
        conf['MARKER_FAR'] = '( floor, side1, inlet, outlet )'
        conf['ADAP_CAD_FILE'] = str(Path('block_strip.stp' if mode == 'upper' else 'block.stp').resolve(strict=True))
    cfg.write_text(''.join(f'{key}= {value}\n' for key, value in conf.items()))


def check(folder, mode):
    text = (folder / 'run.log').read_text()
    rc = int((folder / 'status').read_text())
    assert rc not in (124, 137) and 'CAD reference promoted:' in text
    assert (rc == 0) == (mode == 'exact')
    if mode != 'exact':
        assert not list(folder.glob('*_adap_00001*')), 'rejected event published an output'
    if mode == 'open':
        assert 'cause=entity_mismatch' in text and 'boundary parameter refresh failed on 2/2 workers' in text
    elif mode == 'fault':
        assert text.count('REFRESH_FAULT rank=1 vertex=') == 1
        assert 'boundary parameter refresh failed on 2/2 workers' in text
        assert 'CAD3E_HAUSDORFF_CERT verdict=' not in text and 'param_refresh_ok' not in text
    else:
        missing = re.search(r'param_refresh_ok missing=(\d+)', text)
        assert missing and int(missing.group(1)) > 1
        assert 'h9_failed=0' in text
        line, = [s for s in text.splitlines() if 'CAD3E_HAUSDORFF_CERT verdict=' in s]
        cert = dict(field.split('=', 1) for field in line.split() if '=' in field)
        assert cert['faces_cov'] == '6/6' and float(cert['tol']) == .005
        assert cert['m2s_fail'] == '0'
        if mode == 'upper':
            assert cert['verdict'] == 'VIOLATED' and int(cert['s2m_fail']) > 0
            assert abs(float(cert['s2m_sampled_max']) - .02) < 1e-10
        else:
            assert cert['verdict'] == 'PASSED' and 'Exit Success' in text
            path, = folder.glob('*_adap_00001.su2')
            mesh = capcheck.read_su2(path)
            assert set(mesh.M) == {'lower','upper','floor','side0','side1','inlet','outlet'}
            vol = capcheck.volumes(mesh.P, mesh.E, 3)
            assert np.isfinite(vol).all() and vol.min() > 0 and abs(vol.sum() - 2.75) < 1e-10
            xyz, fields, _ = capcheck.read_restart(folder / 'restart_flow_adap_00001.dat')
            assert xyz.shape == mesh.P.shape and np.max(np.abs(xyz - mesh.P)) < 1e-12
            assert np.isfinite(fields['Density']).all() and fields['Density'].min() > 0
            assert Path(str(path) + '.native_ref').stat().st_size > 0
            print('published', len(mesh.P), len(vol), 'min vol', vol.min(), 'sum', vol.sum())
    print(folder, 'verified', mode, rc)


if __name__ == '__main__':
    action, base, mode = sys.argv[1:]
    assert __debug__ and mode in ('exact', 'upper', 'fault', 'open')
    assert action in ('prepare', 'check')
    (prepare if action == 'prepare' else check)(Path(base) / mode, mode)
