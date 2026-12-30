"""Private continuation. Preserve the underlying UV results and all CAD sampling."""
from pathlib import Path
import hashlib
from transform import apply,replace

def update(unit):
    unit=apply(unit)
    unit=replace(unit,'  mutable std::vector<ProjCacheEntry> proj_cache;',Path('reuse.inc').read_text()+'  mutable std::vector<ProjCacheEntry> proj_cache;')
    unit=replace(unit,'''      const gp_Pnt qp(query.x, query.y, query.z);
      const gp_Pnt2d uv = rec.analyzer->ValueOfUV(qp, 1e-6);''',
                 '      const gp_Pnt2d uv = impl_->GlobalUV(face_id, query);')
    unit=replace(unit,'''      (selected.empty() || selected[size_t(hint_face)])) {''','''      (selected.empty() || selected[size_t(hint_face)]) &&
      (!require_in_trim || FaceInRange(query, hint_face, max_dist))) {''')
    return replace(unit,'''          if (cert.mesh_exceeding_tol || !CellInBall(rec, c.u0, c.v0, c.du, c.dv, q, face_tol - d_center))''',
                        '''          // A ball that cannot contain two opposite corners cannot enclose this parameter cell.
          const double radius = face_tol - d_center;
          if (cert.mesh_exceeding_tol || cell_rad > radius || !CellInBall(rec, c.u0, c.v0, c.du, c.dv, q, radius))''')

def instrument(data):
    data=replace(data,"struct CADModel3D::Impl {\n  static constexpr size_t kProjCacheSize",'''namespace {
struct FallbackAudit {
  size_t hits=0,misses=0,checked=0,bypassed=0,bounds=0;
  ~FallbackAudit() {
    const char* rank=std::getenv("OMPI_COMM_WORLD_RANK");
    if (!rank) return;
    std::ofstream out(std::string("projections-")+rank+".log");
    out<<"hits "<<hits<<" misses "<<misses<<" checked "<<checked
       <<" rejected_diameter "<<bypassed<<" tested_boxes "<<bounds<<std::endl;
  }
} reuse_audit;
}
struct CADModel3D::Impl {
  static constexpr size_t kProjCacheSize''')
    data=replace(data,'if (saved.face == face && saved.point == key) return saved.uv;', '''if (saved.face == face && saved.point == key) {
      if ((reuse_audit.hits++ % 257) == 0) {
        const auto check=faces[face].analyzer->ValueOfUV(gp_Pnt(point.x, point.y, point.z), 1e-6);
        if (saved.uv.X()!=check.X() || saved.uv.Y()!=check.Y()) throw std::logic_error("CAD UV reuse mismatch");
        ++reuse_audit.checked;
      }
      return saved.uv;
    }
    ++reuse_audit.misses;''')
    return replace(data,'          if (cert.mesh_exceeding_tol || cell_rad > radius || !CellInBall(',
                 '''          if (!cert.mesh_exceeding_tol) ++(cell_rad > radius ? reuse_audit.bypassed : reuse_audit.bounds);
          if (cert.mesh_exceeding_tol || cell_rad > radius || !CellInBall(''')

if __name__=="__main__":
    import sys
    prod=update(Path(sys.argv[1]).read_text())
    for name,s in (("unit",prod),("audit",instrument(prod))):
        print(name,hashlib.sha256(s.encode()).hexdigest())
