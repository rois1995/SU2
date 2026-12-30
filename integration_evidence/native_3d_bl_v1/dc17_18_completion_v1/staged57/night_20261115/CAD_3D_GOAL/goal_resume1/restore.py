"""Use the verified disk driver with the full STEP restart and ordered wall samples."""
import hashlib
from pathlib import Path
import sys


def driver():
    source = Path("replay_m6.py").read_bytes()
    assert hashlib.sha256(source).hexdigest() == "bb6cec08c82b3abb9c6ca8627e13dbee2b0c470e82c11f2e67dcdf7b8c049988"
    text = source.decode()
    start = text.index("    replace('const double yp_cur")
    end = text.index("    replace('    RunTimeLoop();", start)
    # The single Y_Plus field cannot represent a separate value per incident marker.
    hook = """    begin = text.index('  if (!native3d) return;')
    last = '  native3d->SetBLWallH0Samples(std::move(samples));'
    end = text.index(last, begin) + len(last)
    replace(text[begin:end], '''
  if (!native3d || replay.empty() || !config.GetAdap_BL_AdaptFirstHeight())
    throw std::runtime_error("Expected isolated native remeshing with variable first height");
  using Sample = std::array<double, 4>;
  const auto rank = SU2_MPI::GetRank();
  std::ifstream input("height-2-" + std::to_string(rank) + ".bin", std::ios::binary | std::ios::ate);
  const std::streamoff bytes = input.tellg();
  if (bytes < 0 || bytes % sizeof(Sample)) throw std::runtime_error("Invalid CRM wall sample file");
  std::vector<Sample> samples(bytes / sizeof(Sample));
  input.seekg(0);
  if (!input.read(reinterpret_cast<char*>(samples.data()), bytes) || input.peek() != EOF)
    throw std::runtime_error("Invalid CRM wall sample length");
  std::cout << "WALL_INPUT rank=" << rank << " samples=" << samples.size() << std::endl;
  native3d->SetBLWallH0Samples(std::move(samples));
''')
"""
    text = text[:start]+hook+text[end:]
    assert text.count("target()")==2 and text.count("replay.clear()")==1
    anchor = "        subprocess.run([link[0], '-o', dest, obj] + link[3:], cwd=build_dir,check=True)"
    assert text.count(anchor)==1
    text=text.replace(anchor, """
        from build_h8 import read, compile_copy
        from work import update, instrument
        name="CNativeCADReference3D.cpp"
        unit=instrument(update(read(name,"40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c")))
        assert hashlib.sha256(unit.encode()).hexdigest()=="221d4b978ba2ca7679a5ef050264d32ff7826828185ef9a0619a67f81705f8ac"
        cad=compile_copy(name,unit,Path(tmp))
        subprocess.run([link[0], '-o', dest, obj,cad] + link[3:], cwd=build_dir,check=True)""")
    return text.split("if __name__")[0]


def target():
    import capcheck
    import numpy as np
    xyz, fields, prec = capcheck.read_restart("restart_flow.dat")
    assert prec == "Float64" and xyz.shape[1] == 3 and len(xyz)
    keys = "Density Momentum_x Momentum_y Momentum_z Energy Nu_Tilde".split()
    keys += ["Metric_"+s for s in "XX XY XZ YY YZ ZZ".split()] + ["Y_Plus"]
    values = np.column_stack([xyz, *(fields[k] for k in keys)])
    assert values.shape == (len(xyz), 16) and np.isfinite(values).all()
    assert values[:,3].min() > 0
    data = []
    for rank in range(6):
        path = Path(f"height-2-{rank}.bin")
        assert path.stat().st_size % 32 == 0
        data.append(np.fromfile(path,dtype="=f8").reshape(-1,4))
    wall = np.concatenate(data)
    assert len(wall) and np.isfinite(wall).all()
    bounds = wall[:,3]
    assert bounds.min() >= .0005 and bounds.max() <= .02
    # Compare every occurrence, including repeated points at marker boundaries.
    index = np.nonzero(fields["Y_Plus"]>0)[0]
    print("restart", len(xyz), "positive Y+", len(index))
    coords = np.ascontiguousarray(wall[:,:3]).view("V24").ravel()
    cloud = np.ascontiguousarray(xyz).view("V24").ravel()
    assert np.isin(coords,cloud).all()
    print("ordered sample counts", [len(a) for a in data], "repeated XYZ", len(wall)-len(np.unique(coords)))
    print("h0", bounds.min(), np.median(bounds), bounds.max())
    values.astype("=f8", copy=False).tofile("target.bin")


if __name__ == "__main__":
    assert __debug__ and sys.argv[1:] in (["build"], ["target"])
    if sys.argv[1] == "build":
        assert Path("replay").is_dir() and not Path("replay/run.log").exists()
        context = {}
        exec(compile(driver(), "replay_m6.py", "exec"), context)
        context["build"]()
    else:
        target()
