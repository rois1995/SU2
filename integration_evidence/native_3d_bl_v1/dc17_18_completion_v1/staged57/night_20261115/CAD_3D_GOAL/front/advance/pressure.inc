      size_t movable=0, active_top=0, anchored_top=0, remote=0, negative=0;
      double ratio_min=1.;
      for (const auto ci : rejected) {
        const auto& t=vol_cells[ci].pts;
        unsigned active_nodes=0, mobile_nodes=0;
        for (auto v : t) {
          const auto j=local_to_wall[v];
          if (j==UINT32_MAX || !step_active[j]) continue;
          active_nodes++;
          if (layer>1 && !anchored[j]) mobile_nodes++;
        }
        active_top+=active_nodes>0;
        movable+=mobile_nodes>0;
        anchored_top+=active_nodes>0 && !mobile_nodes;
        remote+=active_nodes==0;
        const auto p=[&](unsigned j) {return Add(cur_pos[t[j]],du[t[j]]);};
        negative+=!IsPositiveTet(p(0),p(1),p(2),p(3));
        ratio_min=std::min(ratio_min,TetHeightRatio(p(0),p(1),p(2),p(3)));
      }
      pressure << layer << ',' << retry << ',' << rejected.size() << ',' << active_top << ',' << movable
               << ',' << anchored_top << ',' << remote << ',' << negative << ',' << ratio_min << '\n';
