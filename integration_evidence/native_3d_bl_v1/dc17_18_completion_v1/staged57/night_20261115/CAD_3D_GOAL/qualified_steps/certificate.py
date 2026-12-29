"""Insert the solver's complete pre-BL check before H7 in the disk replay."""

def add_certificate(code, new, section, once):
    dump = section(new, '        std::ofstream out(save_prebl_env);',
                   '      if (preparation.pending->state.original &&')
    verify = section(new, '        const auto cad_att = preparation.pending->state.original->Parameters()->CADAttachment();',
                     '      if (stop_prebl_env &&')
    assert dump.endswith("      }\n") and verify.endswith("      }\n")
    verify = verify.replace("preparation.pending->state.original", "base.reference")
    assert verify.count("SU2_TYPE::GetValue(config.GetAdap_Hausd())")==1
    verify = verify.replace("SU2_TYPE::GetValue(config.GetAdap_Hausd())", "throw std::runtime_error(\"Missing tolerances\")")
    block = """
      if (workers.rank==0) {
        const char* save_prebl_env="reopened.csv";
""" + dump + """
      if (workers.rank==0) {
        std::ifstream saved(path+"/prebl.csv"), now("reopened.csv");
        using Read=std::istreambuf_iterator<char>;
        if (!saved || !now || !std::equal(Read(saved),Read(),Read(now),Read()))
          throw std::runtime_error("Different pre-BL wall after disk restore");
        std::cout << std::setprecision(17);
      }
      receipt(workers,"restored",start);
      {
""" + verify[:-8] + """
        if (!workers.rank)
          std::cout << "WALL_PROOF tiles=" << pcert.continuous_tiles << " initial="
                    << pcert.initial_open_mesh << "/" << pcert.initial_open_cad
                    << " exhausted=" << pcert.initial_depth_exhausted << " exceptions=" << pcert.occt_exceptions
                    << " unresolved=" << pcert.failed_projections << " sample_max=" << pcert.cad_to_mesh_sampled_max
                    << " deflection=" << pcert.ref_deflection << std::endl;
        if (!pcert.within_tolerance || pcert.expected_cad_faces!=27 || pcert.continuous_tiles!=865253 ||
            pcert.initial_open_mesh!=168134 || pcert.initial_open_cad!=5551162 ||
            pcert.initial_depth_exhausted!=6701434)
          throw std::runtime_error("Different or unresolved pre-BL certificate");
      }
      receipt(workers,"certified",start);
"""
    return once(code, "    // CAD-3D / CAD-4A: populate exact OCCT", block)
