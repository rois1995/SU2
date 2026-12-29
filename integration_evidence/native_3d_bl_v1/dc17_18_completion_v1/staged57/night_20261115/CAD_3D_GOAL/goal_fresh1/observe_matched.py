"""Use the original CFD objects and only replace the remeshing library and observed units."""
import inspect
import hashlib
from pathlib import Path

script = Path("observe_candidate.py").read_bytes()
assert __debug__ and hashlib.sha256(script).hexdigest()=="3140cee08813c00ebbca890a6d6b04d4a8be0e96a0d0ef706479e6c6e7094218"
exec(compile(script.decode().split("observer.main()")[0], "observe_candidate.py", "exec"))
legacy = Path(os.environ["CFD_BUILD"])
native = "Common/src/libSU2AccurateSum.a"
required = {"SU2_CFD/src/SU2_CFD.p/SU2_CFD.cpp.o", "SU2_CFD/src/libSU2core.a", "Common/src/libSU2Common.a",
            "SU2_CFD/src/libSU2BLMetric.a", "externals/metis/libmetis.a", "externals/parmetis/libparmetis.a", native}


def matched(link):
    inputs = {x for x in link if not x.startswith(("-", "/")) and x.endswith((".a", ".o"))}
    assert inputs==required,inputs
    resolved = {f:(build if f==native else legacy)/f for f in inputs}
    sources = set(resolved.values())
    for file in sorted(sources):
        if file.suffix==".a" and file.open("rb").read(8)==b"!<thin>\n":
            sources.update(Path(t) for t in subprocess.check_output(["ar","t",str(file)],text=True).splitlines())
    with open("objects.sha256","x") as out:
        for path in sorted(sources):
            assert path.is_absolute()
            print(hashlib.sha256(path.read_bytes()).hexdigest(),"",path,file=out)
    return [str(resolved.get(f,f)) for f in link]


main = change(inspect.getsource(observer.main), "*objects, *link[3:]", "*objects, *matched(link[3:])")
observer.__dict__["matched"] = matched
exec(main,observer.__dict__)
observer.main()
