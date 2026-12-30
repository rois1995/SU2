    {
      SU2NativeGeometry::AtlasBudget atlas;
      atlas.maximum_bytes = ceiling;
      atlas.caller_bytes = OwnedStorageBytes(working);
      atlas.maximum_integer_bits = bl::SurfaceAtlasIntegerBits();
      atlas.maximum_work = 65ull * 1224216 * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
      atlas.within_time = [&] { return MPI_Wtime()-start < 5400.; };
      bl::MemoryBudget mem{ceiling, 0, sizeof(Owned::value_type) + 4*sizeof(void*)};
      bl::StateSurfaceGeometry geometry(base.reference, std::move(atlas));
      bl::SurfaceFixtureAccess::Apply(workers, base, geometry, mem, marker_to_spec);
      receipt(workers, "new_wall", start);
      mem.caller_bytes = 0;
      const auto held = OwnedStorageBytes(working);
      const auto checked = bl::VerifyPassContact(workers, working, mem, held+geometry.ResidentBytes(), true);
      geometry.Exchange(workers, mem, held);
      auto rebuilt = bl::BuildSurfaceState(workers, working, geometry, mem, held, true, true);
      if (!rebuilt.state) throw std::runtime_error("No committed change to certify");
      const auto& prior = base.reference->Parameters()->Coverage().traces;
      const auto& after = rebuilt.state->Coverage().traces;
      if (prior.size() != after.size()) throw std::runtime_error("Trace count changed");
      for (const auto& entry : prior) {
        const auto& a = entry.second.pieces;
        const auto& b = after.at(entry.first).pieces;
        if (a.size() != b.size()) throw std::runtime_error("Changed trace length");
        for (size_t j=0; j<a.size(); ++j)
          if (a[j].facet != b[j].facet) throw std::runtime_error("Trace ownership changed");
      }
      if (!workers.rank)
        std::cout << "CONTACT traces=" << prior.size() << " checked=" << checked.verify_calls
                  << " modeled=" << mem.maximum_bytes << std::endl;
      base.reference = base.reference->WithParameterState(rebuilt.state);
      state.original = base.reference;
    }
    if (!bl::WriteBLFreeBase(workers, "result.bin", base, reason)) throw std::runtime_error(reason);
    receipt(workers, "joined", start);
