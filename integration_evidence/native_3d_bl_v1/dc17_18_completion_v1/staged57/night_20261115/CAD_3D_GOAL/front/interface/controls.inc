namespace SU2NativeLocal3D {
namespace transition {
void CheckCuts() {
  Cut flow(6);
  flow.Add(0, 2, Never);
  flow.Add(2, 3, 5.);
  flow.Add(2, 4, 3.);
  flow.Add(3, 5, Never);
  flow.Add(4, 5, Never);
  flow.Add(5, 1, 7.);
  if (flow.Solve() != 7. || !flow.Selected(5)) throw std::logic_error("Directed cone cost.");
  Cut blocked(3);
  blocked.Add(0, 2, Never);
  blocked.Add(2, 1, Never);
  if (blocked.Solve() != Never) throw std::logic_error("Forced blocked face.");
  for (const double h : {1.15, .8}) {
    const Point x[5] = {{0., 0., -h}, {0., 0., h}, {1., 0., 0.}, {-.5, .866, 0.}, {-.5, -.866, 0.}};
    Owned owned;
    for (unsigned j = 0; j < 3; ++j) {
      auto& c = owned[j + 1];
      c.cell.id = j + 1;
      c.sensor_present = true;
      unsigned k = 0;
      for (auto v : {0u, 1u, 2u + j, 2u + ((j + 1) % 3)}) c.cell.v[k++] = {v + 1, x[v]};
      for (unsigned a = 0; a < 2; ++a) c.physical[a] = {true, 2 * j + a};
    }
    Mesh mesh(owned);
    mesh.Check();
    const auto changed = Reconnect(mesh, 0);
    mesh.Check();
    IdSequence cells(3);
    mesh.WriteBack(owned, cells);
    if (changed.done != (h > 1.) || owned.size() != (h > 1. ? 2 : 3))
      throw std::runtime_error("Missed the clean central edge removal.");
    std::set<Id> facets;
    for (const auto& pair : owned) {
      for (const auto& f : pair.second.physical)
        if (f.present) facets.insert(f.facet);
      for (unsigned j = 1; j < 4; ++j)
        for (unsigned k = 0; k < j; ++k)
          if (NodalEdgeLength(pair.second, j, k) > SU2Native3D::MaximumMetricEdge)
            throw std::runtime_error("Residual long edge in bipyramid.");
    }
    if (facets.size() != 6) throw std::runtime_error("Lost a bipyramid surface.");
  }
}
}  // namespace transition
}  // namespace SU2NativeLocal3D
