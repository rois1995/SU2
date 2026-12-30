"""Build the sparse active constraint fixture from existing, signed implementations."""
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
def source(path,key):
    s=Path(path).read_bytes()
    assert sha256(s).hexdigest()==key,path
    return s.decode()
def cut(s,a,b):
    start=s.index(a)
    return s[start:s.index(b,start)]
root=Path(sys.argv[1])/'Common'
assert "constexpr size_t PatchOptimizerWork = 200;" in (root/"include/adaptation/CNativeLocalCore3D.hpp").read_text()
src=root/'src/adaptation/native_local'
bl=source(src/'CNativeLocalBL3D.cpp','6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b')
h=source(root/'include/adaptation/CNativeLocalBL3D.hpp','7e7fa9956b6eb1559df0dc86ca276d58a93e4b125d22f4b3f23633d12a93e0ba')
motion=source(src/'CNativeLocalBLMotion.inc','a3c810d972f7e44f13d33dca9638a3e8791d8be2055efb3e6d8c75a8b3565940')
stars=source('original.inc','891ec4590aef6ca75ee197dea00be003b1df23f6daf49c889c64ab0b63668d48')
source('base.inc','b586cb681d987f00df4b0241982ede258ce92c6e60e3ceb9033c49893ea45360')
solve=Path('solve.inc').read_text()
updated=stars.replace(cut(stars,'struct Feasibility {','template <class Range'),solve+'\n')
Path('CNativeLocalBLStars.inc').write_text(updated)
math=(cut(h,'inline Point CanonicalBLPoint','/*! H0:')+cut(bl,'Point Add(Point','\n}')+'\n}\n'
    +cut(bl,'double TetHeightRatio','\n}')+'\n}\n'
    +cut(motion,'struct MotionConstraint','namespace clearance {')
    +cut(stars,'struct Variable {','struct Feasibility {'))
Path('evaluate.inc').write_text(math)
