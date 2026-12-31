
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
