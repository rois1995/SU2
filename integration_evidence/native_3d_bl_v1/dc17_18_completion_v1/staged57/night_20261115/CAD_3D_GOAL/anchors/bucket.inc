// Keep the coarse grid's visitation order. Inside a bucket equal minima belong
// to the first input triangle, even when the nearer child is visited second.
struct WallBucket {
  using Triangles = std::vector<std::array<Point, 3>>;
  struct Node {
    AABB box;
    size_t begin = 0, end = 0, left = 0, right = 0;
  };
  std::vector<uint32_t> ids;
  std::vector<Node> tree;

  size_t Build(const std::vector<AABB>& boxes, size_t first, size_t last) {
    Node node;
    auto& box = node.box;
    box = boxes[ids[first]];
    for (size_t i = first + 1; i < last; ++i) {
      const auto& b = boxes[ids[i]];
      box.xmin = std::min(box.xmin, b.xmin);
      box.ymin = std::min(box.ymin, b.ymin);
      box.zmin = std::min(box.zmin, b.zmin);
      box.xmax = std::max(box.xmax, b.xmax);
      box.ymax = std::max(box.ymax, b.ymax);
      box.zmax = std::max(box.zmax, b.zmax);
    }
    if (last - first <= 8) {
      node.begin = first;
      node.end = last;
    } else {
      const double dx = box.xmax - box.xmin, dy = box.ymax - box.ymin, dz = box.zmax - box.zmin;
      const int axis = dx >= dy && dx >= dz ? 0 : (dy >= dz ? 1 : 2);
      const auto center = [&](uint32_t i) {
        const auto& b = boxes[i];
        return axis == 0 ? b.xmin + b.xmax : (axis == 1 ? b.ymin + b.ymax : b.zmin + b.zmax);
      };
      const size_t middle = first + (last - first) / 2;
      std::nth_element(ids.begin() + first, ids.begin() + middle, ids.begin() + last, [&](uint32_t i, uint32_t j) {
        return std::make_pair(center(i), i) < std::make_pair(center(j), j);
      });
      node.left = Build(boxes, first, middle);
      node.right = Build(boxes, middle, last);
    }
    tree.push_back(node);
    return tree.size() - 1;
  }

  void Nearest(Point q, const std::vector<AABB>& boxes, const Triangles& tris, double& best, int& triangle) const {
    const double incoming = best;
    const auto visit = [&](auto&& self, size_t index) -> void {
      const auto& n = tree[index];
      if (n.end) {
        for (size_t j = n.begin; j < n.end; ++j) {
          const auto id = ids[j];
          const double lower = boxes[id].MinDistSq(q);
          if (lower > best || lower >= incoming) continue;
          const auto& t = tris[id];
          const double d = PointToTriangleDistSq(q, t[0], t[1], t[2]);
          if (d < best || (d == best && d < incoming && int(id) < triangle)) {
            best = d;
            triangle = int(id);
          }
        }
        return;
      }
      size_t a = n.left, b = n.right;
      double da = tree[a].box.MinDistSq(q), db = tree[b].box.MinDistSq(q);
      if (db < da) {
        std::swap(a, b);
        std::swap(da, db);
      }
      if (da <= best && da < incoming) self(self, a);
      if (db <= best && db < incoming) self(self, b);
    };
    if (tree.back().box.MinDistSq(q) < incoming) visit(visit, tree.size() - 1);
  }
};
