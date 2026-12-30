namespace {
namespace front {
void CheckRetiling() {
  // Slides in the tangent plane must never create a nearly coplanar last increment.
  const std::array<Point,4> slab{{{0.,0.,0.},{1.,0.,0.},{0.,1.,0.},{0.,0.,.1}}};
  const auto bound = LayerFloor(slab,.1,.004);
  if (!(bound > .0002 && bound < .0004) ||
      TetHeightRatio(slab[0],slab[1],slab[2],Point{.75,.25,1.e-10}) >= bound)
    throw std::logic_error("Failed to protect a partial prism.");
  const std::vector<Point> x{{0., 0., -1.}, {0., 0., 1.}, {1., 0., 0.}, {-.5, .866, 0.}, {-.5, -.866, 0.}};
  const std::vector<VolCellRef> mesh{{1, {0, 1, 2, 3}}, {2, {0, 1, 3, 4}}, {3, {0, 1, 4, 2}}};
  std::vector<Vec3> motion(x.size());
  motion[0] = {3., 0., 0.};
  for (const bool open : {false, true}) {
    auto input = mesh;
    if (open) input.pop_back();
    std::vector<size_t> bad;
    for (size_t i = 0; i < input.size(); ++i) {
      const auto t = input[i].pts;
      if (!IsPositiveTet(Add(x[0], motion[0]), x[1], x[t[2]], x[t[3]])) bad.push_back(i);
    }
    if (bad.size() != (open ? 1 : 2)) throw std::logic_error("Incorrect bipyramid fixture.");
    Retiling patch;
    patch.Propose(input, x, motion, .004, bad);
    if (open) {
      if (bad.size() != 1 || !patch.old.empty()) throw std::logic_error("Modified an incomplete cavity.");
    } else {
      if (!bad.empty() || patch.old.size() != 3 || patch.fresh.size() != 2 || !patch.Conforms(input))
        throw std::logic_error("Missed the visible post-advance triangulation.");
      patch.fresh.pop_back();
      if (patch.Conforms(input)) throw std::logic_error("Unmatched front faces.");
    }
  }
}
}  // namespace front
}  // namespace
