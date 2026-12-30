"""Recount the requested intervals from the signed, per-layer solver ledgers."""
import csv
from hashlib import sha256
from pathlib import Path
import sys
assert __debug__
root=Path(__file__).resolve().parents[1]
out=csv.writer(sys.stdout,lineterminator='\n')
out.writerow(('job','event','k','cells','q','J','shape','L','only_L','both','union','L_percent'))
for directory,job in [('goal_iges2',690113),('goal_crm1',690061),('goal_crm2',690127)]:
    folder=root/directory
    assert (folder/'submit.log').read_text().strip()==str(job)
    for event in (1,2):
        f=folder/f'distribution-{event}.csv'
        line=sha256(f.read_bytes()).hexdigest()+'  '+f.name
        assert line in (folder/'checks.sha256').read_text().splitlines()
        assert line in (folder/'receipt.list').read_text().splitlines()
        with f.open() as stream:
            rows=[{a:int(b) for a,b in row.items()} for row in csv.DictReader(stream)]
        assert [x['k'] for x in rows]==list(range(1,1+len(rows)))
        total=0
        for start,end in ((1,10),(11,20),(21,len(rows))):
            part=rows[start-1:end]
            n,q,j,s,l,t=(sum(x[a] for x in part) for a in ('cells','q','J','shape','length','any'))
            assert n>0 and max(q,j)<=s<=q+j and max(s,l)<=t<=min(n,s+l)
            total+=t
            out.writerow((job,event,f'{start}-{end}',n,q,j,s,l,t-s,s+l-t,t,f'{l*100/n:.5f}'))
        assert total=={690113:(20159,36631),690061:(565368,460882),690127:(417753,346413)}[job][event-1]
