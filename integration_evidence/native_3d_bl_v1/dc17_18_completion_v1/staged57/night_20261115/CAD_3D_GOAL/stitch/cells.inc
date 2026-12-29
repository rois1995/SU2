// Metric quality pass. The three corner paths and both bounding sections are immutable.
struct Debt {
  unsigned q=0,jac=0,large=0,shape=0,any=0;
  double qmin=MinimumMeanRatio, jmin=MinimumScaledJacobian, lmax=MaximumMetricEdge;

  unsigned addCell(MetricMeasures quality,double L) {
    const bool poor=quality.mean_ratio<MinimumMeanRatio;
    const bool flat=quality.minimum_scaled_jacobian<MinimumScaledJacobian;
    const bool longEdge=L>MaximumMetricEdge;
    q+=poor;
    jac+=flat;
    large+=longEdge;
    shape+=poor || flat;
    any+=poor || flat || longEdge;
    qmin=std::min(qmin,quality.mean_ratio);
    jmin=std::min(jmin,quality.minimum_scaled_jacobian);
    lmax=std::max(lmax,L);
    return unsigned(poor)+2u*flat+4u*longEdge;
  }

  bool preserves(const Debt& old) const {
    return q<=old.q && jac<=old.jac && large<=old.large && shape<=old.shape && any<=old.any &&
           qmin>=old.qmin && jmin>=old.jmin && lmax<=old.lmax;
  }
};

struct SectionData {
  Row row;
  std::array<uint64_t,6> id{};
  unsigned count=0, advanced=0;
  Debt before;

  void accept(const int* slot,const uint64_t* nodes,const Tetrahedron& x,const std::array<Tensor,4>& m,
              MetricMeasures shape,double L,bool top) {
    ++count;
    if(count>3 || slot[3]>2 || slot[0]!=0 || slot[1]!=1 || slot[2]!=2) {
      row.full=false;
      return;
    }
    const unsigned i=slot[3];
    for(unsigned j=0;j<3;++j) {
      if(count==1) {
        row.p[j]={x[j],m[j]};
        id[j]=nodes[j];
      } else if(nodes[j]!=id[(advanced & (1u<<j))?3+j:j]) {
        throw std::logic_error("Discontinuous advancing front");
      }
    }
    if(advanced & (1u<<i)) throw std::logic_error("Repeated advance");
    advanced|=1u<<i;
    row.p[3+i]={x[3],m[3]};
    id[3+i]=nodes[3];
    if(count==1) row.earlier=1u<<i;
    if(count==2 && !(row.earlier & (1u<<next(i)))) row.earlier|=1u<<i;
    before.addCell(shape,L);
    if(count!=3) return;
    row.full=true;
    if(top) for(unsigned j=0;j<3;++j) {
      std::swap(row.p[j],row.p[3+j]);
      std::swap(id[j],id[3+j]);
    }
    for(unsigned j=0;j<3;++j) row.p[6+j]=middle(row.p[3+j],row.p[3+next(j)]);
  }

  template<class Output>
  bool assemble(unsigned mask,unsigned hub,bool top,Debt& score,Output put) const {
    bool valid=true;
    fan(hub,mask,row.earlier,top,[&](Quad t){
      // For a wall-base tet, the fourth point is always the apex.
      if(t[1]==0 && t[2]==2 && t[3]==1) t={0,1,2,t[0]};
      const auto& p=row.p;
      const Tetrahedron x{p[t[0]].x,p[t[1]].x,p[t[2]].x,p[t[3]].x};
      if(!(Orientation(x[0],x[1],x[2],x[3])>0)) {valid=false;return;}
      const std::array<const Tensor*,4> m{&p[t[0]].m,&p[t[1]].m,&p[t[2]].m,&p[t[3]].m};
      const auto shape=CheckedShape(x,m);
      double L=0.;
      for(unsigned a=0;a<4;++a)for(unsigned b=a+1;b<4;++b)
        L=std::max(L,MetricLength(x[a],x[b],*m[a],*m[b]));
      if(!(shape.mean_ratio>0 && shape.minimum_scaled_jacobian>0 && std::isfinite(L))) valid=false;
      put(t,score.addCell(shape,L));
    });
    return valid && score.preserves(before);
  }
};

struct Choice {
  unsigned hub=3;
  unsigned losses=0;
  double load=0.;
};
Choice select(const SectionData& a,const SectionData& b,unsigned mask,double height) {
  Choice best;
  const auto discard=[](Quad,unsigned){};
  for(unsigned i=0;i<3;++i) {
    if(!(mask & (1u<<i))) continue;
    if(height>0.) {
      const auto& p=a.row.p;
      const auto area=Cross(Sub(p[1].x,p[0].x),Sub(p[2].x,p[0].x));
      const double ratio=Dot(Sub(p[6+i].x,p[0].x),area)/(Norm(area)*height);
      if(!(ratio>=.9 && ratio<=1.08)) continue;
    }
    Debt lo,hi;
    if(!a.assemble(mask,i,false,lo,discard) || !b.assemble(mask,i,true,hi,discard)) continue;
    Choice cand{i,lo.any+hi.any,std::max({lo.lmax/MaximumMetricEdge,hi.lmax/MaximumMetricEdge,
        MinimumMeanRatio/lo.qmin,MinimumMeanRatio/hi.qmin,
        MinimumScaledJacobian/lo.jmin,MinimumScaledJacobian/hi.jmin})};
    if(best.hub==3 || std::tie(cand.losses,cand.load,cand.hub)<std::tie(best.losses,best.load,best.hub)) best=cand;
  }
  return best;
}
