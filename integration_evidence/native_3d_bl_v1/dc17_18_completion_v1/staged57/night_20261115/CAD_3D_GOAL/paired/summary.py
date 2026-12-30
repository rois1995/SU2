"""Compare archived events. Leave fields blank if the original job did not measure them."""
import csv
from collections import Counter
import hashlib
from pathlib import Path
import math
import re
import sys
assert __debug__
runs=dict(goal_iges1=690043,goal_iges2=690113,goal_crm1=690061,goal_crm2=690127)
def fields(text):
    return dict(re.findall(r'(\S+?)=(\S+)',text))
def combine(folder,job=None):
    if job is None: job=runs[folder.name]
    assert (folder/'submit.log').read_text().strip()==str(job)
    checks=set((folder/'receipt.list').read_text().splitlines())
    def content(name):
        data=(folder/name).read_bytes()
        assert hashlib.sha256(data).hexdigest()+'  '+name in checks, name
        return data.decode().splitlines()
    run=content('run.log')
    geometry,layer,column=([fields(t) for t in run if t.startswith(word)] for word in (
        'CAD3E_HAUSDORFF_CERT ','NATIVE3D_LOCAL_BL stage=','NATIVE3D_BL_COLUMN_DIST '))
    assert len(geometry)==len(layer)==len(column)==2
    hist=csv.reader(content('history.csv'),skipinitialspace=True)
    header=[name.strip() for name in next(hist)]
    assert header.count("Adap_Cycle")==1 and "rms[Rho]" in header
    repeated=[(j,header.index(key)) for j,key in enumerate(header) if j!=header.index(key)]
    values={}
    nonfinite=[]
    for iteration,line in enumerate(hist):
        assert len(line)==len(header)
        nonfinite.extend((iteration,key) for key,x in zip(header,line) if not math.isfinite(float(x)))
        assert all(float(line[a])==float(line[b]) for a,b in repeated)
        values.setdefault(int(line[header.index('Adap_Cycle')]),[]).append(float(line[header.index('rms[Rho]')]))
    assert not nonfinite or nonfinite==[(0,"Buffet")] and 0 in values, nonfinite
    native=[fields(t) for t in run if t.startswith('NATIVE3D rank=')]
    assert len(native)==12
    stages=list(csv.DictReader((folder/'resources.csv').open()))
    transfer=list(csv.DictReader((folder/'transfer.csv').open()))
    assert len(transfer)==len(values)-1
    for i,(g,l,c) in enumerate(zip(geometry,layer,column),1):
        assert g['verdict']=='PASSED' and int(g['depth_exh'])==0 and int(g['failed_proj'])==0
        assert int(g['m2s_tris'])==int(l['h9_faces'])==int(l['wing_faces_after'])
        assert l['h9_passed']=='1' and int(l['row_unmeasured'])==0
        assert int(c['nv'])==int(l['wing_pts_after'])==sum(int(c['stop_'+s]) for s in ('valid','collision','thickness'))
        ranks=native[6*i-6:6*i]
        assert sorted(int(t['rank']) for t in ranks)==list(range(6))
        def stage(name):
            row,=[r for r in stages if r['stage'].startswith(name) and int(r['occurrence'])==i]
            return row
        cost=stage('remesh')
        peak=sum(int(q['process_peak_rss']) for q in ranks)/2**20
        seconds=max(float(q['total']) for q in ranks)
        assert peak==float(cost['sum_of_peaks_MiB']) and seconds==float(cost['max_s'])
        done,={int(t['complete']) for t in ranks}
        result=dict(case='M6' if 'iges' in folder.name else 'CRM-HL',job=job,event=i,returned=done,
                    initial_nonfinite=" ".join(k for _,k in nonfinite),
                    wall=int(l['wing_faces_after']),supports=g['faces_cov'],tiles=g['continuous_tiles'],
                    m2s=g['m2s_max'],s2m_sampled=g['s2m_sampled_max'],H9=int(l['h9_faces']),
                    columns=c['nv'],layers=c['layers_min/p10/p50/p90/max'],depth=c['T_ratio_min/p10/p50/p90/max'],
                    validity=c['stop_valid'],collision=c['stop_collision'],
                    bl=int(l['bl_tets']),bl_bad=int(l['row_bad_after']),strict='fail' if int(l['row_bad_after']) else 'open',
                    projection_s=l['t_proj'],preparation_s=l['t_pre_bl'],extrusion_s=l['t_extrude'],
                    h8_rows_s=l['t_h8'],parameters_s=l['t_param'],certificate_s=g['seconds'],
                    native_s=seconds,native_peak_MiB=peak,tracked_MiB=cost['tracked_MiB'])
        if job!=690043:
            rows=Counter()
            for rank in range(6):
                for record in csv.reader(content(f'layers-{i}-{rank}.csv')):
                    a,*x=map(int,record)
                    assert len(x)==18 and 1<=a<=int(l['layers'])
                    for j in range(6): rows[a,j]+=x[j]-x[j+6]+x[j+12]
            assert set(k for k,j in rows)==set(range(1,int(l['layers'])+1))
            totals=[sum(n for (k,t),n in rows.items() if t==j) for j in range(6)]
            assert (totals[0],totals[5])==(result['bl'],result['bl_bad'])
            if 'final_cells' in l:
                # The row ledger describes the mesh before parameter binding and joint motion.
                result['unbound_bl_bad']=totals[5]
                final=Counter()
                for rank in range(6):
                    for record in csv.reader(content(f'census-{i}-{rank}.csv')):
                        k=int(record[0])
                        if k>255:continue
                        for j,n in enumerate(record[1:7]):final[k,j]+=int(n)
                for k in range(1,256):assert rows[k,0]==final[k,0]
                rows=final
                totals=[sum(n for (k,t),n in rows.items() if t==j) for j in range(6)]
                result['bl_bad']=int(l['final_layer_rejected'])
                assert totals[0]==int(l['final_layers'])==result['bl'] and totals[5]==result['bl_bad']
            outer=[content(f'outer-after-{i}-{r}.csv')[-1].split(',') for r in range(6)]
            assert all(v[0]=='total' for v in outer)
            side=[sum(int(r[j]) for r in outer) for j in range(1,7)]
            result.update(bl_q=totals[1],bl_J=totals[2],bl_L=totals[3],bl_shape=totals[4],
                          bl_L_only=totals[5]-totals[4],bl_L_late=sum(n for (k,j),n in rows.items() if k>=21 and j==3),
                          first_shape=rows[1,4],first_L=rows[1,3],outer=side[0],outer_q=side[1],outer_J=side[2],
                          outer_L=side[3],outer_shape=side[4],outer_bad=side[5],outer_worst_L=max(float(r[9]) for r in outer),
                          tets=totals[0]+side[0],rejected=totals[5]+side[5])
            if 'final_cells' in l:
                assert [totals[j]+side[j] for j in (0,3,4,5)]==[int(l[key]) for key in
                    ('final_cells','strict_large','strict_shape','strict_rejected')]
                result['strict']='fail' if result['rejected'] else 'pass'
            assert max(totals[4],totals[3])<=totals[5]<=totals[4]+totals[3]
        if i<=len(transfer):
            t=transfer[i-1]
            replace=stage('replace')
            assert done and int(t['event'])==i and i in values
            result.update(replace_s=replace['max_s'],transfer_s=replace['transfer_s'],
                          replace_peak_MiB=replace['sum_of_peaks_MiB'],
                          flow=max(abs(float(t[s])) for s in ('Density','Momentum-x','Momentum-y','Momentum-z','Energy')),
                          SA=abs(float(t['Nu_Tilde'])),limited=t['limited'],steps=len(values[i]),logRMSdensity=values[i][-1])
        yield result

if __name__=='__main__':
    root=Path(sys.argv[1])
    rows=[r for d in (sys.argv[2:] or runs) for r in combine(root/d)]
    assert rows and len(set((row['job'],row['event']) for row in rows))==len(rows)
    out=csv.DictWriter(sys.stdout,list(dict.fromkeys(k for row in rows for k in row)),lineterminator='\n')
    out.writeheader()
    out.writerows(rows)
