"""Cross-check full mesh gradient gains against the saved stars and the independent census."""
import csv
from pathlib import Path
import subprocess
import sys
import numpy as np
assert __debug__
here=Path(__file__).resolve().parent

def fields(line):
    return dict(word.split('=',1) for word in line.split() if '=' in word)

def study(folder,donor,event,w):
    file=folder/f'{donor}-adapted_mesh_adap_{event:05}.log'
    lines=file.read_text().splitlines()
    info=fields(' '.join(t for t in lines if not t.startswith('GG ')))
    assert info['contacts']=='0'
    stats={t.split()[1]:fields(t) for t in lines if t.startswith('GG ')}
    err=stats.pop('errors')
    for key in ('n','boundary'):
        assert int(stats['all'][key])==int(stats['rejected'][key])+int(stats['clear'][key])
    assert int(info['points'])==int(stats['all']['n'])+int(stats['all']['boundary'])
    assert int(info['positions'])==int(stats['rejected']['n'])+int(stats['rejected']['boundary'])
    print(donor,event,info,err)
    if donor=='goal_iges6':
        ref=np.genfromtxt(here/f'gain-{event}.csv',delimiter=',',names=True)
        for group in ('probe','severe','severe_BL','severe_outer','over4','shape'):
            x=ref['gain'] if group=='probe' else ref['gain'][ref[group]!=0]
            row=stats[group]
            if group in ('shape','over4'):
                # Neither long edges alone nor moderate shape violations imply complete capture.
                assert len(x)<=int(row['n'])
                continue
            assert len(x)==int(row['n'])
            observed=np.array([row[k] for k in ('sum','p50','p95','p99','max')],float)
            expected=np.r_[x.sum(),np.percentile(x,[50,95,99,100])]
            np.testing.assert_allclose(observed,expected,rtol=1.e-7)
            print(group,len(x),'max relative error',np.max(abs(observed/expected-1)))
    for group,row in stats.items():
        w.writerow([donor,event,group,*[row.get(k,'') for k in columns],err['affine'],err['constant']])

if __name__=='__main__':
    folder=Path(sys.argv[1])
    subprocess.run(['sha256sum','--quiet','-c','receipt.list'],cwd=folder,check=True)
    subprocess.run(['sha256sum','--quiet','-c','check.sha256'],cwd=here,check=True)
    columns='n boundary sum p50 p95 p99 max point x y z'.split()
    with (folder/'stencils.csv').open('w') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow(['donor','event','group',*columns,'affine','constant'])
        for donor in ('goal_iges6','goal_crm6'):
            for event in (1,2):
                study(folder,donor,event,writer)
