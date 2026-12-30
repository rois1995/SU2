    if (phase != Seed) {
      for (const auto& source : added) {
        auto row = layers.at(source.id);
        row.sensor = source.measured;
        Cell(row,source.level,source.panel,source.corner,source.axis,source.step,source.middle);
      }
    }
