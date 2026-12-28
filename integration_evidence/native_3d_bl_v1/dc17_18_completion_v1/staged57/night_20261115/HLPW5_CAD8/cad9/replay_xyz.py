"""Isolate the mixed STEP ASCII coordinate round trip in a private copy."""
from pathlib import Path
import filecmp
import subprocess
import sys
import numpy as np
from capcheck import read_su2, read_restart

assert __debug__
solver, ranks = sys.argv[1:]
original = Path("../mixbase1")
continuous, isolated = original / "continuous", original / "isolated"
for filename in ["inputs.sha256", "outputs.sha256"]:
    subprocess.run(["sha256sum", "--quiet", "-c", filename], cwd=original, check=True)
for f in ["seed.dat", "input.su2.native_ref", "input.su2.native_bl_base", "run.cfg"]:
    Path(f).symlink_to(isolated / f)

# Write only values which the SU2 ASCII writer replaced with zero.
points, _, _ = read_restart(continuous / "restart_flow_adap_00001.dat")
old = read_su2(isolated / "input.su2").P
assert np.array_equal(old, np.where(abs(points) < 1.e-300, 0., points))
lines = (isolated / "input.su2").read_text().splitlines(True)
start = next(i+1 for i,line in enumerate(lines) if line.startswith("NPOIN="))
for row, dim in zip(*np.where(old != points)):
    values = lines[start+row].split("\t")
    assert float(values[dim]) == 0
    values[dim] = format(points[row,dim], ".16e")
    lines[start+row] = "\t".join(values)
with Path("input.su2").open("x") as f:
    f.writelines(lines)
assert np.array_equal(read_su2(Path("input.su2")).P, points)
print("restored", np.count_nonzero(old != points), "coordinates", flush=True)

with Path("run.log").open("x") as f:
    subprocess.run(["mpirun","--bind-to","none","--mca","btl","self,vader,tcp",
                    "-np",ranks,solver,"run.cfg"], stdout=f, stderr=subprocess.STDOUT, check=True)
before, _, _ = read_restart(Path("restart_flow_adap_00000.dat"))
print("solver input coordinate differences", np.count_nonzero(points != before))
assert np.array_equal(before, points)
for name in ["mesh_out_adap_00001.su2"+suffix for suffix in ("",".native_ref",".native_bl_base")] + [
        "restart_flow_adap_00001.dat"]:
    print(name, "equal to continuous", filecmp.cmp(name,continuous/name.replace("00001","00002"),shallow=False),
          "equal to old isolated", filecmp.cmp(name,isolated/name,shallow=False))
