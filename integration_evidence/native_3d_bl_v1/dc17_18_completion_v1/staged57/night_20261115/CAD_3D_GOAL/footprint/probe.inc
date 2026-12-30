#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
namespace SU2NativeLocal3D {
double WallPriceProbe(const PointRow&, const PointRow&, const PointRow&);
struct SurfaceFixtureAccess {
  static void Apply(World& world, BLFreeBase& base, StateSurfaceGeometry& geometry, MemoryBudget& budget,
                    const std::unordered_map<int, uint32_t>& markers) {
    auto& cells = base.working;
    budget.caller_bytes=geometry.ResidentBytes();
    auto meeting=MeetBorderPoints(world,cells,budget,0,true);
    auto held=geometry.ResidentBytes()+SU2Native3D::OwnedStorageBytes(cells)+meeting.Bytes();
    auto remote=GatherRemoteSurface(world,cells,SurfaceContactMargin(geometry.Tolerance()),budget,held,true,true);
    const auto fixed=geometry.ResidentBytes()+Mesh::PatchReserveBytes()+meeting.Bytes()+remote.Bytes();
    const auto per_cell=Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+budget.owned_row_bytes;
    const auto admission=AdmittedContactPass(budget.ceiling,fixed,per_cell);
    budget.Require(world,admission.cell_limit<cells.size()?SIZE_MAX:admission.peak_bytes,"Contact stage admission");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes+meeting.Bytes()+
                            remote.Bytes()+Mesh::PatchReserveBytes());
    Id last=0,max_cell=0;
    for (const auto& entry:cells) {
      max_cell=std::max(max_cell,entry.second.cell.id);
      for (const auto& p:entry.second.cell.v) last=std::max(last,p.id);
    }
    IdSequence ids(world.reduce<uint64_t>(last,CPassiveComm::Op::MAX),world.rank,world.size);
    IdSequence new_cells(world.reduce<uint64_t>(max_cell,CPassiveComm::Op::MAX),world.rank,world.size);
    CoreOptions opts;
    opts.surface_splits=opts.distance_error_cut=opts.surface_hausd_aniso=opts.cap_repair=true;
    opts.outward_collapses=true;
    opts.min_euclidean_tet_ratio=1./(50*5);
    opts.cad_wall=CADWallStage::Close;
    opts.surface_collapses = true;
    opts.surface_collapse_min_cos = -0.70710678;
    Mesh mesh(cells, true, opts);
    mesh.MarkBorderSurface(meeting);
    PassStats stats;
    stats.report = true;
    const auto selected = [&](Id facet) { return markers.count(base.reference->Get(facet).marker) != 0; };
    size_t initial = 0;
    for (unsigned phase : {0, 1}) {
      size_t count = 0, poor = 0, fixed = 0;
      double worst = 0.;
      std::ofstream out(std::string("foot-") + std::to_string(phase) + "-" + std::to_string(world.rank) + ".csv");
      out.exceptions(std::ios::failbit | std::ios::badbit);
      out << std::setprecision(17);
      for (auto pf : mesh.PhysicalFaces()) {
        const auto face = mesh.SurfaceFaceAt(pf);
        if (!selected(face.facet)) continue;
        const auto t = OrientedFace(mesh.cells_[pf.cell].vertices, pf.face);
        const auto& p = mesh.points_;
        const double cost = WallPriceProbe(p[t[0]], p[t[1]], p[t[2]]);
        ++count;
        if (cost > 1.) {
          ++poor;
          unsigned locks = 0;
          for (auto v : t) {
            const auto& row = p[v];
            locks += row.border || row.unresolved || geometry.Dimension(row.node.id) != 2 ||
                     geometry.FrozenSeamPoint(row.node.id);
          }
          fixed += locks == 3;
          out << face.facet << ',' << face.v[0] << ',' << face.v[1] << ',' << face.v[2]
              << ',' << locks << ',' << cost << '\n';
        }
        worst = std::max(worst, cost);
      }
      out.close();
      auto sum = [&](uint64_t n) { return world.reduce<uint64_t>(n, CPassiveComm::Op::SUM); };
      const auto wall = sum(count), rejected = sum(poor), blocked = sum(fixed);
      worst = world.reduce<double>(worst, CPassiveComm::Op::MAX);
      if (!world.rank)
        std::cout << "BASE phase=" << phase << " n=" << wall << " poor=" << rejected
                  << " locked=" << blocked << " max=" << std::setprecision(17) << worst << std::endl;
      if (!phase) {
        initial = wall;
        if (initial != base.wall_faces) throw std::runtime_error("Wall inventory");
        mesh.ImproveBLWall(geometry, ids, admission.cell_limit, stats, &remote, selected);
        mesh.Check();
      } else {
        if (wall >= initial || ((initial - wall) % 2)) throw std::runtime_error("No admissible wall removal");
        base.wall_faces = wall;
      }
    }
    mesh.WriteBack(cells, new_cells);
  }
};
}  // namespace SU2NativeLocal3D
