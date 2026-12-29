namespace clearance {
struct Plane {
  Id cell;
  std::array<Id,4> id;
  std::array<Vec3,4> gradient;
  double bound;
};

using Field = std::unordered_map<Id,Vec3>;

double DotRows(const Plane& a, const Plane& b) {
  double value=0.;
  for (unsigned i=0;i<4;++i)
    for (unsigned j=0;j<4;++j)
      if (a.id[i]==b.id[j]) value+=Dot(a.gradient[i],b.gradient[j]);
  return value;
}

// Minimum displacement in diagonal elastic coordinates, subject to all planes of a free component.
bool Project(const std::vector<const Plane*>& planes, Field& correction, size_t& pivots) {
  struct Active { const Plane* plane; double multiplier; };
  std::vector<Active> basis;
  const auto deficit=[&](const Plane& p) {
    double gap=p.bound;
    for (const auto& a:basis) gap-=a.multiplier*DotRows(p,*a.plane);
    return gap;
  };
  const auto start=pivots;
  for (;;) {
    double worst=0.;
    const Plane* enter=nullptr;
    for (auto p:planes) {
      if (std::any_of(basis.begin(),basis.end(),[&](const Active& a){return a.plane==p;})) continue;
      const double gap=deficit(*p);
      if (!std::isfinite(gap)) return false;
      if (gap>worst) {
        worst=gap;
        enter=p;
      }
    }
    if (!enter) break;

    // Increase the new multiplier until contact, or release a plane whose multiplier reaches zero.
    double amount=0.;
    for (;;) {
      if (pivots-start==PatchOptimizerWork) return false;
      ++pivots;
      const size_t n=basis.size();
      Eigen::VectorXd rate(n);
      double slope=DotRows(*enter,*enter);
      if (n) {
        Eigen::MatrixXd gram(n,n);
        Eigen::VectorXd rhs(n);
        for (size_t i=0;i<n;++i) {
          rhs[i]=DotRows(*enter,*basis[i].plane);
          for (size_t j=0;j<=i;++j) gram(i,j)=DotRows(*basis[i].plane,*basis[j].plane);
        }
        Eigen::LLT<Eigen::MatrixXd> factor(gram);
        if (factor.info()!=Eigen::Success) return false;
        rate=factor.solve(rhs);
        if (!rate.allFinite()) return false;
        slope-=rhs.dot(rate);
      }
      const double gap=deficit(*enter)-amount*DotRows(*enter,*enter);
      double step=slope>std::numeric_limits<double>::epsilon()*(n+1)
                     ? std::max(0.,gap)/slope : std::numeric_limits<double>::infinity();
      size_t drop=n;
      for (size_t i=0;i<n;++i) {
        if (rate[i]>0. && basis[i].multiplier/rate[i]<step) {
          step=basis[i].multiplier/rate[i];
          drop=i;
        }
      }
      amount+=step;
      if (!std::isfinite(amount)) return false;
      for (size_t i=0;i<n;++i) {
        auto& m=basis[i].multiplier;
        m-=step*rate[i];
        if (!std::isfinite(m)) return false;
        m=std::max(0.,m);
      }
      if (drop==n) {
        basis.push_back({enter,amount});
        break;
      }
      basis.erase(basis.begin()+drop);
    }
  }
  for (const auto& a:basis)
    for (unsigned j=0;j<4;++j) {
      const auto& g=a.plane->gradient[j];
      if (Dot(g,g)==0.) continue;
      auto& z=correction[a.plane->id[j]];
      z=Add(z,Scale(g,a.multiplier));
    }
  return true;
}

Field Solve(std::vector<Plane>& rows, size_t& blocks, size_t& failed, size_t& pivots) {
  std::sort(rows.begin(),rows.end(),[](const Plane& a,const Plane& b){return a.cell<b.cell;});
  std::unordered_map<Id,std::vector<size_t>> stars;
  for (size_t i=0;i<rows.size();++i)
    for (unsigned j=0;j<4;++j)
      if (Dot(rows[i].gradient[j],rows[i].gradient[j])>0.) stars[rows[i].id[j]].push_back(i);

  Field change;
  std::vector<uint8_t> seen(rows.size());
  for (size_t i=0;i<rows.size();++i) {
    if (seen[i]) continue;
    std::vector<const Plane*> block{&rows[i]};
    seen[i]=1;
    for (size_t p=0;p<block.size();++p)
      for (unsigned j=0;j<4;++j) {
        const auto& g=block[p]->gradient[j];
        if (Dot(g,g)==0.) continue;
        const auto it=stars.find(block[p]->id[j]);
        if (it==stars.end()) continue;
        for (auto k:it->second) {
          if (!seen[k]) block.push_back(&rows[k]);
          seen[k]=1;
        }
        stars.erase(it);
      }
    ++blocks;
    if (!Project(block,change,pivots)) ++failed;
  }
  return change;
}
}  // namespace clearance
