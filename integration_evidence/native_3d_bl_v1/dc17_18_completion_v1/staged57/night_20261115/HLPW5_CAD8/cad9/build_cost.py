"""Instrument the internal specific-face OCCT solve in one private translation unit."""
from build_h8 import build, root, read, insert, compile_copy
from pathlib import Path
import shlex
import subprocess
import tempfile

name = "CNativeCADReference3D.cpp"
cad = read(name, "51660a59d0d4fa49d15c0f6df95b1c215bb9e88936fca7da9dc9efe646d6a3b2")
target = "CADProjection CADModel3D::ProjectOnSpecificFace(Point query, int face_id, bool with_curvature,"
cad = insert(cad, target, Path("specific_cost.inc").read_text())
start = cad.index(target)
end = cad.index("CADProjection CADModel3D::ProjectOnFaceWithGuess(", start)
segment = insert(cad[start:end], "  if (face_id < 0", "  cost::Probe meter{{face_id, query.x, query.y, query.z, with_curvature, need_normal}, out};")
segment = insert(segment, "      const gp_Pnt2d uv = rec.analyzer->ValueOfUV(", "      meter.slow = true;")
driver = Path("tip_trace.cpp").read_text()
a = driver.index("  SU2NativeGeometry::AtlasBudget budget;")
b = driver.index("int main(")
unit = "#include <chrono>\n#include <map>\n" + cad[:start] + segment + cad[end:] + "\n"
unit += driver[:a] + Path("cost_probe.inc").read_text() + "\n" + driver[b:]
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=root) as work:
    # tip_trace includes adaptation/ and parallelization/ relative to Common/include.
    unit = unit.replace('#include "adaptation/', '#include "../../include/adaptation/').replace(
        '#include "parallelization/', '#include "../../include/parallelization/')
    assert unit.count("meter.slow = true;") == unit.count("cost::Probe meter") == 1
    obj = compile_copy(name, unit, Path(work))
    subprocess.run([link[0], "-o", str(root/"cost"), obj, *link[link.index("-Wl,--as-needed"):]], cwd=build, check=True)
