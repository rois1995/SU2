  // Only the seed-independent OCCT fallback is reusable across local and global queries.
  struct FaceUV {
    std::array<uint64_t, 3> point{};
    int face = -1;
    gp_Pnt2d uv;
  };
  mutable std::vector<FaceUV> fallback;

  gp_Pnt2d GlobalUV(int face, Point point) const {
    if (fallback.empty()) fallback.resize(kProjCacheSize);
    const auto key = CanonicalPointKey(point);
    uint64_t hash = uint64_t(face);
    for (auto v : key) hash = (hash ^ v) * 1099511628211ULL;
    hash ^= hash >> 32;
    hash ^= hash >> 16;
    auto& saved = fallback[hash & (kProjCacheSize - 1)];
    if (saved.face == face && saved.point == key) return saved.uv;
    const auto uv = faces[face].analyzer->ValueOfUV(gp_Pnt(point.x, point.y, point.z), 1e-6);
    if (std::isfinite(uv.X()) && std::isfinite(uv.Y())) saved = {key, face, uv};
    return uv;
  }
