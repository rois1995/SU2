  // One Newton step on sum(S^2/A), S the sum of squared sides and A twice the projected area.
  // Its Hessian is positive definite in the orientation kernel. A fold gives infinite energy.
  static double inner(Point x,Tensor m,Point y) {
    return x.x*(m.xx*y.x+m.xy*y.y+m.xz*y.z)+x.y*(m.xy*y.x+m.yy*y.y+m.yz*y.z)+
           x.z*(m.xz*y.x+m.yz*y.y+m.zz*y.z);
  }
  static Tensor scaleTensor(Tensor m,double a) {
    return {m.xx*a,m.xy*a,m.xz*a,m.yy*a,m.yz*a,m.zz*a};
  }

  bool relocate(unsigned a) {
    if(!model || sites[a].fixed || star[a].empty()) return false;
    auto& d=data[a];
    if(!d.diff || d.plane!=Vector{}) return false;
    const auto patch=faces[*star[a].begin()].patch;
    double room=std::numeric_limits<double>::infinity();
    std::vector<unsigned> incident;
    std::vector<Panel> fan;
    Point sum{};
    Load was{};
    for(auto i:star[a]) {
      const auto& face=faces[i];
      if(face.patch!=patch) return false;
      incident.push_back(i);
      fan.push_back(face.t);
      room=std::min(room,face.budget);
      sum=add(sum,normal(face.t),1.);
      was+=face.cost;
    }
    if(!was.bad && !was.invalid && !was.h9) return false;
    if(!(room>0 && norm(sum)>0)) return false;
    const auto n=unit(sum),p=x(a);
    const auto basis=std::abs(n.x)<.5 ? Point{1.,0.,0.}:Point{0.,1.,0.};
    const auto e=unit(cross(n,basis)),f=cross(n,e);
    const auto m=sites[a].m;
    const auto U=inner(e,m,e),V=inner(f,m,f),W=inner(e,m,f);
    const auto flat=[&](Point x){return add(x,n,-dot(x,n));};
    const auto sq=[&](Point v){return inner(v,m,v);};
    double h00=0,h11=0,h01=0,g0=0,g1=0,energy=0;
    for(auto t:fan) {
      auto j=std::find(t.begin(),t.end(),a)-t.begin();
      const auto b=flat(Difference(x(t[(j+1)%3]),p)),c=flat(Difference(x(t[(j+2)%3]),p));
      const auto z=Difference(b,c);
      const auto area2=dot(cross(b,c),n);
      if(!(area2>0)) return false;
      const auto S=sq(b)+sq(c)+sq(z),ratio=S/area2;
      const auto v=add(b,c,1.), w=cross(z,n);
      const double sx=-2*inner(v,m,e),sy=-2*inner(v,m,f);
      const double fx=sx-ratio*dot(w,e),fy=sy-ratio*dot(w,f);
      g0+=ratio*(sx+fx);
      g1+=ratio*(sy+fy);
      h00+=8*ratio*U+2*fx*fx/area2;
      h11+=8*ratio*V+2*fy*fy/area2;
      h01+=8*ratio*W+2*fx*fy/area2;
      energy+=ratio*S;
    }
    const double det=h00*h11-h01*h01;
    if(!(det>0)) return false;
    const auto dx=add(add(Point{},e,(g1*h01-h11*g0)/det),f,(g0*h01-h00*g1)/det);
    if(!(norm(dx)>0)) return false;
    const int route=d.chart;
    SU2NativeCAD::CADProjection hint;
    if(route>=0) hint=model->EvaluateFace(route,d.u,d.v);
    else hint=model->ProjectToFace(p,-1,nullptr,room);
    if(!hint.valid || !hint.in_trim) return false;
    auto q=model->ProjectOnFaceWithGuess(add(p,dx,1.),hint.face_id,hint.u,hint.v);
    if(!q.valid || !q.in_trim || !(q.distance<=room)) return false;
    q=model->EvaluateFace(q.face_id,q.u,q.v,true);
    if(!q.valid || !q.in_trim || !q.has_curvature) return false;
    const auto delta=Difference(q.point,p);
    if(!(dot(delta,dx)>0)) return false;
    double change=0.,next=0.;
    std::optional<Tensor> blend;
    for(auto t:fan) {
      auto j=std::find(t.begin(),t.end(),a)-t.begin();
      const auto i1=t[(j+1)%3],i2=t[(j+2)%3];
      const auto b=x(i1),c=x(i2);
      const auto old=area(p,b,c);
      const double A=dot(old,n),B=dot(area(q.point,b,c),n);
      if(!(B>0)) return false;
      // Along a linear centre path the projected area is affine. Bound the vertical velocity at every point.
      change=std::max(change,std::abs(dot(delta,old))/std::min(A,B));
      if(change>room) return false;
      const auto y=flat(Difference(b,q.point)),z=flat(Difference(c,q.point));
      const auto S=sq(y)+sq(z)+sq(Difference(y,z));
      next+=S*S/B;
      const double w1=dot(area(p,q.point,c),n)/A,w2=dot(area(p,b,q.point),n)/A;
      if(!blend && w1>=0 && w2>=0 && w1+w2<1.)
        blend=plus(scaleTensor(m,1.-w1-w2),plus(scaleTensor(sites[i1].m,w1),scaleTensor(sites[i2].m,w2)));
    }
    if(!(blend && next<energy)) return false;
    auto backup=sites[a];
    sites[a].m=*blend;
    for(auto& step:sites[a].path) {
      step.x=add(step.x,delta,1.);
      step.mid=add(step.mid,delta,1.);
    }
    sites[a].path.front().x=q.point;
    bool ok=true;
    Load now{};
    for(auto t:fan) {
      for(auto b:t) if(a!=b && !compatible(side(a,b))) ok=false;
      if(!ok) break;
      now+=price(t);
      ok=now.replaces(was);
    }
    if(!ok || !replace(incident,fan,patch,room-change)) {
      sites[a]=std::move(backup);
      return false;
    }
    d.cad={q.normal.x,q.normal.y,q.normal.z};
    d.chart=q.face_id;
    d.u=q.u;
    d.v=q.v;
    d.k1=q.k1;
    d.k2=q.k2;
    edits<<"move,"<<a<<','<<a<<','<<fan.size()<<','<<was.bad<<','<<now.bad<<','<<change<<','<<room-change<<'\n';
    return true;
  }
