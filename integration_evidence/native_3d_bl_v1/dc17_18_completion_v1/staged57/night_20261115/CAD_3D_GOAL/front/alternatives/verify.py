"""Check the alternative on every local choice and the identical pre-decision history."""
from compare import tables,report,line
import csv
from itertools import zip_longest
from pathlib import Path
import sys
assert __debug__
def decisions(path):
    logs=[]
    for rank in range(6):
        f=path/f'choices-{rank}.csv'
        logs.append([list(map(int,r)) for r in csv.reader(f.open())] if f.exists() else [])
    stamps=[]
    for step,group in enumerate(zip_longest(*logs),1):
        assert all(r and len(r)==26 and r[3]>=r[4] for r in group)
        common={tuple(r[:2]+r[5:18]+r[19:25]) for r in group}
        assert len(common)==1
        r=group[0]
        changed=any(row[3]!=row[4] for row in group) or r[5]!=r[6] or not r[7]
        if changed or not r[5]:
            print('decision',step,'layer retry',r[:2],'remaining obstacles',sum(g[2] for g in group),
                  'before/after filled',sum(g[3] for g in group),sum(g[4] for g in group),
                  'old/new/same',r[5:8],'holds',r[8:10],'stops',r[10:12],
                  'passes/constraints/empty/not_all_held/work/failed',r[12:18],r[19:25],
                  'paired',sum(g[25] for g in group))
        if changed: stamps.append(tuple(r[:2]))
    print('shared decisions',len(logs[0]),'different',len(stamps))
    return stamps
def check(name):
    old=Path('../goal_motion13')/name
    path=Path(name)
    changes=decisions(path)
    if name.startswith('crm') and name.endswith('-trial'):
        import compare
        assert line(path,'PREBL_HAUSDORFF_CERT')['verdict']=='PASSED'
        compare.check(name.split('-')[0])
        return
    for rank in range(6):
        def read(root):
            return list(csv.reader((root/f'growth-1-{rank}.csv').open()))[1:]
        before,after=read(old),read(path)
        if changes:
            mark=[str(i) for i in changes[0]]+['corrected']
            i,=[index for index,r in enumerate(before) if r[:3]==mark]
            assert before[:i+1]==after[:i+1],(rank,mark)
        else:
            assert before==after,rank
            assert line(old,'BL_FINAL')==line(path,'BL_FINAL')
    print(name,'prefix through first changed displacement' if changes else 'identical growth and strict verdict on all ranks')
    report(old)
    report(path)
    a,control=tables(old,{})
    b,trial=tables(path,{})
    assert a==b and control.keys()==trial.keys()
    assert all(v[:3]==trial[i][:3] and v[4]==trial[i][4] for i,v in control.items())
    print('lost/gained',sum(trial[i][3]<v[3] for i,v in control.items()),sum(trial[i][3]>v[3] for i,v in control.items()))
    if name=='m61-trial':
        assert any(int(r[0])==27 and int(r[1])==0 for r in csv.reader((old/'stops-1-0.csv').read_text().splitlines()[1:]))
if __name__=='__main__':check(sys.argv[1])
