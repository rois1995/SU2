"""Re-run the four saved inventories and the rank comparison on a private renamed copy."""
import csv
from pathlib import Path
import os
import subprocess
import tempfile

from compare import check, tables
assert __debug__
root=Path(__file__).resolve().parents[3]
m6=root/'goal_iges6'
crm=root/'checkpoints/goal_crm6'
with tempfile.TemporaryDirectory() as folder:
    control=Path(folder)/'m61-control'
    trial=Path(folder)/'m61-trial'
    os.chdir(folder)
    os.symlink(m6,'goal_iges6')
    Path('study').mkdir()
    os.chdir('study')
    for origin in [m6,crm]:
        for e in ('1','2'):
            digest='report.sha256' if origin==m6 else f'wall-{e}.sha256'
            subprocess.run(['sha256sum','-c','--quiet',digest],cwd=origin,check=True)
            data,wall=tables(origin,{},'-'+e,'-'+e)
            assert len(wall)>0 and len(data)>len(wall)
    for d in [control,trial]:
        d.mkdir()
        os.symlink(d,d.name)
        for f in (root/'goal_motion11/m6-control').iterdir():
            if f.suffix in ('.csv','.log','.kib'):
                (d/f.name).symlink_to(f)
        for name in ('columns','triangles','markers','panels','stopping'):
            src=m6/f'{name}-1.csv'
            dest=src.name if name=='stopping' else f'{name}.csv'
            if name!='columns' or d==control:
                (d/dest).symlink_to(src)
                continue
            with src.open() as inp,(d/dest).open('x') as out:
                rows=csv.reader(inp)
                writer=csv.writer(out)
                writer.writerow(next(rows))
                row=next(rows)
                old=int(row[0])
                new=old+10000000
                row[0]=new
                row[2]=float(row[2])+1.e-6
                writer.writerow(row)
                writer.writerows(rows)
    # A synthetic replacement tests only the correspondence checker.
    for rank in range(6):
        lines='vertex,step,refusal,line,next\n'
        if rank==0:
            lines+=f'{old},0,-1,0,0\n{old},1,0,0,{new}\n'
        (trial/f'motion-{rank}.csv').write_text(lines)
    log=trial/'run.log'
    content=log.read_text()
    log.unlink()
    log.write_text(content+'\nWALL_MOVES n=1\nPREBL_HAUSDORFF_CERT verdict=PASSED\nCONTACT traces=1\n')
    check('m61')
    # A flipped orientation must still be detected even after the ID is mapped.
    faces=trial/'triangles.csv'
    text=faces.read_text().splitlines()
    text[0]=','.join(reversed(text[0].split(',')))
    faces.unlink()
    faces.write_text('\n'.join(text)+'\n')
    assert tables(trial,{new:old})[0]!=tables(control,{})[0]
    print('Synthetic reader checks passed')
