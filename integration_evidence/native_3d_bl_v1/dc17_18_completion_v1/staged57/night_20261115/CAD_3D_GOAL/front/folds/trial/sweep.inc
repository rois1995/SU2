  std::map<Id, Slot> candidates;
  const auto collect = [&] {
    candidates.clear();
    size_t bad = 0;
    for (auto face : mesh_.PhysicalFaces()) {
      const auto facet = mesh_.SurfaceFaceAt(face).facet;
      if (geometry_.CADFaceForFacet(facet) < 0 || !wall_marker(facet)) continue;
      const auto t = OrientedFace(mesh_.cells_[face.cell].vertices, face.face);
      const auto& p = mesh_.points_;
      if (PrismCost(p[t[0]], p[t[1]], p[t[2]]) <= 1.) continue;
      ++bad;
      for (auto s : t) candidates.emplace(p[s].node.id, s);
    }
    return bad;
  };
  const auto bad = collect(), original = candidates.size();
  size_t changed = 0, removed = 0, moved = 0;
  if (!candidates.empty()) {
    ++mesh_.sweep_;
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
    for (const auto& [id, slot] : candidates)
      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker, false)) {
        ++changed;
        removed += mesh_.points_[slot].removed;
      }
    // A changed sector can put a different point opposite a poor panel.
    if (changed) collect();
    for (const auto& [id, slot] : candidates)
      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker, true)) ++moved;
  }
  if (report_)
    std::cout << "NATIVE3D_BL_WALL panels=" << bad << " candidates=" << original
              << " removed=" << removed << " reconnected=" << changed - removed << " moved=" << moved
              << " seconds=" << CADClock(true) - start << std::endl;
  return changed + moved;
}
