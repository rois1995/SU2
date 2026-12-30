"""Reconcile successful pre-BL operations with the in-memory part of 690061, per rank in source order."""
from pathlib import Path
import hashlib
import re
import sys

assert __debug__
def read(path, require=True):
    data=(path/'run.log').read_bytes()
    if require:
        assert hashlib.sha256(data).hexdigest()+'  run.log' in (path/'results.sha256').read_text().splitlines()
    return data.decode(errors='replace')

def records(text, element):
    rows=[[] for _ in range(6)]
    for line in text.splitlines():
        if line.startswith(element+' '):
            fields=dict(re.findall(r'(\w+)=(\S+)',line))
            assert len(fields)==len(line.split())-1,line
            rows[int(fields.get('rank',0))].append(fields)
    return rows

def compare(left,right,tag):
    a=records(left,tag)
    b=records(right,tag)
    assert any(a)
    for r,(before,after) in enumerate(zip(a,b)):
        assert len(before)==len(after),(tag,r,len(before),len(after))
        for i,(p,q) in enumerate(zip(before,after)):
            for key in p.keys()|q.keys():
                if key=='seconds' or key.startswith('t_'): continue
                assert p.get(key)==q.get(key),(tag,r,i,key,p.get(key),q.get(key))
    print(tag,sum(map(len,b)),'matched')
    return a,b

def main():
    old,now=map(Path,sys.argv[1:3])
    interim=sys.argv[3:]==['--interim']
    source=read(old)
    one,two,last=source.split('NATIVE3D_LOCAL_BL stage=')
    text=read(now,not interim)
    assert text.count('NATIVE3D_LOCAL_BL stage=')==1 or interim
    disk=text.split('NATIVE3D_LOCAL_BL stage=')[0]
    for tag,n,name in [('REPLAY_INPUT',3713294,'owned'),('WALL_INPUT',88126,'samples')]:
        ranks=records(text,tag)
        assert all(len(rr)==1 for rr in ranks)
        assert sum(int(rr[0][name]) for rr in ranks)==n
        assert all(float(rr[0].get(k,0))==0. for rr in ranks for k in ('xyz','fields'))
        print(tag,n)
    for tag in ('NATIVE3D_LOCAL_SWEEP','NATIVE3D_CAD_TARGETS','CAD4A_LAYER_START','CAD4A_RETRY'):
        compare(two,disk,tag)
    for stage in compare(two,disk,'NATIVE3D_CAD_PATCH'):
        print('projection calls', sum(int(q['occt_projs']) for rr in stage for q in rr),
              'max patch seconds',max(sum(float(q['t_total']) for q in rr) for rr in stage))
    if interim: return
    fields=['hits','misses','checked','rejected_diameter','tested_boxes']
    sums=dict.fromkeys(fields,0)
    pins=(now/'results.sha256').read_text().splitlines()
    for rank in range(6):
        path=now/f'projections-{rank}.log'
        assert hashlib.sha256(path.read_bytes()).hexdigest()+'  '+path.name in pins
        values=path.read_text().split()
        assert values[::2]==fields and len(values)==2*len(fields)
        audit=dict(zip(fields,map(int,values[1::2])))
        assert audit['checked']==(audit['hits']+256)//257
        for key in fields: sums[key]+=audit[key]
    print('UV and certificate work',sums)
    assert min(sums.values())>0
    changed=0
    for prefix in ('CAD4A_FRAME_DIST ', 'NATIVE3D_BL_COLUMN_DIST ','NATIVE3D_LOCAL_BL stage=', 'CAD3E_HAUSDORFF_CERT '):
        assert source.count(prefix)==2 and text.count(prefix)==1
        p,q=[s.split(prefix)[-1].splitlines()[0] for s in (source,text)]
        def counts(line):
            return {k:v for k,v in re.findall(r'([\w/]+)=(\[[^\]]+\]|\S+)',line)
                    if k not in ('seconds','base_source','t_proj','t_pre_bl','t_extrude','t_h8','t_param')}
        a,b=counts(p),counts(q)
        assert a.keys()==b.keys()
        if 'DIST' in prefix: assert (a==b)==(p==q)
        diff=[(k,v,b[k]) for k,v in a.items() if b[k]!=v]
        print(prefix,len(a),'reported fields',len(diff),'differences',diff)
        changed+=len(diff)
    for rank in range(6):
        label='height-2-{}.bin'.format(rank)
        a,b=[next(row for row in path.read_text().splitlines() if row.endswith('  '+label))
             for path in (old/'results.sha256',now/'start.sha256')]
        assert a==b
    print('six ordered wall sample manifests identical')
    assert changed==0, ('number of differing fields',changed)

if __name__=='__main__': main()
