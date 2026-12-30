void AuditFinal(const Owned& layers, const std::vector<BLWallSpec>& specs, const Owned& outer, int rank) {
  rows::census.Retained(layers, specs, outer, rank);
  if (!rank) {
    const auto& skin = rows::census.extrusion->outer_skin;
    std::ofstream out("front-" + study::tag + ".csv");
    out.exceptions(std::ios::badbit | std::ios::failbit);
    for (const auto& f : skin.triangles)
      out << skin.vertex_ids.at(f[0]) << ',' << skin.vertex_ids.at(f[1]) << ',' << skin.vertex_ids.at(f[2]) << '\n';
    out.close();
  }
}
