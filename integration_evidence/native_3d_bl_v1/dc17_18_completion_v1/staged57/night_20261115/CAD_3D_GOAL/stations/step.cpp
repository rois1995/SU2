// Local feasibility in the two free coordinates of an assigned layer station.
#include <Eigen/Dense>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

namespace {
using V = Eigen::Vector3d;
using P = Eigen::Vector2d;
using M = Eigen::Matrix3d;
using Plane = Eigen::Matrix<double, 3, 2>;
using Index = std::array<int, 4>;
constexpr double limit = 1.8;
constexpr double shape = .2 / 12;
const double jac = .05 / std::sqrt(2.);
using Counts = std::array<int, 5>;

struct Fit {
  Counts bad{};
  double loss = 0;
  P g = P::Zero();
  Eigen::Matrix2d H = Eigen::Matrix2d::Zero();

  void add(double residual, const P& gradient) {
    if (residual <= 0.) return;
    loss += .5 * residual * residual;
    g += residual * gradient;
    H += gradient * gradient.transpose();
  }
  bool preserves(const Fit& old) const {
    for (unsigned j = 0; j < bad.size(); ++j)
      if (bad[j] > old.bad[j]) return false;
    return loss < old.loss;
  }
};

struct Member {
  V point[3], volume_gradient;
  int corner[3];
  std::array<M,4> field;
  M mean;
  double fixed_sum = 0., fixed_product[3]{1.,1.,1.}, fixed_length = 0.;
  int moving;

  double edge(int j, const V& d, V& gradient) const {
    const V first = field[moving] * d, second = field[corner[j]] * d;
    const double a = std::sqrt(d.dot(first)), b = std::sqrt(d.dot(second));
    const double sum = a+b;
    // The integral is 2/3 (a+b-ab/(a+b)). Its gradient is regular also for a=b.
    gradient = (2./3./(sum*sum))*((a+2*b)*first+(b+2*a)*second);
    return (2./3.) * (sum-a*b/sum);
  }
  void set(int slot, const V* x, const Index& cell, const double* values, double weight) {
    for (int i=0; i<4; ++i) field[i] = Eigen::Map<const M>(values+9*i);
    const auto& m=field;
    moving = slot;
    mean = .25 * (m[0]+m[1]+m[2]+m[3]);
    for (int j=0; j<3; ++j) {
      corner[j] = (slot+j+1)%4;
      point[j] = x[cell[corner[j]]];
      for (int k=0; k<j; ++k) {
        const V v = point[j]-point[k];
        const double s = v.dot(mean*v);
        fixed_sum += s;
        fixed_product[j] *= s;
        fixed_product[k] *= s;
        const double a = std::sqrt(v.dot(m[corner[j]]*v)), b = std::sqrt(v.dot(m[corner[k]]*v));
        fixed_length = std::max(fixed_length, (2./3.)*(a+b-a*b/(a+b)));
      }
    }
    volume_gradient = ((slot&1) ? weight : -weight) * (point[1]-point[0]).cross(point[2]-point[0]);
  }

