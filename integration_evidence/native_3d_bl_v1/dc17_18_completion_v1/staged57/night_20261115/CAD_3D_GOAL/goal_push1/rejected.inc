        if (bl_diag_on) {
          bool changed=false;
          for (size_t i=0;i<nv;++i) changed |= stop_wall_global[i] && step_active[i];
          if (!changed || retry==31) {
            using Snapshot=study::IndexedLayer;
            Snapshot::Save(world.rank,"move-ids",local_pids);
            Snapshot::Save(world.rank,"move-positions",cur_pos);
            Snapshot::Save(world.rank,"move-index",local_to_wall);
            Snapshot::Save(world.rank,"move-cell",vol_cells);
            Snapshot::Save(world.rank,"move-min",min_vol_ratio);
            Snapshot::Save(world.rank,"move-fixed",is_fixed);
            Snapshot::Save(world.rank,"move-slip",has_slip);
            Snapshot::Save(world.rank,"move-normals",slip_n);
            Snapshot::Save(world.rank,"move-diagonal",diagonal);
            Snapshot::Save(world.rank,"move-result",du);
            if (!world.rank) {
              Snapshot::Save(0,"move-active",step_active);
              Snapshot::Save(0,"move-dx",wall_dx);
            }
            std::cout << "MOVE_SNAPSHOT rank=" << world.rank << " layer=" << layer << " retry=" << retry
                      << " points=" << n_local << " cells=" << vol_cells.size() << std::endl;
          }
        }
