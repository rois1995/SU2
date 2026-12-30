void CheckFaceExchange(World& world) {
  Cell base{};
  for (unsigned j = 0; j < 4; ++j) base.v[j].id = j + 1;
  std::vector<Incidence> entries;
  const auto owner = [&](int j) { return j % world.size == world.rank; };
  if (owner(0)) Trace(entries, base, -1);
  for (int j = 0; j < 4; ++j) {
    auto part = base;
    part.v[j].id = 5;
    if (owner(j + 1)) Trace(entries, part, 1);
  }
  auto valid = entries;
  if (!SameBoundary(world, valid)) throw std::logic_error("Lost a valid 1-to-4 subdivision.");
  auto open = entries;
  if (owner(0)) open.pop_back();
  if (SameBoundary(world, open)) throw std::logic_error("Accepted an open subdivision.");
  auto flip = entries;
  if (owner(0)) flip.back().orientation *= -1;
  if (SameBoundary(world, flip)) throw std::logic_error("Accepted a reversed face.");
  // A second pair on the same interior face would have zero signed sum.
  if (owner(1)) entries.push_back({MakeFaceKey(1,2,5), 2});
  if (owner(2)) entries.push_back({MakeFaceKey(1,2,5), -2});
  if (SameBoundary(world, entries)) throw std::logic_error("Accepted four incident cells.");
  if (!world.rank) std::cout << "BL_FACE_EXCHANGE valid=1 open=0 reversed=0 duplicate=0" << std::endl;
}
