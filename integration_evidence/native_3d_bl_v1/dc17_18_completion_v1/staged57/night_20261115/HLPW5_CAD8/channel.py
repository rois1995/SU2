"""Flat variant of the SU2 adaptation channel. Keep the same grid and flow for both STEP files."""
import sys
from pathlib import Path
import meshgen


def settings(path):
    rows = (s.split('%', 1)[0].strip() for s in path.read_text().splitlines())
    return dict(tuple(p.strip() for p in s.split('=', 1)) for s in rows if s)


def make(folder, model, field):
    folder.mkdir()
    meshgen.BUMP_HEIGHT = 0.
    assert meshgen.bump(0., .5) == 0.
    meshgen.bump3d(str(folder / 'mesh.su2'), nx=12, ny=4, nz=4)
    conf = settings(Path('common.cfg'))
    conf.update(settings(Path('bump3d_euler.cfg')))
    assert conf['ADAP_HAUSD'] == '0.005' and model in ('exact', 'extended')
    conf.update(AOA='2.0', ITER='5', ADAP_FLOW_ITER='2', ADAP_COMPLEXITY='4000',
                ADAP_REMESHER='NATIVE_CAVITY', ADAP_TRANSFER='CONSERVATIVE',
                ADAP_NATIVE_MEMORY_LIMIT='19073', ADAP_NATIVE_MAX_TIME='5400',
                ADAP_NATIVE_RANKS='1', ADAP_SURFACE='YES',
                ADAP_CAD_FILE=str(Path(model + '.stp').resolve(strict=True)), ADAP_CAD_UNIT='MM')
    if field != 'standard':
        conf.update(ADAP_NATIVE_LOCAL_CORE='YES', ADAP_NATIVE_LOCAL_SURFACE='YES')
    if field == 'uniform':
        # A separate target for an already admissible grid. Edge lengths are 0.25 to sqrt(3)/4.
        conf.update(ADAP_COMPLEXITY='90', ADAP_SIZES='(90)', ADAP_HMIN='0.32', ADAP_HMAX='0.33')
    (folder / 'channel.cfg').write_text(''.join(f'{key}= {value}\n' for key, value in conf.items()))


if __name__ == '__main__':
    root = Path(sys.argv[1])
    assert sys.argv[2] in ('standard', 'local', 'uniform')
    for name in ('exact', 'extended'):
        make(root / name, name, sys.argv[2])
    assert (root / 'exact/mesh.su2').read_bytes() == (root / 'extended/mesh.su2').read_bytes()
