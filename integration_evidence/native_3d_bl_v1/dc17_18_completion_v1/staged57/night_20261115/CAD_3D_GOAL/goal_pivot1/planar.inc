    if (shared) {
      // The unshared endpoint owns a complete star. Prove that the two diagonals cross in one plane
      // so replacing the triangles cannot change the domain next to the frozen partition faces.
      const auto& parent = shell.parents[0];
      const auto apex = mesh_.cells_[parent.cell].vertices[parent.face];
      const auto point = [&](Slot v) { return mesh_.points_[v].node.p; };
      const auto separates = [&](Slot i, Slot j, Slot u, Slot v) {
        const auto first = SU2Native3D::Orientation(point(i), point(j), point(u), point(apex));
        const auto last = SU2Native3D::Orientation(point(i), point(j), point(v), point(apex));
        return (first < 0 && last > 0) || (first > 0 && last < 0);
      };
      if (SU2Native3D::Orientation(point(edge[0]), point(edge[1]), point(shell.c), point(shell.d)) != 0 ||
          !separates(edge[0], edge[1], shell.c, shell.d) || !separates(shell.c, shell.d, edge[0], edge[1]))
        return SurfaceFlipRefusal::EndBorder;
    }
