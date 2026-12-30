  for (size_t t = 0; t < incident.size(); ++t)
    if (incident[t].layer) solver.bounds[t].LayerClearance(x, solver.variables, outer_floor);
  std::vector<Id> chords;
  for (const auto& pair : phase.replacement) {
    const auto& arc = pair.second;
    for (unsigned j = 0; j < arc.intervals; ++j) {
      const auto a = arc.PointId(j);
      const auto first = index.find(a), second = index.find(a + 1);
      const auto mobile = [&](auto it) {
        return it != index.end() && solver.variables[it->second].scale > 0.;
      };
      if (mobile(first) || mobile(second)) chords.push_back(a);
    }
  }
  std::sort(chords.begin(), chords.end());
  for (const auto a : chords) solver.bounds.push_back(Bound::Chord(index.at(a), index.at(a + 1), x));
