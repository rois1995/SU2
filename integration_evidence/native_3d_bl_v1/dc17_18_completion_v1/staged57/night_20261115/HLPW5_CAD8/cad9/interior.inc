    // Track the independent inverse witness and its three possible diagonals on this frozen input.
    unsigned seen = 0;
    for (Slot c = 0; c < mesh.Cells().size(); ++c) {
      const auto& cell = mesh.Cells()[c];
      if (!cell.live) continue;
      for (unsigned k = 0; k < 4; ++k) {
        if (cell.neighbors[k] != Physical) continue;
        const auto face = mesh.SurfaceFaceAt({c,k});
        unsigned count = 0;
        for (auto v : face.v) count += (v == 64451 || v == 66257 || v == 67937);
        if (count < 2) continue;
        const auto f = OrientedFace(cell.vertices,k);
        const auto sample = geometry.Samples(face);
        auto selected = std::find_if(mesh.cad_defect_candidates_.begin(),mesh.cad_defect_candidates_.end(),
                                    [&](const auto& candidate){return candidate.cell==c && candidate.face==k;});
        std::cout << "M6_INTERIOR face=" << geometry.CADFaceForFacet(face.facet) << " active="
                  << (selected==mesh.cad_defect_candidates_.end() ? -1 : int(selected->refusal))
                  << " samples=" << sample.distances[0] << "/" << sample.distances[1] << "/"
                  << sample.distances[2] << "/" << sample.distances[3];
        for (unsigned j = 0; j < 3; ++j)
          std::cout << " " << mesh.Points()[f[j]].node.id << "=" << mesh.Length({f[j],f[(j+1)%3]});
        std::cout << std::endl;
        ++seen;
      }
    }
    if (seen!=4) throw std::runtime_error("M6 inverse witness star changed before recovery.");
