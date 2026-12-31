"""Small positive pair and four negative controls, independent of production decisions."""
from pathlib import Path
import subprocess
import tempfile

pair = """NDIME= 3
NELEM= 2
10 0 1 2 3 0
10 0 2 1 4 1
NPOIN= 5
0 0 0 0
1 0 0 1
0 1 0 2
0 0 1 3
0 0 -1 4
NMARK= 1
MARKER_TAG= wall
MARKER_ELEMS= 6
5 0 1 3
5 0 2 3
5 1 2 3
5 0 1 4
5 0 2 4
5 1 2 4
"""
overlap = pair.replace("10 0 2 1 4 1", "10 4 5 6 7 1").replace("NPOIN= 5", "NPOIN= 8")
overlap = overlap.replace("0 0 -1 4", ".1 .1 .1 4\n1.1 .1 .1 5\n.1 1.1 .1 6\n.1 .1 1.1 7")
overlap = overlap.replace("MARKER_ELEMS= 6", "MARKER_ELEMS= 8").split("5 0 1 4")[0]
overlap += "5 0 1 2\n5 4 5 6\n5 4 5 7\n5 4 6 7\n5 5 6 7\n"
assert __debug__
with tempfile.TemporaryDirectory(dir=".") as d:
    name = Path(d)/"unit.su2"
    for mesh, result, rc in [
        (pair, "checked=2 contacts=0", 0),
        (pair.replace("0 0 -1 4", "0 0 0 4"), "nonpositive cell 1", 1),
        (pair.replace("5 1 2 4", "5 0 2 4"), "incidence", 1),
        (pair.replace("0 2 1 4 1", "0 1 2 4 1").replace("-1 4", "2 4"), "co-oriented internal face", 1),
        (overlap, "contact 0 1", 1),
    ]:
        name.write_text(mesh)
        job = subprocess.run(["./published", str(name)], stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, universal_newlines=True)
        assert job.returncode == rc and result in job.stdout, (rc, result, job.stdout)
        print(rc, result)

# Exercise the exact publication match even if both reported and actual cells are positive.
import struct
assert struct.calcsize('<5Q12d192x')==328
with tempfile.TemporaryDirectory(dir='.') as folder:
    root=Path(folder)
    mesh=root/'unit.su2'
    mesh.write_text(pair)
    reports=[root/('part%d.bin'%i) for i in range(6)]
    for p in reports:p.touch()
    xyz=(0.,0.,0., 1.,0.,0., 0.,1.,0., 0.,0.,1.)
    def row(points):
        return struct.pack('<5Q12d192x',1,12,22,32,42,*points)
    for code,check,record in [
            (0,'verified rejected=1 positions=4',row(xyz)),
            (1,'missing recorded coordinate',row((1.e-13,)+xyz[1:])),
            (1,'missing recorded incidence',row((0.,0.,-1.)+xyz[3:])),
            (1,'duplicate failure record',row(xyz)*2),
            (1,'partial failure record',row(xyz)[:-1])]:
        reports[3].write_bytes(record)
        job=subprocess.run(['./published',str(mesh),*map(str,reports)],stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT,universal_newlines=True)
        assert job.returncode==code and check in job.stdout,(code,check,job.stdout)
        print(code,check)

    # An octahedron assembled from the eight axial tetrahedra has one interior
    # stencil. Stretching just one half axis gives a known oblique projector.
    import itertools
    reports[3].write_bytes(b'')
    for x,z in [(1.,1.),(16.,1.e-5)]:
        points=[(0,0,0),(x,0,0),(0,1,0),(0,0,z),(-1,0,0),(0,-1,0),(0,0,-z)]
        faces=[]
        for a,b,c in itertools.product((1,4),(2,5),(3,6)):
            if (int(a>3)+int(b>3)+int(c>3))%2:
                b,c=c,b
            faces.append(f'{a} {b} {c}')
        mesh.write_text('NDIME= 3\nNELEM= 8\n'+''.join(f'10 0 {t} {i}\n' for i,t in enumerate(faces))+
                        'NPOIN= 7\n'+''.join(f'{a} {b} {c} {i}\n' for i,(a,b,c) in enumerate(points))+
                        'NMARK= 1\nMARKER_TAG= wall\nMARKER_ELEMS= 8\n'+''.join(f'5 {t}\n' for t in faces))
        text=subprocess.check_output(['./published',str(mesh),*map(str,reports)],universal_newlines=True)
        line,=[v for v in text.splitlines() if v.startswith('GG all n=1 boundary=6 ')]
        gain=float(line.split('max=')[1].split()[0])
        predicted=(2*(1+x*x-(x-1)**2/7))**.5/(1+x)
        assert abs(gain-predicted)<1.e-10,(gain,predicted)
        print('Green-Gauss',gain,predicted)
