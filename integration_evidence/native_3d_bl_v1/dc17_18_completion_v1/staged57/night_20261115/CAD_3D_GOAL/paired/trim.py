from pathlib import Path
import sys
import hashlib

assert __debug__
root=Path(sys.argv[1])
def read(name,sha):
    text=(root/name).read_text()
    assert hashlib.sha256(text.encode()).hexdigest()==sha
    return text

def replace(s,a,b):
    assert s.count(a)==1
    return s.replace(a,b)

surface='Common/src/adaptation/native_local/CNativeLocalSurfaceGeometry3D.cpp'
s=read(surface,'13227331f23a44cced10ce3b654b556f62b1c980344c151e64aaaeb794de45c2')
a=s.index('  // A persistent UV is a seed.')
s=s[:a]+'''  std::vector<int> SheetNeighbors(Id facet, int primary, Point query) const {
    if (cad->owners.empty()) return {};
    const auto owner = state.Entity(facet);
    auto faces = cad->attachment.model->SmoothAdjacentFaces(primary, query);
    faces.erase(std::remove_if(faces.begin(), faces.end(), [&](int face) {
      return face == primary || !cad->owners.count({face, owner});
    }), faces.end());
    return faces;
  }

'''+s[a:]
s=replace(s,'''    if ((!best.valid || best.distance > SurfaceDistanceFactor * tol) && !cad->owners.empty()) {
      const auto owner = state.Entity(facet);
      for (int face : model.SmoothAdjacentFaces(primary, query)) {
        const double radius = best.valid ? best.distance : limit;
        if (face != primary && cad->owners.count({face, owner}) && model.FaceInRange(query, face, radius))
          consider(face);
      }
    }''','''    if (!best.valid || best.distance > SurfaceDistanceFactor * tol) {
      for (int face : SheetNeighbors(facet, primary, query))
        if (model.FaceInRange(query, face, best.valid ? best.distance : limit)) consider(face);
    }''')
s=replace(s,'''    const auto rim = cad->attachment.model->TrimDistance(q, primary, std::min({max_d, tol, best}), &budget);
    return std::min(best, rim);''','''    const auto& model = *cad->attachment.model;
    const auto radius = [&] { return std::min({max_d, tol, best}); };
    best = std::min(best, model.TrimDistance(q, primary, radius(), &budget));
    // The parent facet can span a smooth chart boundary even after its feature edge was split.
    if (best > limit) {
      for (int face : SheetNeighbors(facet, primary, q))
        if (model.FaceInRange(q, face, radius())) best = std::min(best, model.TrimDistance(q, face, radius(), &budget));
    }
    return best;''')
Path(surface).parent.mkdir(exist_ok=True,parents=True)
Path(surface).write_text(s)

test="UnitTests/Common/adaptation/CNativeGeometryBackend3D_tests.cpp"
s=read(test,'bd41430d08d583e8df6ac72586087a7ffa7af577322ed4d9d3aef9deeac0b8a2')
a=s.index('TEST_CASE("A wall seam spanning two smooth')
s=s[:a]+'''TEST_CASE("A split wall chord can use an adjacent trim only on its own sheet", "[.][CADMixedSeam]") {
  const char* step = std::getenv("SU2_NATIVE_CAD_TEST_MIXED");
  REQUIRE((step && *step));
  const auto model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(model);
  // Midpoint of a retained wing-root chord on curve 113. The primary chart ends before this point.
  const Point a{1045.781810883651, 120.0804224971392, 192.7018226773852};
  const Point b{1047.6599262940695, 120.07635371335924, 192.7631646582048};
  const Point q{(a.x + b.x) / 2., (a.y + b.y) / 2., (a.z + b.z) / 2.};
  const auto neighbors = model->SmoothAdjacentFaces(24, q);
  REQUIRE(std::find(neighbors.begin(), neighbors.end(), 25) != neighbors.end());
  auto budget = BackendBudget();
  auto [box, ref, geom, policy, support, entity] = MakeSymmetryBox(a, b, budget);
  REQUIRE(entity->Entity(1) == entity->Entity(0));
  REQUIRE(entity->Entity(1) != entity->Entity(2));
  const auto distance = [&](Id neighbor) {
    auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
    cad->model = model;
    cad->facet_to_cad_face.emplace(1, 24);
    cad->facet_to_cad_face.emplace(neighbor, 25);
    auto state = entity->WithCADAttachment(cad);
    SU2NativeLocal3D::StateSurfaceGeometry local(PlanarReference::WithParameters(ref, state), budget);
    return local.CADWallDistance(1, q, nullptr);
  };
  REQUIRE_FALSE(std::isfinite(model->TrimDistance(q, 24, .005, &budget)));
  const double bound = model->TrimDistance(q, 25, .005, &budget);
  REQUIRE(std::abs(bound - .00215949606919) < 1.e-9);
  CHECK(distance(2) > .005);
  CHECK(distance(0) == bound);
}

'''+s[a:]
Path(test).parent.mkdir(exist_ok=True,parents=True)
Path(test).write_text(s)
