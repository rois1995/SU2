      if (solved) {
        // Test observer. Compare these owned values offline against the CFD
        // restart and its VTU or full metric after the isolated study ends.
        std::ofstream out("restored-" + std::to_string(rank) + ".bin", std::ios::binary);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        const auto* flow = solver[FLOW_SOL]->GetNodes();
        for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
          const uint64_t id = geometry.nodes->GetGlobalIndex(i);
          std::array<double, 15> row;
          for (unsigned j = 0; j < 3; ++j) row[j] = SU2_TYPE::GetValue(geometry.nodes->GetCoord(i, j));
          for (unsigned j = 0; j < 5; ++j) row[j + 3] = SU2_TYPE::GetValue(flow->GetSolution(i, j));
          row[8] = SU2_TYPE::GetValue(solver[TURB_SOL]->GetNodes()->GetSolution(i, 0));
          for (unsigned j = 0; j < 6; ++j) row[j + 9] = SU2_TYPE::GetValue(flow->GetMetric()(i, j));
          out.write(reinterpret_cast<const char*>(&id), sizeof(id));
          out.write(reinterpret_cast<const char*>(row.data()), sizeof(row));
        }
        out.close();
      }
