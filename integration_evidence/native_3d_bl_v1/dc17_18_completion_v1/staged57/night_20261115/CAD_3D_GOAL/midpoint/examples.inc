void examples() {
  const auto point=[](unsigned j) {
    const auto i=j%9;
    const auto z=double(j/3);
    return Point{double(i%3==1),double(i%3==2),z};
  };
  // Unsigned singleton faces are precisely the prescribed side and end triangles.
  // Interior incidences cancel with opposite signs.
  auto add=[](std::map<Trio,int>& boundary,Trio tri) {
    int sign=1;
    for(unsigned i=0;i<3;++i) for(unsigned j=i+1;j<3;++j) if(tri[i]>tri[j]) {
      std::swap(tri[i],tri[j]); sign=-sign;
    }
    boundary[tri]+=sign;
    if(!boundary[tri]) boundary.erase(tri);
  };
  unsigned trials=0;
  for(unsigned first=1;first<7;++first)for(unsigned second=1;second<7;++second)
    for(unsigned mask=1;mask<8;++mask)for(unsigned hub=0;hub<3;++hub) {
      if(!(mask&(1u<<hub))) continue;
      std::array<Sample,12> nodes;
      for(unsigned j=0;j<9;++j) nodes[j].x=point(j);
      for(unsigned j=0;j<3;++j) nodes[9+j]=middle(nodes[3+j],nodes[3+next(j)]);
      std::map<Trio,int> boundary;
      long double volume=0;
      for(unsigned side=0;side<2;++side) {
        const auto rank=side?second:first;
        const auto map=[&](unsigned i){return i<3?(side?i+6:i):(i<6?i:i+3);};
        fan(hub,mask,rank,side,[&](Quad t){
          for(auto& i:t) i=map(i);
          const auto det=Orientation(nodes[t[0]].x,nodes[t[1]].x,nodes[t[2]].x,nodes[t[3]].x);
          if(!(det>0)) throw std::logic_error("Incorrect triangle orientation");
          volume+=det;
          for(unsigned j=0;j<4;++j) {
            Trio triangle{t[(j+1)%4],t[(j+2)%4],t[(j+3)%4]};
            if(j%2)std::swap(triangle[0],triangle[1]);
            add(boundary,triangle);
          }
        });
        // Remove the expected outside of the slab, retaining the shared middle until the other side is complete.
        const auto remove=[&](unsigned i,unsigned j,unsigned k){
          add(boundary,side?Trio{map(i),map(j),map(k)}:Trio{map(i),map(k),map(j)});
        };
        remove(0,2,1);
        for(unsigned i=0;i<3;++i) {
          const unsigned j=next(i);
          if(mask&(1u<<i)) {
            remove(i,j,6+i); remove(i,6+i,3+i); remove(j,3+j,6+i);
          } else if(bool(rank&(1u<<i))!=bool(side)) {
            remove(i,j,3+i); remove(j,3+j,3+i);
          } else {
            remove(i,j,3+j); remove(i,3+j,3+i);
          }
        }
      }
      if(!boundary.empty() || volume!=6.) throw std::logic_error("Changed frontier or volume");
      ++trials;
    }
  if(trials!=432) throw std::logic_error("Incomplete diagonal tests");
  std::cout<<"PAIRED_CHECK trials="<<trials<<" positive=1 boundary=1 volume=1"<<std::endl;
}
