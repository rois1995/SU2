  // Evaluate the terminal normals and the cost of the whole stencil, including unchanged triangles.
  bool replace(std::vector<unsigned> previous,const std::vector<Panel>& next,unsigned patch,double room) {
    std::set<unsigned> affected,stencil;
    std::vector<FacePlan> restore;
    if(next.size()>previous.size()) throw std::logic_error("Growing disk");
    for(auto i:previous) {
      auto t=faces[i].t;
      affected.insert(t.begin(),t.end());
      restore.push_back(faces[i]);
    }
    for(auto a:affected) stencil.insert(star[a].begin(),star[a].end());
    Load before{};
    for(auto i:stencil) before+=faces[i].cost;
    for(auto i:previous) detach(i);
    for(size_t j=0;j<next.size();++j) {
      faces[previous[j]]={next[j],patch,room,{}};
      attach(previous[j]);
    }
    bool ok=true;
    std::vector<Tensor> old;
    for(auto a:affected) {
      auto& v=sites[a];
      old.push_back(v.terminal);
      if(star[a].empty()) continue;
      const auto top=[&](unsigned b){return sites[b].path[sites[b].end].x;};
      Point n{};
      for(auto i:star[a]) {
        auto t=faces[i].t;
        n=add(n,area(top(t[0]),top(t[1]),top(t[2])),1.);
      }
      if(!(norm(n)>0.)) {ok=false;continue;}
      n=unit(n);
      Tensor m=v.m;
      Constrain(m,{n.x,n.y,n.z},std::max(2*v.path[v.end].h,5.e-4));
      auto b=v.m;
      v.terminal={m.xx-b.xx,m.xy-b.xy,m.xz-b.xz,m.yy-b.yy,m.yz-b.yz,m.zz-b.zz};
    }
    std::vector<std::pair<unsigned,Load>> fresh;
    Load after{};
    for(auto i:stencil) {
      if(!ok || faces[i].t==Panel{}) continue;
      const auto s=price(faces[i].t);
      fresh.emplace_back(i,s);
      after+=s;
      if(!after.noWorse(before)) ok=false;
    }
    if(!ok) {
      for(size_t j=0;j<next.size();++j) detach(previous[j]);
      for(size_t j=0;j<previous.size();++j) {
        faces[previous[j]]=restore[j];
        attach(previous[j]);
      }
      auto it=old.begin();
      for(auto a:affected) sites[a].terminal=*it++;
      ++denied;
      return false;
    }
    for(auto [i,s]:fresh) faces[i].cost=s;
    for(auto a:affected) version[a]=++serial;
    return true;
  }
