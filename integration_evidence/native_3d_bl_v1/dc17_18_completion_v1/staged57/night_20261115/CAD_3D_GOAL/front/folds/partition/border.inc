  RemoteSurface remote;
  if (other) {
    const auto& row = cells.at(other);
    const unsigned face = other == 9 ? 2 : 3;
    REQUIRE(row.physical[face].present);
    remote = RemoteSurface::FromFaces({{row.cell, face}}, SurfaceContactMargin(geom.Tolerance()));
    cells.erase(other);
  }
  Mesh mesh(cells, other != 0, opts);
  const auto boundary = [&] {
    using Vertex = std::tuple<Id, double, double, double>;
    std::set<std::array<Vertex, 3>> faces;
    for (const auto& cell : mesh.Cells()) {
      if (!cell.live) continue;
      for (unsigned j = 0; j < 4; ++j) {
        if (cell.neighbors[j] != Border) continue;
        const auto face = OrientedFace(cell.vertices, j);
        std::array<Vertex, 3> signature;
        for (size_t k = 0; k < face.size(); ++k) {
          const auto& p = mesh.Points()[face[k]];
          CHECK(p.border);
          signature[k] = Vertex{p.node.id, p.node.p.x, p.node.p.y, p.node.p.z};
        }
        std::rotate(signature.begin(), std::min_element(signature.begin(), signature.end()), signature.end());
        faces.insert(signature);
      }
    }
    return faces;
  };
  const auto before = boundary();
  REQUIRE(before.size() == (other ? 3 : 0));
  for (const auto& row : mesh.Points())
    if (row.node.id == 7) REQUIRE(row.border == (other == 1));
