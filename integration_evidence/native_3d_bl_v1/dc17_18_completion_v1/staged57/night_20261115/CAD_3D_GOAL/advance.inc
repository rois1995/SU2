    opts.cad_wall=CADWallStage::Adapt;
    for (int level : {16,4}) {
      const auto begin=MPI_Wtime();
      budget.caller_bytes=geometry.ResidentBytes();
      auto meeting=MeetBorderPoints(world,cells,budget,0,true);
      auto held=geometry.ResidentBytes()+SU2Native3D::OwnedStorageBytes(cells)+meeting.Bytes();
      size_t count=0,splits=0;
      {
        auto remote=GatherRemoteSurface(world,cells,SurfaceContactMargin(geometry.Tolerance()),budget,held,true,true);
        const auto fixed=geometry.ResidentBytes()+Mesh::PatchReserveBytes()+meeting.Bytes()+remote.Bytes();
        const auto per_cell=Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+budget.owned_row_bytes;
        const auto admission=AdmittedContactPass(budget.ceiling,fixed,per_cell);
        budget.Require(world,admission.cell_limit<cells.size()?SIZE_MAX:admission.peak_bytes,"Contact stage admission");
        geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes+meeting.Bytes()+
                                remote.Bytes()+Mesh::PatchReserveBytes());
        Mesh mesh(cells,true,opts);
        mesh.MarkBorderSurface(meeting);
        PassStats stats;
        stats.report=true;
        mesh.CADChordWork(geometry,ids,admission.cell_limit,stats,&remote,level);
        mesh.Check();
        for (auto face : mesh.PhysicalFaces())
          if (geometry.CADFaceForFacet(mesh.SurfaceFaceAt(face).facet)>=0) ++count;
        mesh.WriteBack(cells,cell_ids);
        splits=stats.surface.splits_distance;
      }
      base.wall_faces=world.reduce<uint64_t>(count,CPassiveComm::Op::SUM);
      held=SU2Native3D::OwnedStorageBytes(cells)+meeting.Bytes();
      auto verified=VerifyPassContact(world,cells,budget,held+geometry.ResidentBytes(),true);
      geometry.Exchange(world,budget,held);
      budget.caller_bytes=geometry.ResidentBytes();
      ShiftStats shift;
      meeting=BorderMeeting{};
      if (level==16) {
        geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells));
        FocusCADPatches(world,cells,budget,geometry,shift,true);
      }
      std::ostringstream line;
      line << "ADVANCE rank=" << world.rank << " level=" << level << " wall=" << count
           << " global=" << base.wall_faces << " split=" << splits << " contact=" << verified.verify_calls
           << " sent=" << shift.sent << " received=" << shift.received << " seconds=" << MPI_Wtime()-begin;
      std::cout << line.str() << std::endl;
    }
    budget.caller_bytes=0;
