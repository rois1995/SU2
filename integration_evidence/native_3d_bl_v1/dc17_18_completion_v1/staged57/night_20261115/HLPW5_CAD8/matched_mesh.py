"""Pair the captured v9 STEP reference with the precise symmetry coordinates it records."""
import math
from pathlib import Path
import shutil
import sys


def pair(original):
    ref = Path("HLPW5_TC1_Adapt.su2.native_ref")
    new = ref.with_suffix("")
    assert __debug__ and ref.is_file() and not new.is_symlink() and not new.exists()
    with ref.open() as stream:
        assert stream.readline().strip() == "SU2_NATIVE_REFERENCE_3D 9"
        nm, nf, *rest = map(int, stream.readline().split()[:7])
        assert (nm, nf, rest[-2]) == (8, 85104, 42554)
        names = [stream.readline().strip().strip('"') for _ in range(nm)]
        coords, plane = {}, set()
        for _ in range(nf):
            fields = stream.readline().split()
            assert len(fields) == 14
            for i in (2,6,10):
                node = int(fields[i])
                xyz = tuple(map(float,fields[i+1:i+4]))
                assert coords.setdefault(node,xyz) == xyz and all(map(math.isfinite,xyz))
                if names[int(fields[1])] == "Symmetry":
                    plane.add(node)
                    assert abs(xyz[1]) <= 1e-12
    assert len(coords) == 42554 and len(plane) == 3688
    changed = []
    with open(original) as src, new.open("x") as dst:
        for line in src:
            dst.write(line)
            if line.startswith("NPOIN="):
                break
        count = int(line.split()[1])
        assert count == 219472
        for node in range(count):
            line = src.readline()
            fields = line.split()
            assert len(fields) == 4 and int(fields[3]) == node
            if node in coords and tuple(map(float,fields[:3])) != coords[node]:
                x,y,z = coords[node]
                assert node in plane and (float(fields[0]), float(fields[2])) == (x,z)
                changed.append(abs(float(fields[1])-y))
                line = f"{fields[0]} {y:.17g} {fields[2]} {node}\n"
            dst.write(line)
        shutil.copyfileobj(src,dst)
    print("prepared mesh", count, "boundary", len(coords), "symmetry", len(plane),
          "changed", len(changed), "max", max(changed))
    assert len(changed)==187 and max(changed)<=1e-4


if __name__ == "__main__":
    pair(sys.argv[1])
