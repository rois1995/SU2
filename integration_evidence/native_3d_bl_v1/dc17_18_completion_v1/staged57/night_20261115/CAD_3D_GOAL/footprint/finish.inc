      for (const auto& item : cells)
        for (const auto& point : item.second.cell.v) max_point=std::max(max_point,point.id);
      max_point=world.reduce<uint64_t>(max_point,CPassiveComm::Op::MAX);
      receipt(workers,"H8",start_total);
      const auto changes=bl::RecombineBLRows(world,wall,frame,specs,ms.extrusion,.10,max_point,cids,working,protection);
      const auto layers=world.reduce<uint64_t>(working.size(), CPassiveComm::Op::SUM);
      if (changes.unmeasured || layers+changes.removed!=ms.generated_tets+changes.inserted)
        throw std::runtime_error("Layer accounting");
      if (!world.rank)
        std::cout << "BL_FINAL cells=" << layers << " points=" << changes.points << " before=" << changes.before
                  << " after=" << changes.after << " removed=" << changes.removed << " inserted=" << changes.inserted
                  << " unmeasured=" << changes.unmeasured << std::endl;
      receipt(workers,"rows",start_total);
    }
    const auto audit=bl::VerifyBLFirstHeights(workers,working,wall,specs,protection,.10,&frame);
    if (!workers.rank)
      std::cout << std::setprecision(17) << "LAYER_H9 pass=" << audit.passed << " n=" << audit.total_wall_faces
                << " failed=" << audit.failed_faces << " min=" << audit.min_ratio << " max=" << audit.max_ratio
                << " layers=" << ms.extrusion.layers_built << " emitted=" << ms.generated_tets << std::endl;
    if (!audit.passed || audit.total_wall_faces!=wall.triangles.size()) throw std::runtime_error("H9");
    receipt(workers,"heights",start);
