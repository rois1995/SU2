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
