void CheckMerge() {
  const Point x[] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, {-.03, 0, 0}, {.03, 0, 0}, {0, 0, 1}, {0, 0, -1}};
  const unsigned face[][3] = {{0, 1, 5}, {5, 4, 0}, {0, 4, 3}, {4, 5, 3}, {3, 5, 2}, {5, 1, 2}};
  std::vector<TerminalCell> cells(12);
  Fusion move{4, 5, {}, {}, {}};
  for (size_t i = 0; i < cells.size(); ++i) {
    auto& c = cells[i];
    c.layer = i >= 6;
    for (unsigned j = 0; j < 4; ++j) {
      const auto v = j == 3 ? 6u + c.layer : face[i % 6][c.layer ? 2 - j : j];
      c.cell.v[j] = {v, x[v]};
      c.constrained[j] = c.measured[j] = c.sensor[j] = {.25, 0., 0., .25, 0., .25};
    }
    move.star.push_back(i);
  }
  auto valid = move;
  if (!InteriorEdge(valid, cells) || !Fit(valid, cells, .004) || valid.removed != 4)
    throw std::logic_error("Lost a valid contraction");
  auto inverted = move;
  inverted.p = {2., 0., 0.};
  if (Fit(inverted, cells, .004)) throw std::logic_error("Inverted contraction accepted");
  cells[1].physical = 8;
  if (InteriorEdge(move, cells)) throw std::logic_error("Protected contraction accepted");
  cells[1].physical = 0;
  for (auto& c : cells)
    for (unsigned j = 0; j < 4; ++j) c.constrained[j].xx = c.measured[j].xx = c.sensor[j].xx = 400.;
  if (Fit(move, cells, .004)) throw std::logic_error("Wide contraction accepted");
  Point p;
  if (!CommonEnd({-.03, 0, 0}, {.1, 0, 1}, {.03, 0, 0}, {-.1, 0, 1}, p) || std::abs(p.x) > 1.e-14 ||
      std::abs(p.z + .003) > 1.e-14)
    throw std::logic_error("Common endpoint left its tangent planes");
}
