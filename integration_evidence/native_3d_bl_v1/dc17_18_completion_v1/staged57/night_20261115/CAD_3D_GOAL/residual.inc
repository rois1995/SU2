      const int fid = geometry.CADFaceForFacet(face.facet);
      const auto& distances = row.measured.distances;
      const double worst = *std::max_element(distances.begin(), distances.end());
      const double target = geometry.Tolerance(face.facet);
      if (fid >= 0 && (worst > target || row.measured.unconverged)) {
        auto outward = [&](PhysicalFace pf) {
          const auto v = OrientedFace(cells_[pf.cell].vertices, pf.face);
          const auto a = points_[v[0]].node.p, b = points_[v[1]].node.p, c = points_[v[2]].node.p;
          const Point u{b.x - a.x, b.y - a.y, b.z - a.z}, w{c.x - a.x, c.y - a.y, c.z - a.z};
          Point n{u.y*w.z - u.z*w.y, u.z*w.x - u.x*w.z, u.x*w.y - u.y*w.x};
          const double len = std::hypot(n.x, n.y, n.z);
          return Point{n.x / len, n.y / len, n.z / len};
        };
        const auto n = outward(parent);
        double angle = -1;
        for (auto edge : FaceEdges(OrientedFace(cells_[parent.cell].vertices, parent.face))) {
          for (auto other : SurfaceParents(edge, EdgeRing(edge, parent.cell))) {
            if (other.cell == parent.cell && other.face == parent.face) continue;
            const auto m = outward(other);
            angle = std::max(angle, std::acos(std::clamp(n.x*m.x + n.y*m.y + n.z*m.z, -1., 1.)) * 180 / std::acos(-1.));
          }
        }
        const auto choice = chosen_edge_by_face.find(face.v);
        residuals << fid << ',' << face.v[0] << ',' << face.v[1] << ',' << face.v[2] << ',' << target << ','
                  << worst << ',' << row.measured.unconverged << ',' << angle << ',';
        if (choice == chosen_edge_by_face.end()) {
          residuals << "-1,-1,-1,-1\n";
        } else {
          const auto hit = refusal_by_edge.find(choice->second);
          residuals << int(row.reason) << ',' << choice->second[0] << ',' << choice->second[1] << ','
                    << (hit == refusal_by_edge.end() ? -1 : int(hit->second)) << '\n';
        }
      }
