
// Verify a serial publication after ownership has been discarded. Use the same
// boundary-cell witness and closed-box test as VerifyPassContact.
#include <fstream>
#include <iostream>
#include <set>
#include <map>
#include <iomanip>
#include <Eigen/Eigenvalues>
#include <Eigen/Geometry>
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

struct Failure {
  uint64_t id, v[4];
  Point p[4];
  double q, j, volume, length[6], tangent[6], normal[6];
  uint32_t panel;
  uint8_t level, marker, skin, stop, crease, partial;
  uint8_t station[4], role[6], reserved[4];
};
static_assert(sizeof(Failure) == 328);
// Distinguish all vertices of a rejected cell from the two endpoints of an offending edge.
namespace gradient {
enum Flags : unsigned {
  Bad=1, Shape=2, Severe=4, Layer=8, Exterior=16, Large=32, Probe=64, Other=128,
  Terminal=256, Sector=512, Initial=1024, Near=2048, Boundary=4096, NearSevere=8192, NearLarge=16384
};

std::array<unsigned,4> flags(const Failure& row) {
  unsigned common = Bad;
  const bool shape = row.q < .2 || row.j < .05;
  if (shape) common |= Shape;
  if (row.q < .05 || row.j < .0125) {
    common |= Severe | Probe | (row.level ? Layer : Exterior);
    if (row.level == 1) common |= Initial;
    if (row.partial) common |= Terminal;
    if (row.crease & 128) common |= Sector;
  }
  std::array<unsigned,4> result{};
  int e = 0;
  bool diagonal = false, other = shape;
  for (int i = 1; i < 4; ++i) {
    for (int j = 0; j < i; ++j, ++e) {
      if (row.length[e] <= 1.8) continue;
      if (row.length[e] > 4.) common |= Large;
      if (row.role[e] == 4) result[row.station[i] < row.station[j] ? i : j] |= Probe;
      if (row.role[e] == 3 && row.length[e] <= 1.9) diagonal = true;
      else other = true;
    }
  }
  if (other || !diagonal) common |= Other;
  for (auto& f : result) f |= common;
  return result;
}

using V = Eigen::Vector3d;
using M = Eigen::Matrix3d;
struct Neighbor {
  V dx, area;
};

void survey(const std::vector<Point>& points, const std::vector<Tet>& tets, std::vector<unsigned>& tag) {
  const size_t n = points.size();
  std::vector<size_t> first(n+1);
  for (const auto& cell : tets) {
    unsigned local = 0;
    for (auto i : cell) local |= tag[i];
    for (auto i : cell) {
      ++first[i+1];
      if (local & Bad) tag[i] |= Near;
      if (local & Severe) tag[i] |= NearSevere;
      if (local & Large) tag[i] |= NearLarge;
    }
  }
  for (size_t i = 1; i <= n; ++i) first[i] += first[i-1];
  std::vector<uint32_t> star(first.back());
  auto cursor = first;
  for (size_t k = 0; k < tets.size(); ++k)
    for (auto v : tets[k]) star[cursor[v]++] = k;
  std::fill(cursor.begin(),cursor.end(),0);
  std::vector<double> gain(n);
  std::vector<Neighbor> row;
  std::vector<uint32_t> touched;
  double affine = 0., constant = 0.;
  for (uint32_t v = 0; v < n; ++v) {
    if (tag[v] & Boundary) continue;
    const auto& p = points[v];
    row.assign(1,{V::Zero(),V::Zero()});
    touched.clear();
    double total = 0.;
    for (size_t k = first[v]; k < first[v+1]; ++k) {
      std::array<size_t,3> s;
      unsigned j = 0;
      for (auto w : tets[star[k]]) {
        if (w == v) continue;
        if (!cursor[w]) {
          const auto& x = points[w];
          cursor[w] = row.size();
          touched.push_back(w);
          row.push_back({V{x.x-p.x,x.y-p.y,x.z-p.z},V::Zero()});
        }
        s.at(j++) = cursor[w];
      }
      require(j == 3, "invalid stencil");
      const V& a = row[s[0]].dx;
      const V& b = row[s[1]].dx;
      const V& c = row[s[2]].dx;
      const V g[3] = {b.cross(c), c.cross(a), a.cross(b)};
      const double vol = g[0].dot(a);
      total += std::abs(vol);
      const V opposite = g[0]+g[1]+g[2];
      for (j = 0; j < 3; ++j) row[s[j]].area += std::copysign(1.,vol)*(g[j]+opposite);
    }
    for (auto w : touched) cursor[w] = 0;
    require(total > 0., "empty stencil");
    M test = M::Zero();
    V mean = V::Zero();
    for (size_t j = 1; j < row.size(); ++j) {
      row[j].area /= 2.*total;
      mean += row[j].dx;
      test += row[j].area*row[j].dx.transpose();
      row[0].area += row[j].area;
    }
    affine = std::max(affine,(test-M::Identity()).cwiseAbs().maxCoeff());
    mean /= row.size();
    for (auto& a : row) a.dx -= mean;
    // X=QR. Form the three rows of R before taking the Gram matrix to
    // avoid squaring the condition number of a thin layer.
    M R = M::Zero();
    for (unsigned j = 0; j < 3; ++j) {
      for (const auto& a : row) R(j,j) += a.dx[j]*a.dx[j];
      R(j,j) = std::sqrt(R(j,j));
      require(R(j,j)>0., "singular star");
      for (auto& a : row) a.dx[j] /= R(j,j);
      for (unsigned k = j+1; k < 3; ++k) {
        for (const auto& a : row) R(j,k) += a.dx[j]*a.dx[k];
        for (auto& a : row) a.dx[k] -= R(j,k)*a.dx[j];
      }
    }
    constant = std::max(constant,2.*(R*row[0].area).norm());
    M gram = M::Zero();
    for (const auto& a : row) {
      const V b = R*a.area;
      gram += b*b.transpose();
    }
    Eigen::SelfAdjointEigenSolver<M> solver;
    solver.computeDirect(gram,Eigen::EigenvaluesOnly);
    require(solver.info()==Eigen::Success, "stencil eigensystem");
    gain[v] = std::sqrt(solver.eigenvalues().maxCoeff());
    require(std::isfinite(gain[v]) && gain[v]>0., "stencil gain");
  }
  std::cout << std::setprecision(16) << "GG errors affine=" << affine << " constant=" << constant << '\n';
  std::vector<double> sample;
  auto report = [&](const char* name, unsigned include, unsigned exclude) {
    sample.clear();
    size_t at=0, boundary=0;
    double sum=0.;
    for (size_t v=0; v<n; ++v) {
      if ((tag[v]&include)!=include || (tag[v]&exclude)) continue;
      if (tag[v]&Boundary) { ++boundary; continue; }
      if (sample.empty() || gain[v]>gain[at]) at=v;
      sample.push_back(gain[v]);
      sum+=gain[v];
    }
    std::cout << "GG " << name << " n=" << sample.size() << " boundary=" << boundary;
    if (!sample.empty()) {
      std::sort(sample.begin(),sample.end());
      auto percentile=[&](double q) {
        const double pos=q*(sample.size()-1);
        const size_t i=pos;
        return sample[i]+(pos-i)*(sample[size_t(std::ceil(pos))]-sample[i]);
      };
      const auto& p=points[at];
      std::cout << " sum=" << sum << " p50=" << percentile(.5) << " p95=" << percentile(.95)
                << " p99=" << percentile(.99) << " max=" << gain[at] << " point=" << at
                << " x=" << p.x << " y=" << p.y << " z=" << p.z;
    }
    std::cout << '\n';
  };
  report("all",0,0);
  report("clear",0,Bad);
  report("adjacent_clear",Near,Bad);
  report("near_severe_clear",NearSevere,Bad);
  report("near_large_clear",NearLarge,Bad);
  report("rejected",Bad,0);
  report("shape",Shape,0);
  report("severe",Severe,0);
  report("severe_BL",Layer,0);
  report("severe_outer",Exterior,0);
  report("severe_first",Initial,0);
  report("severe_terminal",Terminal,0);
  report("severe_sector",Sector,0);
  report("only_mild_diagonals",Bad,Other);
  report("over4",Large,0);
  report("probe",Probe,0);
}
}  // namespace gradient
// The solver discards the original ids on publication. Require a bijection on
// recorded points, followed by unique incidence of each recorded tetrahedron.
void verify(const std::vector<Point>& points, const std::vector<Tet>& tets, char** reports,
            std::vector<unsigned>& tag) {
  using Position = std::array<double, 3>;
  struct Node {
    uint64_t id;
    uint32_t index = UINT32_MAX;
    unsigned mask = 0;
  };
  std::map<Position, Node> positions;
  std::map<uint64_t, const Node*> vertices;
  std::set<uint64_t> cells;
  std::vector<std::array<const Node*,4>> rows;
  for (int rank = 0; rank < 6; ++rank) {
    std::ifstream input(reports[rank], std::ios::binary);
    require(input.is_open(), "missing failure ledger");
    Failure row;
    while (input.read(reinterpret_cast<char*>(&row), sizeof(row))) {
      require(cells.insert(row.id).second, "duplicate failure record");
      std::array<const Node*,4> nodes;
      const auto mask = gradient::flags(row);
      for (unsigned j = 0; j < 4; ++j) {
        const auto p = row.p[j];
        require(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "invalid observation");
        auto& v = positions.try_emplace(Position{p.x,p.y,p.z}, Node{row.v[j]}).first->second;
        require(v.id == row.v[j] && vertices.emplace(v.id, &v).first->second == &v, "inconsistent recorded point");
        v.mask |= mask[j];
        nodes[j] = &v;
      }
      rows.push_back(nodes);
    }
    require(input.eof() && !input.bad() && input.gcount() == 0, "partial failure record");
  }
  for (uint32_t i = 0; i < points.size(); ++i) {
    const auto& p = points[i];
    const auto it = positions.find({p.x,p.y,p.z});
    if (it == positions.end()) continue;
    require(it->second.index == UINT32_MAX, "ambiguous published point");
    it->second.index = i;
    tag[i] |= it->second.mask;
  }
  std::map<Tet, bool> required;
  for (const auto& nodes : rows) {
    Tet t;
    for (unsigned j = 0; j < 4; ++j) {
      t[j] = nodes[j]->index;
      require(t[j] != UINT32_MAX, "missing recorded coordinate");
    }
    std::sort(t.begin(), t.end());
    require(required.emplace(t, false).second, "duplicate recorded incidence");
  }
  size_t found = 0;
  for (auto t : tets) {
    std::sort(t.begin(), t.end());
    const auto it = required.find(t);
    if (it == required.end()) continue;
    require(!it->second, "duplicate published incidence");
    it->second = true;
    ++found;
  }
  require(found == rows.size(), "missing recorded incidence");
  std::cout << "verified rejected=" << found << " positions=" << positions.size() << std::endl;
}

void check(std::istream& input, char** reports) {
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
  if (reports) {
    std::vector<unsigned> tag(points.size());
    for (const auto& edge : edges) tag[edge.first] |= gradient::Boundary;
    verify(points,tets,reports,tag);
    gradient::survey(points,tets,tag);
  }
}
}  // namespace publication

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int rc = 0;
  try {
    publication::require(argc == 2 || argc == 8, "one SU2 mesh required");
    std::ifstream input(argv[1]);
    publication::check(input, argc == 8 ? argv + 2 : nullptr);
  } catch (const std::exception& e) {
    std::cerr << "invalid " << e.what() << std::endl;
    rc = 1;
  }
  SU2_MPI::Finalize();
  return rc;
}
