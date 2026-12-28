// Standalone probe only. All edits die with this copy of the M6 mesh.
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include <iostream>
#include <iomanip>

namespace SU2NativeLocal3D {
struct SurfaceFixtureAccess {
  static void Replay(const Owned& cells, CoreOptions opts, StateSurfaceGeometry& geometry,
                     const SU2NativeCAD::CADModel3D& cad, const std::set<SurfaceEdge>& targets,
                     size_t limit, const std::function<bool(Id)>& wall) {
    Mesh mesh(cells, false, opts);
    std::set<int> active;
    std::map<int,double> tolerances;
    for (int i = 0; i < int(cad.NumFaces()); ++i) {
      active.insert(i);
      tolerances.emplace(i, 1e-4);
    }
    const auto measure = [&](const char* label, bool initial) {
      mesh.Check();
      std::vector<std::array<Point,3>> triangles;
      std::set<SurfaceEdge> left;
      size_t live = 0;
      for (Slot c = 0; c < mesh.Cells().size(); ++c) {
        const auto& cell = mesh.Cells()[c];
        if (!cell.live) continue;
        ++live;
        auto at = [&](unsigned k) { return mesh.Points()[cell.vertices[k]].node.p; };
        if (SU2Native3D::Orientation(at(0),at(1),at(2),at(3)) <= 0)
          throw std::runtime_error("M6 replay nonpositive cell.");
        for (unsigned k = 0; k < 4; ++k) {
          if (cell.neighbors[k] != Physical) continue;
          const auto facet = mesh.Bindings(c)[k].facet;
          if (!wall(facet)) continue;
          if (geometry.Tolerance(facet) != 1e-4) throw std::runtime_error("Wrong M6 tolerance.");
          const auto f = OrientedFace(cell.vertices,k);
          const auto node = [&](unsigned j) { return mesh.Points()[f[j]].node; };
          triangles.push_back({node(0).p,node(1).p,node(2).p});
          for (unsigned j = 0; j < 3; ++j) {
            SurfaceEdge ab{node(j).id,node((j+1)%3).id};
            std::sort(ab.begin(),ab.end());
            if (targets.count(ab)) left.insert(ab);
          }
        }
      }
      const auto counts = cad.CertifyHausdorff(triangles, std::vector<double>(triangles.size(),1.e-4),
                                               1.e-4,0.,&active,&tolerances,MPI_COMM_SELF);
      std::cout << std::setprecision(17) << "M6_STAGE name=" << label << " cells=" << live
                << " wall=" << triangles.size() << " survived=" << left.size()
                << " m2s=" << counts.mesh_exceeding_tol << " max=" << counts.mesh_to_cad_max
                << " s2m=" << counts.cad_exceeding_tol << " reverse=" << counts.cad_to_mesh_sampled_max
                << " unproven_m=" << counts.unproven_mesh_triangles << " unproven_s=" << counts.unproven_cad_cells
                << " failed=" << counts.failed_projections << " covered=" << counts.covered_cad_faces << std::endl;
      if (counts.failed_projections || counts.covered_cad_faces != 8 || counts.mesh_triangles_checked != triangles.size())
        throw std::runtime_error("Incomplete M6 support comparison.");
      if (initial && (triangles.size()!=15833 || live!=214692 || left!=targets ||
                      counts.mesh_exceeding_tol!=18 || counts.cad_exceeding_tol!=208 ||
                      std::abs(counts.mesh_to_cad_max-0.00048524677305297715)>1e-12))
        throw std::runtime_error("Mismatch with the M6 captured starting state.");
    };
    measure("initial",true);
    IdSequence ids(1000000000);
    PassStats stats;
    stats.report = true;
    stats.surface_refusal_sink = [&](const char* step, const SurfaceEdge& edge, SurfaceRefusal why) {
      if (targets.count(edge))
        std::cout << "M6_REJECT step=" << step << " a=" << edge[0] << " b=" << edge[1]
                  << " code=" << int(why) << std::endl;
    };
#ifdef M6_PRIVATE_RIM
    const bool selective = false;
    const char* mode = "rim";
#else
    const bool selective = std::getenv("M6_DIRECT_PATCH") == nullptr;
    const char* mode = selective ? "selective" : "direct";
#endif
    if (selective) mesh.SurfaceDistance(geometry,ids,limit,stats);
    std::set<SurfaceEdge> eligible;
    for (const auto& cand : mesh.cad_defect_candidates_) {
      const auto face = mesh.SurfaceFaceAt({cand.cell,cand.face});
      for (unsigned j=0; j<3; ++j) {
        SurfaceEdge ab{face.v[j],face.v[(j+1)%3]};
        std::sort(ab.begin(),ab.end());
        if (!targets.count(ab)) continue;
        eligible.insert(ab);
        std::cout << "M6_CANDIDATE a=" << ab[0] << " b=" << ab[1] << " face=" << cand.fid
                  << " why=" << int(cand.refusal) << " err=" << cand.err << std::endl;
      }
    }
    const auto before = stats.surface.splits_distance;
    const auto accepted = mesh.CADPatchWork(geometry,ids,limit,stats,nullptr);
    if (selective && accepted && !mesh.cad_modified_verts_.empty())
      mesh.SurfaceDistance(geometry,ids,limit,stats,&mesh.cad_modified_verts_);
    std::cout << "M6_PATCH selective=" << selective << " eligible=" << eligible.size() << " before=" << before
              << " patches=" << accepted << " extra=" << (stats.surface.splits_distance-before) << std::endl;
    measure(mode,false);
  }
};
}  // namespace SU2NativeLocal3D
