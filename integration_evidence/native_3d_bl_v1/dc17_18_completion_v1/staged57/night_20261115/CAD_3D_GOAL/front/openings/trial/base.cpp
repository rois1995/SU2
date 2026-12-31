#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../../include/parallelization/mpi_structure.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>
#include <unordered_set>

using namespace SU2Native3D;
namespace bl = SU2NativeLocal3D;

static void receipt(World& world,const char* stage,double start) {
  struct rusage usage{};
  if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("getrusage");
  const auto kib=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
  const double elapsed=world.reduce<double>(MPI_Wtime()-start,CPassiveComm::Op::MAX);
  std::cout << "LAYER_COST stage=" << stage << " rank=" << world.rank << " peak_kib=" << usage.ru_maxrss
            << " sum_kib=" << kib << " elapsed=" << elapsed << std::endl;
  if (kib>6*32*1024*1024 || elapsed>5400) throw std::runtime_error("Layer resources");
}


#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeMetric3D.hpp"
int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    World workers(MPI_COMM_WORLD);
    if (argc!=9 || workers.size!=6) throw std::runtime_error("Need model, base directory unit, event, donor points, donor cells");
    const double start=MPI_Wtime();
    const std::string path=argv[2],units=argv[3];
    if (units!="IN" && units!="M") throw std::runtime_error("Unexpected unit");
    const bool metric=units=="M";
    const std::string event=argv[4];
    if (event!="1" && event!="2") throw std::invalid_argument("event");
    const auto np=std::stoull(argv[5]), nc=std::stoull(argv[6]);
    if (!np || !nc) throw std::invalid_argument("donor dimensions");
    const size_t ceiling=size_t(32*1024)<<20;
    size_t peak=0;
    bool loaded=false;
    ReferenceState state;
    std::string reason;
    if (!LoadReference(path+"/adapted_mesh_adap_00001.su2.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Reference "+reason);
    std::set<int> planes,excluded;
    for (size_t i=0;i<state.marker_names.size();++i) {
      if (state.marker_names[i]==(metric?"SYMMETRY":"Symmetry")) planes.insert(i);
      if (state.marker_names[i]==(metric?"FARFIELD":"Farfield")) excluded.insert(i);
    }
    if (planes.size()!=1 || excluded.size()!=1) throw std::runtime_error("Boundary masks");
    std::unordered_set<int> sym_markers(planes.begin(),planes.end());
    state.original=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,argv[1],units,excluded);
    double maximum=0;
    for (const auto& f:state.facets) for (const auto& v:f.v)
      maximum=std::max({maximum,std::abs(v.p.x),std::abs(v.p.y),std::abs(v.p.z)});
    std::unique_ptr<MarkerTolerance3D> table;
    std::vector<bl::BLWallSpec> specs;
    std::unordered_map<int,uint32_t> marker_to_spec;
    const auto add=[&](const std::string& tag,double tol) {
      const auto i=std::find(state.marker_names.begin(),state.marker_names.end(),tag);
      if (i==state.marker_names.end()) throw std::runtime_error(tag);
      marker_to_spec.emplace(int(i-state.marker_names.begin()),specs.size());
      specs.push_back({tag,metric?1.e-6:.0005,1.2,metric?.01:4.,1.6,60.,metric?.0001:.0005,
                       metric?100.:15000.,tol,metric?5.e-5:.02});
    };
    if (metric) add("WING3D",1.e-4);
    else {
      table.reset(new MarkerTolerance3D({{"Fuselage", .05}, {"WingLower", .02}, {"WingUpper", .02},
                    {"WingTEIB", .005}, {"WingTEOB", .005}, {"WingTip", .01}, {"Farfield", 50.}, {"Symmetry", 1.}},
                    state.marker_names,maximum));
      active_marker_tolerance=table.get();
      add("Fuselage",.05);
      add("WingLower",.02);
      add("WingUpper",.02);
      add("WingTEIB",.005);
      add("WingTEOB",.005);
      add("WingTip",.01);
    }
    if (!bl::ValidateBLWallSpecs(specs,reason)) throw std::runtime_error(reason);
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(workers,argv[7],state.original,ceiling,base,reason))
      throw std::runtime_error("Base "+reason);
    auto& working=base.working;
    state.original=base.reference;
    receipt(workers,"base",start);
    const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    // 2. Scan distributed BL-free working mesh for BL wall faces, symmetry-plane normals, and fixed outer boundaries.
    struct PackedTri {
      uint64_t ids[3];
      double coords[9];
      uint32_t spec;
    };
    std::vector<PackedTri> local_tris;
    std::unordered_map<Id, std::array<double, 3>> local_sym_n;
    std::unordered_map<Id, std::array<double, 3>> local_sym_n_old;
    const char* cad2_diag_env = std::getenv("SU2_NATIVE_CAD2_DIAG");
    const bool cad2_diag_on = (cad2_diag_env && cad2_diag_env[0] != '\0');
    std::unordered_set<Id> fixed_bdy;
    SU2Native3D::FacetBinding local_sym_binding{};

    for (const auto& [cid, row] : working) {
      const auto& v = row.cell.v;
      for (unsigned f = 0; f < 4; ++f) {
        if (!row.physical[f].present) continue;
        const int marker = state.original->Get(row.physical[f].facet).marker;
        const auto sit = marker_to_spec.find(marker);
        if (sit != marker_to_spec.end()) {
          unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
          if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) > 0)) std::swap(b, c);
          PackedTri pt;
          pt.ids[0] = v[a].id; pt.ids[1] = v[b].id; pt.ids[2] = v[c].id;
          pt.coords[0] = v[a].p.x; pt.coords[1] = v[a].p.y; pt.coords[2] = v[a].p.z;
          pt.coords[3] = v[b].p.x; pt.coords[4] = v[b].p.y; pt.coords[5] = v[b].p.z;
          pt.coords[6] = v[c].p.x; pt.coords[7] = v[c].p.y; pt.coords[8] = v[c].p.z;
          pt.spec = sit->second;
          local_tris.push_back(pt);
        } else if (sym_markers.count(marker)) {
          if (!local_sym_binding.present) local_sym_binding = row.physical[f];
          unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
          if (cad2_diag_on) {
            const double ox1 = v[b].p.x - v[a].p.x, oy1 = v[b].p.y - v[a].p.y, oz1 = v[b].p.z - v[a].p.z;
            const double ox2 = v[c].p.x - v[a].p.x, oy2 = v[c].p.y - v[a].p.y, oz2 = v[c].p.z - v[a].p.z;
            double onx = oy1 * oz2 - oz1 * oy2, ony = oz1 * ox2 - ox1 * oz2, onz = ox1 * oy2 - oy1 * ox2;
            const double onl = std::sqrt(onx * onx + ony * ony + onz * onz);
            if (onl > 1e-30) {
              onx /= onl; ony /= onl; onz /= onl;
              if (onx < -1e-6 || (std::abs(onx) <= 1e-6 && (ony < -1e-6 || (std::abs(ony) <= 1e-6 && onz < 0.0)))) {
                onx = -onx; ony = -ony; onz = -onz;
              }
              for (unsigned idx : {a, b, c}) {
                auto& acc_o = local_sym_n_old[v[idx].id];
                acc_o[0] += onx; acc_o[1] += ony; acc_o[2] += onz;
              }
            }
          }
          // CAD-2A: orient every symmetry face consistently inward into the fluid via tet 4th vertex and
          // accumulate area-weighted cross products (2*Area*n_in) without lexicographic sign canonicalization.
          if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) > 0)) std::swap(b, c);
          const double dx1 = v[b].p.x - v[a].p.x, dy1 = v[b].p.y - v[a].p.y, dz1 = v[b].p.z - v[a].p.z;
          const double dx2 = v[c].p.x - v[a].p.x, dy2 = v[c].p.y - v[a].p.y, dz2 = v[c].p.z - v[a].p.z;
          const double nx = dy1 * dz2 - dz1 * dy2;
          const double ny = dz1 * dx2 - dx1 * dz2;
          const double nz = dx1 * dy2 - dy1 * dx2;
          const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
          if (nl > 1e-30) {
            for (unsigned idx : {a, b, c}) {
              auto& acc = local_sym_n[v[idx].id];
              acc[0] += nx; acc[1] += ny; acc[2] += nz;
            }
          }
        } else {
          for (int k = 0; k < 3; ++k) fixed_bdy.insert(v[fidx[f][k]].id);
        }
      }
    }

    // Replicate wall triangles and symmetry vertex normals across all worker ranks deterministically.
    std::vector<PackedTri> all_tris = local_tris;
    struct PackedSym { uint64_t id; double n[3]; };
    std::vector<PackedSym> local_syms, local_syms_old;
    local_syms.reserve(local_sym_n.size());
    for (const auto& [id, n] : local_sym_n) local_syms.push_back({id, {n[0], n[1], n[2]}});
    if (cad2_diag_on) {
      local_syms_old.reserve(local_sym_n_old.size());
      for (const auto& [id, n] : local_sym_n_old) local_syms_old.push_back({id, {n[0], n[1], n[2]}});
    }
    std::vector<PackedSym> all_syms = local_syms, all_syms_old = local_syms_old;
    uint64_t sym_facet_global = local_sym_binding.present ? uint64_t(local_sym_binding.facet) : 0;
    if (workers.size > 1) {
#ifdef HAVE_MPI
      auto gather_pod = [&](const auto& send_vec, auto& recv_vec) {
        using Elem = typename std::decay_t<decltype(send_vec)>::value_type;
        int loc_bytes = int(send_vec.size() * sizeof(Elem));
        std::vector<int> counts(workers.size, 0), displs(workers.size, 0);
        MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, workers.comm);
        int tot_bytes = 0;
        for (int r = 0; r < workers.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
        recv_vec.resize(size_t(tot_bytes) / sizeof(Elem));
        MPI_Allgatherv(send_vec.data(), loc_bytes, MPI_BYTE, recv_vec.data(), counts.data(), displs.data(),
                       MPI_BYTE, workers.comm);
      };
      gather_pod(local_tris, all_tris);
      gather_pod(local_syms, all_syms);
      if (cad2_diag_on) gather_pod(local_syms_old, all_syms_old);
      std::vector<uint64_t> local_fixed(fixed_bdy.begin(), fixed_bdy.end()), all_fixed;
      gather_pod(local_fixed, all_fixed);
      for (uint64_t fid : all_fixed) fixed_bdy.insert(Id(fid));
      sym_facet_global = CPassiveComm::Allreduce(sym_facet_global, CPassiveComm::Op::MAX, workers.comm);
#endif
    }

    // Sort wall triangles canonically so every rank assigns identical local indices and global IDs.
    std::sort(all_tris.begin(), all_tris.end(), [](const PackedTri& a, const PackedTri& b) {
      return std::tie(a.ids[0], a.ids[1], a.ids[2]) < std::tie(b.ids[0], b.ids[1], b.ids[2]);
    });
    std::unordered_map<Id, std::array<double, 3>> global_sym_n, global_sym_n_old;
    for (const auto& ps : all_syms) {
      auto& acc = global_sym_n[Id(ps.id)];
      acc[0] += ps.n[0]; acc[1] += ps.n[1]; acc[2] += ps.n[2];
    }
    for (auto& [id, n] : global_sym_n) {
      const double nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
      if (nl > 1e-30) { n[0] /= nl; n[1] /= nl; n[2] /= nl; }
    }
    if (cad2_diag_on) {
      for (const auto& ps : all_syms_old) {
        auto& acc = global_sym_n_old[Id(ps.id)];
        acc[0] += ps.n[0]; acc[1] += ps.n[1]; acc[2] += ps.n[2];
      }
      for (auto& [id, n] : global_sym_n_old) {
        const double nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (nl > 1e-30) { n[0] /= nl; n[1] /= nl; n[2] /= nl; }
      }
    }

    bl::WallSurfaceMesh wall;
    for (const auto& pt : all_tris) {
      std::array<uint32_t, 3> ltri{};
      for (int k = 0; k < 3; ++k) {
        const Id gid = Id(pt.ids[k]);
        auto it = wall.id_to_index.find(gid);
        if (it == wall.id_to_index.end()) {
          const uint32_t idx = uint32_t(wall.vertex_ids.size());
          wall.id_to_index.emplace(gid, idx);
          wall.vertex_ids.push_back(gid);
          wall.coords.push_back({pt.coords[3 * k + 0], pt.coords[3 * k + 1], pt.coords[3 * k + 2]});
          const auto sit = global_sym_n.find(gid);
          wall.plane_normal.push_back(sit != global_sym_n.end() ? sit->second : std::array<double, 3>{0.0, 0.0, 0.0});
          ltri[k] = idx;
        } else {
          ltri[k] = it->second;
        }
      }
      wall.triangles.push_back(ltri);
      wall.tri_spec.push_back(pt.spec);
    }


    // CAD-3D / CAD-4A: populate exact OCCT normals and principal curvatures for smooth BL wall vertices (MPI-sharded).
    if (base.reference && base.reference->Mapped() &&
        base.reference->Parameters() &&
        base.reference->Parameters()->CADAttachment() &&
        base.reference->Parameters()->CADAttachment()->model && !wall.vertex_ids.empty()) {
      const auto* params = base.reference->Parameters();
      const auto& att = *params->CADAttachment();
      const auto& cad = *att.model;
      const size_t nv = wall.vertex_ids.size();
      std::vector<double> loc_buf(nv * 5, 0.0);  // nx, ny, nz, k1, k2
      std::vector<int> loc_ok(nv, 0);
      for (size_t v = size_t(workers.rank); v < nv; v += size_t(workers.size)) {
        const Id gid = wall.vertex_ids[v];
        int fid = -1;
        double u = 0.0, vv = 0.0;
        if (const auto* bp = params->Find(gid);
            bp && SU2NativeGeometry::IsCADBinding(bp->binding) && bp->binding.dimension == 2) {
          fid = int(bp->binding.feature);
          u = bp->binding.u;
          vv = bp->binding.v;
        } else if (const auto it = att.vertex_associations.find(gid);
                   it != att.vertex_associations.end() && it->second.dim == 2 && it->second.Valid()) {
          fid = it->second.entity_id;
          u = it->second.u;
          vv = it->second.v;
        }
        if (fid >= 0) {
          const auto pr = cad.EvaluateFace(fid, u, vv, /*with_curvature=*/true, /*need_normal=*/true);
          const double nl = std::hypot(pr.normal.x, pr.normal.y, pr.normal.z);
          if (pr.valid && pr.in_trim && pr.has_curvature && nl > 0.5) {
            loc_buf[5 * v + 0] = pr.normal.x / nl;
            loc_buf[5 * v + 1] = pr.normal.y / nl;
            loc_buf[5 * v + 2] = pr.normal.z / nl;
            loc_buf[5 * v + 3] = pr.k1;
            loc_buf[5 * v + 4] = pr.k2;
            loc_ok[v] = 1;
          }
        }
      }
      std::vector<double> glob_buf(nv * 5, 0.0);
      std::vector<int> glob_ok(nv, 0);
#ifdef HAVE_MPI
      if (workers.size > 1) {
        MPI_Allreduce(loc_buf.data(), glob_buf.data(), int(nv * 5), MPI_DOUBLE, MPI_SUM, workers.comm);
        MPI_Allreduce(loc_ok.data(), glob_ok.data(), int(nv), MPI_INT, MPI_SUM, workers.comm);
      } else
#endif
      {
        glob_buf.swap(loc_buf);
        glob_ok.swap(loc_ok);
      }
      wall.cad_normal.assign(nv, {0.0, 0.0, 0.0});
      wall.cad_k1.assign(nv, 0.0);
      wall.cad_k2.assign(nv, 0.0);
      wall.cad_has_diff.assign(nv, 0);
      for (size_t v = 0; v < nv; ++v) {
        if (glob_ok[v] != 0) {
          wall.cad_normal[v] = {glob_buf[5 * v + 0], glob_buf[5 * v + 1], glob_buf[5 * v + 2]};
          wall.cad_k1[v] = glob_buf[5 * v + 3];
          wall.cad_k2[v] = glob_buf[5 * v + 4];
          wall.cad_has_diff[v] = 1;
        }
      }
    }


    if (wall.triangles.size()!=base.wall_faces || wall.cad_has_diff.size()!=wall.coords.size() ||
        std::count(wall.cad_has_diff.begin(),wall.cad_has_diff.end(),1)==0)
      throw std::runtime_error("Incomplete CAD wall");
    // Reconstruct the driver's original Allgatherv order, retaining every marker occurrence.
    std::ifstream src(path+"/height-"+event+"-"+std::to_string(workers.rank)+".bin",std::ios::binary);
    std::array<double,4> sample;
    std::vector<bl::WallH0Sample> part;
    while(src.read(reinterpret_cast<char*>(sample.data()),sizeof(sample)))
      part.push_back({{sample[0],sample[1],sample[2]},sample[3]});
    if(!src.eof() || src.gcount()) throw std::runtime_error("Truncated sample");
    const auto all_h0_samples = CPassiveComm::Allgatherv(part,nullptr,workers.comm);
    const auto altitudes=bl::WallVertexAltitudes(workers,working,wall);
    auto constant=all_h0_samples;
    for (auto& s:constant) s.h0=specs.front().h0;
    {
      const auto fixed=bl::BuildBLWallFrame(wall,specs);
      const auto same=bl::BuildBLWallFrame(wall,specs,&constant,&altitudes);
      if (fixed.h0_loc!=same.h0_loc || fixed.growth_dir!=same.growth_dir || fixed.normal!=same.normal ||
          fixed.t_loc!=same.t_loc || fixed.miter_scale!=same.miter_scale || fixed.rows!=same.rows)
        throw std::runtime_error("Different plans at equal input height");
    }
    auto frame=bl::BuildBLWallFrame(wall,specs,&all_h0_samples,&altitudes);
    // Match the exact growth inputs even if reconstruction of the CAD normal differs in the last bit.
    std::ifstream pinned(argv[8]);
    std::string line;
    std::getline(pinned,line);
    double max_delta = 0.;
    const auto restore = [&](double& value,double expected) {
      if (!std::isfinite(expected) || std::abs(value-expected)>1.e-10*std::max(1.,std::abs(expected)))
        throw std::runtime_error("Different growth input");
      max_delta = std::max(max_delta,std::abs(value-expected));
      value=expected;
    };
    for (size_t i=0;i<wall.coords.size();++i) {
      if(!std::getline(pinned,line)) throw std::runtime_error("Short column list");
      std::replace(line.begin(),line.end(),',',' ');
      std::istringstream input(line);
      std::array<double,22> data{};
      for(auto& d:data) if (!(input>>d)) throw std::runtime_error("Incomplete column");
      const auto p=wall.coords[i];
      if(data[0]!=wall.vertex_ids[i] || p.x!=data[2] || p.y!=data[3] || p.z!=data[4] ||
         data[21]!=specs[frame.vertex_spec[i]].growth) throw std::runtime_error("Wall mismatch");
      restore(frame.h0_loc[i],data[10]);
      restore(frame.t_loc[i],data[12]);
      for(unsigned j=0;j<3;++j)restore(frame.growth_dir[i][j],data[17+j]);
      restore(frame.miter_scale[i],data[20]);
    }
    if (std::getline(pinned,line)) throw std::runtime_error("Long column list");
    if (!workers.rank) std::cout << "BL_PIN largest_difference=" << std::setprecision(17) << max_delta << std::endl;

    if (!workers.rank) {
        std::ofstream tris("triangles.csv");
        tris.exceptions(std::ios::failbit | std::ios::badbit);
        for (const auto& f : wall.triangles) tris << f[0] << ',' << f[1] << ',' << f[2] << '\n';
        std::ofstream markers("panels.csv");
        markers.exceptions(std::ios::badbit | std::ios::failbit);
        for (auto index : wall.tri_spec) markers << index << '\n';
        markers.close();
        std::ofstream names("markers.csv");
        names.exceptions(std::ios::badbit | std::ios::failbit);
        for (const auto& spec : specs)
          names << spec.marker << ',' << spec.thickness << ',' << spec.hausd << '\n';
        names.close();

        tris.close();
    }
    receipt(workers,"frame",start);
    if (!workers.rank)
      std::cout << "LAYER_WALL fixed_equal=1 count=" << wall.triangles.size() << " columns=" << wall.coords.size()
                << " samples=" << all_h0_samples.size() << std::endl;
    Id p_base=np-1, c_base=nc-1;
    for (const auto& [cid,row]:working) {
      c_base=std::max(c_base,cid);
      for (const auto& pt:row.cell.v) p_base=std::max(p_base,pt.id);
    }
    constexpr double min_tet_ratio=1./(50.*5.);
      p_base = workers.reduce<uint64_t>(p_base, CPassiveComm::Op::MAX);
      c_base = workers.reduce<uint64_t>(c_base, CPassiveComm::Op::MAX);

      bl::BLMultiStitchOptions mopts;
      mopts.retain_tets = false;
      mopts.first_height_tolerance = .10;
      mopts.max_layers = 48;
      mopts.min_outer_tet_ratio = min_tet_ratio;
      mopts.fixed_boundary_ids = std::move(fixed_bdy);
      mopts.slip_plane_normals = global_sym_n;
      if (sym_facet_global > 0) {
        mopts.slip_plane_binding.present = true;
        mopts.slip_plane_binding.facet = Id(sym_facet_global);
      }
      auto ms = bl::ExtrudeAndStitchBLMultiLayer(workers, working, wall, frame, specs,
                                                       p_base + 10, c_base + 10, mopts);

    if (!ms.valid || ms.stitch.non_positive_volume_cells)
      throw std::runtime_error("Coupled growth "+ms.reason);
    receipt(workers,"growth",start);
    auto& protection=ms.stitch.protection;
    if (workers.reduce<uint64_t>(ms.stitch.inserted_bl_tets,CPassiveComm::Op::SUM)!=ms.generated_tets)
      throw std::runtime_error("Incomplete layer ownership");

    if (!workers.rank)
      std::cout << "BL_COUNTS validity=" << ms.extrusion.stopped_by_validity
                << " collision=" << ms.extrusion.stopped_by_collision
                << " full=" << ms.extrusion.stopped_by_thickness
                << " extra=" << ms.extrusion.outer_skin.coords.size()-wall.coords.size() << std::endl;
    const auto audit=bl::VerifyBLFirstHeights(workers,working,wall,specs,protection,.10,&frame);
    if (!workers.rank)
      std::cout << std::setprecision(17) << "LAYER_H9 pass=" << audit.passed << " n=" << audit.total_wall_faces
                << " failed=" << audit.failed_faces << " min=" << audit.min_ratio << " max=" << audit.max_ratio
                << " layers=" << ms.extrusion.layers_built << " emitted=" << ms.generated_tets << std::endl;
    if (!audit.passed || audit.total_wall_faces!=wall.triangles.size()) throw std::runtime_error("H9");
    receipt(workers,"heights",start);
    active_marker_tolerance=nullptr;
  } catch (const std::exception& e) {
    std::cerr << "LAYER_ERROR " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
}
