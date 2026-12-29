// Fixed-field experiment on a complete archived mesh, including both sides of the BL interface.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

using V = std::array<double,3>;
using M = std::array<double,6>;
using Tet = std::array<int,4>;
static V sub(V a,V b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
static V mul(V a,double t) { return {a[0]*t,a[1]*t,a[2]*t}; }
static V cross(V a,V b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
static double dot(V a,V b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static V metric_product(const M& m,V x) {
  return {m[0]*x[0]+m[1]*x[1]+m[2]*x[2],m[1]*x[0]+m[3]*x[1]+m[4]*x[2],m[2]*x[0]+m[4]*x[1]+m[5]*x[2]};
}
static double volume(const M& m) {
  return std::sqrt(m[0]*(m[3]*m[5]-m[4]*m[4])+m[1]*(m[2]*m[4]-m[1]*m[5])+m[2]*(m[1]*m[4]-m[2]*m[3]));
}
static V solve(const M& m,V rhs) {
  const double a=std::sqrt(m[0]),b=m[1]/a,c=m[2]/a,d=std::sqrt(m[3]-b*b),e=(m[4]-b*c)/d;
  const double x=rhs[0]/a,y=(rhs[1]-b*x)/d,z=(rhs[2]-c*x-e*y)/(m[5]-c*c-e*e);
  const double v=(y-e*z)/d;
  return {(x-b*v-c*z)/a,v,z};
}

struct Loss {
  double sum=0;
  V gradient{};
  M curvature{};
  void add(double residual,V g) {
    sum+=residual*residual;
    gradient=sub(gradient,mul(g,-residual));
    for (int k=0,i=0;i<3;i++)
      for (int j=i;j<3;j++) curvature[k++]+=g[i]*g[j];
  }
};

// Differentiation moves one corner only. The determinant varies affinely along the segment.
static bool score(const V* points,const Tet& t,const M* field,int vertex,Loss& loss) {
  const V a=sub(points[t[1]],points[t[0]]),b=sub(points[t[2]],points[t[0]]),c=sub(points[t[3]],points[t[0]]);
  const double v=dot(a,cross(b,c));
  if (!(v>64*std::numeric_limits<double>::epsilon()*std::sqrt(dot(a,a)*dot(b,b)*dot(c,c)))) return false;
  M m{};
  for (int i=0;i<4;i++) for (int j=0;j<6;j++) m[j]+=.25*field[i][j];
  double total=0, product[4]={1.,1.,1.,1.};
  V dt{},dp[4]{};
  for (int i=0;i<3;i++) for (int j=i+1;j<4;j++) {
    const V x=sub(points[t[i]],points[t[j]]),mx=metric_product(m,x);
    const double r=dot(x,mx);
    total+=r;
    product[i]*=r;
    product[j]*=r;
    const int sign=(vertex==t[i])-(vertex==t[j]);
    const V du=mul(mx,2*sign);
    dt=sub(dt,du);
    dp[i]=sub(dp[i],mul(du,1/r));
    dp[j]=sub(dp[j],mul(du,1/r));
    const auto u=metric_product(field[i],x),w=metric_product(field[j],x);
    const double s=std::sqrt(dot(x,u)),h=std::sqrt(dot(x,w)),f=s*s+s*h+h*h;
    const double length=(2./3.)*f/(s+h);
    if (length>1.8) {
      auto g=sub(mul(u,s+2*h),mul(w,-(h+2*s)));
      loss.add(std::log(length/1.8),mul(g,sign/(f*(s+h))));
    }
  }
  const int corner=std::max_element(product,product+4)-product;
  const double size=v*volume(m);
  const double q=12*std::pow(size/2,2./3.)/total,j=std::sqrt(2./product[corner])*size;
  if (!(q>0 && j>0 && std::isfinite(q+j))) return false;
  if (q<.2 || j<.05) {
    const auto dv=vertex==t[0]?cross(sub(b,a),sub(c,a)):
                  vertex==t[1]?cross(c,b):vertex==t[2]?cross(a,c):cross(b,a);
    if (q<.2) loss.add(std::log(.2/q),sub(mul(dv,2./(3*v)),mul(dt,1/total)));
    if (j<.05) loss.add(std::log(.05/j),sub(mul(dv,1/v),mul(dp[corner],.5)));
  }
  return std::isfinite(loss.sum);
}

extern "C" int improve(int nv,int nc,V* x,const Tet* cells,const M* field,const V* normal,
                       const unsigned char* fixed,int count) {
  std::vector<std::vector<int>> star(nv);
  std::vector<unsigned char> active(nv),next(nv);
  std::vector<V> base(x,x+nv);
  double energy=0;
  for (int i=0;i<nc;i++) {
    Loss loss;
    if (!score(x,cells[i],field+4*i,-1,loss)) return 1;
    energy+=loss.sum;
    for (int v:cells[i]) {
      star[v].push_back(i);
      if (loss.sum>0) active[v]=1;
    }
  }
  for (int pass=0;pass<count;pass++) {
    int moved=0,attempted=0;
    for (int v=0;v<nv;v++) {
      if (!active[v] || fixed[v]) continue;
      Loss now;
      M scale{};
      for (int i:star[v]) {
        if (!score(x,cells[i],field+4*i,v,now)) return 2;
        for (int k=0;k<4;k++) for (int j=0;j<6;j++) scale[j]+=field[4*i+k][j];
      }
      if (!now.sum) continue;
      attempted++;
      for (int j=0;j<6;j++) now.curvature[j]+=scale[j]*std::sqrt(now.sum)/(4*star[v].size());
      const auto n=normal[v];
      const auto direction=[&](const M& matrix) {
        auto move=solve(matrix,now.gradient);
        if (dot(n,n)>0) {
          const auto z=solve(matrix,n);
          move=sub(move,mul(z,dot(n,move)/dot(n,z)));
        }
        return move;
      };
      // Vanishing residuals remove the metric damping. Keep the normal equations positive at working precision.
      static bool captured=false;
      if (!captured && !std::isfinite(dot(now.gradient,direction(now.curvature)))) {
        std::printf("singular %d %d loss %.17g normal %.17g matrix",pass,v,now.sum,dot(n,n));
        for (auto entry:now.curvature) std::printf(" %.17g",entry);
        std::puts("");
        captured=true;
      }
      const double scale_max=std::max({now.curvature[0],now.curvature[3],now.curvature[5]});
      for (int k:{0,3,5}) now.curvature[k]+=std::sqrt(std::numeric_limits<double>::epsilon())*scale_max;
      const auto move=direction(now.curvature);
      const double descent=dot(now.gradient,move);
      if (!std::isfinite(descent)) return 3;
      if (!(descent>0)) continue;
      const auto start=x[v];
      for (double alpha=1;alpha>=0x1p-22;alpha*=.5) {
        x[v]=sub(start,mul(move,alpha));
        x[v]=sub(x[v],mul(n,dot(n,sub(x[v],base[v]))));
        Loss trial;
        bool valid=true;
        for (int i:star[v]) {
          if (!score(x,cells[i],field+4*i,-1,trial) || trial.sum>=now.sum) { valid=false; break; }
        }
        if (valid && trial.sum<now.sum-.0002*alpha*descent) {
          energy+=trial.sum-now.sum;
          moved++;
          for (int i:star[v]) for (int w:cells[i]) next[w]=1;
          break;
        }
        x[v]=start;
      }
    }
    std::printf("sweep %d active %d moved %d energy %.14g\n",pass+1,attempted,moved,energy);
    std::fflush(stdout);
    if (!moved) break;
    active.swap(next);
    std::fill(next.begin(),next.end(),0);
  }
  return 0;
}

extern "C" int check() {
  const M f[4]={{1,0,0,3,0,4},{2,.1,.2,2,.1,3},{1,0,0,1,0,1},{4,0,0,1,0,8}};
  V x[4]={{0,0,0},{2.5,0,0},{0,1.4,0},{.4,.5,.006}};
  const Tet t{0,1,2,3};
  for (int i:t) {
    Loss ref;
    if (!score(x,t,f,i,ref)) return 4;
    for (int j=0;j<3;j++) {
      const auto a=x[i][j];
      const double step=1.e-7;
      Loss plus,minus;
      x[i][j]=a+step;
      if (!score(x,t,f,i,plus)) return 5;
      x[i][j]=a-step;
      if (!score(x,t,f,i,minus)) return 6;
      x[i][j]=a;
      const double err=std::abs((plus.sum-minus.sum)/(4*step)-ref.gradient[j]);
      if (err>1.e-6*(1+std::abs(ref.gradient[j]))) return 7;
    }
  }
  std::swap(x[1],x[2]);
  Loss invalid;
  return score(x,t,f,0,invalid)?8:0;
}
