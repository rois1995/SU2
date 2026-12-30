struct Incidence {
  FaceKey face;
  int orientation;  // +1, -1 for an old face and +2, -2 for a new face

  template <class Stream>
  void Fields(Stream& stream) {
    stream(face.v, orientation);
  }
};

void Trace(std::vector<Incidence>& entries, const Cell& t, int side) {
  const int tag = side < 0 ? 1 : 2;
  for (unsigned j = 0; j < 4; ++j) {
    const auto a = t.v[(j + 1) % 4].id, b = t.v[(j + 2) % 4].id, c = t.v[(j + 3) % 4].id;
    const bool odd = ((a > b) + (a > c) + (b > c) + j) % 2;
    entries.push_back({MakeFaceKey(a, b, c), odd ? -tag : tag});
  }
}

// Each internal face has one incident tetrahedron per side. Check multiplicity
// before cancelling opposite signs, including pairs on different ranks.
bool MatchingFaces(std::vector<Incidence>& entries) {
  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) { return a.face.v < b.face.v; });
  for (size_t i = 0; i < entries.size();) {
    const auto key = entries[i].face;
    if (key.v[0] == key.v[1] || key.v[1] == key.v[2]) return false;
    bool seen[2][2]{};
    do {
      const auto orientation = entries[i++].orientation;
      if (!orientation || orientation < -2 || orientation > 2) return false;
      bool& present = seen[std::abs(orientation) - 1][orientation > 0];
      if (present) return false;
      present = true;
    } while (i < entries.size() && entries[i].face == key);
    if (seen[0][1] - seen[0][0] != seen[1][1] - seen[1][0]) return false;
  }
  return true;
}

bool SameBoundary(World& world, std::vector<Incidence>& entries) {
  if (world.size == 1) return MatchingFaces(entries);
  std::vector<std::vector<Incidence>> target;
  rows::Local(world, [&] {
    target.resize(world.size);
    for (const auto& e : entries) target[FaceKeyHash{}(e.face) % world.size].push_back(e);
    std::vector<Incidence>().swap(entries);
  });
  entries = world.exchange(target);
  return !world.reduce<unsigned>(!MatchingFaces(entries), CPassiveComm::Op::MAX);
}
