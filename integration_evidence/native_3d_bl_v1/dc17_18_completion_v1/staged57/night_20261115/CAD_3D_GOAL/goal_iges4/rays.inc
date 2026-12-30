// Track radial rays independently of global numbering. A new fan inherits
// the offset of its last unsplit station.
namespace study {
struct Ray {
  Vec3 axis;
  unsigned j, n;
  Point center;
  double radius;
  Point p;
};
std::map<Id, Ray> rays;

bool Radial(Id a, Id b) {
  const auto left = rays.find(a), right = rays.find(b);
  if (left == rays.end() || right == rays.end()) return true; // common origin
  return uint64_t(left->second.j) * right->second.n == uint64_t(right->second.j) * left->second.n;
}
}  // namespace study