  bool visit(const V& p, const Plane& tangent, Fit& fit) const {
    const double volume = (p-point[0]).dot(volume_gradient);
    if (!(volume>0.)) return false;
    double sum = fixed_sum, product = 1., longest = fixed_length;
    V sum_g = V::Zero(), log_g = V::Zero();
    double length2[3];
    V g[3];
    for (int j=0; j<3; ++j) {
      const V d = p-point[j];
      g[j] = mean*d;
      const double l2 = d.dot(g[j]);
      if (!(l2>0.)) return false;
      length2[j] = l2;
      product *= l2;
      sum += l2;
      sum_g += g[j];
      log_g += g[j]/l2;
      V grad;
      const double l = edge(j,d,grad);
      if (!std::isfinite(l)) return false;
      longest = std::max(longest,l);
      if (l > limit) fit.add(l/limit-1., tangent.transpose()*grad/limit);
    }
    const double target = 2.*shape*sum*std::sqrt(shape*sum);
    const bool poor = volume < target;
    if (poor)
      fit.add(1.-volume/target, tangent.transpose()*(3.*volume/sum*sum_g-volume_gradient)/target);
    // Each of the four corners bounds the scaled Jacobian.
    bool flat = false;
    for (int i=0; i<4; ++i) {
      const double goal = jac*std::sqrt(i<3 ? fixed_product[i]*length2[i] : product);
      if (!(volume < goal)) continue;
      flat = true;
      const V z = i<3 ? V(g[i]/length2[i]) : log_g;
      fit.add(1.-volume/goal, tangent.transpose()*(volume*z-volume_gradient)/goal);
    }
    fit.bad[0] += poor;
    fit.bad[1] += flat;
    fit.bad[2] += poor || flat;
    fit.bad[3] += longest>limit;
    fit.bad[4] += poor || flat || longest>limit;
    return true;
  }
};

Plane axes(const V& n) {
  Plane t;
  t.col(0) = n.unitOrthogonal();
  t.col(1) = n.cross(t.col(0));
  return t;
}

bool change(V& x, const V& initial, const V& normal, const std::vector<Member>& star, int& gain) {
  const Plane t = axes(normal);
  Fit fit;
  for (const auto& member : star)
    if (!member.visit(x,t,fit)) return false;
  if (!(fit.loss>0. && fit.g.squaredNorm()>0.)) return false;
  fit.H.diagonal().array() += std::sqrt(std::numeric_limits<double>::epsilon()) * fit.H.trace();
  const P step = fit.H.ldlt().solve(-fit.g);
  if (!step.allFinite() || step.dot(fit.g)>=0.) return false;
  const P offset = t.transpose()*(x-initial);
  for (double alpha=1.; alpha>std::numeric_limits<double>::epsilon(); alpha*=.5) {
    const V test = initial + t*(offset+alpha*step);
    if (test==x) return false;
    Fit next;
    bool ok = true;
    for (const auto& member : star) {
      if (!member.visit(test,t,next) || !(next.loss < fit.loss)) {
        ok=false;
        break;
      }
    }
    if (!ok || !next.preserves(fit)) continue;
    gain += fit.bad[4]-next.bad[4];
    x=test;
    return true;
  }
  return false;
}
}  // namespace

extern "C" int improve(int nv, int nc, double* coordinates, const int* corners, const double* field, const double* w,
                        const double* normals, const unsigned char* free, const unsigned char* active, int budget) {
  static_assert(sizeof(V)==3*sizeof(double) && sizeof(M)==9*sizeof(double));
  std::vector<V> x(nv);
  for (int i=0; i<nv; ++i) x[i]=Eigen::Map<const V>(coordinates+3*i);
  const auto start=x;
  std::vector<Index> tet(nc);
  static_assert(sizeof(Index)==4*sizeof(int));
  std::memcpy(tet.data(),corners,nc*sizeof(Index));
  std::vector<std::vector<int>> incident(nv);
  std::vector<unsigned char> work(nv,0);
  for (int i=0; i<nc; ++i)
    for (int j=0; j<4; ++j) {
      const int s=tet[i][j];
      if (s<0 || s>=nv) return -1;
      if (free[s]) {
        incident[s].push_back(4*i+j);
        work[s] |= active[i];
      }
    }
  for (int it=0; it<budget; ++it) {
    int moved=0, gain=0;
    std::vector<unsigned char> next(nv,0);
    for (int k=0; k<nv; ++k) {
      const int v = it%2 ? nv-1-k : k;
      if (!work[v]) continue;
      std::vector<Member> star(incident[v].size());
      int count=0;
      for (int id : incident[v]) {
        const int i=id/4;
        star[count++].set(id%4,x.data(),tet[i],field+36*i,w[i]);
      }
      if (!change(x[v],start[v],Eigen::Map<const V>(normals+3*v),star,gain)) continue;
      ++moved;
      for (int id : incident[v])
        for (auto s : tet[id/4]) if (free[s]) next[s]=1;
    }
    std::printf("sweep=%d active=%d moved=%d gain=%d\n",it,
                int(std::count(work.begin(),work.end(),1)),moved,gain);
    std::fflush(stdout);
    if (!gain) break;
    work.swap(next);
  }
  for (int i=0; i<nv; ++i) {
    Eigen::Map<V> dest(coordinates+3*i);
    dest=x[i];
  }
  return 0;
}

extern "C" double derivatives(const double* p, const double* field, const double* normal, int j, double* gradient) {
  V x[4];
  M mean=M::Zero();
  for (int i=0; i<4; ++i) {
    x[i]=Eigen::Map<const V>(p+3*i);
    mean+=.25*Eigen::Map<const M>(field+9*i);
  }
  Member m;
  m.set(j,x,Index{0,1,2,3},field,std::sqrt(mean.determinant()));
  const auto t=axes(Eigen::Map<const V>(normal));
  Fit f;
  if (!m.visit(x[j],t,f)) return -1.;
  Eigen::Map<V> result(gradient);
  result=t*f.g;
  return f.loss;
}
