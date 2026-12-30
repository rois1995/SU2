      std::cout << std::setprecision(17);
      {
        const auto cad_att = base.reference->Parameters()->CADAttachment();
        const double global_tol = active_marker_tolerance ? active_marker_tolerance->Strict()
                                                          : 1.e-4;
        std::vector<std::array<Point, 3>> pre_tris;
        std::vector<double> pre_tols;
        pre_tris.reserve(wall.triangles.size());
        pre_tols.reserve(wall.triangles.size());
        for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
          const auto& t = wall.triangles[ti];
          pre_tris.push_back({wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]]});
          double tol_i = global_tol;
          if (ti < wall.tri_spec.size() && wall.tri_spec[ti] < specs.size() && specs[wall.tri_spec[ti]].hausd > 0.0)
            tol_i = specs[wall.tri_spec[ti]].hausd;
          pre_tols.push_back(tol_i);
        }
        std::set<int> active_faces;
        std::map<int, double> face_tols;
        for (const auto& kv : cad_att->facet_to_cad_face) {
          if (kv.second < 0) continue;
          const int mk = base.reference->Get(kv.first).marker;
          if (cad_att->planar_markers.count(mk) || cad_att->excluded_markers.count(mk)) continue;
          active_faces.insert(kv.second);
          double ftol = active_marker_tolerance ? active_marker_tolerance->Marker(mk) : global_tol;
          auto it = face_tols.find(kv.second);
          if (it == face_tols.end() || ftol < it->second) face_tols[kv.second] = ftol;
        }
        const double tc0 = workers.seconds();
        const auto pcert = cad_att->model->CertifyHausdorff(pre_tris, pre_tols, global_tol, 0.0,
                                                            active_faces.empty() ? nullptr : &active_faces,
                                                            face_tols.empty() ? nullptr : &face_tols
#ifdef HAVE_MPI
                                                            , workers.comm
#endif
                                                            );
        if (workers.rank == 0) {
          const char* vs = pcert.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Passed
                               ? "PASSED"
                               : (pcert.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated ? "VIOLATED" : "INCOMPLETE");
          std::cout << "PREBL_HAUSDORFF_CERT verdict=" << vs
                    << " m2s_max=" << pcert.mesh_to_cad_max << " m2s_p99=" << pcert.mesh_to_cad_p99
                    << " s2m_max=" << pcert.cad_to_mesh_max << " s2m_p99=" << pcert.cad_to_mesh_p99
                    << " m2s_fail=" << pcert.mesh_exceeding_tol << " s2m_fail=" << pcert.cad_exceeding_tol
                    << " m2s_unproven=" << pcert.unproven_mesh_triangles << " s2m_unproven=" << pcert.unproven_cad_cells
                    << " faces_cov=" << pcert.covered_cad_faces << "/" << pcert.expected_cad_faces
                    << " depth_exh=" << pcert.depth_exhausted_cells
                    << " seconds=" << (workers.seconds() - tc0) << std::endl;
        }

        if (!workers.rank)
          std::cout << "WALL_PROOF tiles=" << pcert.continuous_tiles << " initial="
                    << pcert.initial_open_mesh << "/" << pcert.initial_open_cad
                    << " exhausted=" << pcert.initial_depth_exhausted << " exceptions=" << pcert.occt_exceptions
                    << " unresolved=" << pcert.failed_projections << " sample_max=" << pcert.cad_to_mesh_sampled_max
                    << " deflection=" << pcert.ref_deflection << std::endl;

        if (!pcert.within_tolerance || pcert.expected_cad_faces!=(metric?8u:27u) ||
            pcert.covered_cad_faces!=pcert.expected_cad_faces || !pcert.continuous_tiles ||
            pcert.mesh_triangles_checked!=wall.triangles.size() || pcert.unproven_mesh_triangles ||
            pcert.unproven_cad_cells || pcert.failed_projections || pcert.occt_exceptions)
          throw std::runtime_error("Incomplete pre-BL proof");
      }
      receipt(workers,"certified",start);
