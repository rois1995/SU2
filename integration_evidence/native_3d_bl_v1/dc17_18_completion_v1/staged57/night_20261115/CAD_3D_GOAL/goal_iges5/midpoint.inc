      Corners corner;
      std::array<double,4> spacing;
      for (unsigned j = 0; j < 4; ++j) {
        const auto s = tet[j] % 3;
        corner[j] = tet[j] < 6 ? s : tet[j];
        spacing[j] = tet[j] < 6 ? half.height[s] : .5 * (half.height[s] + half.height[Next(s)]);
      }
      census.Cell(measured, layer, half.panel, corner, half.axis, spacing, level);
