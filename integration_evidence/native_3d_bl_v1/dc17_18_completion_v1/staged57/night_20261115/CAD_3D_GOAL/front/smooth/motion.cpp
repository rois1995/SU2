/* Private post-construction experiment on complete signed stars from 690192. */
#include <Eigen/Dense>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using Vector = Eigen::Vector3d;
using Matrix = Eigen::Matrix3d;
using Map = Eigen::Map<Vector>;
using Input = Eigen::Map<const Vector>;
using Face = std::array<int,4>;

Matrix metric(const double* m) {
  Matrix t;
  t << m[0],m[1],m[2], m[1],m[3],m[4], m[2],m[4],m[5];
  return t;
}

struct Direction {
  Vector gradient = Vector::Zero();
  Matrix hessian = Matrix::Zero();

  void add(double residual, const Vector& derivative) {
    gradient += residual * derivative;
    hessian.noalias() += derivative * derivative.transpose();
  }
};

struct Score {
  double cost = 0.;
  std::array<double,3> worst{};
  int shape = 0, length = 0, either = 0;

  bool preserves(const Score& old) const {
    for (int i=0; i<3; ++i)
      if (worst[i] > old.worst[i]) return false;
    return shape <= old.shape && length <= old.length && either <= old.either;
  }
};

struct Row {
  Face v;
  int group;
  double ratio;
  Matrix mean;
  double scale;
  std::array<Matrix,4> endpoint;

  Row(const int* keys, int side, double floor, const double* m) : group(side), ratio(floor) {
    mean.setZero();
    for (int i=0; i<4; ++i) {
      v[i]=keys[i];
      endpoint[i]=metric(m+6*i);
      mean+=.25*endpoint[i];
    }
    const Eigen::LLT<Matrix> factor(mean);
    if (factor.info()!=Eigen::Success) throw std::runtime_error("non-SPD row");
    scale=factor.matrixLLT().diagonal().prod();
  }

  bool measure(const double* p, int variable, Score& score, Direction* direction) const {
    Vector x[4];
    for (int i=0; i<4; ++i) x[i]=Input(p+3*v[i]);
    const Vector u=x[1]-x[0], w=x[2]-x[0], z=x[3]-x[0];
    const Vector areas[4]={(w-u).cross(z-u),w.cross(z),z.cross(u),u.cross(w)};
    const double volume=u.dot(areas[1]);
    if (!(volume>0.)) return false;
    double span2=0.,area2=0.,sum=0.,longest=0.;
    double product[4]={1.,1.,1.,1.};
    Vector sumGrad=Vector::Zero(), lengthGrad=Vector::Zero(), detGrad=Vector::Zero();
    std::array<Vector,4> prodGrad;
    for (auto& g : prodGrad) g.setZero();
    for (int i=0; i<4; ++i) {
      area2=std::max(area2,areas[i].squaredNorm());
      if (direction && variable==v[i]) detGrad=areas[i]*((i ? 1. : -1.)/volume);
      for (int j=0; j<i; ++j) {
        const Vector d=x[i]-x[j];
        const Vector md=mean*d, mi=endpoint[i]*d, mj=endpoint[j]*d;
        const double t=d.dot(md), a=std::sqrt(d.dot(mi)), b=std::sqrt(d.dot(mj));
        if (!(t>0. && a>0. && b>0.)) return false;
        span2=std::max(span2,d.squaredNorm());
        sum+=t;
        product[i]*=t;
        product[j]*=t;
        double r=std::min(a,b)/std::max(a,b);
        const double L=std::max(a,b)*(2./3.)*(1+r+r*r)/(1+r);
        const int sign=int(variable==v[i])-int(variable==v[j]);
        if (direction && sign) {
          sumGrad+=2.*sign*md;
          const Vector dt=(2.*sign/t)*md;
          prodGrad[i]+=dt;
          prodGrad[j]+=dt;
        }
        if (L>longest) {
          longest=L;
          if (direction) {
            const double s=a+b;
            lengthGrad=(sign*(2./3.)/L)*((1.-b*b/(s*s))/a*mi+(1.-a*a/(s*s))/b*mj);
          }
        }
      }
    }
    if (!(volume>ratio*std::sqrt(span2*area2))) return false;
    const auto at=std::max_element(product,product+4)-product;
    const auto root=std::cbrt(volume*scale*.5);
    const double q=12.*root*root/sum;
    const double J=std::sqrt(2.)*volume*scale/std::sqrt(product[at]);
    const double excess[3]={.2/q,.05/J,longest/1.8};
    const bool bad=excess[0]>1. || excess[1]>1., large=excess[2]>1.;
    score.shape+=bad;
    score.length+=large;
    score.either+=bad || large;
    for (int i=0; i<3; ++i) {
      if (!(excess[i]>1.)) continue;
      const double gap=std::log(excess[i]);
      score.worst[i]=std::max(score.worst[i],gap);
      score.cost+=.5*gap*gap;
      if (!direction) continue;
      if (i==0) direction->add(gap,sumGrad/sum-(2./3.)*detGrad);
      if (i==1) direction->add(gap,.5*prodGrad[at]-detGrad);
      if (i==2) direction->add(gap,lengthGrad);
    }
    return std::isfinite(score.cost);
  }
};

