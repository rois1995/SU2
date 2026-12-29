struct Edge {
  unsigned adjacent=0;
  bool active=false;
  bool remove=false;
  uint64_t id=0;
  std::array<uint64_t,2> ends{};
};

struct Repair {
  std::array<std::vector<SectionData>,2> halves;
  std::vector<Trio> edges;
  unsigned sides=0, k=0;
  // Disjoint private namespace in the archived patch. The solver must allocate from its own global sequence.
  uint64_t pointBase=uint64_t{1}<<62, cellBase=uint64_t{1}<<62;

  void start(const WallSurfaceMesh& wall,unsigned layer) {
    if(layer==1) {
      std::map<std::array<unsigned,2>,unsigned> keys;
      for(const auto& tri:wall.triangles) {
        Trio t;
        for(unsigned j=0;j<3;++j) {
          std::array<unsigned,2> side{tri[j],tri[next(j)]};
          if(side[1]<side[0]) std::swap(side[0],side[1]);
          t[j]=keys.emplace(side,keys.size()).first->second;
        }
        edges.push_back(t);
      }
      sides=keys.size();
    }
    if(layer!=++k || edges.size()!=wall.triangles.size()) throw std::logic_error("Layer sequence");
    halves[(k-1)%2].assign(edges.size(),SectionData{});
  }

  void finish(const WallSurfaceMesh& wall,const BLWallFrame& frame) {
    if(k%2) return;
    const auto& left=halves[0];
    const auto& right=halves[1];
    std::vector<Edge> choices(sides);
    for(unsigned f=0;f<edges.size();++f) {
      const auto& a=left[f];
      const auto& b=right[f];
      if(!a.row.full || !b.row.full) continue;
      const unsigned mask=a.row.Long(false)|b.row.Long(true);
      for(unsigned j=0;j<3;++j) {
        if(a.id[3+j]!=b.id[3+j]) throw std::logic_error("Unmatched intermediate vertex");
        Edge& edge=choices[edges[f][j]];
        std::array<uint64_t,2> ends{a.id[3+j],a.id[3+next(j)]};
        if(edge.adjacent && (edge.ends[1]!=ends[0] || edge.ends[0]!=ends[1]))
          throw std::logic_error("Unmatched intermediate edge");
        edge.ends=ends;
        if(++edge.adjacent>2) throw std::logic_error("Nonmanifold edge");
        if(mask & (1u<<j)) edge.active=true;
      }
    }
    unsigned triggered=0,eligible=0;
    for(auto& edge:choices) {
      triggered+=edge.active;
      edge.active=edge.active && edge.adjacent==2;
      eligible+=edge.active;
    }

    struct Plan { unsigned mask=8,hub=3; };
    std::vector<Plan> plans(edges.size());
    unsigned passes=0,subsets=0;
    // Remove only incompatible marks. A chain stops as soon as both sides accept their current shared triangulation.
    for(;;) {
      ++passes;
      for(unsigned f=0;f<edges.size();++f) {
        auto& plan=plans[f];
        unsigned mask=0;
        for(unsigned j=0;j<3;++j)
          mask|=unsigned(choices[edges[f][j]].active)<<j;
        if(plan.mask==mask) continue;
        plan.mask=mask;
        if(!mask) continue;
        const auto& a=left[f];
        const auto& b=right[f];
        const auto& tri=wall.triangles[f];
        const double h=k==2?(frame.h0_loc[tri[0]]+frame.h0_loc[tri[1]]+frame.h0_loc[tri[2]])/3.:0.;
        plan.hub=select(a,b,mask,h).hub;
        if(plan.hub!=3) continue;
        unsigned retain=0;
        auto best=std::make_tuple(a.before.any+b.before.any,3u,0u);
        for(unsigned sub=(mask-1)&mask;sub;sub=(sub-1)&mask) {
          const auto attempt=select(a,b,sub,h);
          if(attempt.hub==3) continue;
          const unsigned cost=3-unsigned(bool(sub&1))-unsigned(bool(sub&2))-unsigned(bool(sub&4));
          const auto price=std::make_tuple(attempt.losses,cost,sub);
          if(price<best) {best=price;retain=sub;}
        }
        subsets+=retain!=0;
        for(unsigned j=0;j<3;++j)
          if((mask&~retain)&(1u<<j)) choices[edges[f][j]].remove=true;
      }
      bool done=true;
      for(auto& edge:choices) if(edge.active && edge.remove) {
        edge.active=false;
        done=false;
      }
      if(done) break;
    }

    std::ofstream points("points-"+std::to_string(k)+".bin",std::ios::binary);
    std::ofstream output("cells-"+std::to_string(k)+".bin",std::ios::binary);
    for(auto stream:{&points,&output}) stream->exceptions(std::ios::failbit|std::ios::badbit);
    const auto firstPoint=pointBase,firstCell=cellBase;
    for(auto& edge:choices) if(edge.active) {
      edge.id=++pointBase;
      const uint64_t record[]={edge.id,edge.ends[0],edge.ends[1]};
      points.write(reinterpret_cast<const char*>(record),sizeof(record));
    }
    unsigned panels=0,removed=0,remaining=0,uses=0;
    for(unsigned f=0;f<edges.size();++f) {
      const auto plan=plans[f];
      if(!plan.mask) continue;
      if(plan.hub==3 || !(plan.mask & (1u<<plan.hub))) throw std::logic_error("Unresolved face");
      for(unsigned j=0;j<3;++j) {
        const auto& e=choices[edges[f][j]];
        if(e.active!=bool(plan.mask & (1u<<j))) throw std::logic_error("Nonconforming side");
        uses+=e.active;
      }
      ++panels;
      for(unsigned top=0;top<2;++top) {
        const auto& half=halves[top][f];
        auto id=[&](unsigned j){return j<6?half.id[j]:choices[edges[f][j-6]].id;};
        Debt after;
        const auto emit=[&](Quad t,unsigned flags) {
          const uint64_t record[]={++cellBase,f,k-1+top,id(t[0]),id(t[1]),id(t[2]),id(t[3]),flags};
          output.write(reinterpret_cast<const char*>(record),sizeof(record));
        };
        if(!half.assemble(plan.mask,plan.hub,top,after,emit)) throw std::logic_error("Inconsistent reconstruction");
        removed+=half.before.any;
        remaining+=after.any;
      }
    }
    points.close();
    output.close();
    if(uses!=2*(pointBase-firstPoint)) throw std::logic_error("Missing adjacent substitution");
    std::cout<<"INSERT k="<<k<<" triggered="<<triggered<<" eligible="<<eligible<<" subsets="<<subsets
             <<" passes="<<passes<<" points="<<pointBase-firstPoint<<" panels="<<panels
             <<" cells="<<cellBase-firstCell<<" old_bad="<<removed<<" new_bad="<<remaining<<std::endl;
  }
};
static Repair patch;
