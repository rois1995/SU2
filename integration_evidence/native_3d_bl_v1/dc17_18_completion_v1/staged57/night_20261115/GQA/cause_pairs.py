import sys, collections
sys.path.insert(0, sys.argv[1])
from pathlib import Path
import analyse_gqc as A
for target in ('cyl','today'):
    case = Path(sys.argv[1])/f'run_{target}'
    hist = A.core_history(case)
    lines = list(A.rank_lines(case))
    rows = [dict(A.fields(l.split('GQC_P1 ',1)[1]), rank=r) for r,l in lines if 'GQC_P1 ' in l]
    ho = [r for r in rows if r['stage']=='0' and r['seed']=='1']
    edges = collections.defaultdict(list)
    for r in ho:
        cls, note, birth = A.classify(r, hist)
        ids=[int(r[k]) for k in 'abc']; dims=[int(d) for d in r['dims'].split(',')]
        ratio=float(r['error'])/float(r['allowed'])
        old=[v for v,d in zip(ids,dims) if d!=2]
        brank = birth['rank'] if birth else None
        bpass = birth['birth_pass'] if birth else None
        key=tuple(sorted(old)) if len(old)==2 else tuple(sorted(ids))
        edges[key].append((ratio, cls, brank, bpass, ids, dims))
    print('==',target, 'faces', len(ho), 'distinct kept edges/keys', len(edges))
    twins=0
    for k,v in sorted(edges.items(), key=lambda kv:-max(x[0] for x in kv[1])):
        ranks={x[2] for x in v}
        if len(v)==2: twins+=2
        print(k, [(round(x[0],2), x[1][:4], 'r%s p%s'%(x[2],x[3])) for x in v])
    print('faces in twin pairs', twins)
