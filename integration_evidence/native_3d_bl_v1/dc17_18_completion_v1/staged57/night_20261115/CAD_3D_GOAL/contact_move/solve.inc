      // Keep every constraint reached during this displacement, including cells just made admissible.
      std::vector<size_t> touched, rejected;
      for (unsigned sweep=0;;++sweep) {
        rejected.clear();
        for (size_t ci=0;ci<vol_cells.size();++ci) {
          const auto& t=vol_cells[ci].pts;
          const auto point=[&](unsigned j) { return Add(cur_pos[t[j]],du[t[j]]); };
          if (!is_valid_pushed_tet(ci,point(0),point(1),point(2),point(3))) {
            touched.push_back(ci);
            rejected.push_back(ci);
          }
        }
        const auto bad=world.reduce<uint64_t>(rejected.size(),CPassiveComm::Op::SUM);
        if (bl_diag_on && !world.rank && (bad || sweep))
          std::cout << "MOTION layer=" << layer << " retry=" << retry << " sweep=" << sweep << " bad=" << bad << std::endl;
        if (!bad || sweep==12) break;

        std::sort(touched.begin(),touched.end());
        touched.erase(std::unique(touched.begin(),touched.end()),touched.end());
        std::vector<clearance::Plane> local;
        for (const auto ci:touched) {
          const auto& v=vol_cells[ci];
          std::array<Point,4> p;
          for (unsigned j=0;j<4;++j) p[j]=Add(cur_pos[v.pts[j]],du[v.pts[j]]);
          const auto c=OuterClearance(p,layer==1 ? 0. : min_vol_ratio[ci]);
          clearance::Plane row{v.cid,{},{},c.roundoff-c.value};
          double squared=0.;
          for (unsigned j=0;j<4;++j) {
            const auto i=v.pts[j];
            row.id[j]=local_pids[i];
            row.gradient[j]=Scale(tangent(i,c.gradient[j]),1./std::sqrt(diagonal[i]));
            squared+=Dot(row.gradient[j],row.gradient[j]);
          }
          if (!(squared>0.)) continue;
          const double inv=1./std::sqrt(squared);
          for (auto& g:row.gradient) g=Scale(g,inv);
          row.bound*=inv;
          local.push_back(row);
        }
        auto rows=world.size>1 ? CPassiveComm::Allgatherv(local,nullptr,world.comm) : std::move(local);
        size_t blocks=0, failed=0, pivots=0;
        const auto correction=clearance::Solve(rows,blocks,failed,pivots);
        if (bl_diag_on && !world.rank)
          std::cout << "CONTACT_MOVE rows=" << rows.size() << " blocks=" << blocks << " failed=" << failed
                    << " pivots=" << pivots << " changed=" << correction.size() << std::endl;
        if (correction.empty()) break;
        for (const auto& [id,z]:correction) {
          const auto pos=pid_to_local.find(id);
          if (pos==pid_to_local.end()) continue;
          const auto i=pos->second;
          if (local_to_wall[i]!=UINT32_MAX || is_fixed[i]) throw std::logic_error("Moving a constrained point");
          du[i]=Add(du[i],Scale(tangent(i,z),1./std::sqrt(diagonal[i])));
        }
      }
