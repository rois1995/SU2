// Private observer. Use the same non-physical open faces that set EdgeRing::border.
#include <set>

namespace SU2NativeLocal3D {
void AuditSkin(const WallSurfaceMesh& skin, const BLWallFrame& frame) {
  std::ofstream xyz("front-xyz.txt");
  xyz.exceptions(std::ios::failbit | std::ios::badbit);
  xyz << std::setprecision(17);
  for (size_t i = 0; i < skin.vertex_ids.size(); ++i) {
    const auto x = skin.coords.at(i);
    const auto n = frame.normal.at(i);
    xyz << skin.vertex_ids[i] << ' ' << x.x << ' ' << x.y << ' ' << x.z << ' '
        << n[0] << ' ' << n[1] << ' ' << n[2] << '\n';
  }
  std::ofstream out("front-wall.txt");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  for (const auto& face : skin.triangles)
    out << skin.vertex_ids.at(face[0]) << ' ' << skin.vertex_ids.at(face[1]) << ' '
        << skin.vertex_ids.at(face[2]) << '\n';
}

void AuditSizes(const std::unordered_map<Id, double>& sizes, const BLProtectionState& protection, int rank) {
  std::ofstream out("front-size-" + std::to_string(rank) + ".txt");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17);
  for (const auto& pair : sizes)
    if (protection.outer_skin_vertices.count(pair.first)) out << pair.first << ' ' << pair.second << '\n';
}

void AuditEdges(const Mesh& mesh, int rank, int stage) {
  static_assert(SU2Native3D::MaximumMetricEdge == 1.8, "Unexpected size gate");
  std::ofstream out("front-" + std::to_string(stage) + "-" + std::to_string(rank) + ".txt");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17);
  std::set<Edge> borders, physical;
  for (const auto& cell : mesh.Cells()) {
    if (!cell.live) continue;
    for (unsigned f = 0; f < 4; ++f) {
      if (cell.neighbors[f] >= 0) continue;
      const auto face = OrientedFace(cell.vertices, f);
      bool open = cell.neighbors[f] == Border;
      if (open) out << 'f';
      for (unsigned i = 0; i < 3; ++i) {
        if (open) out << ' ' << mesh.Points().at(face[i]).node.id;
        Edge e{face[i], face[(i+1)%3]};
        std::sort(e.begin(), e.end());
        (open ? borders : physical).insert(e);
      }
      if (open) out << '\n';
    }
  }
  for (auto use : mesh.Edges()) {
    auto e = use.edge;
    const double L = mesh.Length(e);
    if (!std::isfinite(L) || !(L > 0)) throw std::runtime_error("Invalid length");
    std::sort(e.begin(), e.end());
    if (borders.count(e) || L > SU2Native3D::MaximumMetricEdge)
      out << "e " << mesh.Points().at(e[0]).node.id << ' ' << mesh.Points().at(e[1]).node.id
          << ' ' << L << ' ' << physical.count(e) << '\n';
  }
}
}