struct Chord {
  int other;
  Vector initial;
};

using Scores=std::array<Score,4>;

struct Problem {
  std::vector<Row> rows;
  std::vector<std::vector<int>> star;
  std::vector<std::vector<Chord>> chords;

  bool evaluate(const double* x, int v, Scores& scores, Direction* direction=nullptr) const {
    for (const auto& c:chords[v]) {
      const Vector edge=Input(x+3*v)-Input(x+3*c.other);
      if (c.initial.dot(edge)<.5*c.initial.squaredNorm()) return false;
    }
    for (int index:star[v]) {
      const auto& row=rows[index];
      if (!row.measure(x,v,scores[row.group],direction)) return false;
    }
    return true;
  }

  bool move(double* x, int v, double scale, Vector normal) const {
    Scores old;
    Direction dir;
    if (!evaluate(x,v,old,&dir)) throw std::runtime_error("inadmissible input");
    if (dir.gradient.squaredNorm()==0.) return false;
    Matrix basis=Matrix::Identity();
    if (normal.squaredNorm()>0.) basis.noalias()-=normal*normal.transpose()/normal.squaredNorm();
    Matrix system=basis*dir.hessian*basis;
    system.diagonal().array()+=1./(scale*scale);
    Vector delta=-basis*system.llt().solve(basis*dir.gradient);
    if (!delta.allFinite()) throw std::runtime_error("non-finite step");
    if (delta.norm()>scale) delta*=scale/delta.norm();
    Map here(x+3*v);
    const Vector ref=here;
    for (double alpha=1.; alpha>std::numeric_limits<double>::epsilon(); alpha*=.5) {
      here=ref+alpha*delta;
      if (here==ref) break;
      Scores trial;
      if (!evaluate(x,v,trial)) continue;
      double diff=0.;
      bool accepted=true;
      for (int i=0; i<4; ++i) {
        accepted &= trial[i].preserves(old[i]);
        diff+=trial[i].cost-old[i].cost;
      }
      if (accepted && diff<0. && diff<=1.e-4*alpha*delta.dot(dir.gradient)) return true;
    }
    here=ref;
    return false;
  }
};
}  // namespace

extern "C" int improve(int n, int m, int c, const double* start, double* x, const double* axes, const double* h,
                       const int* ids, const double* floor, const int* pairs, const double* sensors,
                       const unsigned char* group, int sweeps, int* moves) {
  try {
    Problem problem;
    problem.star.resize(n);
    problem.chords.resize(n);
    problem.rows.reserve(m);
    for (int i=0; i<m; ++i) {
      problem.rows.emplace_back(ids+4*i,group[i],floor[i],sensors+24*i);
      for (int v:problem.rows.back().v) if (h[v]>0.) problem.star.at(v).push_back(i);
    }
    for (int i=0; i<c; ++i) {
      const int a=pairs[2*i],b=pairs[2*i+1];
      const Vector d=Input(start+3*a)-Input(start+3*b);
      problem.chords.at(a).push_back({b,d});
      problem.chords.at(b).push_back({a,-d});
    }
    for (int iter=0; iter<sweeps; ++iter) {
      int count=0;
      for (int id=0; id<n; ++id) {
        const int v=iter%2 ? n-1-id : id;
        if (h[v]>0.) count+=problem.move(x,v,h[v],Input(axes+3*v));
      }
      moves[iter]=count;
      if (!count) break;
    }
    return 1;
  } catch (const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 0;
  }
}

extern "C" double cost(double* x, const double* field, int v, double* gradient) {
  const int corners[4]={0,1,2,3};
  Direction dir;
  Score score;
  if (!Row(corners,0,0.,field).measure(x,v,score,&dir)) return -1.;
  Map output(gradient);
  output=dir.gradient;
  return score.cost;
}
