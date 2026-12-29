// Pair two rows on the same triangle. A vertex 6+i bisects the intermediate edge i -> (i+1)%3.
using Trio = std::array<unsigned,3>;
using Quad = std::array<unsigned,4>;
using Vec = std::array<double,3>;
constexpr unsigned next(unsigned i) {return (i+1)%3;}

template<class Apply>
void fan(unsigned root, unsigned marked, unsigned earlier, bool reverse, Apply emit) {
  const unsigned pivot=6+root;
  const auto cone=[&](unsigned a,unsigned b,unsigned c) {
    Quad tet{pivot,a,b,c};
    if (reverse) std::swap(tet[1],tet[2]);
    emit(tet);
  };
  cone(0,2,1);
  for(unsigned i=0;i<3;++i) {
    if(i==root) continue;
    const auto j=next(i);
    if(marked&(1u<<i)) {
      cone(i,j,6+i);
      cone(i,6+i,3+i);
      cone(j,3+j,6+i);
    } else if(bool(earlier&(1u<<i))!=reverse) {
      cone(i,j,3+i);
      cone(j,3+j,3+i);
    } else {
      cone(i,j,3+j);
      cone(i,3+j,3+i);
    }
  }
}

struct Sample {
  Point x;
  Tensor m;
};

Sample middle(const Sample& a,const Sample& b) {
  return {{.5*(a.x.x+b.x.x),.5*(a.x.y+b.x.y),.5*(a.x.z+b.x.z)},
          {.5*(a.m.xx+b.m.xx),.5*(a.m.xy+b.m.xy),.5*(a.m.xz+b.m.xz),
           .5*(a.m.yy+b.m.yy),.5*(a.m.yz+b.m.yz),.5*(a.m.zz+b.m.zz)}};
}

using Section = std::array<Sample,9>;

struct Trial {
  double load=0, ratio=1;
  unsigned cells=0,reason=0;
  bool valid() const {return reason==0;}
  void append(const Section& p,Quad t) {
    const Tetrahedron x{p[t[0]].x,p[t[1]].x,p[t[2]].x,p[t[3]].x};
    const std::array<const Tensor*,4> m{&p[t[0]].m,&p[t[1]].m,&p[t[2]].m,&p[t[3]].m};
    ++cells;
    if(!(Orientation(x[0],x[1],x[2],x[3])>0)) {reason|=1;return;}
    const auto shape=CheckedShape(x,m);
    if(!(shape.mean_ratio>=MinimumMeanRatio && shape.minimum_scaled_jacobian>=MinimumScaledJacobian)) reason|=2;
    load=std::max({load,MinimumMeanRatio/shape.mean_ratio,MinimumScaledJacobian/shape.minimum_scaled_jacobian});
    for(unsigned a=0;a<4;++a)for(unsigned b=a+1;b<4;++b) {
      const auto L=MetricLength(x[a],x[b],*m[a],*m[b]);
      if(!(L<=MaximumMetricEdge)) reason|=4;
      load=std::max(load,L/MaximumMetricEdge);
    }
  }
};

struct Row {
  Section p;
  unsigned earlier=0;
  unsigned bad=0;
  bool full=false;
  unsigned Long(bool reverse) const {
    unsigned mask=0;
    for(unsigned i=0;i<3;++i) {
      const auto j=next(i);
      const auto long_link=[&](unsigned a,unsigned b) {
        return MetricLength(p[a].x,p[b].x,p[a].m,p[b].m)>MaximumMetricEdge;
      };
      if(long_link(3+i,3+j) || ((bool(earlier&(1u<<i))!=reverse)?long_link(3+i,j):long_link(i,3+j))) mask|=1u<<i;
    }
    return mask;
  }
};

Trial choose(const Row& lower,const Row& upper,unsigned mask, double height, unsigned& best) {
  Trial picked;
  picked.reason=16;
  unsigned reasons=0;
  for(unsigned i=0;i<3;++i) {
    if(!(mask&(1u<<i))) continue;
    Trial trial;
    if(height>0.) {
      const auto& p=lower.p;
      const auto area=Cross(Sub(p[1].x,p[0].x),Sub(p[2].x,p[0].x));
      trial.ratio=Dot(Sub(p[6+i].x,p[0].x),area)/(Norm(area)*height);
      if(!(trial.ratio>=.9 && trial.ratio<=1.08)) trial.reason|=8;
    }
    fan(i,mask,lower.earlier,false,[&](Quad t){trial.append(lower.p,t);});
    fan(i,mask,upper.earlier,true,[&](Quad t){trial.append(upper.p,t);});
    reasons|=trial.reason;
    if(trial.valid() && (!picked.valid() || trial.load<picked.load)) {picked=trial;best=i;}
  }
  if(!picked.valid()) picked.reason=reasons;
  return picked;
}
