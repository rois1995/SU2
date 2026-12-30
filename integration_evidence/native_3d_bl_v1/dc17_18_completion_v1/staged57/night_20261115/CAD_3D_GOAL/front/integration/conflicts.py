"""Associate violated bounds with their nearest open wall sources using the saved graph."""
import sys
import csv
from collections import Counter,deque
from pathlib import Path
import numpy as np
from failure import load
assert __debug__
def main(folder,base,archive):
    v,cells,_,chords=load(folder/'stars.bin')
    with (base/'columns.csv').open() as f:
        at={int(r['wall']):i for i,r in enumerate(csv.DictReader(f))}
    with (folder/'opening.csv').open() as f:
        opened={at[int(r['v'])] for r in csv.DictReader(f) if int(r['station'])}
    with (folder/'stopping.csv').open() as f:
        halted={i for i,r in enumerate(csv.DictReader(f)) if r['reason']!='1'}
    ring={i:set() for i in halted}
    with (folder/'triangles.csv').open() as f:
        for t in csv.reader(f):
            face=set(map(int,t))
            for w in halted.intersection(face):ring[w].update(face)
    affected=set().union(*ring.values())
    cause=[int(w) if w in opened else -1 for w in v['wall'].tolist()]
    depth=[0]*len(v)
    q=deque(i for i,w in enumerate(cause) if w>=0)
    links=[[] for _ in v]
    all_sites=cells['t'].tolist()+chords.tolist()
    for i,face in enumerate(all_sites):
        for j in face:links[j].append(i)
    while q:
        i=q.popleft()
        for row in links[i]:
            for j in all_sites[row]:
                if cause[j]>=0:continue
                cause[j]=cause[i]
                depth[j]=depth[i]+1
                q.append(j)
    with np.load(archive) as data:
        vs={j for i in data['bad'] for j in all_sites[i]}
        vs.update(j for i in data['arcs'] for j in all_sites[len(cells)+i])
        assert vs==set(data['sites'].tolist())
    blocked={cause[j] for j in vs}
    print('open',len(opened),'affected vertices',len(vs),'unassigned',sum(cause[j]<0 for j in vs),
          'blocked',len(blocked),'distance',sorted(Counter(depth[j] for j in vs).items()))
    assert blocked and blocked<=opened
    print('blocked near validity stops',len(affected&blocked),'parent indices',sorted(blocked)[:30])
if __name__=='__main__':main(*map(Path,sys.argv[1:]))
