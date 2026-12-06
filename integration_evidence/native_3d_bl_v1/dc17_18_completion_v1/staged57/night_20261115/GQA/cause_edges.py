import sys
path=sys.argv[1]
pairs=[tuple(map(int,p.split('-'))) for p in sys.argv[2:]]
edges={}; marker=None; coords={}
want=set(v for p in pairs for v in p)
with open(path) as f:
    lines=iter(f)
    for line in lines:
        s=line.strip()
        if s.startswith('NPOIN='):
            n=int(s.split('=')[1].split()[0])
            for i in range(n):
                c=next(lines).split()
                idx=int(c[-1]) if len(c)>=4 else i
                if i in want: coords[i]=tuple(map(float,c[:3]))
        elif s.startswith('MARKER_TAG='):
            marker=s.split('=')[1].strip()
        elif s.startswith('MARKER_ELEMS='):
            n=int(s.split('=')[1])
            for i in range(n):
                c=list(map(int,next(lines).split()))[1:]
                for k in range(len(c)):
                    e=tuple(sorted((c[k],c[(k+1)%len(c)])))
                    if e[0] in want or e[1] in want:
                        edges.setdefault(e,[]).append(marker)
for p in pairs:
    e=tuple(sorted(p)); print(p, 'original edge' if e in edges else 'NOT an original edge', edges.get(e), coords.get(p[0]), coords.get(p[1]))
