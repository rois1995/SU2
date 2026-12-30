
// Verify a serial publication after ownership has been discarded. Use the same
// boundary-cell witness and closed-box test as VerifyPassContact.
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

namespace publication {
using namespace SU2NativeLocal3D;
using SU2Native3D::Cell;
using Triangle = std::array<uint32_t, 3>;
using Tet = std::array<uint32_t, 4>;
struct Incidence {
  Triangle nodes;
  int32_t owner;  // Zero for a marker. Sign records the orientation of a cell's face.
};

void require(bool ok, const std::string& reason) {
  if (!ok) throw std::runtime_error(reason);
}

Incidence face(Triangle t, int32_t owner) {
  if (t[0] > t[1]) std::swap(t[0], t[1]), owner = -owner;
  if (t[1] > t[2]) std::swap(t[1], t[2]), owner = -owner;
  if (t[0] > t[1]) std::swap(t[0], t[1]), owner = -owner;
  return {t, owner};
}

void check(std::istream& input) {
  input.exceptions(std::ios::badbit | std::ios::failbit);
  auto read = [&](const char* key) {
    std::string tag;
    uint64_t value;
    input >> tag >> value;
    require(tag == key && value && value < INT32_MAX, key);
    return static_cast<uint32_t>(value);
  };
  require(read("NDIME=") == 3, "dimension");
  std::vector<Tet> tets(read("NELEM="));
  uint32_t type, id;
  for (size_t i = 0; i < tets.size(); ++i) {
    auto& t = tets[i];
    input >> type >> t[0] >> t[1] >> t[2] >> t[3] >> id;
    require(type == 10 && id == i, "tetrahedron");
  }
  std::vector<Point> points(read("NPOIN="));
  for (size_t i = 0; i < points.size(); ++i) {
    auto& p = points[i];
    input >> p.x >> p.y >> p.z >> id;
    require(id == i, "node");
  }
  auto cell = [&](size_t i) {
    Cell c;
    c.id = i;
    for (unsigned j = 0; j < 4; ++j) {
      auto k = tets[i][j];
      c.v[j] = {k, points.at(k)};
    }
    return c;
  };
  std::vector<Incidence> faces;
  const auto markers = read("NMARK=");
  std::set<std::string> tags;
  for (size_t m = 0; m < markers; ++m) {
    std::string tag, name;
    input >> tag >> name;
    require(tag == "MARKER_TAG=" && tags.insert(name).second, "marker");
    auto n = read("MARKER_ELEMS=");
    while (n--) {
      Triangle t;
      input >> type >> t[0] >> t[1] >> t[2];
      require(type == 5, "boundary triangle");
      faces.push_back(face(t, 0));
    }
  }
  input.exceptions(std::ios::badbit);
  input >> std::ws;
  require(input.eof(), "trailing mesh data");
  auto boundary = faces.size();
  faces.reserve(boundary + 4 * tets.size());
  std::vector<char> used(points.size());
  SU2Native3D::KernelStats stats;
  for (size_t i = 0; i < tets.size(); ++i) {
    const auto c = cell(i);
    const auto& v = c.v;
    if (!(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p, &stats) > 0))
      throw std::runtime_error("nonpositive cell " + std::to_string(i));
    const auto& t = tets[i];
    for (auto k : t) used[k] = true;
    const auto s = static_cast<int32_t>(i + 1);
    faces.push_back(face({t[1], t[2], t[3]}, s));
    faces.push_back(face({t[0], t[2], t[3]}, -s));
    faces.push_back(face({t[0], t[1], t[3]}, s));
    faces.push_back(face({t[0], t[1], t[2]}, -s));
  }
  require(std::find(used.begin(), used.end(), 0) == used.end(), "unused point");
  std::cout << "points=" << points.size() << " positive=" << tets.size()
            << " exact_fallbacks=" << stats.exact_orientations << " markers=" << markers
            << " boundary=" << boundary << std::endl;
  std::sort(faces.begin(), faces.end(), [](const auto& a, const auto& b) { return a.nodes < b.nodes; });
  std::vector<uint32_t> skin;
  std::vector<std::pair<uint32_t, uint32_t>> edges;
  for (size_t i = 0; i < faces.size(); i += 2) {
    const auto& t = faces[i].nodes;
    if (i + 1 == faces.size() || t != faces[i+1].nodes || (i+2 < faces.size() && t == faces[i+2].nodes))
      throw std::runtime_error("incidence " + std::to_string(t[0]) + " " + std::to_string(t[1]) +
                               " " + std::to_string(t[2]));
    const auto a = faces[i].owner, b = faces[i+1].owner;
    if (a && b) {
      require((a < 0) != (b < 0), "co-oriented internal face");
      continue;
    }
    const auto owner = a ? a : b;
    require(owner != 0, "orphan marker");
    skin.push_back(std::abs(owner)-1);
    for (unsigned j = 0; j < 3; ++j) {
      auto u = t[j], v = t[(j+1)%3];
      if (owner < 0) std::swap(u, v);
      edges.emplace_back(u, v);
    }
  }
  require(skin.size() == boundary, "marker coverage");
  std::vector<Incidence>().swap(faces);
  std::sort(edges.begin(), edges.end());
  require(std::adjacent_find(edges.begin(), edges.end()) == edges.end(), "nonmanifold edge");
  for (auto edge : edges) {
    std::swap(edge.first, edge.second);
    require(std::binary_search(edges.begin(), edges.end(), edge), "open edge");
  }
  std::sort(skin.begin(), skin.end());
  skin.erase(std::unique(skin.begin(), skin.end()), skin.end());
  std::cout << "inner_pairs=" << (4*tets.size()-boundary)/2 << " skin_cells=" << skin.size()
            << " closed_edges=" << edges.size()/2 << std::endl;
  std::vector<ContactBox> boxes;
  for (auto i : skin) boxes.push_back(BoundsOf(cell(i)));
  auto tree = BuildTree(skin.size(), [&](size_t i) -> const ContactBox& { return boxes[i]; });
  std::vector<unsigned long> hits;
  uint64_t calls = 0;
  for (size_t i = 0; i < tets.size(); ++i) {
    const auto c = cell(i);
    const auto box = BoundsOf(c);
    Query(tree.get(), box, hits);
    for (auto j : hits) {
      if (i == skin.at(j) || !Meets(box, boxes[j])) continue;
      ++calls;
      if (!SU2Native3D::ConformingDisjoint(c, cell(skin[j])))
        throw std::runtime_error("contact " + std::to_string(i) + " " + std::to_string(skin[j]));
    }
  }
  std::cout << "checked=" << calls << " contacts=0" << std::endl;
}
}  // namespace publication

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int rc = 0;
  try {
    publication::require(argc == 2, "one SU2 mesh required");
    std::ifstream input(argv[1]);
    publication::check(input);
  } catch (const std::exception& e) {
    std::cerr << "invalid " << e.what() << std::endl;
    rc = 1;
  }
  SU2_MPI::Finalize();
  return rc;
}
