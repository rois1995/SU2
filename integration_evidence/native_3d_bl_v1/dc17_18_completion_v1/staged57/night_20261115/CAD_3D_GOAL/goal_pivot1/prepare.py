from pathlib import Path
import hashlib
import sys
def generate(path,edits):
    s=(Path(sys.argv[1])/path).read_text()
    for a,b in edits:
        assert s.count(a)==1,a
        s=s.replace(a,b)
    out=Path("new")/path
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(s)
    print(hashlib.sha256(out.read_bytes()).hexdigest()," "+path)
shared="mesh_.points_[edge[0]].border || mesh_.points_[edge[1]].border"
quality="    if (!SurfaceQuadQualityImproves(mesh_.points_, shell.faces[0]"
generate("Common/src/adaptation/native_local/CNativeLocalCore3DSurfaceFlips.inc",[
 ("its ends are no rank-border points;", "its ends are local (quality swaps also admit one shared end on an exact planar quad);"),
 ("  if ("+shared+") return SurfaceFlipRefusal::EndBorder;", """  const bool shared = mesh_.points_[edge[0]].border || mesh_.points_[edge[1]].border;
  if (shared && (!quality_mode_ || (mesh_.points_[edge[0]].border && mesh_.points_[edge[1]].border)))
    return SurfaceFlipRefusal::EndBorder;"""),
 (quality,Path("planar.inc").read_text()+quality),
 ("      if ("+shared+") continue;","      if ("+shared.replace("||","&&")+") continue;")])
anchor='TEST_CASE("SURF1A a long surface edge is flipped'
generate("UnitTests/Common/adaptation/CNativeLocalCore3DSurface_tests.cpp",[(anchor,Path("test.inc").read_text()+anchor)])
