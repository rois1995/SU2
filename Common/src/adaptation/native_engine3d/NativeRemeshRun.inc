#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
#ifdef __GLIBC__
#include <malloc.h>
#endif


// Remesh owns the timer and public transaction. These stages borrow its controls and live inputs.
namespace {
namespace cert = SU2Native3D::geometry_certificates;

/*! MEM4: glibc keeps freed heap pages resident, so the phase after one that frees large maps (here the old engine's
 *  state) starts from the freed level instead of the live one, and its own peak stacks on top of it. Returns the free
 *  pages to the system. Rank-local and memory only: no decision, row, model or timer scope reads or opens anything
 *  here; the process RSS rows are the only printed values it changes. */
void ReleaseFreedHeap() {
#ifdef __GLIBC__
  malloc_trim(0);
#endif
}

struct Publication {
  ReferenceState state;
  bool published = false;
};

// Shared geometry ownership is counted once even while pending and live state both refer to it.
struct ReferencePreparation {
  CLocalFailure& failure;
  std::shared_ptr<Publication>& pending;
  size_t& retained;
};

// Import and target lifetimes span the worker run and return packing.
struct RemeshInput {
  NormalizationStage3D& normalizer;
  ImportedGeometry& imported;
  MetricComposition& composition;
  double& frozen_core;
  size_t base_caller;
};

// All workers operate on the original working map and selected original donor source.
struct WorkerMesh {
  Owned& working;
  std::vector<DonorCell>& migrated;
  const std::vector<DonorCell>*& worker_source;
  bool repartition;
  bool& ready;
  std::vector<SU2NativeLocal3D::WallH0Sample> wall_samples{};
};

// Borrows a single worker trial, including its private policy and deadline accounting.
struct WorkerTrial {
  World& workers;
  EngineOptions& kernel;
  double worker_seconds;
  double worker_start;
  bool& valid;
  std::string& detail;
  std::vector<DonorCell>& stage_source;
  double begin;
};

// Executes one remesh while the caller's parent communicator and remesh timer stay alive.
struct RemeshRun {
  const CConfig& config;
  const CGeometry& geometry;
  const su2activematrix& sensor;
  const std::shared_ptr<ReferenceState>& reference;
  const EngineOptions& options;
  const CNativeRemesher3D::CompositionFactory& compositionFactory;
  const CNativeRemesher3D::NormalizationFactory& normalizationFactory;
  const CNativeRemesher3D::ConstructionFactory& construction;
  const std::function<void()>& constructionAccepted;
  RemeshStats& stats;
  World& parent;
  CRemeshResult& result;
  EngineOptions& control;
  double start;
  std::clock_t cpu;
  double& now;
  std::chrono::steady_clock::time_point deadline_start;
  const char* caller;
  std::shared_ptr<cert::Owner>& certificate_owner;
  cert::Event* certificates;
  bool surface_mode;
  int probe;
  const std::vector<std::array<double, 4>>* bl_wall_h0_samples = nullptr;
  std::optional<SU2_Comm> certificate_comm{};
  std::string reason{};
  SU2NativeGeometry::AtlasBudget target_event_budget{};
  bool reset_need_at_start = false;
  std::optional<MarkerTolerance3D> tolerance_table{};
  std::pair<size_t, size_t> seam_counts{};
  size_t seam_refusals = 0;
  size_t seam_splits = 0;

  size_t CertificateBytes() const { return certificates ? certificates->Bytes() : 0; }
  size_t ToleranceBytes() const { return tolerance_table ? tolerance_table->Bytes() : 0; }
  bool CADRequested() const {
    const auto& file = config.GetAdap_CAD_File();
    return !file.empty() && file != "NONE";
  }
  bool UseModeSBL() const {
    return config.GetAdap_Native_Local_Core() && config.GetAdap_Native_Local_Surface() &&
           config.GetnAdap_BL() > 0 && !construction;
  }

  void PrepareTolerances(const ReferenceState& state, size_t caller_bytes) {
    if (config.GetAdap_MarkerHausd().empty() || tolerance_table) return;
    CLocalFailure failure;
    try {
      PrepareMarkerTolerance(config, state, control.memory_ceiling, caller_bytes, tolerance_table);
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    CollectiveFailure(failure, caller);
    active_marker_tolerance = &*tolerance_table;
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, transfer_memory::Add(
        caller_bytes, state.original->ResidentBytes(), MarkerTolerance3D::ConstructionBytes(
            state.marker_names, config.GetAdap_MarkerHausd().size())));
  }

  void ReportTolerance() {
    if (config.GetAdap_MarkerHausd().empty() || !control.timings) return;
    SU2NativeTiming3D::Scope communication(SU2NativeTiming3D::Operation::Communication);
    const std::array<uint64_t, 2> local{seam_refusals, seam_splits};
    std::array<uint64_t, 2> total{};
    CPassiveComm::Allreduce(local.data(), total.data(), total.size(), CPassiveComm::Op::SUM, parent.comm);
    if (parent.rank || !tolerance_table) return;
    SU2NativeTiming3D::Scope output(SU2NativeTiming3D::Operation::Output);
    std::ostringstream row;
    row << std::setprecision(17) << "NATIVE3D_TOLERANCE rank=0 strict=" << tolerance_table->Strict()
        << " seam_corners=" << seam_counts.first << " seam_edges=" << seam_counts.second
        << " refused_seam_edits=" << total[0] << " seam_splits=" << total[1]
        << " seam_points=" << seam_counts.first + total[1] << " markers=";
    tolerance_table->WriteMarkers(row);
    std::cout << row.str() << '\n';
  }

  void ReleaseCertificateComm() {
    if (!certificate_comm) return;
#ifdef HAVE_MPI
    MPI_Comm_free(&*certificate_comm);
#endif
    certificate_comm.reset();
  }

  // Agrees the remaining parent-event time from the original deadline origin.
  double RemainingTime() {
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - deadline_start).count();
    return CPassiveComm::Allreduce(control.maximum_seconds - elapsed, CPassiveComm::Op::MIN, parent.comm);
  }

  // Charges the preceding interval to the selected remesh phase.
  void Phase(size_t i) {
    const auto end = parent.seconds();
    stats.phases[i] += end - now;
    now = end;
  }

  // Elects the synchronous failure and stores its reason for the event.
  bool Vote(bool valid, const std::string& message) {
    CLocalFailure local;
    if (!valid) local.Set(2, 0, message);
    const auto elected = parent.elect(local);
    reason = elected.message;
    return !elected.any;
  }

  // Elects the whole-job memory refusal at the existing safe point.
  bool CheckJobMemory(size_t peak, const char* message) {
    CLocalFailure local;
    if (control.job_memory_limit && peak > control.job_memory_limit) local.Set(3, 0, message);
    const auto elected = parent.elect(local);
    if (!elected.any) return true;
    stats.refine.stop = EngineStop::MemoryBudget;
    reason = elected.message;
    return false;
  }

  // Records the peak modeled bytes before voting on the current allowance.
  bool Admit(size_t bytes) {
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, bytes);
    return Vote(bytes != SIZE_MAX && bytes <= control.memory_ceiling,
                "Native3D runtime retained/working storage exceeds budget.");
  }

  // Accounts for the retained partition vectors used throughout the event.
  size_t PartitionBytes() {
    return transfer_memory::Add(
        transfer_memory::Bytes(stats.partition.destinations), transfer_memory::Bytes(stats.partition.cells_before),
        transfer_memory::Bytes(stats.partition.cells_after), transfer_memory::Bytes(stats.partition.work_before),
        transfer_memory::Bytes(stats.partition.work_after), transfer_memory::Bytes(stats.partition.geometry_before),
        transfer_memory::Bytes(stats.partition.geometry_after));
  }

  // Accounts for the shared authority once while both reference states remain live.
  size_t Held(const ReferencePreparation& preparation) {
    return transfer_memory::Add(preparation.retained, ReferenceStorageBytes(preparation.pending->state),
                                PartitionBytes(), CertificateBytes(), ToleranceBytes());
  }

  // Reads the same frozen deadline for the local geometry and metric queries.
  bool WithinTime() const {
    return !control.maximum_seconds ||
           std::chrono::duration<double>(std::chrono::steady_clock::now() - deadline_start).count() <
               control.maximum_seconds;
  }

  // Owns the event geometry ledger through final reporting, including failed transactions.
  void Run() {
    cert::ScopedValue<size_t*> refusal_counter(SU2NativeGeometry::frozen_seam_refusals,
        control.timings && !config.GetAdap_MarkerHausd().empty() ? &seam_refusals : nullptr);
    cert::ScopedValue<size_t*> split_counter(SU2NativeGeometry::accepted_seam_splits,
        control.timings && !config.GetAdap_MarkerHausd().empty() ? &seam_splits : nullptr);
    if (reference->original && reference->original->Parameters()) {
      reference->original->Parameters()->Geometry().ResetGeometryNeedStats();
      reset_need_at_start = true;
    }

    TryRemesh();
    ReleaseCertificateComm();
    Finalize();
    ReportRemesh(config, control, parent, stats, reason, target_event_budget);
    ReportTolerance();
  }

  // Agrees event controls before making any private reference changes.
  void TryRemesh() {
    CNativeRemesher3D::CheckSupport(config, geometry);
    {
      SU2NativeTiming3D::Scope communication(SU2NativeTiming3D::Operation::Communication);
      const auto word = MarkerTolerance3D::Identity(config.GetAdap_MarkerHausd());
      const std::array<uint64_t, 2> local{word, ~word};
      std::array<uint64_t, 2> agreed{};
      CPassiveComm::Allreduce(local.data(), agreed.data(), local.size(), CPassiveComm::Op::MIN, parent.comm);
      if (agreed[0] != ~agreed[1]) SU2_MPI::Error("ADAP_HAUSD differs between ranks.", caller);
    }
    Phase(0);
    // The agreement reductions are named communication time (design FP4, timer attribution).
    std::optional<SU2NativeTiming3D::Scope> agreement;
    agreement.emplace(SU2NativeTiming3D::Operation::Communication);
    stats.job_peak_rss_bytes = JobPeakRSS3D(parent.comm);
    if (!CheckJobMemory(stats.job_peak_rss_bytes, "Native3D whole-job peak RSS exceeds ADAP_NATIVE_JOB_MEMORY_LIMIT."))
      return;
    const int worker_low = CPassiveComm::Allreduce(stats.workers, CPassiveComm::Op::MIN, parent.comm),
              worker_high = CPassiveComm::Allreduce(stats.workers, CPassiveComm::Op::MAX, parent.comm);
    const int low = CPassiveComm::Allreduce(int(control.timings), CPassiveComm::Op::MIN, parent.comm),
              high = CPassiveComm::Allreduce(int(control.timings), CPassiveComm::Op::MAX, parent.comm);
    CLocalFailure failure;
    if (low != high || worker_low != worker_high || stats.workers < 1 || stats.workers > parent.size)
      failure.Set(1, 0, "Native3D profile/worker configuration differs or is invalid.");
    const auto work_lo = CPassiveComm::Allreduce(control.maximum_work, CPassiveComm::Op::MIN, parent.comm);
    const auto work_hi = CPassiveComm::Allreduce(control.maximum_work, CPassiveComm::Op::MAX, parent.comm);
    const auto time_lo = CPassiveComm::Allreduce(control.maximum_seconds, CPassiveComm::Op::MIN, parent.comm);
    const auto time_hi = CPassiveComm::Allreduce(control.maximum_seconds, CPassiveComm::Op::MAX, parent.comm);
    const auto memory_lo =
        CPassiveComm::Allreduce(uint64_t(control.job_memory_limit), CPassiveComm::Op::MIN, parent.comm);
    const auto memory_hi =
        CPassiveComm::Allreduce(uint64_t(control.job_memory_limit), CPassiveComm::Op::MAX, parent.comm);
    agreement.reset();
    if (work_lo != work_hi || time_lo != time_hi || memory_lo != memory_hi || !std::isfinite(time_lo) ||
        !std::isfinite(time_hi) || time_lo < 0)
      failure.Set(1, 0, "Native3D work/time controls differ or are invalid.");
    const int normalizer_low =
                  CPassiveComm::Allreduce(int(bool(normalizationFactory)), CPassiveComm::Op::MIN, parent.comm),
              normalizer_high =
                  CPassiveComm::Allreduce(int(bool(normalizationFactory)), CPassiveComm::Op::MAX, parent.comm);
    if (normalizer_low != normalizer_high) failure.Set(1, 0, "Native3D normalization factory differs across ranks.");
    CollectiveFailure(failure, caller);
    if (surface_mode) {
      const int probe_lo = CPassiveComm::Allreduce(probe, CPassiveComm::Op::MIN, parent.comm),
                probe_hi = CPassiveComm::Allreduce(probe, CPassiveComm::Op::MAX, parent.comm);
      if (!Vote(probe_lo == probe_hi, "Native3D surface probes differ across ranks.")) return;
    }
    const int bl_low = CPassiveComm::Allreduce(int(config.GetnAdap_BL()), CPassiveComm::Op::MIN, parent.comm),
              bl_high = CPassiveComm::Allreduce(int(config.GetnAdap_BL()), CPassiveComm::Op::MAX, parent.comm);
    if (!Vote(bl_low == bl_high, "Native3D geometric policy differs across CFD ranks.")) return;
    PrepareReference(failure);
  }

  // Loads and validates the pending reference before geometry import.
  void PrepareReference(CLocalFailure& failure) {
    // Admit retained/publication state first; sidecar loading admits its actual byte and construction demand.
    const size_t reference_setup = transfer_memory::Add(options.caller_bytes, ReferenceStorageBytes(*reference),
                                                        ReferenceStorageBytes(*reference, false), CertificateBytes());
    if (!Admit(reference_setup)) {
      Phase(1);
      return;
    }
    auto pending = std::make_shared<Publication>();
    pending->state = *reference;
    if (!pending->state.original) {
      bool loaded = false;
      // Design PC1 item 6 (T1): in default mode S the first-event decode of the sidecar is named import time.
      std::optional<SU2NativeTiming3D::Scope> decode;
      if (control.timings && surface_mode && probe == int(SU2NativeLocal3D::CollapseProbe::None))
        decode.emplace(SU2NativeTiming3D::Operation::Import);
      const bool read = LoadReference(config.GetMesh_FileName() + ".native_ref", pending->state, loaded, reason,
                                      control.memory_ceiling, reference_setup, stats.maximum_native_bytes, CADRequested());
      decode.reset();
      if (!read) {
        Phase(1);
        return;
      }
      if (config.GetRestart() && !loaded)
        failure.Set(1, 0, "Native3D restart requires its original .native_ref sidecar; geometry cannot be rebased.");
      if (pending->state.original && pending->state.original->Mapped() &&
          pending->state.original->Parameters() && !pending->state.original->Parameters()->CADAttachment() &&
          CADRequested()) {
        try {
          std::set<int> planar, excluded;
          for (size_t m = 0; m < pending->state.marker_names.size(); ++m) {
            const auto kind = config.GetMarker_CfgFile_KindBC(pending->state.marker_names[m]);
            if (kind == SYMMETRY_PLANE) planar.insert(int(m));
            else if (kind == FAR_FIELD || kind == INLET_FLOW || kind == OUTLET_FLOW ||
                     kind == SUPERSONIC_INLET || kind == SUPERSONIC_OUTLET || kind == RIEMANN_BOUNDARY)
              excluded.insert(int(m));
          }
          pending->state.original = SU2NativeCAD::AttachCADToExistingReference(
              pending->state.original, pending->state.facets, planar, config.GetAdap_CAD_File(),
              config.GetAdap_CAD_Unit(), excluded);
          if (parent.rank == 0) {
            const auto cad_att = pending->state.original->Parameters()->CADAttachment();
            std::cout << "CAD3E_RESTART_ATTACHED file=" << config.GetAdap_CAD_File()
                      << " cad_faces=" << (cad_att && cad_att->model ? cad_att->model->NumFaces() : 0)
                      << " facets_mapped=" << (cad_att ? cad_att->facet_to_cad_face.size() : 0)
                      << " vertices_mapped=" << (cad_att ? cad_att->vertex_associations.size() : 0) << std::endl;
          }
        } catch (const std::exception& e) {
          failure.Set(2, 0, e.what());
        }
      }
    }
    try {
      pending->state.first_height_tol = SU2NativeFirstHeight::AdoptRecorded(
          pending->state.first_height_tol, SU2_TYPE::GetValue(config.GetAdap_BL_FirstHeightTol()));
    } catch (const std::exception& e) {
      failure.Set(1, 0, e.what());
    }
    CollectiveFailure(failure, caller);
    Phase(1);
    Import(failure, pending);
  }

  // Retains the pending mobility and normalization state through the private mesh stages.
  void Import(CLocalFailure& failure, std::shared_ptr<Publication>& pending) {
    // Retained and pending state share the immutable authority: count its allocation once.
    size_t retained = transfer_memory::Add(options.caller_bytes, ReferenceStorageBytes(*reference, false));
    ReferencePreparation preparation{failure, pending, retained};
    if (pending->state.original)
      PrepareTolerances(pending->state, transfer_memory::Add(retained, CertificateBytes()));
    try {
      PrepareMobility(config, pending->state, control.memory_ceiling,
                      transfer_memory::Add(retained, CertificateBytes(), ToleranceBytes()), active_marker_tolerance,
                      PreparationRanks{parent.comm, parent.rank, parent.size});
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    {
      const auto setup_failure = parent.elect(failure);
      if (setup_failure.any) {
        reason = setup_failure.message;
        return;
      }
    }
    NormalizationStage3D normalizer;
    try {
      if (normalizationFactory) normalizer = normalizationFactory(config, geometry, sensor);
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    {
      const auto setup_failure = parent.elect(failure);
      if (setup_failure.any) {
        reason = setup_failure.message;
        return;
      }
    }
    const int job_low = CPassiveComm::Allreduce(int(bool(normalizer.propose)), CPassiveComm::Op::MIN, parent.comm),
              job_high = CPassiveComm::Allreduce(int(bool(normalizer.propose)), CPassiveComm::Op::MAX, parent.comm);
    if (!Vote(job_low == job_high, "Native3D normalization job differs across ranks.")) return;
    retained = transfer_memory::Add(retained, normalizer.retained_bytes);
    control.caller_bytes = transfer_memory::Add(control.caller_bytes, normalizer.retained_bytes);
    const auto base_caller = control.caller_bytes;
    ImportedGeometry imported;
    bool ready = ImportGeometry(config, geometry, &sensor, pending->state, imported, reason, stats.imported,
                                control.memory_ceiling, transfer_memory::Add(retained, CertificateBytes(), ToleranceBytes()));
    if (!reset_need_at_start && pending->state.original && pending->state.original->Parameters())
      pending->state.original->Parameters()->Geometry().ResetGeometryNeedStats();
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, stats.imported.maximum_native_bytes);
    Phase(2);
    if (!ready) return;
    if (CADRequested() && !pending->state.original->Mapped()) {
      if (!PromoteReference(pending)) return;
    }
    const auto imported_bytes = transfer_memory::Add(retained, OwnedStorageBytes(imported.cells),
        transfer_memory::Bytes(imported.original), CertificateBytes());
    PrepareTolerances(pending->state, imported_bytes);
    try {
      PrepareMobility(config, pending->state, control.memory_ceiling,
                      transfer_memory::Add(imported_bytes, ToleranceBytes()), active_marker_tolerance,
                      PreparationRanks{parent.comm, parent.rank, parent.size});
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    {
      const auto setup_failure = parent.elect(failure);
      if (setup_failure.any) {
        reason = setup_failure.message;
        return;
      }
    }
    if (tolerance_table && control.timings && parent.rank == 0)
      seam_counts = pending->state.original->Parameters()->FrozenSeamCounts();
    if (!PromoteReference(pending)) return;
    CreateTarget(preparation, normalizer, base_caller, imported, ready);
  }

  // Uses one authority kind on all parent ranks before staging first-row work.
  bool PromoteReference(const std::shared_ptr<Publication>& pending) {
    // A configured CAD file needs the same authority on every rank, with or without a layer request.
    if ((CADRequested() || (construction && pending->state.original->Affine().empty())) &&
        !pending->state.original->Mapped() && pending->state.original->Analytic().empty()) {
      CLocalFailure promotion;
      try {
        double declared = 0;
        // DC-17: symmetry-plane markers (configuration kinds) get fitted affine plane authorities first, so their
        // interior original vertices can slide on the promoted reference (any plane orientation); the fit contract is
        // the promotion's own declared mapping error (code review 1: a looser fit would fail the promotion)
        std::set<int> planar, excluded;
        for (size_t m = 0; m < pending->state.marker_names.size(); ++m) {
          const auto kind = config.GetMarker_CfgFile_KindBC(pending->state.marker_names[m]);
          if (kind == SYMMETRY_PLANE) planar.insert(int(m));
          else if (kind == FAR_FIELD || kind == INLET_FLOW || kind == OUTLET_FLOW ||
                   kind == SUPERSONIC_INLET || kind == SUPERSONIC_OUTLET || kind == RIEMANN_BOUNDARY)
            excluded.insert(int(m));
        }
        const std::string& cad_file = config.GetAdap_CAD_File();
        if (CADRequested()) {
          SU2NativeCAD::CADPromotionStats cad_stats;
          pending->state.original = SU2NativeCAD::PromoteCADReference(
              pending->state.original, pending->state.facets, planar, cad_file, config.GetAdap_CAD_Unit(),
              1e-13, declared, cad_stats, SIZE_MAX, excluded);
          if (parent.rank == 0) {
            std::cout << "CAD reference promoted: file=" << cad_file
                      << " unit=" << cad_stats.resolved_unit
                      << " cad_faces=" << cad_stats.cad_faces
                      << " cad_edges=" << cad_stats.cad_edges
                      << " facets_matched=" << cad_stats.facets_matched << "/" << pending->state.facets.size()
                      << " curved=" << cad_stats.facets_curved
                      << " flat=" << cad_stats.facets_flat_fallback
                      << " cad_curve_edges=" << cad_stats.edges_on_cad_curve
                      << " max_dist=" << cad_stats.max_vertex_dist << std::endl;
          }
        } else {
          size_t fitted = 0;
          const auto fittedReference =
              SU2Native3D::FitPlanarMarkers(pending->state.original, pending->state.facets, planar, 1e-13, fitted);
          pending->state.original =
              SU2Native3D::PromoteFacetedReference(fittedReference, pending->state.facets, 1e-13, declared);
          if (parent.rank == 0)
            std::cout << "DC17 symmetry planes fitted: " << fitted << " of the components of " << planar.size()
                      << " symmetry marker(s)" << std::endl;
        }
        control.surface_tolerance = std::max(control.surface_tolerance, declared);
      } catch (const std::exception& e) {
        promotion.Set(2, 0, e.what());
      }
      if (!Vote(!promotion.Failed(), promotion.message)) return false;
    }
    return true;
  }

  // Composes the initial target from the imported frozen sensor and wall policy.
  void CreateTarget(ReferencePreparation& preparation, NormalizationStage3D& normalizer, size_t base_caller,
                    ImportedGeometry& imported, bool& ready) {
    auto& failure = preparation.failure;
    auto& pending = preparation.pending;
    auto& retained = preparation.retained;
    MetricComposition composition;
    double frozen_core = 0;
    if (config.GetnAdap_BL() && !UseModeSBL()) {
      if (!Vote(bool(compositionFactory), "Native3D configured BL requires an actual-query geometric policy.")) return;
      // shortcut: conservative wall-policy construction scratch; replace with measured peak admission for large
      // surfaces.
      if (!Admit(transfer_memory::Add(Held(preparation), OwnedStorageBytes(imported.cells),
                                      transfer_memory::Bytes(imported.original),
                                      transfer_memory::Mul(pending->state.facets.size(), 8192))))
        return;
      double localCore = std::numeric_limits<double>::max();
      try {
        for (unsigned long p = 0; p < geometry.GetnPointDomain(); ++p) {
          su2double m[3][3] = {{sensor(p, 0), sensor(p, 1), sensor(p, 2)},
                               {sensor(p, 1), sensor(p, 3), sensor(p, 4)},
                               {sensor(p, 2), sensor(p, 4), sensor(p, 5)}},
                    vec[3][3], val[3], work[3];
          CBlasStructure::EigenDecomposition(m, vec, val, 3, work);
          const double smallest = SU2_TYPE::GetValue(*std::min_element(val, val + 3));
          if (!(std::isfinite(smallest) && smallest > 0))
            throw std::runtime_error("Invalid Native3D frozen sensor core.");
          localCore = std::min(localCore, smallest);
        }
      } catch (const std::exception& e) {
        failure.Set(2, 0, e.what());
      }
      CollectiveFailure(failure, caller);
      const double core = CPassiveComm::Allreduce(localCore, CPassiveComm::Op::MIN, parent.comm);
      frozen_core = core;
      try {
        SU2NativeTiming3D::Scope target_timer(SU2NativeTiming3D::Operation::TargetComposition);
        composition = compositionFactory(config, pending->state, core, control);
      } catch (const std::exception& e) {
        failure.Set(2, 0, e.what());
      }
      CollectiveFailure(failure, caller);
      if (!Vote(bool(composition) && bool(control.edge_breakpoints),
                "Native3D BL policy omitted composition or geometric edge bands."))
        return;
      if (!Vote(control.caller_bytes >= options.caller_bytes, "Native3D geometric policy decreased retained storage."))
        return;
      retained = transfer_memory::Add(retained, control.caller_bytes - base_caller);
      if (!Admit(transfer_memory::Add(Held(preparation), OwnedStorageBytes(imported.cells),
                                      transfer_memory::Bytes(imported.original))))
        return;
    }
    RemeshInput input{normalizer, imported, composition, frozen_core, base_caller};
    LeaseTarget(preparation, input, ready);
  }

  // Keeps the geometry workspace reserved through packing and private teardown.
  void LeaseTarget(ReferencePreparation& preparation, RemeshInput& input, bool& ready) {
    auto& failure = preparation.failure;
    auto& imported = input.imported;
    Phase(12);
    stats.initial_cells = CPassiveComm::Allreduce(uint64_t(imported.cells.size()), CPassiveComm::Op::SUM, parent.comm);
    if (control.maximum_work == SIZE_MAX)
      control.maximum_work = std::max<size_t>(4096, transfer_memory::Mul(stats.initial_cells, 64));
    if (!Vote(control.maximum_work != SIZE_MAX, "Native3D automatic global work ceiling overflows.")) return;
    std::shared_ptr<void> target_event_lease;
    if (control.geometry_workspace_bytes) {
      try {
        if (control.geometry_workspace_bytes >= control.memory_ceiling)
          throw std::length_error("Native event geometry scratch exceeds shared memory ceiling.");
        target_event_budget.maximum_bytes = control.memory_ceiling;
        control.memory_ceiling -= control.geometry_workspace_bytes;
        target_event_budget.caller_bytes = control.memory_ceiling;
        target_event_budget.maximum_work =
            transfer_memory::Mul(transfer_memory::Add(stats.initial_cells, control.maximum_work),
                                 SU2NativeGeometry::MappedFacetReference::ClearanceWork);
        if (target_event_budget.maximum_work == SIZE_MAX)
          throw std::length_error("Native event geometry work overflows.");
        target_event_budget.within_time = [this] { return WithinTime(); };
        if (!control.geometry_reservation)
          throw std::invalid_argument("Native event omitted its retained geometry reservation binding.");
        target_event_lease = control.geometry_reservation(target_event_budget);
      } catch (const std::exception& e) {
        failure.Set(2, 0, e.what());
      }
      if (!Vote(!failure.Failed(), failure.message)) return;
      if (!Admit(transfer_memory::Add(Held(preparation), OwnedStorageBytes(imported.cells),
                                      transfer_memory::Bytes(imported.original))))
        return;
    }
    AdaptImported(preparation, input, ready);
  }

  // Owns the working mesh and donors until the remesh result is packed.
  void AdaptImported(ReferencePreparation& preparation, RemeshInput& input, bool& ready) {
    auto& imported = input.imported;
    Owned working = std::move(imported.cells);  // Private import already owns this map; no duplicate is needed.
    std::vector<DonorCell> migrated;
    const std::vector<DonorCell>* worker_source = &imported.original;
    // Event 2+ Mode S BL Strip & Re-extrude: when a BL-free base is already available (in-memory or `.native_bl_base`
    // sidecar) and all ranks are workers, skip ParMETIS repartitioning & donor migration of the multi-million-tet
    // incoming BL mesh that RunLocalBL will immediately sample and discard (saves ~6.5 GiB peak RSS on M6!).
    bool bl_strip_ready = false;
    if (UseModeSBL() && stats.workers == parent.size && preparation.pending && preparation.pending->state.original) {
      int has_mem = SU2NativeLocal3D::HasBLFreeBase(*preparation.pending->state.original, parent.size, parent.rank) ? 1 : 0;
      if (parent.size > 1) has_mem = CPassiveComm::Allreduce(has_mem, CPassiveComm::Op::MIN, parent.comm);
      int has_disk = 0;
      if (!has_mem && parent.rank == 0) {
        std::ifstream test_sidecar(config.GetMesh_FileName() + ".native_bl_base", std::ios::binary);
        has_disk = test_sidecar.good() ? 1 : 0;
      }
      if (!has_mem && parent.size > 1) has_disk = CPassiveComm::Allreduce(has_disk, CPassiveComm::Op::MAX, parent.comm);
      bl_strip_ready = (has_mem != 0) || (has_disk != 0);
    }
    const bool repartition = (config.GetAdap_Native_Repartition() || stats.workers < parent.size) && !bl_strip_ready;
    WorkerMesh mesh{working, migrated, worker_source, repartition, ready};
    Partition(preparation, input, mesh);
    // Index and weight teardown is part of source preparation.
    Phase(3);
    std::unique_ptr<DonorImport> return_source;
    RunStages(preparation, input, mesh, return_source);
    FinalizeMesh(preparation, input, mesh, return_source);
  }

  // Moves immutable donors under the existing migration storage vote.
  void MigrateSource(RemeshInput& input, WorkerMesh& mesh, size_t baseline) {
    auto& imported = input.imported;
    auto& migrated = mesh.migrated;
    auto& worker_source = mesh.worker_source;
    auto& ready = mesh.ready;
    SU2NativeTiming3D::Scope migration_timer(SU2NativeTiming3D::Operation::Communication);
    if (Admit(transfer_memory::Add(baseline, transfer_memory::GrowthBound(imported.original.size(), sizeof(DonorCell)),
                                   transfer_memory::Mul(stats.partition.destinations.size(),
                                                        sizeof(std::pair<const Id, int>) + 4 * sizeof(void*)),
                                   transfer_memory::Mul(parent.size, sizeof(std::vector<DonorCell>))))) {
      std::vector<std::vector<DonorCell>> send(parent.size);
      try {
        const bool coverage = std::any_of(imported.original.begin(), imported.original.end(),
                                          [](const DonorCell& d) { return d.extension_component != UINT64_MAX; });
        if (!coverage) {
          for (size_t j = 0; j < imported.original.size(); ++j)
            send.at(stats.partition.destinations.at(j)).push_back(imported.original[j]);
        } else {
          std::map<Id, int> destinations;
          size_t j = 0;
          for (const auto& d : imported.original)
            if (d.extension_component == UINT64_MAX)
              destinations.emplace(d.cell.id, stats.partition.destinations.at(j++));
          for (const auto& d : imported.original)
            send.at(destinations.at(d.extension_component == UINT64_MAX ? d.cell.id : d.parent_cell)).push_back(d);
        }
      } catch (const std::exception& e) {
        ready = false;
        reason = e.what();
      }
      ready = Vote(ready, reason);
      // Empty original owners still enter this same migration collective after common preparation approval.
      if (ready) {
        bool admitted = false;
        migrated = parent.exchange(send, &admitted, control.memory_ceiling, baseline);
        ready = admitted;
        if (!ready) reason = "Native3D original donor migration exceeds budget.";
        worker_source = &migrated;
      }
    } else
      ready = false;
  }

  // Keeps the donor index and weights alive through partition and migration.
  void Partition(const ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh) {
    auto& imported = input.imported;
    auto& working = mesh.working;
    auto& repartition = mesh.repartition;
    auto& ready = mesh.ready;
    DonorImport source(parent, control.timings);

    const int partition_low = CPassiveComm::Allreduce(int(repartition), CPassiveComm::Op::MIN, parent.comm),
              partition_high = CPassiveComm::Allreduce(int(repartition), CPassiveComm::Op::MAX, parent.comm);
    if (partition_low != partition_high) ready = Vote(false, "Inconsistent native3D repartition controls.");
    if (ready && repartition)
      ready = source.Build(imported.original, reason, control.memory_ceiling,
                           transfer_memory::Add(Held(preparation), OwnedStorageBytes(working)));
    Phase(3);
    std::vector<uint32_t> weights, geometry_weights;
    {
      SU2NativeTiming3D::Scope partition_timer(SU2NativeTiming3D::Operation::Communication);
      PrepareWeights(preparation, input, mesh, source, weights, geometry_weights);
      Phase(4);
      RepartitionMesh(preparation, input, mesh, source, weights, geometry_weights);
    }
    Phase(5);
    if (ready && repartition) {
      const size_t baseline = transfer_memory::Add(
          Held(preparation), transfer_memory::Bytes(imported.original), OwnedStorageBytes(working),
          source.ResidentBytes(), transfer_memory::Bytes(weights), transfer_memory::Bytes(geometry_weights));
      MigrateSource(input, mesh, baseline);
    }
    Phase(6);
    stats.maximum_native_bytes = std::max({stats.maximum_native_bytes, source.Statistics().maximum_work_bytes,
                                           stats.weights.maximum_native_bytes, stats.partition.maximum_native_bytes,
                                           parent.max_exchange_work_bytes});
    stats.source = source.Statistics();
  }

  // Mode S runs coarsening and splitting in the local core on the initial partition without a mid-core
  // repartition, so it weights predicted mixed work and relaxes the input-cell balance constraint (WW1).
  bool ModeSInitialPartition(const RemeshInput& input) const {
    return config.GetAdap_Native_Local_Core() && config.GetAdap_Native_Local_Surface() && !input.composition;
  }

  // Measures routing work only when more than one destination can use it.
  void PrepareWeights(const ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                      DonorImport& source, std::vector<uint32_t>& weights, std::vector<uint32_t>& geometry_weights) {
    auto& pending = preparation.pending;
    auto& imported = input.imported;
    auto& composition = input.composition;
    auto& working = mesh.working;
    auto& repartition = mesh.repartition;
    auto& ready = mesh.ready;
    if (ready && repartition && stats.workers == 1) {
      // A sole destination cannot use work estimates; keep graph validation and complete migration.
      ready = Admit(transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original),
                                         OwnedStorageBytes(working), source.ResidentBytes(),
                                         transfer_memory::Mul(working.size(), sizeof(uint32_t))));
      if (ready) {
        try {
          weights.assign(working.size(), 1);
        } catch (const std::exception& e) {
          ready = false;
          reason = e.what();
        }
        ready = Vote(ready, reason);
      }
    } else if (ready && repartition) {
      const auto work_phase =
          ModeSInitialPartition(input) ? PartitionWorkPhase::Mixed : PartitionWorkPhase::Coarsening;
      ready = WorkingWeights(
          parent, working, source, weights, reason, stats.weights, composition, control.memory_ceiling,
          transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original)), control.timings,
          pending->state.original.get(), control.surface_tolerance, &geometry_weights, work_phase);
    }
  }

  // Changes working-cell owners and emits the corresponding partition row.
  void RepartitionMesh(const ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                       DonorImport& source, const std::vector<uint32_t>& weights,
                       const std::vector<uint32_t>& geometry_weights) {
    auto& imported = input.imported;
    auto& working = mesh.working;
    auto& repartition = mesh.repartition;
    auto& ready = mesh.ready;
    if (ready && repartition) {
      const double cell_tolerance = ModeSInitialPartition(input) ? 1.60 : 1.15;
      ready = Repartition(
          parent, working, weights, stats.workers, stats.partition, reason, control.memory_ceiling,
          transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original), source.ResidentBytes()),
          geometry_weights, {}, cell_tolerance);
    }
    if (ready && repartition) {
      const auto& p = stats.partition;
      const auto r = parent.rank;
      const auto& w = stats.weights;
      std::cout << std::setprecision(17) << "NATIVE3D_PARTITION rank=" << r << " parts=" << stats.workers
                << " uniform_routing_weights=" << (stats.workers == 1) << " cells_before=" << p.cells_before.at(r)
                << " cells_after=" << p.cells_after.at(r) << " metric_before=" << p.work_before.at(r)
                << " metric_after=" << p.work_after.at(r) << " geometry_before=" << p.geometry_before.at(r)
                << " geometry_after=" << p.geometry_after.at(r) << " geometry_positive_cells="
                << std::count_if(geometry_weights.begin(), geometry_weights.end(), [](uint32_t x) { return x != 0; })
                << " geometry_unit_cells=" << std::count(geometry_weights.begin(), geometry_weights.end(), uint32_t(1))
                << " geometry_maximum_cells="
                << std::count(geometry_weights.begin(), geometry_weights.end(), MaximumPartitionWeight)
                << " geometry_weight_scale=" << w.geometry_weight_scale
                << " estimate_seconds=" << w.geometry_estimate_seconds
                << " original_operations=" << w.geometry_operations << " original_geometry_work=" << w.geometry_work
                << " original_boundary_faces=" << w.geometry_faces
                << " original_cross_chart_faces=" << w.geometry_cross_chart_faces
                << " migration_seconds=" << p.migration_seconds << " partition_seconds=" << p.partition_seconds
                << " moved_cells=" << p.moved_cells << " edgecut=" << p.edgecut << " arcs=" << p.graph_arcs
                << " native_bytes=" << p.maximum_native_bytes << std::endl;
      if (certificates && control.timings) {
        SU2NativeTiming3D::Scope output(SU2NativeTiming3D::Operation::Output);
        uint64_t digest = 14695981039346656037ULL;
        for (const auto destination : p.destinations) cert::AddDigestWord(digest, destination);
        std::cout << "NATIVE3D_CERTIFICATE_PARTITION rank=" << r << " site=initial cells="
                  << p.destinations.size() << " assignments_digest=" << digest << '\n';
      }
    }
  }

  // Runs worker adaptation, then at most one agreed normalization correction.
  void RunStages(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                 std::unique_ptr<DonorImport>& return_source) {
    auto& normalizer = input.normalizer;
    auto& ready = mesh.ready;
    for (unsigned stage = 0; ready && stage < 2; ++stage) {
      if (certificates && stage) {
        SU2NativeTiming3D::PhaseScope phase(SU2NativeTiming3D::Phase::Transfer);
        SU2NativeTiming3D::Scope transfer(SU2NativeTiming3D::Operation::Import);
        ReleaseCertificateComm();
        certificates->DiscardStage();
      }
      ++stats.normalization_stages;
      stats.construction_stats = {};
      stats.refine = {};
      stats.coarsen = {};
      if (ready) RunWorkers(preparation, input, mesh);
      const auto used = CPassiveComm::Allreduce(
          stats.construction_stats.global_work + stats.refine.global_work + stats.coarsen.global_work,
          CPassiveComm::Op::MAX, parent.comm);
      stats.normalization_stage_work[stage] = used;
      stats.cumulative_work += used;
      stats.maximum_native_bytes = std::max({stats.maximum_native_bytes, stats.construction_stats.maximum_work_bytes,
                                             stats.refine.maximum_work_bytes, stats.coarsen.maximum_work_bytes});
      now = parent.seconds();
      // The worker trial and the engine have ended; the return-to-CFD donor build must not sit on their freed heap.
      ReleaseFreedHeap();
      std::shared_ptr<const PreparedComplexity3D> prepared;
      if (!UseModeSBL()) Reassess(preparation, input, mesh, return_source, prepared);
      Phase(13);
      if (ready && stage == 1 && stats.complexity.estimated) {
        const double target = SU2_TYPE::GetValue(config.GetAdap_Complexity());
        if (std::abs(stats.complexity.value - target) >
            std::max(target * 1e-6, stats.complexity.uncertainty + stats.normalization.estimate.uncertainty))
          stats.normalization.reason = "correction_stage_limit_budget_residual";
      }
      if (!ready || stage == 1 || UseModeSBL() || !normalizer.propose || !prepared) break;
      if (!Normalize(preparation, input, mesh, return_source, prepared)) break;
    }
  }

  // Keeps the communicator alive through worker activity and the parent join.
  void RunWorkers(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh) {
    auto& pending = preparation.pending;
    auto& imported = input.imported;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    auto& ready = mesh.ready;
    // Wall samples belong to the CFD owners, some of whom can be idle during remeshing.
    if (UseModeSBL() && config.GetAdap_BL_AdaptFirstHeight()) {
      std::vector<SU2NativeLocal3D::WallH0Sample> local;
      if (bl_wall_h0_samples) {
        local.reserve(bl_wall_h0_samples->size());
        for (const auto& s : *bl_wall_h0_samples) local.push_back({{s[0], s[1], s[2]}, s[3]});
      }
      mesh.wall_samples = CPassiveComm::Allgatherv(local, nullptr, parent.comm);
    }
    const auto idle_peak = CPassiveComm::Allreduce(uint64_t(parent.rank >= stats.workers ? ProcessPeakRSS3D() : 0),
                                                   CPassiveComm::Op::SUM, parent.comm);
    auto comm = parent.comm;
#ifdef HAVE_MPI
    MPI_Comm_split(parent.comm, parent.rank < stats.workers ? 0 : MPI_UNDEFINED, parent.rank, &comm);
#endif
    Phase(7);
    double worker_seconds = 0;
    if (control.maximum_seconds) {
      worker_seconds = RemainingTime();
      ready = Vote(worker_seconds > 0, "Native3D elapsed deadline exhausted before worker adaptation.");
    }
    bool valid = ready;
    std::string detail = ready ? std::string{} : reason;
    if (parent.rank < stats.workers && ready)
      AdaptWorker(preparation, input, mesh, comm, idle_peak, worker_seconds, valid, detail);
    JoinWorkers(comm, valid, detail);
    Phase(7);
    ready = Vote(valid, detail);
    // review 3: the construction worker may have raised the publication ceiling; every parent rank uses that value
    control.memory_ceiling =
        size_t(CPassiveComm::Allreduce(uint64_t(control.memory_ceiling), CPassiveComm::Op::MAX, parent.comm));
    if (control.geometry_workspace_bytes) {
      target_event_budget.maximum_bytes =
          transfer_memory::Add(control.memory_ceiling, control.geometry_workspace_bytes);
      target_event_budget.caller_bytes = control.memory_ceiling;
    }
    if (ready && stats.workers < parent.size && pending->state.original->Mapped()) {
      ready = SynchronizeBoundaryParameters(
          parent, stats.workers, pending->state, reason, stats.parameter_return, control.memory_ceiling,
          transfer_memory::Add(Held(preparation), OwnedStorageBytes(working), transfer_memory::Bytes(imported.original),
                               transfer_memory::Bytes(migrated)));
      Phase(11);
    }
  }

  // Waits for all ranks before measuring the peak and freeing the worker communicator.
  void JoinWorkers([[maybe_unused]] SU2_Comm& comm, bool& valid, std::string& detail) {
    now = parent.seconds();
    const auto idle_cpu = std::clock();
#ifdef HAVE_MPI
#if MPI_VERSION >= 3
    MPI_Request request;
    MPI_Ibarrier(parent.comm, &request);
    int complete = 0;
    while (!complete) {
      MPI_Test(&request, &complete, MPI_STATUS_IGNORE);
      if (!complete) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
#else
    MPI_Barrier(parent.comm);
#endif
#endif
    Phase(10);
    if (parent.rank >= stats.workers) stats.idle_cpu_seconds += double(std::clock() - idle_cpu) / CLOCKS_PER_SEC;
    stats.job_peak_rss_bytes = JobPeakRSS3D(parent.comm);
    if (!CheckJobMemory(stats.job_peak_rss_bytes,
                        "Native3D whole-job peak RSS exceeds ADAP_NATIVE_JOB_MEMORY_LIMIT.")) {
      valid = false;
      detail = reason;
    }
    now = parent.seconds();
#ifdef HAVE_MPI
    if (comm != MPI_COMM_NULL) {
      if (certificates && certificates->eligible) certificate_comm = comm;
      else MPI_Comm_free(&comm);
    }
#else
    if (certificates && certificates->eligible) certificate_comm = comm;
#endif
  }

  // Keeps private shape admission and donor state through both worker stages.
  void AdaptWorker(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh, SU2_Comm comm,
                   uint64_t idle_peak, double worker_seconds, bool& valid, std::string& detail) {
    auto& imported = input.imported;
    auto& worker_source = mesh.worker_source;
    World workers(comm);
    auto kernel = control;
    kernel.close_construction_collapse = false;
    kernel.idle_peak_rss_bytes = stats.workers < parent.size ? idle_peak : 0;
    if (control.geometry_workspace_bytes) kernel.shared_geometry_budget = &target_event_budget;
    kernel.maximum_seconds = worker_seconds;
    kernel.maximum_work = control.maximum_work - stats.cumulative_work;
    const auto worker_start = workers.seconds();
    // The engine charges its input map/source; caller_bytes covers only other live runtime buffers.
    kernel.caller_bytes =
        transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original),
                             transfer_memory::Bytes(mesh.wall_samples),
                             worker_source == &imported.original ? 0 : transfer_memory::Bytes(*worker_source));
    try {
      struct RestoreShape {
        ShapeAdmission previous = GetShapeAdmission();
        ~RestoreShape() { SetShapeAdmission(previous); }
      } restore_shape;
      SetShapeAdmission(ShapeAdmission::ValidityOnly);
      // Design F1: the step-C bounds of this stage, rank-local until the final reverse proof of this stage.
      cert::HeldBounds stage_held_bounds;
      const auto begin = workers.seconds();
      std::vector<DonorCell> stage_source;
      WorkerTrial trial{workers, kernel, worker_seconds, worker_start, valid, detail, stage_source, begin};
      bool bl_local_completed = false;
      if (UseModeSBL()) {
        bl_local_completed = RunLocalBL(mesh, trial, preparation);
        if (!bl_local_completed) valid = false;
      } else if (config.GetAdap_Native_Local_Core()) {
        const bool eligible = !input.composition && !construction && kernel.wall_heights.empty() &&
                              kernel.region_walls.empty();
        const bool surface_requested = config.GetAdap_Native_Local_Surface();
        int eligibility = 2;
        if (eligible) {
          const bool missing_sensor = std::any_of(mesh.working.begin(), mesh.working.end(),
                                                  [](const auto& row) { return !row.second.sensor_present; });
          const int local = missing_sensor ? 2 : (surface_requested && !LocalSurfaceEligible(preparation) ? 1 : 0);
          eligibility = workers.maximum(local);
        }
        if (eligibility < 2) {
          const bool enable_surface = surface_requested && eligibility == 0;
          auto* stage_certificates = enable_surface ? certificates : nullptr;
          if (stage_certificates) {
            CLocalFailure failure;
            try {
              const auto& state = *preparation.pending->state.original->Parameters();
              stage_certificates->StartStage(
                  state, stats.normalization_stages - 1,
                  transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(mesh.working)), kernel.memory_ceiling);
            } catch (const std::exception& error) {
              failure.Set(3, 0, error.what());
            }
            if (const auto elected = workers.elect(failure); elected.any) throw elected;
            kernel.caller_bytes = transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original),
                worker_source == &imported.original ? 0 : transfer_memory::Bytes(*worker_source));
          }
          cert::ScopedValue<cert::Event*> bind_certificates(cert::active, stage_certificates);
          // Design F1 shares held bounds between ranks; a single rank runs the present proof.
          const bool hold_bounds = stage_certificates && workers.size > 1;
          cert::ScopedValue<cert::HeldBounds*> bind_held(cert::held_bounds, hold_bounds ? &stage_held_bounds : nullptr);
          const auto outcome = RunLocalCore(mesh, trial, preparation, enable_surface);
          kernel.close_construction_collapse = outcome.step_c_completed &&
              SU2NativeLocal3D::FP3Probe() != SU2NativeLocal3D::CollapseProbe::Engine;
          if (stage_certificates) {
            SU2NativeTiming3D::Scope topology(SU2NativeTiming3D::Operation::Topology);
            stage_certificates->FinishCore(kernel.close_construction_collapse);
            if (stage_certificates->eligible) {
              CLocalFailure failure;
              try {
                stage_certificates->CheckStage(*preparation.pending->state.original->Parameters(),
                    transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(mesh.working)),
                    kernel.memory_ceiling);
              } catch (const std::exception& error) {
                failure.Set(3, 0, error.what());
              }
              if (const auto elected = workers.elect(failure); elected.any) throw elected;
            }
          }
          if (outcome.installed_surface)
            kernel.caller_bytes = transfer_memory::Add(
                Held(preparation), transfer_memory::Bytes(imported.original),
                worker_source == &imported.original ? 0 : transfer_memory::Bytes(*worker_source));
        } else if (control.timings) {
          std::cout << "NATIVE3D_LOCAL_CORE rank=" << workers.rank << " applicable=0" << std::endl;
        }
      }
      if (valid && !bl_local_completed) valid = SnapshotSource(mesh, trial, *worker_source);
      if (valid && construction) ConstructRows(preparation, input, mesh, trial);
      if (valid && construction) valid = SnapshotSource(mesh, trial, stage_source);
      if (valid && !bl_local_completed && control.maximum_seconds) {
        kernel.maximum_seconds = CPassiveComm::Allreduce(worker_seconds - (workers.seconds() - worker_start),
                                                         CPassiveComm::Op::MIN, workers.comm);
        if (!(kernel.maximum_seconds > 0)) {
          valid = false;
          detail = "Native3D deadline exhausted preparing current stage metrics.";
        }
      }
      cert::ScopedValue<cert::Event*> bind_engine(cert::active,
          certificates && certificates->eligible ? certificates : nullptr);
      cert::ScopedValue<cert::HeldBounds*> bind_engine_held(
          cert::held_bounds, certificates && certificates->eligible && workers.size > 1 ? &stage_held_bounds : nullptr);
      if (valid && !bl_local_completed) ApplyMetric(preparation, input, mesh, trial);
    } catch (const CElectedFailure& e) {
      valid = false;
      detail = e.message;
    } catch (const std::exception& e) {
      SU2_MPI::Error(e.what(), caller);
    }
    stats.worker_transport_bytes += workers.bytes_sent;
    stats.worker_transport_calls += workers.collective_calls;
    stats.worker_transport_seconds += workers.collective_seconds;
  }

  void PrintLocalPass(int rank, unsigned pass, const SU2NativeLocal3D::PassStats& p, double seconds, size_t bytes) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_CORE rank=" << rank << " stage=" << stats.normalization_stages - 1
              << " pass=" << pass << " applicable=1 cells_in=" << p.cells_in << " cells_out=" << p.cells_out
              << " points_in=" << p.points_in << " points_out=" << p.points_out
              << " surface_points=" << p.surface_points << " border_points=" << p.border_points
              << " wall_near_points=" << p.wall_near_points << " collapses=" << p.collapses << " splits=" << p.splits
              << " edge_removals=" << p.edge_removals << " face_swaps=" << p.face_swaps << " moves=" << p.moves
              << " deferred=" << p.deferred << " skipped_memory=" << p.skipped_memory
              << " refused_numeric=" << p.refused_numeric << " seconds_build=" << p.seconds_build
              << " seconds_collapse=" << p.seconds_collapse << " seconds_split=" << p.seconds_split
              << " seconds_quality=" << p.seconds_quality << " seconds_check=" << p.seconds_check
              << " seconds_write=" << p.seconds_write << " evaluated_collapse=" << p.evaluated_collapse
              << " evaluated_split=" << p.evaluated_split << " evaluated_quality=" << p.evaluated_quality
              << " round_changes=" << p.round_changes << " quality_changes=" << p.quality_changes
              << " refused_valid=" << p.refused_valid << " refused_size=" << p.refused_size
              << " refused_topology=" << p.refused_topology << " refused_memory=" << p.refused_memory
              << " refused_shape=" << p.refused_shape << " refused_exact=" << p.refused_exact
              << " blocked=" << p.blocked
              << " long_left_surface=" << p.long_left_surface << " long_left_border=" << p.long_left_border
              << " short_out=" << p.short_out << " edges_out=" << p.edges_out << " bad_in=" << p.bad_in
              << " bad_out=" << p.bad_out << " bad_out_free=" << p.bad_out_free
              << " sweeps_collapse=" << p.sweeps_collapse << " sweeps_split=" << p.sweeps_split
              << " sweeps_quality=" << p.sweeps_quality << " rounds=" << p.rounds << " limit=" << p.limit
              << " seconds=" << seconds << " bytes=" << bytes
              << " collapses_wall_near=" << p.collapses_wall_near
              << " refused_size_wall=" << p.refused_size_wall << " refused_shape_wall=" << p.refused_shape_wall
              << " refused_topology_wall=" << p.refused_topology_wall << " refused_valid_wall=" << p.refused_valid_wall
              << " blocked_wall=" << p.blocked_wall << " four_surface_cells=" << p.four_surface_cells
              << " short_free=" << p.short_free << " short_wall_near=" << p.short_wall_near
              << " short_border=" << p.short_border << " short_surface=" << p.short_surface;
    SU2NativeLocal3D::PrintCapFields(out, p.caps);
    out << '\n';
    std::cout << out.str() << std::flush;
  }

  void PrintLocalPatch(int rank, unsigned pass, const SU2NativeLocal3D::PatchCounters& counts) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_PATCH rank=" << rank << " pass=" << pass;
    SU2NativeLocal3D::PrintPatchFields(out, counts);
    out << '\n';
    std::cout << out.str() << std::flush;
  }

  void PrintLocalCap(int rank, unsigned pass, const SU2NativeLocal3D::CapSplitRow& row) {
    std::ostringstream out;
    out << std::setprecision(17) << "NATIVE3D_LOCAL_CAP rank=" << rank << " stage=" << stats.normalization_stages - 1
        << " pass=" << pass << " chord=" << row.chord[0] << ',' << row.chord[1] << " cap=" << row.cap[0] << ','
        << row.cap[1] << ',' << row.cap[2] << ',' << row.cap[3] << " margin=" << row.margin << " ring=" << row.ring
        << " old_worst=" << row.old_worst << " new_worst=" << row.new_worst << " point=" << row.point
        << " x=" << row.x.x << ',' << row.x.y << ',' << row.x.z << '\n';
    std::cout << out.str() << std::flush;
  }

  void PrintLocalSweep(int rank, unsigned pass, const SU2NativeLocal3D::SweepRow& row) {
    std::cout << "NATIVE3D_LOCAL_SWEEP rank=" << rank << " stage=" << stats.normalization_stages - 1
              << " pass=" << pass;
    SU2NativeLocal3D::PrintSweepFields(std::cout, row);
    if (row.surface) SU2NativeLocal3D::PrintSurfaceSweepFields(std::cout, row);
    std::cout << std::endl;
  }

  void PrintLocalShort(const SU2NativeLocal3D::Mesh& mesh, int rank, size_t stage, unsigned pass,
                       const char* checkpoint, Id input_point_base) noexcept {
    namespace core = SU2NativeLocal3D;
    const auto prefix = [&](std::ostream& out) -> std::ostream& {
      return out << "NATIVE3D_LOCAL_SHORT rank=" << rank << " stage=" << stage << " pass=" << pass
                 << " checkpoint=" << checkpoint << " input_point_base=" << input_point_base;
    };
    const auto error = [&](const char* reason) {
      try {
        std::ostringstream out;
        prefix(out) << " error=" << std::quoted(reason) << '\n';
        std::cout << out.str() << std::flush;
      } catch (...) {}
    };
    try {
      struct ShortEdge {
        double metric;
        std::array<Id, 2> ids;
        core::Edge edge;
        bool physical = false;
        bool operator<(const ShortEdge& other) const {
          return std::tie(metric, ids) < std::tie(other.metric, other.ids);
        }
      };
      constexpr size_t shortest_count = 5;
      std::array<size_t, 4> bins{};
      std::vector<ShortEdge> shortest;
      shortest.reserve(shortest_count + 1);
      const auto& points = mesh.Points();
      for (const auto& use : mesh.Edges()) {
        const auto metric = mesh.Length(use.edge);
        bins[0] += metric < 1e-6;
        bins[1] += metric < 1e-4;
        bins[2] += metric < 1e-2;
        bins[3] += metric < .1;
        auto edge = use.edge;
        if (points[edge[0]].node.id > points[edge[1]].node.id) std::swap(edge[0], edge[1]);
        const ShortEdge candidate{metric, {points[edge[0]].node.id, points[edge[1]].node.id}, edge};
        if (shortest.size() == shortest_count && !(candidate < shortest.back())) continue;
        shortest.insert(std::lower_bound(shortest.begin(), shortest.end(), candidate), candidate);
        if (shortest.size() > shortest_count) shortest.pop_back();
      }

      for (const auto& cell : mesh.Cells()) {
        if (!cell.live) continue;
        for (unsigned k = 0; k < 4; ++k) {
          if (cell.neighbors[k] != core::Physical) continue;
          const auto face = core::OrientedFace(cell.vertices, k);
          for (auto& edge : shortest)
            if (!edge.physical && std::find(face.begin(), face.end(), edge.edge[0]) != face.end() &&
                std::find(face.begin(), face.end(), edge.edge[1]) != face.end())
              edge.physical = true;
        }
      }

      std::ostringstream out;
      const auto counts = [&]() -> std::ostream& {
        return prefix(out) << " lt_1e_6=" << bins[0] << " lt_1e_4=" << bins[1] << " lt_1e_2=" << bins[2]
                           << " lt_01=" << bins[3];
      };
      const auto endpoint = [&](const char* name, const core::PointRow& point) {
        const auto& node = point.node;
        out << ' ' << name << '=' << node.id << ' ' << name << "_xyz=" << node.p.x << ',' << node.p.y << ','
            << node.p.z << ' ' << name << "_surface=" << point.surface << ' ' << name << "_border=" << point.border
            << ' ' << name << "_new=" << (node.id > input_point_base);
      };
      out << std::setprecision(17);
      if (shortest.empty()) counts() << '\n';
      for (size_t i = 0; i < shortest.size(); ++i) {
        const auto& edge = shortest[i];
        const auto& a = points[edge.edge[0]];
        const auto& b = points[edge.edge[1]];
        const auto& p = a.node.p;
        const auto& q = b.node.p;
        counts() << " order=" << i + 1 << " metric=" << edge.metric
                 << " space=" << std::hypot(p.x - q.x, p.y - q.y, p.z - q.z);
        endpoint("a", a);
        endpoint("b", b);
        out << " physical=" << edge.physical << '\n';
      }
      std::cout << out.str() << std::flush;
    } catch (const std::exception& e) {
      error(e.what());
    } catch (...) {
      error("Unknown local edge probe error");
    }
  }

  void PrintLocalShift(int rank, bool lower, const SU2NativeLocal3D::ShiftStats& shift, double seconds) {
    std::cout << "NATIVE3D_LOCAL_SHIFT rank=" << rank << " stage=" << stats.normalization_stages - 1
              << " direction=" << (lower ? "lower" : "higher")
              << " cells_before=" << shift.cells_before << " cells_after=" << shift.cells_after << " sent=" << shift.sent
              << " received=" << shift.received << " border_points=" << shift.border_points;
    if (!lower) std::cout << " frozen_in_both=" << shift.frozen_in_both;
    std::cout << " seconds=" << seconds << std::endl;
  }

  // Print-only row of one QC1 focus shift (R11).
  static void PrintLocalFocus(int rank, size_t stage, unsigned round, const SU2NativeLocal3D::FocusStats& focus,
                              double seconds) {
    std::cout << "NATIVE3D_LOCAL_FOCUS rank=" << rank << " stage=" << stage << " round=" << round
              << " bad=" << focus.bad << " pull=" << focus.pull << " long_marked=" << focus.long_marked
              << " border_points=" << focus.shift.border_points
              << " sent=" << focus.shift.sent << " received=" << focus.shift.received
              << " cells_after=" << focus.shift.cells_after << " seconds=" << seconds << std::endl;
  }

  // Print-only row of the PORT1A closure-pass splits (R11): the split sweeps and the long edges left to the engine.
  static void PrintLocalPort1(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::Port1SplitCounters& row) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_PORT1 rank=" << rank << " stage=" << stage << " pass=" << pass
        << " split_tried=" << row.split_tried << " split_done=" << row.split_done
        << " left_physical=" << row.left_physical << " left_border=" << row.left_border
        << " left_blocked=" << row.left_blocked << " left_refused=" << row.left_refused << " spoke=" << row.spoke
        << " positivity=" << row.positivity << " split_other=" << row.split_other << '\n';
    std::cout << out.str() << std::flush;
  }

  // Print-only row of the SURF1A closure-pass surface flips (R11): the sweep counters and the refusals by first reason.
  static void PrintLocalSurf1(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::SurfaceFlipCounters& row) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_SURF1 rank=" << rank << " stage=" << stage << " pass=" << pass;
    SU2NativeLocal3D::PrintSurfaceFlipFields(out, row);
    out << '\n';
    std::cout << out.str() << std::flush;
  }

  static bool LocalSurfaceEligible(const ReferencePreparation& preparation) {
    const auto& original = preparation.pending->state.original;
    const auto* state = original ? original->Parameters() : nullptr;
    return state && state->EntityGeometry() && state->Mobility().identity;
  }

  std::unique_ptr<SU2NativeLocal3D::StateSurfaceGeometry> BeginLocalSurface(const ReferencePreparation& preparation,
                                                                          const Owned& working, WorkerTrial& trial) {
    auto& workers = trial.workers;
    const auto& original = preparation.pending->state.original;
    const auto& kernel = trial.kernel;
    std::unique_ptr<SU2NativeLocal3D::StateSurfaceGeometry> surface;
    CLocalFailure local;
    try {
      SU2NativeGeometry::AtlasBudget budget;
      budget.maximum_bytes = kernel.memory_ceiling;
      budget.caller_bytes = transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(working));
      budget.maximum_integer_bits = SU2NativeLocal3D::SurfaceAtlasIntegerBits();
      budget.maximum_work = transfer_memory::Mul(transfer_memory::Add(stats.initial_cells, control.maximum_work),
                                                  SU2NativeGeometry::MappedFacetReference::ClearanceWork);
      if (budget.maximum_work == SIZE_MAX) throw std::length_error("Native local surface geometry work overflows.");
      budget.within_time = [this] { return WithinTime(); };
      surface = std::make_unique<SU2NativeLocal3D::StateSurfaceGeometry>(original, std::move(budget));
    } catch (const std::exception& e) {
      local.Set(2, 0, e.what());
    }
    const auto elected = workers.elect(local);
    if (elected.any) throw elected;
    return surface;
  }

  void PrintLocalSurfacePass(int rank, unsigned pass, const SU2NativeLocal3D::SurfaceCounters& counts) {
    std::cout << "NATIVE3D_LOCAL_SURFACE rank=" << rank << " stage=" << stats.normalization_stages - 1
              << " pass=" << pass << " applicable=1";
    SU2NativeLocal3D::PrintSurfaceFields(std::cout, counts);
    std::cout << std::endl;
  }

  bool InstallLocalSurface(ReferencePreparation& preparation, const Owned& working, WorkerTrial& trial,
                           const SU2NativeLocal3D::StateSurfaceGeometry& surface, SU2NativeLocal3D::MemoryBudget& budget,
                           double exchange_seconds, bool patch_enabled) {
    auto& workers = trial.workers;
    const bool report = control.timings;
    const auto rss = report ? CurrentRSS3D() : 0;
    const auto caller_bytes = transfer_memory::Add(trial.kernel.caller_bytes, OwnedStorageBytes(working));
    auto result = SU2NativeLocal3D::BuildSurfaceState(workers, working, surface, budget, caller_bytes, report,
                                                      patch_enabled || surface.HasCAD());
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
    if (result.state) {
      std::shared_ptr<const PlanarReference> next;
      CLocalFailure local;
      try { next = preparation.pending->state.original->WithParameterState(result.state); }
      catch (const std::exception& e) { local.Set(2, 0, e.what()); }
      const auto elected = workers.elect(local);
      if (elected.any) throw elected;
      if (report && workers.rank == 0 && SU2NativeGeometry::MixedRoleClasses(result.state->Mobility()))
        seam_splits += result.state->FrozenSeamCounts().first - surface.State().FrozenSeamCounts().first;
      preparation.pending->state.original = std::move(next);
    }
    if (report) {
      const auto& state = result.state ? *result.state : surface.State();
      std::cout << "NATIVE3D_LOCAL_SURFACE_STATE rank=" << workers.rank << " stage=" << stats.normalization_stages - 1
                << " splits_all=" << result.splits << " removals_all=" << result.removals
                << " faces=" << state.Surface().size()
                << " points=" << state.Records().size() << " traces=" << state.Coverage().traces.size()
                << " revision=" << state.Revision() << " seconds_exchange=" << exchange_seconds
                << " seconds_gather=" << result.seconds_gather << " seconds_build=" << result.seconds_build
                << " seconds_check=" << result.seconds_check << " modeled_peak=" << budget.maximum_bytes
                << " rss_before=" << rss << " rss_after=" << CurrentRSS3D() << std::endl;
    }
    return bool(result.state);
  }

  // Replace the working volume before the existing current-nodal snapshot.
  struct LocalCoreOutcome {
    bool installed_surface, step_c_completed;
  };

  // BL-5: Distributed Mode S boundary-layer pipeline (H0 -> H1b -> ExtrudeAndStitchBLMultiLayer -> H7/H8 -> H9).
  bool RunLocalBL(WorkerMesh& mesh, WorkerTrial& trial, ReferencePreparation& preparation) {
    namespace bl = SU2NativeLocal3D;
    SU2NativeTiming3D::PhaseScope phase(SU2NativeTiming3D::Phase::Construction);
    SU2NativeTiming3D::Scope topology(SU2NativeTiming3D::Operation::Topology);
    auto& workers = trial.workers;
    auto& working = mesh.working;
    const auto& state = preparation.pending->state;
    const double t0 = workers.seconds();

    // 1. H0: Build and validate BLWallSpec list from config.
    std::vector<bl::BLWallSpec> specs;
    std::unordered_map<int, uint32_t> marker_to_spec;
    std::unordered_set<int> sym_markers;
    for (size_t m = 0; m < state.marker_names.size(); ++m) {
      if (config.GetMarker_CfgFile_KindBC(state.marker_names[m]) == SYMMETRY_PLANE) sym_markers.insert(int(m));
    }
    for (unsigned short b = 0; b < config.GetnAdap_BL(); ++b) {
      const auto& layer = config.GetAdap_BL(b);
      bl::BLWallSpec s;
      s.marker = layer.marker;
      s.h0 = SU2_TYPE::GetValue(layer.firstHeight);
      s.h0_max = SU2_TYPE::GetValue(config.GetAdap_BL_FirstHeightMax());
      s.growth = SU2_TYPE::GetValue(layer.growth);
      s.thickness = SU2_TYPE::GetValue(layer.thickness);
      s.hgrad = SU2_TYPE::GetValue(config.GetAdap_Hgrad());
      s.crease_angle_deg = SU2_TYPE::GetValue(config.GetAdap_Angle());
      s.hmin = SU2_TYPE::GetValue(config.GetAdap_Hmin());
      s.hmax = SU2_TYPE::GetValue(config.GetAdap_Hmax());
      {
        const auto& mhausd = config.GetAdap_MarkerHausd();
        const auto hit = mhausd.find(layer.marker);
        s.hausd = (hit != mhausd.end()) ? hit->second : control.surface_tolerance;
      }
      const auto it = std::find(state.marker_names.begin(), state.marker_names.end(), layer.marker);
      if (it == state.marker_names.end()) {
        trial.detail = "Mode S BL: ADAP_BL_MARKER not found in reference state: " + layer.marker;
        return false;
      }
      marker_to_spec.emplace(int(it - state.marker_names.begin()), uint32_t(specs.size()));
      specs.push_back(s);
    }
    if (!bl::ValidateBLWallSpecs(specs, trial.detail)) return false;

    const auto& all_h0_samples = mesh.wall_samples;
    const auto* samples = all_h0_samples.empty() ? nullptr : &all_h0_samples;

    // 1b. Detect layers from incident cells independently of the source of the requested heights.
    const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    bool pre_has_bl = false;
    uint64_t wing_faces_before = 0;
    {
      double pre_min = 1e30, pre_max = 0.0;
      uint64_t loc_wf = 0, loc_thin_wf = 0;
      for (const auto& [cid, row] : working) {
        const auto& v = row.cell.v;
        for (unsigned f = 0; f < 4; ++f) {
          if (!row.physical[f].present) continue;
          const int marker = state.original->Get(row.physical[f].facet).marker;
          const auto sit = marker_to_spec.find(marker);
          if (sit == marker_to_spec.end()) continue;
          ++loc_wf;
          unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
          const double dx1 = v[b].p.x - v[a].p.x, dy1 = v[b].p.y - v[a].p.y, dz1 = v[b].p.z - v[a].p.z;
          const double dx2 = v[c].p.x - v[a].p.x, dy2 = v[c].p.y - v[a].p.y, dz2 = v[c].p.z - v[a].p.z;
          const double cx = dy1 * dz2 - dz1 * dy2, cy = dz1 * dx2 - dx1 * dz2, cz = dx1 * dy2 - dy1 * dx2;
          const double area2 = std::sqrt(cx * cx + cy * cy + cz * cz);
          const double h_cur = (area2 > 1e-30)
              ? std::abs((v[f].p.x - v[a].p.x) * cx + (v[f].p.y - v[a].p.y) * cy + (v[f].p.z - v[a].p.z) * cz) / area2
              : 0.0;
          const double ratio = h_cur / specs[sit->second].h0;
          pre_min = std::min(pre_min, ratio);
          pre_max = std::max(pre_max, ratio);
          const double h_tan = std::sqrt(std::max(0.5 * area2, 1e-30));
          if (h_cur < 0.05 * h_tan) ++loc_thin_wf;
        }
      }
      const double pre_min_g = (workers.size > 1)
          ? CPassiveComm::Allreduce(pre_min, CPassiveComm::Op::MIN, workers.comm) : pre_min;
      const double pre_max_g = (workers.size > 1)
          ? CPassiveComm::Allreduce(pre_max, CPassiveComm::Op::MAX, workers.comm) : pre_max;
      wing_faces_before = (workers.size > 1)
          ? CPassiveComm::Allreduce(loc_wf, CPassiveComm::Op::SUM, workers.comm) : loc_wf;
      const uint64_t thin_wf_g = (workers.size > 1)
          ? CPassiveComm::Allreduce(loc_thin_wf, CPassiveComm::Op::SUM, workers.comm) : loc_thin_wf;
      const double h_tol_pre = control.wall_heights.tolerance;
      const bool at_prescribed_height = pre_min_g >= 1.0 - h_tol_pre && pre_max_g <= 1.0 + h_tol_pre;
      pre_has_bl = wing_faces_before > 0 && (at_prescribed_height || thin_wf_g * 2 >= wing_faces_before);
    }

    std::string base_source = "fresh";
    double t_proj = 0.0, t_pre_bl = 0.0;
    double proj_alpha = 1.0;
    double proj_alpha_outer = 1.0;
    size_t proj_p1_hits = 0, proj_fb_hits = 0, proj_col_hits = 0;

    auto env_surface_swap = [](bool default_val) -> bool {
      if (const char* v = std::getenv("SU2_NATIVE_SURFACE_SWAP")) {
        if (std::string(v) == "0") return false;
        if (std::string(v) == "1") return true;
      }
      return default_val;
    };
    auto env_surface_ar = []() -> double {
      if (const char* v = std::getenv("SU2_NATIVE_BL_SURFACE_AR")) {
        char* end = nullptr;
        const double parsed = std::strtod(v, &end);
        if (end && end != v && std::isfinite(parsed)) return std::max(1.5, std::min(50.0, parsed));
      }
      return 5.0;
    };

    const double ar_ext = std::max(2.0, std::min(SU2_TYPE::GetValue(config.GetAdap_ARmax()), env_surface_ar()));
    const double min_tet_ratio = std::clamp(1.0 / (50.0 * ar_ext), 1e-5, 1e-2);

    auto dump_cavity_snapshot = [&](const char* tag) {
      const char* cdir = std::getenv("SU2_NATIVE_DUMP_CAVITY_DIR");
      if (!cdir || cdir[0] == '\0') return;
      const auto& ref = *preparation.pending->state.original;
      const auto* params = ref.Mapped() ? ref.Parameters() : nullptr;
      const auto* cad_att = (params && params->CADAttachment()) ? params->CADAttachment().get() : nullptr;
      auto in_roi = [](Point p) -> bool {
        // 1. Aft fuselage face 7 guide region (edge 460-370 & Walk neighbors)
        if (p.x >= 2220.0 && p.x <= 2380.0 && p.y >= 35.0 && p.y <= 85.0 && p.z >= 255.0 && p.z <= 320.0) return true;
        // 2. Near-symmetry edge 55 region
        if (p.x >= 2410.0 && p.x <= 2450.0 && p.y >= -1.0 && p.y <= 5.0 && p.z >= 295.0 && p.z <= 320.0) return true;
        // 3. Nose symmetry face 14 region
        if (p.x >= 85.0 && p.x <= 105.0 && p.y >= -1.0 && p.y <= 8.0 && p.z >= 195.0 && p.z <= 215.0) return true;
        // 4. WingTEIB close-surface region
        if (p.x >= 1445.0 && p.x <= 1470.0 && p.y >= 115.0 && p.y <= 130.0 && p.z >= 135.0 && p.z <= 148.0) return true;
        return false;
      };
      // Expand by 1 ring of vertices so full stars of ROI vertices are captured
      std::set<Id> roi_verts;
      for (const auto& [cid, row] : working) {
        bool hit = false;
        for (unsigned k = 0; k < 4; ++k) if (in_roi(row.cell.v[k].p)) { hit = true; break; }
        if (hit) for (unsigned k = 0; k < 4; ++k) roi_verts.insert(row.cell.v[k].id);
      }
      std::set<Id> saved_verts;
      std::string fname = std::string(cdir) + "/" + tag + "_r" + std::to_string(workers.rank) + ".dat";
      std::ofstream out(fname);
      out << std::setprecision(17);
      size_t n_cells = 0;
      for (const auto& [cid, row] : working) {
        bool keep = false;
        for (unsigned k = 0; k < 4; ++k) if (roi_verts.count(row.cell.v[k].id)) { keep = true; break; }
        if (!keep) continue;
        ++n_cells;
        out << "C " << cid << ' ' << workers.rank;
        for (unsigned k = 0; k < 4; ++k) {
          saved_verts.insert(row.cell.v[k].id);
          out << ' ' << row.cell.v[k].id << ' ' << row.cell.v[k].p.x << ' ' << row.cell.v[k].p.y << ' ' << row.cell.v[k].p.z;
        }
        for (unsigned k = 0; k < 4; ++k) {
          const auto& s = row.sensor[k];
          out << ' ' << s.xx << ' ' << s.xy << ' ' << s.xz << ' ' << s.yy << ' ' << s.yz << ' ' << s.zz;
        }
        for (unsigned f = 0; f < 4; ++f) {
          int mk = row.physical[f].present ? ref.Get(row.physical[f].facet).marker : -1;
          int cf = -1;
          if (row.physical[f].present && cad_att) {
            auto it = cad_att->facet_to_cad_face.find(row.physical[f].facet);
            if (it != cad_att->facet_to_cad_face.end()) cf = it->second;
          }
          out << ' ' << (row.physical[f].present ? 1 : 0) << ' ' << row.physical[f].facet << ' ' << mk << ' ' << cf;
        }
        out << '\n';
      }
      if (params) {
        for (Id vid : saved_verts) {
          const auto* bp = params->Find(vid);
          if (!bp) continue;
          int cdim = -1, ceid = -1;
          double cu = 0.0, cv = 0.0;
          if (cad_att) {
            auto vit = cad_att->vertex_associations.find(vid);
            if (vit != cad_att->vertex_associations.end() && vit->second.Valid()) {
              cdim = int(vit->second.dim); ceid = vit->second.entity_id; cu = vit->second.u; cv = vit->second.v;
            }
          }
          out << "B " << vid << ' ' << bp->binding.feature << ' ' << bp->binding.version << ' '
              << unsigned(bp->binding.dimension) << ' ' << bp->binding.u << ' ' << bp->binding.v << ' '
              << cdim << ' ' << ceid << ' ' << cu << ' ' << cv << '\n';
        }
      }
      if (n_cells > 0) {
        std::cout << "CAVITY_DUMP tag=" << tag << " rank=" << workers.rank
                  << " cells=" << n_cells << " verts=" << saved_verts.size() << std::endl;
      }
    };

    auto run_pre_bl_surface_adapt = [&]() {
      const double t_sb = workers.seconds();
      if (LocalSurfaceEligible(preparation)) {
        const bool do_swap = env_surface_swap(/*default_val=*/true);
        const bool refocus = workers.size > 1;
        dump_cavity_snapshot("pre_pass1");
        RunLocalCore(mesh, trial, preparation, /*enable_surface=*/true, /*surface_collapse_min_cos=*/-0.70710678,
                     do_swap, min_tet_ratio, refocus ? bl::CADWallStage::Adapt : bl::CADWallStage::Close);
        // Pull any remaining long OR short surface rank-border edges strictly interior (2 rings so both collapse
        // endpoints and their surface stars live on one rank) and close them in a fast 2nd pass!
        if (refocus) {
          dump_cavity_snapshot("post_pass1");
          constexpr size_t owned_row_bytes = sizeof(Owned::value_type) + 4 * sizeof(void*);
          bl::MemoryBudget fbudget{trial.kernel.memory_ceiling, trial.kernel.caller_bytes, owned_row_bytes};
          const bool has_cad = (preparation.pending->state.original && preparation.pending->state.original->Mapped() &&
                                preparation.pending->state.original->Parameters() &&
                                preparation.pending->state.original->Parameters()->CADAttachment() &&
                                preparation.pending->state.original->Parameters()->CADAttachment()->model);
          bool shifted = false;
          if (has_cad) {
            const auto geometry = BeginLocalSurface(preparation, working, trial);
            bl::ShiftStats moves;
            fbudget.caller_bytes = transfer_memory::Add(trial.kernel.caller_bytes, geometry->ResidentBytes());
            shifted = bl::FocusCADPatches(workers, working, fbudget, *geometry, moves, control.timings);
            fbudget.caller_bytes = trial.kernel.caller_bytes;
            if (control.timings)
              std::cout << "NATIVE3D_CAD_SHIFT rank=" << workers.rank << " active=" << shifted
                        << " before=" << moves.cells_before << " after=" << moves.cells_after
                        << " sent=" << moves.sent << " received=" << moves.received << std::endl;
          }
          if (!shifted)
            for (int r = 0; r < 2; ++r)
              bl::FocusBorders(workers, working, fbudget, /*report=*/false, SIZE_MAX, /*pull_long=*/true,
                               /*pull_short_surface=*/true, /*pull_all_surface=*/has_cad);
          if (has_cad) stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, fbudget.maximum_bytes);
          dump_cavity_snapshot("pre_pass2");
          RunLocalCore(mesh, trial, preparation, /*enable_surface=*/true, /*surface_collapse_min_cos=*/-0.70710678,
                       do_swap, min_tet_ratio, bl::CADWallStage::Close);
          dump_cavity_snapshot("post_pass2");
        }
      }
      t_pre_bl += workers.seconds() - t_sb;
    };

    auto count_wall_faces = [&](const Owned& cells, const SU2Native3D::PlanarReference& ref) -> size_t {
      uint64_t loc = 0;
      for (const auto& [cid, row] : cells) {
        for (unsigned f = 0; f < 4; ++f) {
          if (row.physical[f].present && marker_to_spec.count(ref.Get(row.physical[f].facet).marker)) ++loc;
        }
      }
      return size_t((workers.size > 1) ? CPassiveComm::Allreduce(loc, CPassiveComm::Op::SUM, workers.comm) : loc);
    };

    if (!pre_has_bl) {
      // Event 1: scale pre-BL metric to reserve budget for BL + H8, adapt WING3D + outer volume, then snapshot BLFreeBase.
      if (LocalSurfaceEligible(preparation)) {
        double max_rows = 1.0;
        for (const auto& s : specs) max_rows = std::max(max_rows, bl::AnalyticBLRows(s.h0, s.growth, s.thickness));
        const double outer_frac = 1.0 / (1.0 + 0.85 * max_rows);
        const double tensor_scale = std::pow(outer_frac, 2.0 / 3.0);
        const double kMaxOuterAR = env_surface_ar();
        const double kMinEigRatio = 1.0 / (kMaxOuterAR * kMaxOuterAR);
        for (auto& [cid, row] : working) {
          for (unsigned k = 0; k < 4; ++k) {
            auto& t = row.sensor[k];
            su2double m[3][3] = {{t.xx * tensor_scale, t.xy * tensor_scale, t.xz * tensor_scale},
                                 {t.xy * tensor_scale, t.yy * tensor_scale, t.yz * tensor_scale},
                                 {t.xz * tensor_scale, t.yz * tensor_scale, t.zz * tensor_scale}};
            su2double vec[3][3], val[3], work[3];
            CBlasStructure::EigenDecomposition(m, vec, val, 3, work);
            const double lmax = std::max({SU2_TYPE::GetValue(val[0]), SU2_TYPE::GetValue(val[1]), SU2_TYPE::GetValue(val[2]), 1e-12});
            const double lfloor = lmax * kMinEigRatio;
            double lam[3]{std::max(SU2_TYPE::GetValue(val[0]), lfloor),
                          std::max(SU2_TYPE::GetValue(val[1]), lfloor),
                          std::max(SU2_TYPE::GetValue(val[2]), lfloor)};
            double r[3][3]{};
            for (int i = 0; i < 3; ++i)
              for (int j = 0; j < 3; ++j)
                for (int e = 0; e < 3; ++e)
                  r[i][j] += SU2_TYPE::GetValue(vec[i][e]) * lam[e] * SU2_TYPE::GetValue(vec[j][e]);
            t = {r[0][0], r[0][1], r[0][2], r[1][1], r[1][2], r[2][2]};
          }
        }
        const char* prebl_load = std::getenv("SU2_NATIVE_PREBL_LOAD");
        bool loaded_prebl = false;
        if (prebl_load && prebl_load[0] != '\0') {
          bl::BLFreeBase ckpt;
          std::string ckpt_reason;
          if (bl::ReadBLFreeBase(workers, prebl_load, preparation.pending->state.original,
                                 trial.kernel.memory_ceiling, ckpt, ckpt_reason)) {
            working = std::move(ckpt.working);
            preparation.pending->state.original = std::move(ckpt.reference);
            loaded_prebl = true;
            if (workers.rank == 0)
              std::cout << "CAD4A_PREBL_LOADED path=" << prebl_load
                        << " wall_faces=" << ckpt.wall_faces << std::endl;
          } else {
            trial.detail = ckpt_reason.empty() ? std::string("Missing requested pre-BL checkpoint: ") + prebl_load
                                              : ckpt_reason;
            if (workers.rank == 0)
              std::cout << "CAD4A_PREBL_LOAD_FAILED path=" << prebl_load << " reason=" << trial.detail << std::endl;
            return false;
          }
        }
        if (!loaded_prebl) {
          run_pre_bl_surface_adapt();
          if (const auto* pre_params = preparation.pending->state.original->Parameters();
              pre_params && pre_params->CADAttachment() && pre_params->CADAttachment()->model) {
            const auto st = pre_params->CADAttachment()->model->ChainCacheStats();
            unsigned long long hits = st.hits;
            unsigned long long misses = st.misses;
            unsigned long long eval_saved = st.eval_edges_saved;
            unsigned long long res_bytes = st.resident_bytes;
            unsigned long long max_bytes = st.resident_bytes;
            double b_sec = st.build_seconds;
            double q_sec = st.query_seconds;
            if (workers.size > 1) {
              hits = CPassiveComm::Allreduce(hits, CPassiveComm::Op::SUM, workers.comm);
              misses = CPassiveComm::Allreduce(misses, CPassiveComm::Op::SUM, workers.comm);
              eval_saved = CPassiveComm::Allreduce(eval_saved, CPassiveComm::Op::SUM, workers.comm);
              res_bytes = CPassiveComm::Allreduce(res_bytes, CPassiveComm::Op::SUM, workers.comm);
              max_bytes = CPassiveComm::Allreduce(max_bytes, CPassiveComm::Op::MAX, workers.comm);
              b_sec = CPassiveComm::Allreduce(b_sec, CPassiveComm::Op::SUM, workers.comm);
              q_sec = CPassiveComm::Allreduce(q_sec, CPassiveComm::Op::SUM, workers.comm);
            }
            if (workers.rank == 0)
              std::cout << "NATIVE3D_CAD_CHAIN_CACHE hits=" << hits << " misses=" << misses
                        << " chains_r0=" << st.chains_built << " eval_edges_saved=" << eval_saved
                        << " resident_bytes_sum=" << res_bytes << " resident_bytes_max=" << max_bytes
                        << " build_rank_s=" << b_sec << " query_rank_s=" << q_sec << std::endl;
          }
        }
      }
      // Snapshot the lightweight BL-free pre-BL mesh & matching BoundaryParameterState for Event 2+ Strip & Re-extrude!
      if (preparation.pending->state.original->Mapped()) {
        bl::BLFreeBase snap;
        snap.working = working;
        snap.reference = preparation.pending->state.original;
        snap.wall_faces = count_wall_faces(working, *snap.reference);
        const char* prebl_save = std::getenv("SU2_NATIVE_PREBL_SAVE");
        if (prebl_save && prebl_save[0] != '\0') {
          std::string save_reason;
          const bool ok_save = bl::WriteBLFreeBase(workers, prebl_save, snap, save_reason);
          if (workers.rank == 0)
            std::cout << "CAD4A_PREBL_SAVED ok=" << (ok_save ? 1 : 0) << " path=" << prebl_save
                      << " wall_faces=" << snap.wall_faces
                      << (ok_save ? "" : (" reason=" + save_reason)) << std::endl;
        }
        bl::StoreBLFreeBase(*preparation.pending->state.original, workers.size, workers.rank, std::move(snap));
      }
    } else {
      // Event 2+: Option 1 — Strip & Re-extrude!
      // Primary 1B: reload lightweight BL-free base (in-memory cache, or `<mesh>.native_bl_base` on isolated disk restart),
      // project the new Cycle N RANS metric onto it (with normal-eigenvalue stripping + column projection + complexity
      // bisection), release the old BL mesh immediately to keep RSS low, re-adapt WING3D + volume, and re-extrude BL!
      const double t_p0 = workers.seconds();
      bl::BLFreeBase base;
      int mem_ok = bl::LoadBLFreeBase(*preparation.pending->state.original, workers.size, workers.rank, base) ? 1 : 0;
      if (workers.size > 1) mem_ok = CPassiveComm::Allreduce(mem_ok, CPassiveComm::Op::MIN, workers.comm);
      bool have_base = (mem_ok != 0);
      if (have_base) {
        base_source = "memory";
      } else {
        std::string disk_reason;
        const std::string sidecar_path = config.GetMesh_FileName() + ".native_bl_base";
        if (bl::ReadBLFreeBase(workers, sidecar_path, preparation.pending->state.original,
                               trial.kernel.memory_ceiling, base, disk_reason)) {
          have_base = true;
          base_source = "disk";
        } else if (!disk_reason.empty()) {
          trial.detail = disk_reason;
          return false;
        }
      }

      // BL-15b: pass nominal target complexity directly to the coherent post-gradation global normalizer (no 0.70 factor).
      double target_pts = SU2_TYPE::GetValue(config.GetAdap_Complexity());
      if (const char* tov = std::getenv("SU2_NATIVE_BL15B_TARGET_OVERRIDE")) {
        const double v = std::atof(tov);
        if (v > 0.0) target_pts = v;
      }
      if (have_base) {
        const auto proj = bl::ProjectMetricOntoBLFreeBase(
            workers, working, base.working, *base.reference, marker_to_spec, specs,
            target_pts, control.surface_tolerance,
            config.GetAdap_Hausd_Aniso(), SU2_TYPE::GetValue(config.GetAdap_Geom_Angle()), samples);
        if (!proj.valid) {
          trial.detail = "Mode S BL Strip & Re-extrude metric projection failed: " + proj.reason;
          return false;
        }
        proj_alpha = proj.sensor_scale_alpha;
        proj_alpha_outer = proj.outer_scale_alpha;
        proj_p1_hits = proj.p1_hits;
        proj_fb_hits = proj.fallback_hits;
        proj_col_hits = proj.column_hits;
        t_proj = workers.seconds() - t_p0;

        // Release the incoming multi-million-tet BL mesh BEFORE running pre-BL RunLocalCore so peak RSS stays low!
        Owned().swap(working);
        ReleaseFreedHeap();
        working = std::move(base.working);
        preparation.pending->state.original = std::move(base.reference);

        // Adapt WING3D surface + outer volume to the newly projected Cycle N RANS metric!
        run_pre_bl_surface_adapt();

        // Update cached BL-free base to the newly adapted pre-BL mesh for Event 3+ and `.native_bl_base` output!
        if (preparation.pending->state.original->Mapped()) {
          bl::BLFreeBase snap;
          snap.working = working;
          snap.reference = preparation.pending->state.original;
          snap.wall_faces = count_wall_faces(working, *snap.reference);
          bl::StoreBLFreeBase(*preparation.pending->state.original, workers.size, workers.rank, std::move(snap));
        }
      } else {
        // Secondary fallback 1A: topological BL strip directly from the incoming BL volume mesh (for legacy restarts
        // without `.native_bl_base`).
        Owned donor_copy = working;
        const auto stripped = bl::StripBLFromVolume(workers, working, *preparation.pending->state.original,
                                                    marker_to_spec, specs);
        if (!stripped.valid) {
          trial.detail = "Mode S BL Strip & Re-extrude fallback (1A) failed and no .native_bl_base was found: " +
                         stripped.reason;
          return false;
        }
        base_source = "strip";
        const auto proj = bl::ProjectMetricOntoBLFreeBase(
            workers, donor_copy, working, *preparation.pending->state.original, marker_to_spec, specs,
            target_pts, control.surface_tolerance,
            config.GetAdap_Hausd_Aniso(), SU2_TYPE::GetValue(config.GetAdap_Geom_Angle()), samples);
        Owned().swap(donor_copy);
        ReleaseFreedHeap();
        if (!proj.valid) {
          trial.detail = "Mode S BL Strip & Re-extrude (1A) metric projection failed: " + proj.reason;
          return false;
        }
        proj_alpha = proj.sensor_scale_alpha;
        proj_alpha_outer = proj.outer_scale_alpha;
        proj_p1_hits = proj.p1_hits;
        proj_fb_hits = proj.fallback_hits;
        proj_col_hits = proj.column_hits;
        t_proj = workers.seconds() - t_p0;
      }
    }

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

    // Opt-in reusable pre-BL surface dump + pre-BL Hausdorff certification (for fast offline/pre-BL diagnosis).
    const char* save_prebl_env = std::getenv("SU2_NATIVE_SAVE_PREBL_DIAG");
    const char* stop_prebl_env = std::getenv("SU2_NATIVE_STOP_AFTER_PREBL_DIAG");
    if ((save_prebl_env && save_prebl_env[0] != '\0') || (stop_prebl_env && stop_prebl_env[0] == '1')) {
      if (save_prebl_env && save_prebl_env[0] != '\0' && workers.rank == 0) {
        std::ofstream out(save_prebl_env);
        out << std::setprecision(17)
            << "tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd\n";
        for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
          const auto& t = wall.triangles[ti];
          const auto& p0 = wall.coords[t[0]];
          const auto& p1 = wall.coords[t[1]];
          const auto& p2 = wall.coords[t[2]];
          const double th = (ti < wall.tri_spec.size() && wall.tri_spec[ti] < specs.size()) ? specs[wall.tri_spec[ti]].hausd : 0.0;
          out << ti << ',' << wall.vertex_ids[t[0]] << ',' << wall.vertex_ids[t[1]] << ',' << wall.vertex_ids[t[2]]
              << ',' << p0.x << ',' << p0.y << ',' << p0.z
              << ',' << p1.x << ',' << p1.y << ',' << p1.z
              << ',' << p2.x << ',' << p2.y << ',' << p2.z
              << ',' << wall.tri_spec[ti] << ',' << th << '\n';
        }
        std::cout << "PREBL_SURFACE_SAVED path=" << save_prebl_env << " tris=" << wall.triangles.size()
                  << " pts=" << wall.vertex_ids.size() << std::endl;
      }
      if (preparation.pending->state.original && preparation.pending->state.original->Mapped() &&
          preparation.pending->state.original->Parameters() &&
          preparation.pending->state.original->Parameters()->CADAttachment() &&
          preparation.pending->state.original->Parameters()->CADAttachment()->model) {
        const auto cad_att = preparation.pending->state.original->Parameters()->CADAttachment();
        const double global_tol = active_marker_tolerance ? active_marker_tolerance->Strict()
                                                          : SU2_TYPE::GetValue(config.GetAdap_Hausd());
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
          const int mk = preparation.pending->state.original->Get(kv.first).marker;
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
      }
      if (stop_prebl_env && stop_prebl_env[0] == '1') {
        trial.detail = "Stopped after pre-BL diagnostic dump (SU2_NATIVE_STOP_AFTER_PREBL_DIAG=1).";
        return false;
      }
    }

    // CAD-3D / CAD-4A: populate exact OCCT normals and principal curvatures for smooth BL wall vertices (MPI-sharded).
    if (preparation.pending->state.original && preparation.pending->state.original->Mapped() &&
        preparation.pending->state.original->Parameters() &&
        preparation.pending->state.original->Parameters()->CADAttachment() &&
        preparation.pending->state.original->Parameters()->CADAttachment()->model && !wall.vertex_ids.empty()) {
      const auto* params = preparation.pending->state.original->Parameters();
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

    const double h_tol = control.wall_heights.tolerance;
    const bool already_has_bl = pre_has_bl;

    // 2b. Unified multi-layer BL extrusion (runs identically on Event 1 AND Event 2+ after Strip & Re-extrude!).
    const double t_ext0 = workers.seconds();
    bl::BLProtectionState protection;
    unsigned layers_built = 0;
    size_t bl_tets_built = 0;
    size_t exact_bl_pts = 0;
    double max_T_built = 0.0;
    std::unordered_map<Id, double> outer_skin_h;
    const auto altitudes = samples ? bl::WallVertexAltitudes(workers, working, wall) : std::vector<double>{};
    const auto frame = bl::BuildBLWallFrame(wall, specs, samples, samples ? &altitudes : nullptr);
    if (const char* bl_diag_env = std::getenv("SU2_NATIVE_BL_LAYER_DIAG");
        bl_diag_env && bl_diag_env[0] == '1' && workers.rank == 0 && !frame.t_loc.empty()) {
      auto pct = [](std::vector<double> v, double q) -> double {
        std::sort(v.begin(), v.end());
        return v[std::min(v.size() - 1, size_t(q * double(v.size())))];
      };
      size_t cad_diff_cnt = 0;
      for (uint8_t f : wall.cad_has_diff) cad_diff_cnt += (f != 0);
      std::cout << "CAD4A_FRAME_DIST nv=" << frame.t_loc.size()
                << " cad_has_diff=" << cad_diff_cnt
                << " curv_lim=" << frame.curvature_limited_vertices
                << " corner_lim=" << frame.corner_limited_vertices
                << " gap_lim=" << frame.gap_limited_vertices
                << " t_raw=[min=" << pct(frame.t_raw, 0.0) << ",p1=" << pct(frame.t_raw, 0.01)
                << ",p5=" << pct(frame.t_raw, 0.05) << ",p50=" << pct(frame.t_raw, 0.50)
                << ",p99=" << pct(frame.t_raw, 0.99) << ",max=" << pct(frame.t_raw, 1.0) << "]"
                << " t_loc=[min=" << pct(frame.t_loc, 0.0) << ",p1=" << pct(frame.t_loc, 0.01)
                << ",p5=" << pct(frame.t_loc, 0.05) << ",p50=" << pct(frame.t_loc, 0.50)
                << ",p99=" << pct(frame.t_loc, 0.99) << ",max=" << pct(frame.t_loc, 1.0) << "]"
                << " k1=[min=" << pct(frame.k1, 0.0) << ",p50=" << pct(frame.k1, 0.50)
                << ",max=" << pct(frame.k1, 1.0) << "]"
                << " k2=[min=" << pct(frame.k2, 0.0) << ",p50=" << pct(frame.k2, 0.50)
                << ",max=" << pct(frame.k2, 1.0) << "]"
                << " miter=[p50=" << pct(frame.miter_scale, 0.50) << ",p99=" << pct(frame.miter_scale, 0.99)
                << ",max=" << pct(frame.miter_scale, 1.0) << "]" << std::endl;
    }
    // CAD-2B env-gated causal audit helper for watched vertices {693739, 14, 13}.
    auto cad2_dump_stage = [&](const char* stage_tag,
                               const std::unordered_map<Id, Point>* pre_snap_pts = nullptr,
                               bool write_vtu = false) {
      if (!cad2_diag_on) return;
      const std::array<Id, 3> watch_ids{Id(693739), Id(14), Id(13)};
      std::unordered_set<uint32_t> watch_tris;
      std::unordered_map<uint64_t, uint32_t> fk_to_ti;
      auto fk3 = [](Id a, Id b, Id c) {
        std::array<Id, 3> s{a, b, c};
        std::sort(s.begin(), s.end());
        uint64_t h = uint64_t(s[0]) * 1469598103934665603ULL;
        h = (h ^ uint64_t(s[1])) * 1099511628211ULL;
        return (h ^ uint64_t(s[2])) * 1099511628211ULL;
      };
      for (uint32_t ti = 0; ti < wall.triangles.size(); ++ti) {
        const auto& wt = wall.triangles[ti];
        for (Id wid : watch_ids) {
          if (wall.vertex_ids[wt[0]] == wid || wall.vertex_ids[wt[1]] == wid || wall.vertex_ids[wt[2]] == wid) {
            watch_tris.insert(ti);
            fk_to_ti.emplace(fk3(wall.vertex_ids[wt[0]], wall.vertex_ids[wt[1]], wall.vertex_ids[wt[2]]), ti);
            break;
          }
        }
      }
      std::ofstream out(std::string(cad2_diag_env) + "/cad2_trace_r" + std::to_string(workers.rank) + ".txt",
                        std::ios::app);
      out << std::setprecision(std::numeric_limits<double>::max_digits10);
      if (workers.rank == 0 && std::string(stage_tag) == "POST_FRAME") {
        for (Id wid : watch_ids) {
          auto wit = wall.id_to_index.find(wid);
          if (wit == wall.id_to_index.end()) continue;
          const uint32_t wv = wit->second;
          const auto oit = global_sym_n_old.find(wid);
          const auto nit = global_sym_n.find(wid);
          const std::array<double, 3> no = (oit != global_sym_n_old.end()) ? oit->second : std::array<double, 3>{0, 0, 0};
          const std::array<double, 3> nn = (nit != global_sym_n.end()) ? nit->second : std::array<double, 3>{0, 0, 0};
          out << "FRAME wid=" << wid << " xyz=(" << wall.coords[wv].x << "," << wall.coords[wv].y << "," << wall.coords[wv].z
              << ") sym_n_old=(" << no[0] << "," << no[1] << "," << no[2]
              << ") sym_n_new=(" << nn[0] << "," << nn[1] << "," << nn[2]
              << ") gdir=(" << frame.growth_dir[wv][0] << "," << frame.growth_dir[wv][1] << "," << frame.growth_dir[wv][2]
              << ") miter=" << frame.miter_scale[wv] << " h0_loc=" << frame.h0_loc[wv] << " t_loc=" << frame.t_loc[wv] << "\n";
        }
        return;
      }
      if (std::string(stage_tag) == "POST_FRAME") return;
      std::unordered_set<Id> watch_apices;
      std::vector<Point> watch_ctrs;
      size_t n_matched = 0;
      for (const auto& [cid, row] : working) {
        const auto& v = row.cell.v;
        for (unsigned f = 0; f < 4; ++f) {
          const auto it = fk_to_ti.find(fk3(v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id));
          if (it == fk_to_ti.end()) continue;
          const uint32_t ti = it->second;
          const auto& wt = wall.triangles[ti];
          std::array<Id, 3> fids{v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id};
          std::array<Id, 3> wids{wall.vertex_ids[wt[0]], wall.vertex_ids[wt[1]], wall.vertex_ids[wt[2]]};
          std::sort(fids.begin(), fids.end());
          std::sort(wids.begin(), wids.end());
          if (fids != wids) continue;
          ++n_matched;
          const Point a = v[fidx[f][0]].p, b = v[fidx[f][1]].p, c = v[fidx[f][2]].p, ap = v[f].p;
          const double bx = b.x - a.x, by = b.y - a.y, bz = b.z - a.z;
          const double cx = c.x - a.x, cy = c.y - a.y, cz = c.z - a.z;
          const double crx = by * cz - bz * cy, cry = bz * cx - bx * cz, crz = bx * cy - by * cx;
          const double area2 = std::sqrt(crx * crx + cry * cry + crz * crz);
          const double h_act = (area2 > 1e-30) ? std::abs((ap.x - a.x) * crx + (ap.y - a.y) * cry + (ap.z - a.z) * crz) / area2 : 0.0;
          const double h0 = (frame.h0_loc[wt[0]] + frame.h0_loc[wt[1]] + frame.h0_loc[wt[2]]) / 3.0;
          const bool pos = SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0;
          double snap_d = -1.0;
          if (pre_snap_pts) {
            auto pit = pre_snap_pts->find(v[f].id);
            if (pit != pre_snap_pts->end())
              snap_d = std::hypot(ap.x - pit->second.x, ap.y - pit->second.y, ap.z - pit->second.z);
          }
          watch_apices.insert(v[f].id);
          watch_ctrs.push_back({(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0, (a.z + b.z + c.z) / 3.0});
          out << stage_tag << " tri=" << ti << " cid=" << cid << " prot=" << int(protection.IsProtectedCell(cid))
              << " wids=(" << wids[0] << "," << wids[1] << "," << wids[2] << ")"
              << " apex_id=" << v[f].id << " apex_xyz=(" << ap.x << "," << ap.y << "," << ap.z << ")"
              << " h_actual=" << h_act << " h0=" << h0 << " ratio=" << (h_act / h0)
              << " pos=" << pos << " snap_delta=" << snap_d << "\n";
        }
      }
      if (write_vtu && n_matched > 0) {
        std::vector<Point> vtu_pts;
        std::vector<Id> vtu_pids;
        std::unordered_map<Id, uint32_t> pmap;
        struct CRec { Id cid; std::array<uint32_t, 4> pt; int prot; int pos; double vol6; int inc; };
        std::vector<CRec> cav;
        auto gp = [&](const Node& n) -> uint32_t {
          auto it = pmap.find(n.id);
          if (it != pmap.end()) return it->second;
          uint32_t idx = uint32_t(vtu_pts.size());
          pmap.emplace(n.id, idx);
          vtu_pts.push_back(n.p);
          vtu_pids.push_back(n.id);
          return idx;
        };
        size_t n_inc_pos = 0, n_inc_tot = 0;
        double min_vol6 = 1e300;
        for (const auto& [cid, row] : working) {
          const auto& v = row.cell.v;
          const Point ctr{(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) * 0.25,
                          (v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) * 0.25,
                          (v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) * 0.25};
          bool inc = false, near = false;
          for (unsigned k = 0; k < 4; ++k) {
            if (watch_apices.count(v[k].id)) inc = true;
            for (Id wid : watch_ids) if (v[k].id == wid) inc = true;
          }
          for (const auto& fc : watch_ctrs) {
            if (std::hypot(ctr.x - fc.x, ctr.y - fc.y, ctr.z - fc.z) <= 4.0) { near = true; break; }
          }
          if (!inc && !near) continue;
          const double ax = v[1].p.x - v[0].p.x, ay = v[1].p.y - v[0].p.y, az = v[1].p.z - v[0].p.z;
          const double bx = v[2].p.x - v[0].p.x, by = v[2].p.y - v[0].p.y, bz = v[2].p.z - v[0].p.z;
          const double cx = v[3].p.x - v[0].p.x, cy = v[3].p.y - v[0].p.y, cz = v[3].p.z - v[0].p.z;
          const double v6 = (ay * bz - az * by) * cx + (az * bx - ax * bz) * cy + (ax * by - ay * bx) * cz;
          const int pos = (SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0) ? 1 : 0;
          if (inc) { ++n_inc_tot; if (pos) ++n_inc_pos; min_vol6 = std::min(min_vol6, v6); }
          cav.push_back({cid, {gp(v[0]), gp(v[1]), gp(v[2]), gp(v[3])},
                         int(protection.IsProtectedCell(cid)), pos, v6, int(inc)});
        }
        out << "CAVITY_SUMMARY rank=" << workers.rank << " total_cells=" << cav.size()
            << " inc_cells=" << n_inc_tot << " inc_pos=" << n_inc_pos << " min_vol6=" << min_vol6 << "\n";
        std::ofstream vf(std::string(cad2_diag_env) + "/cad2_cavity_watch_r" + std::to_string(workers.rank) + ".vtu");
        vf << std::setprecision(std::numeric_limits<double>::max_digits10);
        vf << "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"0.1\" byte_order=\"LittleEndian\">\n"
           << "<UnstructuredGrid>\n<Piece NumberOfPoints=\"" << vtu_pts.size() << "\" NumberOfCells=\"" << cav.size() << "\">\n"
           << "<Points><DataArray type=\"Float64\" NumberOfComponents=\"3\" format=\"ascii\">\n";
        for (const auto& p : vtu_pts) vf << p.x << " " << p.y << " " << p.z << "\n";
        vf << "</DataArray></Points>\n<PointData><DataArray type=\"Int64\" Name=\"GlobalID\" format=\"ascii\">\n";
        for (Id pid : vtu_pids) vf << pid << "\n";
        vf << "</DataArray></PointData>\n<Cells><DataArray type=\"Int32\" Name=\"connectivity\" format=\"ascii\">\n";
        for (const auto& c : cav) vf << c.pt[0] << " " << c.pt[1] << " " << c.pt[2] << " " << c.pt[3] << "\n";
        vf << "</DataArray><DataArray type=\"Int32\" Name=\"offsets\" format=\"ascii\">\n";
        for (size_t i = 1; i <= cav.size(); ++i) vf << (4 * i) << "\n";
        vf << "</DataArray><DataArray type=\"UInt8\" Name=\"types\" format=\"ascii\">\n";
        for (size_t i = 0; i < cav.size(); ++i) vf << "10\n";
        vf << "</DataArray></Cells>\n<CellData>\n<DataArray type=\"Int32\" Name=\"IsProtected\" format=\"ascii\">\n";
        for (const auto& c : cav) vf << c.prot << "\n";
        vf << "</DataArray>\n<DataArray type=\"Int32\" Name=\"IsPositive\" format=\"ascii\">\n";
        for (const auto& c : cav) vf << c.pos << "\n";
        vf << "</DataArray>\n<DataArray type=\"Float64\" Name=\"Vol6\" format=\"ascii\">\n";
        for (const auto& c : cav) vf << c.vol6 << "\n";
        vf << "</DataArray>\n<DataArray type=\"Int32\" Name=\"WatchIncident\" format=\"ascii\">\n";
        for (const auto& c : cav) vf << c.inc << "\n";
        vf << "</DataArray>\n</CellData>\n</Piece>\n</UnstructuredGrid>\n</VTKFile>\n";
      }
    };
    cad2_dump_stage("POST_FRAME");
    {
      Id p_base = 0, c_base = 0;
      for (const auto& [cid, row] : working) {
        c_base = std::max(c_base, cid);
        for (const auto& pt : row.cell.v) p_base = std::max(p_base, pt.id);
      }
      if (mesh.worker_source) {
        for (const auto& donor : *mesh.worker_source) {
          c_base = std::max(c_base, donor.cell.id);
          for (const auto& pt : donor.cell.v) p_base = std::max(p_base, pt.id);
        }
      }
      p_base = workers.reduce<uint64_t>(p_base, CPassiveComm::Op::MAX);
      c_base = workers.reduce<uint64_t>(c_base, CPassiveComm::Op::MAX);

      bl::BLMultiStitchOptions mopts;
      mopts.retain_tets = false;
      mopts.max_layers = 48;
      mopts.min_outer_tet_ratio = min_tet_ratio;
      mopts.fixed_boundary_ids = std::move(fixed_bdy);
      mopts.slip_plane_normals = global_sym_n;
      if (sym_facet_global > 0) {
        mopts.slip_plane_binding.present = true;
        mopts.slip_plane_binding.facet = Id(sym_facet_global);
      }
      const auto ms = bl::ExtrudeAndStitchBLMultiLayer(workers, working, wall, frame, specs,
                                                       p_base + 10, c_base + 10, mopts);
      if (!ms.valid || ms.stitch.non_positive_volume_cells > 0) {
        trial.detail = "Mode S BL extrusion/stitch failed: " + ms.reason;
        return false;
      }
      protection = ms.stitch.protection;
      layers_built = ms.extrusion.layers_built;
      bl_tets_built = ms.generated_tets;
      exact_bl_pts = 0;
      for (size_t v = 0; v < wall.coords.size(); ++v) {
        const auto& a = wall.coords[v];
        const auto& b = ms.extrusion.outer_skin.coords[v];
        max_T_built = std::max(max_T_built, std::hypot(b.x - a.x, b.y - a.y, b.z - a.z));
        const unsigned nlay = (v < ms.extrusion.vertex_layers.size()) ? ms.extrusion.vertex_layers[v] : 1u;
        exact_bl_pts += 1u + nlay;
        const auto& sp = specs[frame.vertex_spec[v]];
        const double h0_v = (v < frame.h0_loc.size()) ? frame.h0_loc[v] : sp.h0;
        const double h_last = h0_v * std::pow(sp.growth, double(nlay > 0 ? nlay - 1 : 0));
        const double h_skin = std::max(2.0 * h_last, 5.0e-4);
        outer_skin_h.emplace(ms.extrusion.outer_skin.vertex_ids[v], h_skin);
      }
    }
    const double t_extrude = workers.seconds() - t_ext0;
    cad2_dump_stage("POST_EXTRUDE_STITCH");

    // 3. H7-protected H8 outer volume adaptation via CNativeLocalCore3D::Mesh (BL cells withheld so outer_skin is frozen).
    const double t_h8_0 = workers.seconds();
    Owned outer_cells;
    for (auto it = working.begin(); it != working.end();) {
      auto current = it++;
      if (!protection.IsProtectedCell(current->first))
        outer_cells.insert(outer_cells.end(), working.extract(current));
    }
    Id max_p = 0, max_c = 0;
    for (const auto& [cid, row] : outer_cells) {
      max_c = std::max(max_c, cid);
      for (const auto& pt : row.cell.v) max_p = std::max(max_p, pt.id);
    }
    for (const auto& [cid, row] : working) {
      max_c = std::max(max_c, cid);
      for (const auto& pt : row.cell.v) max_p = std::max(max_p, pt.id);
    }
    if (mesh.worker_source) {
      for (const auto& donor : *mesh.worker_source) {
        max_c = std::max(max_c, donor.cell.id);
        for (const auto& pt : donor.cell.v) max_p = std::max(max_p, pt.id);
      }
    }
    max_p = workers.reduce<uint64_t>(max_p, CPassiveComm::Op::MAX);
    max_c = workers.reduce<uint64_t>(max_c, CPassiveComm::Op::MAX);
    bl::IdSequence pids(max_p, workers.rank, workers.size), cids(max_c, workers.rank, workers.size);
    size_t h8_splits = 0, h8_collapses = 0, h8_swaps = 0, h8_moves = 0;
    {
      // Smooth outer-skin transition metric (BL-5b): propagate last BL layer height h_last outward through outer_cells
      // with ADAP_HGRAD so H8 refines a clean geometric transition from outer_skin into the farfield (no TE jump!).
      if (!outer_skin_h.empty()) {
        const double hgrad = std::max(1.4, SU2_TYPE::GetValue(config.GetAdap_Hgrad()));
        const double hmin = std::max(1e-6, SU2_TYPE::GetValue(config.GetAdap_Hmin()));
        const double hmax = std::max(hmin, SU2_TYPE::GetValue(config.GetAdap_Hmax()));
        std::unordered_map<Id, double> h_node;
        h_node.reserve(outer_cells.size());
        for (const auto& [cid, row] : outer_cells) {
          for (unsigned k = 0; k < 4; ++k) {
            const Id pid = row.cell.v[k].id;
            const auto oit = outer_skin_h.find(pid);
            if (oit != outer_skin_h.end()) h_node[pid] = std::clamp(oit->second, hmin, hmax);
            else h_node.emplace(pid, hmax);
          }
        }
        const double slope = hgrad - 1.0;
        for (int sweep = 0; sweep < 8; ++sweep) {
          for (const auto& [cid, row] : outer_cells) {
            const auto& v = row.cell.v;
            for (unsigned i = 0; i < 4; ++i) {
              const double hi = h_node.at(v[i].id);
              for (unsigned j = i + 1; j < 4; ++j) {
                const double L = std::hypot(v[j].p.x - v[i].p.x, v[j].p.y - v[i].p.y, v[j].p.z - v[i].p.z);
                double& hj = h_node.at(v[j].id);
                if (hi + slope * L < hj) hj = hi + slope * L;
                if (hj + slope * L < hi) h_node.at(v[i].id) = hj + slope * L;
              }
            }
          }
          // Sync h_node across MPI ranks so every shared border vertex gets the bit-identical minimum size!
          if (workers.size > 1) {
#ifdef HAVE_MPI
            struct HNodePair { uint64_t id; double h; };
            std::vector<HNodePair> loc_h;
            loc_h.reserve(h_node.size());
            for (const auto& [pid, hv] : h_node) if (hv < hmax * 0.999) loc_h.push_back({uint64_t(pid), hv});
            int loc_bytes = int(loc_h.size() * sizeof(HNodePair));
            std::vector<int> counts(workers.size, 0), displs(workers.size, 0);
            MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, workers.comm);
            int tot_bytes = 0;
            for (int r = 0; r < workers.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
            std::vector<HNodePair> all_h(size_t(tot_bytes) / sizeof(HNodePair));
            MPI_Allgatherv(loc_h.data(), loc_bytes, MPI_BYTE, all_h.data(), counts.data(), displs.data(),
                           MPI_BYTE, workers.comm);
            for (const auto& hp : all_h) {
              auto it = h_node.find(Id(hp.id));
              if (it != h_node.end() && hp.h < it->second) it->second = hp.h;
            }
#endif
          }
        }
        auto apply_h_node = [&](Owned& target_cells) {
          for (auto& [cid, row] : target_cells) {
            for (unsigned k = 0; k < 4; ++k) {
              const auto hit = h_node.find(row.cell.v[k].id);
              if (hit == h_node.end()) continue;
              const double h = hit->second;
              if (h >= hmax * 0.99) continue;
              const double lreq = 1.0 / (h * h);
              auto& t = row.sensor[k];
              su2double m[3][3] = {{t.xx, t.xy, t.xz}, {t.xy, t.yy, t.yz}, {t.xz, t.yz, t.zz}};
              su2double vec[3][3], val[3], work[3];
              CBlasStructure::EigenDecomposition(m, vec, val, 3, work);
              double lam[3]{std::max(SU2_TYPE::GetValue(val[0]), lreq),
                            std::max(SU2_TYPE::GetValue(val[1]), lreq),
                            std::max(SU2_TYPE::GetValue(val[2]), lreq)};
              double r[3][3]{};
              for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                  for (int e = 0; e < 3; ++e)
                    r[i][j] += SU2_TYPE::GetValue(vec[i][e]) * lam[e] * SU2_TYPE::GetValue(vec[j][e]);
              t = {r[0][0], r[0][1], r[0][2], r[1][1], r[1][2], r[2][2]};
            }
          }
        };
        apply_h_node(outer_cells);
        apply_h_node(working);
      }
    }
    if (!outer_cells.empty()) {
      bl::Mesh outer_mesh(outer_cells, /*allow_border=*/true);
      bl::CoreOptions h8_opts;
      h8_opts.cap_repair = true;
      h8_opts.min_euclidean_tet_ratio = min_tet_ratio;
      const auto pstats = outer_mesh.RunPass(pids, outer_cells.size() * 4 + 1000, /*report=*/true, h8_opts);
      outer_mesh.WriteBack(outer_cells, cids);
      h8_splits = pstats.splits; h8_collapses = pstats.collapses;
      h8_swaps = pstats.face_swaps; h8_moves = pstats.moves;
    }
    working.merge(outer_cells);
    if (workers.reduce<int>(outer_cells.empty() ? 0 : 1, CPassiveComm::Op::MAX)) {
      trial.detail = "Mode S BL outer volume and protected cells share a cell ID.";
      return false;
    }
    const double t_h8 = workers.seconds() - t_h8_0;
    cad2_dump_stage("POST_H8");

    // 4. Validate ownership and coordinates without building a directory that is never queried.
    std::string dir_reason;
    SU2Native3D::Directory dir(workers);
    if (!dir.CheckOwnership(working, dir_reason, control.memory_ceiling)) {
      trial.detail = "Mode S BL final ownership audit failed: " + dir_reason;
      return false;
    }
    // 4b. Refresh mapped BoundaryParameterState for new/moved SYMMETRY boundary triangles (Event 1 AND Event 2+!).
    double t_param = 0.0;
    std::unordered_map<Id, Point> cad2_pre_snap_pts;
    if (cad2_diag_on) {
      for (const auto& [cid, row] : working)
        for (unsigned k = 0; k < 4; ++k) cad2_pre_snap_pts.emplace(row.cell.v[k].id, row.cell.v[k].p);
    }
    int pr_ok_local = 0, pr_snapped_local = 0;
    if (preparation.pending->state.original->Mapped()) {
      try {
        struct PackedBdyFace {
          uint64_t ids[3];
          double coords[9];
          uint64_t facet;
        };
        std::vector<PackedBdyFace> loc_bf;
        for (const auto& [cid, row] : working) {
          const auto& v = row.cell.v;
          for (unsigned f = 0; f < 4; ++f) {
            if (!row.physical[f].present) continue;
            PackedBdyFace bf;
            bf.facet = uint64_t(row.physical[f].facet);
            unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
            // Outward-oriented face matching SU2Native3D::Faces(cell)[f]: Orientation(a, b, c, opp) < 0.
            if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) < 0)) std::swap(b, c);
            const unsigned tri[3]{a, b, c};
            for (int k = 0; k < 3; ++k) {
              bf.ids[k] = uint64_t(v[tri[k]].id);
              bf.coords[3 * k + 0] = v[tri[k]].p.x;
              bf.coords[3 * k + 1] = v[tri[k]].p.y;
              bf.coords[3 * k + 2] = v[tri[k]].p.z;
            }
            loc_bf.push_back(bf);
          }
        }
        std::vector<PackedBdyFace> all_bf = loc_bf;
        if (workers.size > 1) {
#ifdef HAVE_MPI
          int loc_bytes = int(loc_bf.size() * sizeof(PackedBdyFace));
          std::vector<int> counts(workers.size, 0), displs(workers.size, 0);
          MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, workers.comm);
          int tot_bytes = 0;
          for (int r = 0; r < workers.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
          all_bf.resize(size_t(tot_bytes) / sizeof(PackedBdyFace));
          MPI_Allgatherv(loc_bf.data(), loc_bytes, MPI_BYTE, all_bf.data(), counts.data(), displs.data(),
                         MPI_BYTE, workers.comm);
#endif
        }
        const auto* old_params = preparation.pending->state.original->Parameters();
        std::map<Id, std::pair<Point, std::set<Id>>> bdy_pts;
        std::vector<SurfaceFace> bdy_faces;
        bdy_faces.reserve(all_bf.size());
        for (const auto& bf : all_bf) {
          SurfaceFace sf;
          sf.v = {Id(bf.ids[0]), Id(bf.ids[1]), Id(bf.ids[2])};
          sf.facet = Id(bf.facet);
          bdy_faces.push_back(sf);
          for (int k = 0; k < 3; ++k) {
            auto& entry = bdy_pts[Id(bf.ids[k])];
            if (entry.second.empty())
              entry.first = Point{bf.coords[3 * k], bf.coords[3 * k + 1], bf.coords[3 * k + 2]};
            entry.second.insert(Id(bf.facet));
          }
        }
        const double t_pr = workers.seconds();
        BoundaryPoints new_bpts;
        std::vector<std::pair<Id, std::pair<Point, std::set<Id>>>> missing_bpts;
        for (const auto& [pid, pf] : bdy_pts) {
          const auto* rec = old_params->Find(pid);
          if (rec && std::hypot(rec->node.p.x - pf.first.x, rec->node.p.y - pf.first.y, rec->node.p.z - pf.first.z) < 1e-13) {
            new_bpts.emplace(pid, *rec);
          } else {
            missing_bpts.emplace_back(pid, pf);
          }
        }
        SU2NativeGeometry::AtlasBudget budget;
        budget.maximum_bytes = trial.kernel.memory_ceiling;
        budget.maximum_work = SIZE_MAX / 4;
        budget.maximum_integer_bits = SIZE_MAX / 4;
        // Seed PrivateParameters with up to 16 well-placed existing faces per marker (closest to missing points,
        // binned along x so CurrentEntityHint starts right next to each new SYMMETRY BL point instead of farfield).
        std::unordered_map<int, std::array<double, 2>> mk_xrange;
        for (const auto& [pid, pf] : missing_bpts) {
          for (Id fac : pf.second) {
            const int mk = preparation.pending->state.original->Get(fac).marker;
            auto it = mk_xrange.find(mk);
            if (it == mk_xrange.end()) mk_xrange.emplace(mk, std::array<double, 2>{pf.first.x, pf.first.x});
            else { it->second[0] = std::min(it->second[0], pf.first.x); it->second[1] = std::max(it->second[1], pf.first.x); }
          }
        }
        Patch hint_patch;
        if (!missing_bpts.empty()) {
          constexpr int kBins = 16;
          std::unordered_map<int, std::array<std::pair<double, SurfaceFace>, kBins>> best_faces;
          for (const auto& [mk, xr] : mk_xrange) {
            for (int b = 0; b < kBins; ++b) best_faces[mk][b] = {1e300, SurfaceFace{}};
          }
          for (const auto& [fk, sf] : old_params->Surface()) {
            const int mk = preparation.pending->state.original->Get(sf.facet).marker;
            auto xit = mk_xrange.find(mk);
            if (xit == mk_xrange.end()) continue;
            const auto* r0 = old_params->Find(sf.v[0]);
            const auto* r1 = old_params->Find(sf.v[1]);
            const auto* r2 = old_params->Find(sf.v[2]);
            if (!r0 || !r1 || !r2) continue;
            const double cx = (r0->node.p.x + r1->node.p.x + r2->node.p.x) / 3.0;
            const double cy = (r0->node.p.y + r1->node.p.y + r2->node.p.y) / 3.0;
            const double cz = (r0->node.p.z + r1->node.p.z + r2->node.p.z) / 3.0;
            const double span = std::max(1e-9, xit->second[1] - xit->second[0]);
            const int bin = std::clamp(int((cx - xit->second[0]) / span * kBins), 0, kBins - 1);
            const double x_target = xit->second[0] + (bin + 0.5) * span / kBins;
            const double d2 = (cx - x_target) * (cx - x_target) + cy * cy + cz * cz;
            if (d2 < best_faces[mk][bin].first) best_faces[mk][bin] = {d2, sf};
          }
          for (const auto& [mk, arr] : best_faces) {
            for (const auto& [d2, sf] : arr) {
              if (d2 >= 1e299) continue;
              hint_patch.surface.push_back(sf);
              for (int k = 0; k < 3; ++k) {
                const auto* rec = old_params->Find(sf.v[k]);
                if (rec) hint_patch.parameters.emplace(sf.v[k], *rec);
              }
            }
          }
          std::vector<BoundaryPoint> local_bound;
          int bind_ok_local = 1;
          std::string bind_err;
          try {
            auto priv_ref = preparation.pending->state.original->PrivateParameters(hint_patch, &budget);
            size_t bound_in_batch = 0;
            local_bound.reserve(missing_bpts.size() / std::max(1, workers.size) + 1);
            size_t idx = 0;
            for (const auto& [pid, pf] : missing_bpts) {
              const bool mine = (workers.size <= 1) || (int(idx % size_t(workers.size)) == workers.rank);
              ++idx;
              if (!mine) continue;
              if (bound_in_batch >= 256) {
                priv_ref = preparation.pending->state.original->PrivateParameters(hint_patch, &budget);
                bound_in_batch = 0;
              }
              const Node nd{pid, pf.first};
              const auto& affine_map = old_params->Geometry().Reference().Affine();
              bool all_affine = !pf.second.empty();
              Id aff_facet = 0;
              for (Id fac : pf.second) {
                if (affine_map.count(fac) == 0) {
                  all_affine = false;
                  break;
                }
                aff_facet = fac;
              }
              const Node bound_nd = priv_ref->BindNewPoint(nd, pf.second);
              ++bound_in_batch;
              const double bind_shift = std::hypot(bound_nd.p.x - nd.p.x, bound_nd.p.y - nd.p.y, bound_nd.p.z - nd.p.z);
              if (all_affine && bind_shift > 1e-6) {
                // CAD-8A.1: New BL interior vertex on a prescribed affine plane (e.g. symmetry) where the adjacent
                // CAD wall shifted outside the legacy triangulated polyline. Bind directly on the exact affine plane
                // via AffineChart rather than clamping back onto the stale polyline.
                const auto& plane = affine_map.at(aff_facet);
                const SU2NativeGeometry::AffineChart chart(plane);
                if (chart.ErrorBound(nd.p) <= std::max(plane.maximum_error, 1e-3)) {
                  const Point p_aff = chart.Project(nd.p);
                  const Point flat = chart.Coordinates(p_aff);
                  local_bound.push_back(BoundaryPoint{
                      {pid, p_aff},
                      {aff_facet, SU2NativeGeometry::kAffinePlaneBindingVersion, 2, flat.x, flat.y}});
                  continue;
                }
              }
              const auto* bp = priv_ref->Parameter(bound_nd.p);
              if (bp) {
                BoundaryPoint copy = *bp;
                copy.node.id = pid;
                local_bound.push_back(std::move(copy));
              } else if (const auto* rec = old_params->Find(pid)) {
                local_bound.push_back(*rec);
              }
            }
          } catch (const std::exception& e) {
            bind_ok_local = 0;
            bind_err = e.what();
          }
          // P0-C: Collective vote before entering workers.exchange so a rank-local BindNewPoint failure
          // never deadlocks other workers waiting in exchange.
          const int bind_ok_all =
              (workers.size > 1)
                  ? int(CPassiveComm::Allreduce(uint64_t(bind_ok_local), CPassiveComm::Op::MIN, workers.comm))
                  : bind_ok_local;
          if (!bind_ok_all) {
            throw std::runtime_error(bind_err.empty() ? "Rank-local BindNewPoint failure during param_refresh."
                                                      : bind_err);
          }
          std::vector<BoundaryPoint> all_bound;
          if (workers.size > 1) {
            std::vector<std::vector<BoundaryPoint>> outgoing(size_t(workers.size), local_bound);
            bool admitted = false;
            all_bound = workers.exchange(outgoing, &admitted, trial.kernel.memory_ceiling, trial.kernel.caller_bytes);
            if (!admitted) throw std::length_error("Mode S BL param_refresh exchange exceeded working-storage ceiling.");
          } else {
            all_bound = std::move(local_bound);
          }
          for (const auto& bp : all_bound) {
            new_bpts.emplace(bp.node.id, bp);
          }
        }
        // The lower bound returned by a new binding can round an exact zero down by one ULP.
        for (auto& entry : new_bpts) entry.second.node.p = bl::CanonicalBLPoint(entry.second.node.p);
        auto build_next_params = [&]() {
          try {
            return std::make_shared<BoundaryParameterState>(
                old_params->Authority(), new_bpts, bdy_faces, old_params->Revision() + 1, trial.kernel.memory_ceiling,
                0, old_params->Coverage(), old_params->Mobility(), &budget, old_params->GeometryTolerance(),
                nullptr, old_params->CADAttachment());
          } catch (const std::exception& e) {
            const char* cad8a_env = std::getenv("SU2_NATIVE_CAD8A_DIAG");
            const bool cad8a_diag_on = cad2_diag_on || (cad8a_env && cad8a_env[0] != '\0');
            if (cad8a_diag_on && workers.rank == 0) {
              const auto& geom = old_params->Geometry();
              const auto& ref = geom.Reference();
              const auto& cad_att = old_params->CADAttachment();
              size_t total_fail = 0, n_printed = 0;
              size_t aff_fail = 0, cad_fail = 0, aff_pre_ok = 0, aff_pre_bad = 0;
              double max_bind_shift = 0.0;
              for (const auto& sf : bdy_faces) {
                std::array<BoundaryPoint, 3> pts{};
                bool all_found = true;
                for (unsigned k = 0; k < 3; ++k) {
                  const auto it = new_bpts.find(sf.v[k]);
                  if (it == new_bpts.end()) { all_found = false; break; }
                  pts[k] = it->second;
                }
                if (!all_found) continue;
                if (!old_params->ContainsEntityFace(sf.facet, pts)) {
                  ++total_fail;
                  const bool is_aff = ref.Affine().count(sf.facet) != 0;
                  const auto& rf = ref.Get(sf.facet);
                  const Point r1{rf.v[1].p.x - rf.v[0].p.x, rf.v[1].p.y - rf.v[0].p.y, rf.v[1].p.z - rf.v[0].p.z};
                  const Point r2{rf.v[2].p.x - rf.v[0].p.x, rf.v[2].p.y - rf.v[0].p.y, rf.v[2].p.z - rf.v[0].p.z};
                  const Point rn{r1.y * r2.z - r1.z * r2.y, r1.z * r2.x - r1.x * r2.z, r1.x * r2.y - r1.y * r2.x};
                  const double rn_l = std::hypot(rn.x, rn.y, rn.z);
                  // Pre-BindNewPoint triangle coordinates directly from volumetric mesh (bdy_pts).
                  std::array<Point, 3> pre_p{};
                  double tri_shift = 0.0;
                  for (unsigned k = 0; k < 3; ++k) {
                    const auto pit = bdy_pts.find(sf.v[k]);
                    pre_p[k] = (pit != bdy_pts.end()) ? pit->second.first : pts[k].node.p;
                    const double sh = std::hypot(pts[k].node.p.x - pre_p[k].x, pts[k].node.p.y - pre_p[k].y,
                                                 pts[k].node.p.z - pre_p[k].z);
                    tri_shift = std::max(tri_shift, sh);
                  }
                  max_bind_shift = std::max(max_bind_shift, tri_shift);
                  const Point pe1{pre_p[1].x - pre_p[0].x, pre_p[1].y - pre_p[0].y, pre_p[1].z - pre_p[0].z};
                  const Point pe2{pre_p[2].x - pre_p[0].x, pre_p[2].y - pre_p[0].y, pre_p[2].z - pre_p[0].z};
                  const Point ptn{pe1.y * pe2.z - pe1.z * pe2.y, pe1.z * pe2.x - pe1.x * pe2.z,
                                  pe1.x * pe2.y - pe1.y * pe2.x};
                  const double ptn_l = std::hypot(ptn.x, ptn.y, ptn.z);
                  const double dot_pre = (ptn_l > 0.0 && rn_l > 0.0)
                                             ? (ptn.x * rn.x + ptn.y * rn.y + ptn.z * rn.z) / (ptn_l * rn_l)
                                             : 0.0;
                  if (is_aff) {
                    ++aff_fail;
                    if (dot_pre > 0.5 && ptn_l > 1e-12) ++aff_pre_ok;
                    else ++aff_pre_bad;
                  } else {
                    ++cad_fail;
                  }
                  if (n_printed < 5 || !is_aff) {
                    ++n_printed;
                    const auto ent = old_params->Entity(sf.facet);
                    int cf = -1;
                    if (cad_att) {
                      const auto fit = cad_att->facet_to_cad_face.find(sf.facet);
                      if (fit != cad_att->facet_to_cad_face.end()) cf = fit->second;
                    }
                    const Point e1{pts[1].node.p.x - pts[0].node.p.x, pts[1].node.p.y - pts[0].node.p.y,
                                   pts[1].node.p.z - pts[0].node.p.z};
                    const Point e2{pts[2].node.p.x - pts[0].node.p.x, pts[2].node.p.y - pts[0].node.p.y,
                                   pts[2].node.p.z - pts[0].node.p.z};
                    const Point tn{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
                    const double tn_l = std::hypot(tn.x, tn.y, tn.z);
                    const double dot_tr = (tn_l > 0 && rn_l > 0)
                                              ? (tn.x * rn.x + tn.y * rn.y + tn.z * rn.z) / (tn_l * rn_l)
                                              : 0.0;
                    std::cout << std::setprecision(10)
                              << "CAD8A_PARAM_REFRESH_FAIL #" << n_printed << " marker=" << rf.marker
                              << " facet=" << sf.facet << " entity=(" << std::get<0>(ent) << "," << std::get<1>(ent)
                              << "," << std::get<2>(ent) << ") is_aff=" << (is_aff ? 1 : 0) << " cad_face=" << cf
                              << " dot_pre=" << dot_pre << " ptn_len=" << ptn_l
                              << " dot_post=" << dot_tr << " tn_len=" << tn_l << " bind_shift=" << tri_shift;
                    for (unsigned k = 0; k < 3; ++k) {
                      const auto& bp = pts[k];
                      const bool is_cad = SU2NativeGeometry::IsCADBinding(bp.binding);
                      const double sh = std::hypot(bp.node.p.x - pre_p[k].x, bp.node.p.y - pre_p[k].y,
                                                   bp.node.p.z - pre_p[k].z);
                      std::cout << " v" << k << "=" << bp.node.id << "[cad=" << (is_cad ? 1 : 0)
                                << ",dim=" << bp.binding.dimension << ",feat=" << bp.binding.feature
                                << ",sh=" << sh << "]";
                    }
                    std::cout << std::endl;
                  }
                }
              }
              std::cout << "CAD8A_PARAM_REFRESH_FAIL_TOTAL count=" << total_fail
                        << " aff_fail=" << aff_fail << " cad_fail=" << cad_fail
                        << " aff_pre_ok=" << aff_pre_ok << " aff_pre_bad=" << aff_pre_bad
                        << " max_bind_shift=" << max_bind_shift
                        << " err=" << std::quoted(e.what()) << std::endl;
            }
            throw;
          }
        };
        auto next_params = build_next_params();
        for (auto& [cid, row] : working) {
          auto& v = row.cell.v;
          bool moved = false;
          for (auto& node : v) {
            const auto it = new_bpts.find(node.id);
            if (it == new_bpts.end()) continue;
            const auto& p = it->second.node.p;
            moved |= node.p.x != p.x || node.p.y != p.y || node.p.z != p.z;
            node.p = p;
          }
          if (moved && SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) <= 0)
            throw std::invalid_argument("BL boundary refresh invalidated cell " + std::to_string(cid));
        }
        preparation.pending->state.original = preparation.pending->state.original->WithParameterState(std::move(next_params));
        pr_ok_local = 1;
        pr_snapped_local = 1;
        t_param = workers.seconds() - t_pr;
        if (workers.rank == 0)
          std::cout << "NATIVE3D_LOCAL_BL param_refresh_ok missing=" << missing_bpts.size()
                    << " hint_faces=" << hint_patch.surface.size()
                    << " seconds=" << t_param << std::endl;
      } catch (const std::exception& e) {
        if (workers.rank == 0)
          std::cout << "NATIVE3D_LOCAL_BL param_refresh_warning=" << std::quoted(e.what()) << std::endl;
      }
      // P1.8: Collective agreement on boundary parameter refresh; never publish a partially updated state.
      const int pr_ok_glob = (workers.size > 1)
                                 ? int(CPassiveComm::Allreduce(uint64_t(pr_ok_local), CPassiveComm::Op::SUM, workers.comm))
                                 : pr_ok_local;
      if (cad2_diag_on) {
        const int pr_snap_glob = (workers.size > 1)
                                     ? int(CPassiveComm::Allreduce(uint64_t(pr_snapped_local), CPassiveComm::Op::SUM, workers.comm))
                                     : pr_snapped_local;
        if (workers.rank == 0)
          std::cout << "NATIVE3D_CAD2_PARAM_RANKS ok=" << pr_ok_glob << "/" << workers.size
                    << " snapped=" << pr_snap_glob << "/" << workers.size << std::endl;
      }
      if (pr_ok_glob != workers.size) {
        trial.detail = "Mode S BL boundary parameter refresh failed on " +
                       std::to_string(workers.size - pr_ok_glob) + "/" + std::to_string(workers.size) + " workers.";
        return false;
      }
    }
    cad2_dump_stage("POST_PARAM_REFRESH", cad2_diag_on ? &cad2_pre_snap_pts : nullptr, /*write_vtu=*/true);

    if (std::getenv("SU2_NATIVE_BL15C_DIAG")) {
      // C3 (realized): deduplicated global non-BL outer volume vertex counts across the exact same 7 spatial regions.
      std::unordered_set<Id> bl_vids;
      for (const auto& [cid, row] : working) {
        if (!protection.IsProtectedCell(cid)) continue;
        for (unsigned k = 0; k < 4; ++k) bl_vids.insert(row.cell.v[k].id);
      }
      // Note: outer_skin vertices sit on both BL and outer cells; exclude all BL-cell vertices so BL + Outer = Total.
      struct VRec { uint64_t id; int32_t reg; int32_t prov; };
      auto classify_vol = [](double x, double y, double z) -> int32_t {
        const double r = std::sqrt(x * x + y * y + z * z);
        if (r > 3.0) return 0;
        if (y < 0.002) return 1;
        const double yb = y / 1.1963;
        const double c = 0.8059 + (0.4510 - 0.8059) * std::clamp(yb, 0.0, 1.0);
        const double x_le = y * 0.5773502691896257;
        const double xc = (x - x_le) / std::max(c, 1e-12);
        const bool in_wing_xy = (yb <= 1.04 && xc >= -0.05 && xc <= 1.05);
        if (in_wing_xy && std::abs(z) <= 0.06) return 2;
        if (yb <= 1.05 && z > 0.06 && z <= 0.45 && xc >= 0.05 && xc <= 0.80) return 4;
        if (yb <= 1.15 && xc > 1.05 && x < 2.5 && std::abs(z) <= 0.20) return 5;
        if (r <= 1.8 && yb <= 1.3 && std::abs(z) <= 0.5) return 3;
        return 6;
      };
      std::unordered_map<Id, VRec> loc_outer;
      for (const auto& [cid, row] : working) {
        if (protection.IsProtectedCell(cid)) continue;
        for (unsigned k = 0; k < 4; ++k) {
          const auto& pt = row.cell.v[k];
          if (bl_vids.count(pt.id)) continue;
          if (!loc_outer.count(pt.id))
            loc_outer.emplace(pt.id, VRec{uint64_t(pt.id), classify_vol(pt.p.x, pt.p.y, pt.p.z), 0});
        }
      }
      // Also gather all BL vertex IDs across ranks so rank-border outer-skin vertices are cleanly excluded everywhere!
      std::vector<uint64_t> loc_bl_ids(bl_vids.begin(), bl_vids.end());
      std::vector<VRec> loc_vec;
      loc_vec.reserve(loc_outer.size());
      for (const auto& [id, rec] : loc_outer) loc_vec.push_back(rec);
#ifdef HAVE_MPI
      int nb_loc = int(loc_bl_ids.size());
      std::vector<int> bcnt(workers.size, 0), bdisp(workers.size, 0);
      MPI_Gather(&nb_loc, 1, MPI_INT, bcnt.data(), 1, MPI_INT, 0, workers.comm);
      int btot = 0;
      if (workers.rank == 0) for (int r = 0; r < workers.size; ++r) { bdisp[r] = btot; btot += bcnt[r]; }
      std::vector<uint64_t> all_bl_ids(workers.rank == 0 ? size_t(btot) : 0);
      MPI_Gatherv(loc_bl_ids.data(), nb_loc, MPI_UINT64_T, all_bl_ids.data(), bcnt.data(), bdisp.data(),
                  MPI_UINT64_T, 0, workers.comm);

      int no_loc = int(loc_vec.size() * sizeof(VRec));
      std::vector<int> ocnt(workers.size, 0), odisp(workers.size, 0);
      MPI_Gather(&no_loc, 1, MPI_INT, ocnt.data(), 1, MPI_INT, 0, workers.comm);
      int otot = 0;
      if (workers.rank == 0) for (int r = 0; r < workers.size; ++r) { odisp[r] = otot; otot += ocnt[r]; }
      std::vector<VRec> all_outer(workers.rank == 0 ? size_t(otot) / sizeof(VRec) : 0);
      MPI_Gatherv(loc_vec.data(), no_loc, MPI_BYTE, all_outer.data(), ocnt.data(), odisp.data(),
                  MPI_BYTE, 0, workers.comm);
      if (workers.rank == 0) {
        std::unordered_set<uint64_t> glob_bl(all_bl_ids.begin(), all_bl_ids.end());
        std::unordered_set<uint64_t> seen_out;
        std::array<size_t, 7> cnt_reg{};
        for (const auto& rec : all_outer) {
          if (glob_bl.count(rec.id)) continue;
          if (seen_out.insert(rec.id).second) ++cnt_reg[rec.reg];
        }
        std::cout << "BL15C_C3_REAL glob_bl=" << glob_bl.size() << " glob_outer=" << seen_out.size()
                  << " Farfield=" << cnt_reg[0] << " Symmetry=" << cnt_reg[1] << " BLTrans=" << cnt_reg[2]
                  << " NearField=" << cnt_reg[3] << " VolShock=" << cnt_reg[4] << " Wake=" << cnt_reg[5]
                  << " RestVol=" << cnt_reg[6] << std::endl;
      }
#endif
    }
    const auto audit = bl::VerifyBLFirstHeights(workers, working, wall, specs, protection, h_tol, &frame);
    if (workers.rank == 0) {
      double h0_min_loc = 1e30, h0_max_loc = 0.0;
      for (double hv : frame.h0_loc) { h0_min_loc = std::min(h0_min_loc, hv); h0_max_loc = std::max(h0_max_loc, hv); }
      std::cout << "NATIVE3D_LOCAL_BL stage=" << (stats.normalization_stages - 1)
                << " already_bl=" << already_has_bl
                << " strip_reextrude=" << (already_has_bl ? 1 : 0)
                << " base_source=" << base_source
                << " h0_range=[" << h0_min_loc << ", " << h0_max_loc << "]"
                << " wing_faces_before=" << wing_faces_before
                << " wing_faces_after=" << wall.triangles.size()
                << " wing_pts_after=" << wall.vertex_ids.size()
                << " proj_alpha=" << proj_alpha
                << " proj_alpha_outer=" << proj_alpha_outer
                << " proj_p1=" << proj_p1_hits << " proj_fb=" << proj_fb_hits << " proj_col=" << proj_col_hits
                << " layers=" << layers_built << " bl_tets=" << bl_tets_built << " exact_bl_pts=" << exact_bl_pts
                << " max_T=" << max_T_built
                << " h8_splits=" << h8_splits << " h8_collapses=" << h8_collapses
                << " h8_swaps=" << h8_swaps << " h8_moves=" << h8_moves
                << " h9_passed=" << audit.passed << " h9_faces=" << audit.total_wall_faces
                << " h9_failed=" << audit.failed_faces << " h9_ratio=[" << audit.min_ratio << ", "
                << audit.max_ratio << "]"
                << " t_proj=" << t_proj << " t_pre_bl=" << t_pre_bl
                << " t_extrude=" << t_extrude << " t_h8=" << t_h8 << " t_param=" << t_param
                << " seconds=" << (workers.seconds() - t0) << std::endl;
    }
    const bool cad_ok = CertifyCADSurface(mesh, trial, preparation);
    if (!audit.passed) {
      trial.detail = "Mode S BL H9 first-row height audit failed (" + std::to_string(audit.failed_faces) + " faces).";
      return false;
    }
    if (!cad_ok) return false;
    stats.phases[8] += workers.seconds() - t0;
    return true;
  }

  struct CADWallInput {
    std::vector<std::array<Point, 3>> triangles;
    std::vector<double> tolerances;
    std::map<int,double> faces;
    std::set<int> active;
    double global_tol = 0;
  };
  struct CADPanelKey {
    SU2NativeLocal3D::SurfaceFaceKey ids;
    int owner;
  };

  CADWallInput CollectCADWall(const WorkerMesh& mesh, WorkerTrial& trial, const ReferencePreparation& preparation,
                              std::vector<CADPanelKey>* keys = nullptr) {
    auto& workers = trial.workers;
    const auto& state = preparation.pending->state;
    const auto* params = state.original ? state.original->Parameters() : nullptr;
    const auto cad_att = params ? params->CADAttachment() : nullptr;
    CADWallInput input;
    input.global_tol = active_marker_tolerance ? active_marker_tolerance->Strict()
                                                      : SU2_TYPE::GetValue(config.GetAdap_Hausd());
    const auto global_tol = input.global_tol;
    auto tolerance = [&](int marker) {
      return active_marker_tolerance ? active_marker_tolerance->Marker(marker) : global_tol;
    };
    struct PublishedTriRec {
      std::array<Point, 3> pts;
      int marker;
    };
    std::vector<PublishedTriRec> local;
    std::vector<CADPanelKey> local_keys;
    std::set<int> expected_markers, mapped_markers;
    CLocalFailure failure;
    try {
      if (!cad_att || !cad_att->model) throw std::runtime_error("CAD Hausdorff INCOMPLETE (missing CAD model).");
      for (const auto& facet : state.facets) {
        const int mk = facet.marker;
        if (cad_att->planar_markers.count(mk) || cad_att->excluded_markers.count(mk)) continue;
        expected_markers.insert(mk);
        const auto it = cad_att->facet_to_cad_face.find(facet.id);
        if (it == cad_att->facet_to_cad_face.end() || it->second < 0) continue;
        const int face = it->second;
        if (size_t(face) >= cad_att->model->NumFaces())
          throw std::runtime_error("CAD Hausdorff INCOMPLETE (unknown STEP face).");
        mapped_markers.insert(mk);
        input.active.insert(face);
        const double tol = tolerance(mk);
        const auto inserted = input.faces.emplace(face, tol);
        if (!inserted.second) inserted.first->second = std::min(inserted.first->second, tol);
      }
      if (expected_markers.empty() || mapped_markers != expected_markers)
        throw std::runtime_error("CAD Hausdorff INCOMPLETE (wall without STEP support).");
      static constexpr unsigned kFidx[4][3]{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}};
      for (const auto& [cid, row] : mesh.working) {
        const auto& v = row.cell.v;
        for (unsigned f = 0; f < 4; ++f) {
          if (!row.physical[f].present) continue;
          const Id fid = row.physical[f].facet;
          const int mk = state.original->Get(fid).marker;
          if (cad_att->planar_markers.count(mk) || cad_att->excluded_markers.count(mk)) continue;
          unsigned a = kFidx[f][0], b = kFidx[f][1], c = kFidx[f][2];
          if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) < 0)) std::swap(b, c);
          if (keys) {
            // Use the construction orientation, as in OrientedFace and the saved BL base.
            std::swap(b,c);
            local_keys.push_back({{v[a].id, v[b].id, v[c].id}, workers.rank});
          }
          local.push_back({{v[a].p, v[b].p, v[c].p}, mk});
        }
      }
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    if (const auto elected = workers.elect(failure); elected.any) throw elected;

    auto& wall_tris = input.triangles;
    auto& tri_tols = input.tolerances;
    try {
      const auto all = workers.size > 1 ? CPassiveComm::Allgatherv(local, nullptr, workers.comm) : std::move(local);
      if (keys) {
        *keys = workers.size > 1 ? CPassiveComm::Allgatherv(local_keys, nullptr, workers.comm) : std::move(local_keys);
        if (keys->size() != all.size()) throw std::runtime_error("Mismatched CAD panel keys.");
      }
      wall_tris.reserve(all.size());
      tri_tols.reserve(all.size());
      for (const auto& rec : all) {
        expected_markers.erase(rec.marker);
        wall_tris.push_back(rec.pts);
        tri_tols.push_back(tolerance(rec.marker));
      }
      if (!expected_markers.empty())
        throw std::runtime_error("CAD Hausdorff INCOMPLETE (wall missing from output surface).");
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    if (const auto elected = workers.elect(failure); elected.any) throw elected;

    return input;
  }

  // Move all three vertex stars together before evaluating candidates. Face indices expire at the first edit.
  SU2NativeLocal3D::CADWallTargets LocateCADDefects(WorkerMesh& mesh, WorkerTrial& trial,
                                                  const ReferencePreparation& preparation,
                                                  SU2NativeLocal3D::MemoryBudget& budget) {
    namespace core = SU2NativeLocal3D;
    auto& workers = trial.workers;
    const auto start = control.timings ? workers.seconds() : 0.;
    const auto& attachment = preparation.pending->state.original->Parameters()->CADAttachment();
    core::CADWallTargets targets;
    targets.model = attachment->model.get();
    std::vector<core::SurfaceEdge> links;
    {
      std::vector<CADPanelKey> keys;
      auto input = CollectCADWall(mesh,trial,preparation,&keys);
      const auto samples = targets.model->SampleWall(input.triangles,input.tolerances,input.global_tol,input.faces,
                                                     core::CADChordRequests
#ifdef HAVE_MPI
                                                     ,workers.comm
#endif
                                                     );
      if (workers.maximum(int(samples.truncated || samples.forward.size()!=keys.size()))) return {};
      const auto total = workers.reduce<uint64_t>(samples.inverse.size(), CPassiveComm::Op::SUM);
      if (total > core::CADChordRequests) return {};
      const auto gaps = workers.size > 1 ? CPassiveComm::Allgatherv(samples.inverse, nullptr, workers.comm)
                                         : samples.inverse;
      const auto panel = [&](size_t i) -> std::vector<core::CADWallTargets::Sample>& {
        auto key = keys.at(i).ids;
        std::sort(key.begin(),key.end());
        auto entry = targets.panels.try_emplace(key);
        if (entry.second && keys[i].owner == workers.rank) {
          links.push_back({key[0],key[1]});
          links.push_back({key[0],key[2]});
        }
        return entry.first->second;
      };
      for (size_t i=0; i<keys.size(); ++i)
        if (samples.forward[i]>input.tolerances[i]) {
          panel(i);
          if (targets.panels.size()>core::CADChordRequests/2) return {};
        }
      for (const auto& g : gaps) panel(g.triangle).push_back({g.point,g.tolerance});
      if (targets.panels.size()>core::CADChordRequests/2) return {};
      targets.faces=std::move(input.faces);
      if (control.timings && !workers.rank)
        std::cout << "NATIVE3D_CAD_TARGETS panels=" << targets.panels.size() << " inverse=" << gaps.size()
                  << " seconds=" << workers.seconds()-start << std::endl;
    }
    if (!targets.panels.empty() && workers.size>1) {
      core::ShiftStats moves;
      core::FocusCADChords(workers,mesh.working,budget,links,moves,control.timings);
    }
    return targets;
  }

  // Check all walls on the final worker mesh, including coordinates changed by BL refresh.
  bool CertifyCADSurface(const WorkerMesh& mesh, WorkerTrial& trial, const ReferencePreparation& preparation) {
    auto& workers = trial.workers;
    const auto& state = preparation.pending->state;
    const auto* params = state.original ? state.original->Parameters() : nullptr;
    const auto cad_att = params ? params->CADAttachment() : nullptr;
    if (!CADRequested() && !cad_att) return true;
    const double t_cert0 = workers.seconds();
    const auto input = CollectCADWall(mesh,trial,preparation);
    const auto global_tol = input.global_tol;
    const auto& cad = *cad_att->model;
    const auto cert = cad.CertifyHausdorff(input.triangles, input.tolerances, global_tol, 0.0, &input.active, &input.faces
#ifdef HAVE_MPI
                                           , workers.comm
#endif
                                           );
    const char* verdict_str =
        cert.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Passed
            ? "PASSED"
            : (cert.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated ? "VIOLATED" : "INCOMPLETE");
    if (workers.rank == 0 && (UseModeSBL() || control.timings)) {
      std::cout << "CAD3E_HAUSDORFF_CERT verdict=" << verdict_str
                << " passed=" << (cert.within_tolerance ? 1 : 0)
                << " m2s_max=" << cert.mesh_to_cad_max << " m2s_p99=" << cert.mesh_to_cad_p99
                << " s2m_sampled_max=" << cert.cad_to_mesh_sampled_max
                << " s2m_sample_plus_deflection=" << cert.cad_to_mesh_max
                << " s2m_p99=" << cert.cad_to_mesh_p99
                << " bidir_max=" << cert.bidirectional_max
                << " ref_deflection=" << cert.ref_deflection
                << " tol=" << global_tol
                << " m2s_tris=" << cert.mesh_triangles_checked << " m2s_fail=" << cert.mesh_exceeding_tol
                << " s2m_samples=" << cert.cad_ref_samples_checked << " s2m_fail=" << cert.cad_exceeding_tol
                << " m2s_unproven=" << cert.unproven_mesh_triangles << " s2m_unproven=" << cert.unproven_cad_cells
                << " continuous_tiles=" << cert.continuous_tiles << " initial_open_mesh=" << cert.initial_open_mesh
                << " initial_open_cad=" << cert.initial_open_cad << " initial_depth_exh=" << cert.initial_depth_exhausted
                << " faces_cov=" << cert.covered_cad_faces << "/" << cert.expected_cad_faces
                << " occt_exc=" << cert.occt_exceptions << " depth_exh=" << cert.depth_exhausted_cells
                << " failed_proj=" << cert.failed_projections
                << " seconds=" << (workers.seconds() - t_cert0) << std::endl;
      for (size_t wi = 0; wi < cert.worst_m2s.size(); ++wi) {
        const auto& w = cert.worst_m2s[wi];
        std::cout << "CAD4B_M2S_WORST idx=" << wi << " dist=" << w.dist << " tol=" << w.tol
                  << " face=" << w.face_id << " proj_type=" << int(w.proj_type)
                  << " xyz=(" << w.p.x << "," << w.p.y << "," << w.p.z << ")" << std::endl;
      }
      for (size_t wi = 0; wi < cert.worst_s2m.size(); ++wi) {
        const auto& w = cert.worst_s2m[wi];
        std::cout << "CAD4B_S2M_WORST idx=" << wi << " dist=" << w.dist << " tol=" << w.tol
                  << " face=" << w.face_id << " xyz=(" << w.p.x << "," << w.p.y << "," << w.p.z << ")" << std::endl;
      }
    }
    if (cert.verdict != SU2NativeCAD::CADHausdorffCertificate::Verdict::Passed) {
      trial.detail = std::string("CAD Hausdorff certification ") + verdict_str +
                     " (m2s_fail=" + std::to_string(cert.mesh_exceeding_tol) +
                     ", s2m_fail=" + std::to_string(cert.cad_exceeding_tol) +
                     ", m2s_unproven=" + std::to_string(cert.unproven_mesh_triangles) +
                     ", s2m_unproven=" + std::to_string(cert.unproven_cad_cells) +
                     ", bidir_max=" + std::to_string(cert.bidirectional_max) +
                     ", faces_cov=" + std::to_string(cert.covered_cad_faces) + "/" +
                     std::to_string(cert.expected_cad_faces) + ").";
    }
    if (UseModeSBL()) {
      const auto ps = cad.ProfileStats();
      const uint64_t tot_hits = workers.reduce<uint64_t>(ps.cache_hits, CPassiveComm::Op::SUM);
      const uint64_t tot_misses = workers.reduce<uint64_t>(ps.cache_misses, CPassiveComm::Op::SUM);
      const double hit_rate = (tot_hits + tot_misses) > 0
                                  ? (100.0 * double(tot_hits) / double(tot_hits + tot_misses))
                                  : 0.0;
      const uint64_t tot_pl = workers.reduce<uint64_t>(ps.proj_local_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_rn = workers.reduce<uint64_t>(ps.ref_normal_bypass, CPassiveComm::Op::SUM);
      const uint64_t tot_l0 = workers.reduce<uint64_t>(ps.l0_accept, CPassiveComm::Op::SUM);
      const uint64_t tot_l0b = workers.reduce<uint64_t>(ps.l0b_global_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_l1 = workers.reduce<uint64_t>(ps.l1_ring_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_l2 = workers.reduce<uint64_t>(ps.l2_ring_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_d1 = workers.reduce<uint64_t>(ps.dim1_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_d0 = workers.reduce<uint64_t>(ps.dim0_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_p2f = workers.reduce<uint64_t>(ps.proj_to_face_calls, CPassiveComm::Op::SUM);
      const uint64_t tot_ef = workers.reduce<uint64_t>(ps.eval_face_calls, CPassiveComm::Op::SUM);
      const double max_tl0 = workers.reduce<double>(ps.t_l0, CPassiveComm::Op::MAX);
      const double max_tl0b = workers.reduce<double>(ps.t_l0b, CPassiveComm::Op::MAX);
      const double max_tl1 = workers.reduce<double>(ps.t_l1, CPassiveComm::Op::MAX);
      const double max_tl2 = workers.reduce<double>(ps.t_l2, CPassiveComm::Op::MAX);
      const double max_td10 = workers.reduce<double>(ps.t_dim10, CPassiveComm::Op::MAX);
      const double max_tp2f = workers.reduce<double>(ps.t_proj_to_face, CPassiveComm::Op::MAX);
      if (workers.rank == 0) {
        std::cout << "CAD3F_CACHE_STATS hits=" << tot_hits << " misses=" << tot_misses
                  << " hit_rate_pct=" << hit_rate << std::endl;
        std::cout << "CAD4C_OCCT_PROFILE proj_local=" << tot_pl << " ref_normal_bypass=" << tot_rn
                  << " l0_accept=" << tot_l0 << " l0b_global=" << tot_l0b
                  << " l1_ring=" << tot_l1 << " l2_ring=" << tot_l2
                  << " dim1=" << tot_d1 << " dim0=" << tot_d0
                  << " proj_to_face=" << tot_p2f << " eval_face=" << tot_ef
                  << " max_t_l0=" << max_tl0 << " max_t_l0b=" << max_tl0b
                  << " max_t_l1=" << max_tl1 << " max_t_l2=" << max_tl2
                  << " max_t_dim10=" << max_td10 << " max_t_p2f=" << max_tp2f << std::endl;
      }
    }
    return cert.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Passed;
  }

  LocalCoreOutcome RunLocalCore(WorkerMesh& mesh, WorkerTrial& trial, ReferencePreparation& preparation,
                               bool enable_surface, double surface_collapse_min_cos = -2.0,
                               bool enable_surface_swap = false, double min_euclidean_tet_ratio = 0.0,
                               SU2NativeLocal3D::CADWallStage cad_wall = SU2NativeLocal3D::CADWallStage::Off) {
    namespace core = SU2NativeLocal3D;
    SU2NativeTiming3D::PhaseScope phase(SU2NativeTiming3D::Phase::Construction);
    SU2NativeTiming3D::Scope topology(SU2NativeTiming3D::Operation::Topology);
    auto& workers = trial.workers;
    auto& working = mesh.working;
    auto& kernel = trial.kernel;
    const auto surface = enable_surface ? BeginLocalSurface(preparation, working, trial) : nullptr;
    if (control.timings && config.GetAdap_Native_Local_Surface() && !surface)
      std::cout << "NATIVE3D_LOCAL_SURFACE rank=" << workers.rank << " applicable=0" << std::endl;
    Id point_base = 0, cell_base = 0;
    const auto visit = [&](const Cell& cell) {
      cell_base = std::max(cell_base, cell.id);
      for (const auto& point : cell.v) point_base = std::max(point_base, point.id);
    };
    for (const auto& entry : working) visit(entry.second.cell);
    for (const auto& donor : *mesh.worker_source) visit(donor.cell);
    const auto input_point_base = workers.reduce<uint64_t>(point_base, CPassiveComm::Op::MAX);
    core::IdSequence point_ids(input_point_base, workers.rank, workers.size);
    core::IdSequence cell_ids(workers.reduce<uint64_t>(cell_base, CPassiveComm::Op::MAX), workers.rank, workers.size);

    constexpr size_t owned_row_bytes = sizeof(Owned::value_type) + 4 * sizeof(void*);
    core::MemoryBudget budget{kernel.memory_ceiling, kernel.caller_bytes, owned_row_bytes};
    // Patch repair (ZR1 2.2, ZR2 2.2): with ADAP_NATIVE_LOCAL_PATCH (by default the value of ADAP_NATIVE_LOCAL_SURFACE)
    // and ordinary mode S only, agreed by every rank. The configuration and the lab probe value (the same environment
    // on every rank) are tested before the reduction, so a probe run or a run without the key adds no collective.
    const bool patch_enabled =
        config.GetAdap_Native_Local_Patch() && core::FP3Probe() == core::CollapseProbe::None &&
        workers.reduce<int>(surface ? 1 : 0, CPassiveComm::Op::MIN) == 1;
    // With more ranks and patches (ZR1 2.3): Lower/Higher shift pairs reach the cells at the earlier borders, and a
    // last pass repairs patches after the last shift.
    const unsigned passes = workers.size == 1 ? 1 : patch_enabled ? core::PatchPassCount : core::PassCount;
    // QC1: with patches and more ranks, focus shifts after the patch-only pass and one closure pass after them.
    const bool closure = patch_enabled && workers.size > 1;
    const unsigned last = closure ? passes + 1 : passes;
    // From the focus shifts to the end of the closure pass the refused-region memo is charged at its bound as caller
    // storage (QC1 2.4); the charge is removed again when this call ends.
    const size_t memo_bound = transfer_memory::Mul(core::PatchMemoEntries, core::PatchMemoEntryBytes);
    struct MemoCharge {
      size_t& caller;
      size_t bytes = 0;
      void Add(size_t amount) {
        caller = transfer_memory::Add(caller, amount);
        bytes = amount;
      }
      ~MemoCharge() { caller -= bytes; }
    } memo_charge{kernel.caller_bytes};
    std::optional<std::unordered_set<uint64_t>> patch_memo;  // refused regions of this call only (ZR1 2.8)
    if (patch_enabled) patch_memo.emplace();
    const bool report = control.timings;
    const auto stage = stats.normalization_stages - 1;
    double exchange_seconds = 0;
    core::BorderMeeting previous;
    core::CoreOptions options;
    if (cad_wall != core::CADWallStage::Off && (!surface || !surface->HasCAD())) cad_wall = core::CADWallStage::Off;
    if (surface) {
      options.surface_splits = true;
      options.wall_collapses = true;
      options.surface_collapses = true;
      options.distance_error_cut = true;
      options.outward_collapses = true;
      options.cap_repair = true;
      options.surface_collapse_min_cos = surface_collapse_min_cos;
      bool swap_on = enable_surface_swap;
      if (const char* env_swap = std::getenv("SU2_NATIVE_SURFACE_SWAP")) {
        if (std::string(env_swap) == "1") swap_on = true;
        else if (std::string(env_swap) == "0") swap_on = false;
      }
      options.enable_surface_swap = swap_on;
      options.surface_hausd_aniso = config.GetAdap_Hausd_Aniso();
      options.surface_geom_angle_deg = SU2_TYPE::GetValue(config.GetAdap_Geom_Angle());
      options.min_euclidean_tet_ratio = min_euclidean_tet_ratio;
    }
    options.patch_repair = patch_enabled;
    options.skip_legacy_patch_optimizer = CADRequested();
    if (patch_enabled) options.patch_memo = &*patch_memo;
    const bool staged = cad_wall == core::CADWallStage::Adapt ||
                        (passes == 1 && cad_wall == core::CADWallStage::Close);
    const bool resolve = cad_wall == core::CADWallStage::Close;
    for (unsigned pass = staged ? 0 : 1; pass <= last + unsigned(resolve); ++pass) {
      const bool directed = pass > last;
      const bool early = staged && pass <= 1;
      core::CADWallTargets targets;
      if (directed) {
        budget.caller_bytes = transfer_memory::Add(kernel.caller_bytes, surface->ResidentBytes());
        targets = LocateCADDefects(mesh, trial, preparation, budget);
        if (targets.panels.empty()) break;
      }
      MemoCharge chord_charge{kernel.caller_bytes};
      std::vector<core::SurfaceEdge> chord_border;
      if (directed)
        chord_charge.Add(transfer_memory::Add(transfer_memory::Mul(core::CADChordRequests, sizeof(core::CADWallTargets::Sample) * 2),
                                             transfer_memory::Mul(targets.panels.size(), 128),
                                             transfer_memory::Mul(targets.faces.size(), 64)));
      if (early) chord_charge.Add(transfer_memory::Mul(core::CADChordRequests, sizeof(core::SurfaceEdge)));
      const double begin = report ? workers.seconds() : 0;
      // Pass 1 skips the patches (the border moves after it); the passes after the last standard shift run only the
      // patches, and the closure pass (QC1) adds the quality sweep and the closure rules.
      options.patch_skip = patch_enabled && passes > 1 && pass == 1;
      options.patch_only = patch_enabled && passes > core::PassCount && pass >= passes;
      options.closure = closure && pass == last;
      options.surface_rungs = closure;  // QC1 2.5: surface flips and moves in every pass that runs patches
      // PORT1A (PORT1 plan 2.0): the closure pass splits the closed local rings of long edges before its quality sweep.
      options.port1_split = options.closure;
      // SURF1A: the closure pass flips the long surface edges before those splits.
      options.surface_flips = options.closure;
      options.cad_wall = pass < last && cad_wall == core::CADWallStage::Close ? core::CADWallStage::Adapt : cad_wall;
      // The patch window is admitted at its peak together with the pass (ZR1 2.4).
      const bool needs_patch =
          (options.patch_repair && !options.patch_skip) || options.cad_wall != core::CADWallStage::Off;
      const size_t patch_bytes = needs_patch ? core::Mesh::PatchReserveBytes() : 0;
      if (surface) budget.caller_bytes = transfer_memory::Add(kernel.caller_bytes, surface->ResidentBytes());
      auto meeting = core::MeetBorderPoints(workers, working, budget, previous.Bytes(), report);
      const auto held = transfer_memory::Add(kernel.caller_bytes, previous.Bytes(), meeting.Bytes());
      std::optional<core::RemoteSurface> remote;
      const auto print_contact = [&](const auto& fields) noexcept {
        try {
          std::ostringstream out;
          out << "NATIVE3D_LOCAL_CONTACT rank=" << workers.rank << " stage=" << stage << " pass=" << pass;
          fields(out);
          std::cout << out.str() << '\n' << std::flush;
        } catch (...) {}
      };
      if (options.outward_collapses && workers.size > 1) {
        const auto caller = transfer_memory::Add(held, OwnedStorageBytes(working), surface->ResidentBytes());
        remote.emplace(core::GatherRemoteSurface(workers, working, core::SurfaceContactMargin(surface->Tolerance()),
                                                budget, caller, report, patch_enabled || early || directed));
        if (report) print_contact([&](auto& out) { core::PrintRemoteSurfaceFields(out, *remote); });
      }
      const auto screen_bytes = remote ? remote->Bytes() : 0;
      auto bytes = transfer_memory::Add(held, OwnedStorageBytes(working), core::Mesh::ArrayBytes(working.size()));
      auto cell_limit = (kernel.memory_ceiling - kernel.caller_bytes) / (owned_row_bytes + core::Mesh::BytesPerCell);
      size_t contact_bytes = 0;
      if (options.outward_collapses) {
        const auto fixed = transfer_memory::Add(held, surface->ResidentBytes(), screen_bytes, patch_bytes);
        const auto per_cell = owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true);
        const auto admission = core::AdmittedContactPass(kernel.memory_ceiling, fixed, per_cell);
        cell_limit = admission.cell_limit;
        bytes = cell_limit < working.size() ? SIZE_MAX : admission.peak_bytes;
        contact_bytes = admission.contact_bytes;
      } else if (surface) {
        bytes = transfer_memory::Add(bytes, surface->ResidentBytes(), core::Mesh::SurfaceArrayBytes(working.size(), true),
                                     patch_bytes);
        const auto reserved = transfer_memory::Add(budget.caller_bytes, patch_bytes);
        cell_limit = (kernel.memory_ceiling - std::min(kernel.memory_ceiling, reserved)) /
                     (owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true));
      }
      budget.Require(workers, bytes, "Native local core arrays exceed working-storage admission.");
      stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
      core::PassStats counts;
      counts.report = report;
      if (report) counts.sink = [this, rank = workers.rank, pass](const auto& row) { PrintLocalSweep(rank, pass, row); };
      if (report)
        counts.cap_sink = [this, rank = workers.rank, pass](const auto& row) { PrintLocalCap(rank, pass, row); };
      size_t near_printed = 0, near_left_out = 0;
      CLocalFailure local;
      // SURF1A (plans 2.2a rev 8 and 2.2b): in a closure pass with a remote set every rank meets the flip bound and the
      // flip decision exactly once each, in this order: from its flip stage, or, when it failed before it (mesh build,
      // geometry admission), from Settle after this block.
      const bool exchanges = surface && options.surface_flips && options.patch_only && remote && patch_enabled &&
                             options.outward_collapses;
      core::FlipDecision flip_decision(workers, exchanges);
      try {
        const auto build_start = report ? workers.seconds() : 0.0;
        core::Mesh pass_mesh(working, workers.size > 1, (early || directed) ? options : core::CoreOptions{});
        const auto build_seconds = report ? workers.seconds() - build_start : 0.0;
        pass_mesh.MarkBorderSurface(meeting);
        if (report) {
          try {
            if (surface)
              counts.surface_sink = [&](const auto&) {
                PrintLocalShort(pass_mesh, workers.rank, stage, pass, "c1", input_point_base);
              };
            counts.surface_near_sink = [&](char step, const std::string& row) noexcept {
              if (near_printed >= 50) {
                ++near_left_out;
                return;
              }
              try {
                std::ostringstream out;
                out << "NATIVE3D_LOCAL_NEAR rank=" << workers.rank << " stage=" << stage << " pass=" << pass
                    << " step=" << step << ' ' << row << '\n';
                std::cout << out.str() << std::flush;
                ++near_printed;
              } catch (...) {}
            };
          } catch (...) {}
        }
        if (surface) {
          const auto geometry_caller = options.outward_collapses ? held : kernel.caller_bytes;
          if (auto* active = cert::active) {
            active->core_charged_bytes = transfer_memory::Bytes(active->core);
          }
          surface->SetCallerBytes(transfer_memory::Add(geometry_caller, OwnedStorageBytes(working),
                                                      contact_bytes, screen_bytes));
          // SURF1A: the two collectives of the closure-pass flip stage (each called once by every rank).
          core::FlipExchange exchange;
          // Rev 8 (plan 2.2a), before the sweep: the bound D of the flip rules is agreed as the MAX of the ranks'
          // largest wedges (the same value on every rank). One reduction of one double; it allocates nothing, and the
          // patch step's abort covers it as the decision below.
          exchange.bound = [&](bool failed, double wedge) {
            const core::ScopedAllocationAbort allocation_abort;
            double bound = 0;
            try {
              bound = flip_decision.Bound(failed, wedge);
            } catch (const std::bad_alloc&) {
              core::AllocationAbort();
            }
            return bound;
          };
          // Plan 2.2b, after the sweep: the flip decision tells all ranks whether a flip was made (1) or failed (2)
          // anywhere; only after a flip and no failure the ranks exchange the flip cells into their remote sets, so
          // the later patch screens read them. The larger set is admitted like the pass (AdmittedContactPass) and
          // lowers the cell limit of the rest.
          exchange.exchange = [&](std::vector<SU2Native3D::Cell> made, bool failed, size_t live) {
            // From before the decision to the end of the final admission every failed allocation ends the job (the
            // patch step's abort, constructed before any allocation of the window; plan 2.2b step 3), so no rank can
            // leave the decision, the exchange or the admission elections alone.
            const core::ScopedAllocationAbort allocation_abort;
            core::FlipExchangeResult result;
            try {
              result.decision = flip_decision.Decide(failed, !made.empty());
              if (result.decision != core::FlipDecision::Flipped) return result;
              const auto per_cell =
                  owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true);
              const auto fixed_before =
                  transfer_memory::Add(held, surface->ResidentBytes(), screen_bytes, patch_bytes);
              const auto margin = core::SurfaceContactMargin(surface->Tolerance());
              result.received = core::ExtendRemoteSurface(workers, *remote, std::move(made), margin, budget,
                                                          core::ContactPassPeak(fixed_before, live, per_cell), report);
              const auto fixed = transfer_memory::Add(held, surface->ResidentBytes(), remote->Bytes(), patch_bytes);
              budget.Require(workers, core::ContactPassPeak(fixed, live, per_cell),
                             "Native local core arrays exceed working-storage admission after the flip exchange.");
              surface->SetCallerBytes(transfer_memory::Add(geometry_caller, OwnedStorageBytes(working), contact_bytes,
                                                          remote->Bytes()));
              result.cell_limit = core::AdmittedContactPass(kernel.memory_ceiling, fixed, per_cell).cell_limit;
            } catch (const std::bad_alloc&) {
              core::AllocationAbort();
            }
            return result;
          };
          if (early) {
            chord_border.reserve(core::CADChordRequests);
            pass_mesh.CADChordWork(*surface, point_ids, cell_limit, counts, remote ? &*remote : nullptr, chord_border);
          }
          if (directed)
            pass_mesh.RepairCADWall(targets,*surface,point_ids,cell_limit,counts,remote ? &*remote : nullptr);
          if (pass == 0 || directed) {
            pass_mesh.Check();
          } else {
            counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),
                                       remote ? &*remote : nullptr, exchanges ? &exchange : nullptr);
          }
          if (report && pass == passes && core::FP3Probe() == core::CollapseProbe::Core)
            pass_mesh.ReportHandoverSurface(*surface, workers.rank, stage);
          remote.reset();
          if (cert::active) {
            const auto charged = transfer_memory::Bytes(cert::active->core);
            kernel.caller_bytes = transfer_memory::Add(
                kernel.caller_bytes, charged - cert::active->core_charged_bytes);
            cert::active->core_charged_bytes = charged;
          }
          if (options.outward_collapses)
            surface->SetCallerBytes(transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(working)));
        } else {
          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts));
        }
        counts.surface_sink = {};
        counts.surface_near_sink = {};
        if (report) {
          try {
            std::ostringstream out;
            out << "NATIVE3D_LOCAL_NEAR_LEFT rank=" << workers.rank << " stage=" << stage << " pass=" << pass
                << " printed=" << near_printed << " left_out=" << near_left_out << '\n';
            std::cout << out.str() << std::flush;
          } catch (...) {}
        }
        const auto write_start = report ? workers.seconds() : 0.0;
        pass_mesh.WriteBack(working, cell_ids);
        // The first accepted cap split must reach the owned rows before any border shift (design CAP1).
        if (options.cap_repair) core::CheckCapWriteBack(working, counts.caps);
        if (report) {
          counts.seconds_build = build_seconds;
          counts.seconds_write = workers.seconds() - write_start;
        }
      } catch (const std::exception& e) {
        local.Set(2, 0, e.what());
      }
      flip_decision.Settle();  // a rank that failed before its flip stage meets the bound and the decision here
      const auto elected = workers.elect(local);
      if (report && !local.Failed()) {
        PrintLocalPass(workers.rank, pass, counts, workers.seconds() - begin, bytes);
        if (options.patch_repair) PrintLocalPatch(workers.rank, pass, counts.patch);
        if (options.port1_split) PrintLocalPort1(workers.rank, stage, pass, counts.port1);
        if (options.surface_flips) PrintLocalSurf1(workers.rank, stage, pass, counts.surface_flips);
        if (surface) {
          PrintLocalSurfacePass(workers.rank, pass, counts.surface);
          const auto scratch = counts.surface.query_scratch_max;
          std::cout << "NATIVE3D_LOCAL_SURFACE_BUDGET rank=" << workers.rank << " stage=" << stage
                    << " pass=" << pass << " overlay_peak=" << surface->PeakBytes()
                    << " pass_admitted_bytes=" << bytes << " query_scratch_max=" << scratch
                    << " conservative_sum=" << transfer_memory::Add(bytes, scratch)
                    << " ceiling=" << kernel.memory_ceiling << '\n' << std::flush;
        }
      }
      if (elected.any) throw elected;
      if (options.outward_collapses) {
        const auto caller = transfer_memory::Add(held, OwnedStorageBytes(working), surface->ResidentBytes());
        const auto checked = core::VerifyPassContact(workers, working, budget, caller, report);
        stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
        if (report) print_contact([&](auto& out) { core::PrintPassContactFields(out, checked); });
      }


      if (surface) {
        budget.maximum_bytes = std::max(budget.maximum_bytes, surface->PeakBytes());
        if (passes > 1) {
          const auto exchange_start = report ? workers.seconds() : 0;
          const auto caller_bytes = transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(working),
                                                         previous.Bytes(), meeting.Bytes());
          surface->Exchange(workers, budget, caller_bytes);
          if (report) exchange_seconds += workers.seconds() - exchange_start;
        }
        budget.caller_bytes = transfer_memory::Add(kernel.caller_bytes, surface->ResidentBytes());
        stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
      }

      if (pass == 0) {
        meeting = core::BorderMeeting{};
        if (passes > 1 && workers.maximum(chord_border.empty() ? 0 : 1)) {
          const auto start = report ? workers.seconds() : 0.;
          core::ShiftStats moves;
          core::FocusCADChords(workers, working, budget, chord_border, moves, report);
          stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
          if (report)
            std::cout << "NATIVE3D_CAD_COARSE_SHIFT rank=" << workers.rank << " sent=" << moves.sent
                      << " received=" << moves.received << " seconds=" << workers.seconds() - start << std::endl;
        }
        continue;
      }
      if (directed) break;
      if (passes > 1 && !options.patch_only) {
        // Lower after odd passes, Higher after even ones; with two passes this is today's single pair.
        const bool lower = pass % 2 == 1;
        const double shift_begin = report ? workers.seconds() : 0;
        const auto direction = lower ? core::Direction::Lower : core::Direction::Higher;
        const auto shift =
            core::ShiftBorders(workers, working, meeting, direction, budget, lower ? nullptr : &previous, report);
        stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
        if (report) PrintLocalShift(workers.rank, lower, shift, workers.seconds() - shift_begin);
        if (lower) previous.rendezvous = std::move(meeting.rendezvous);
        // A Higher shift has used the saved rendezvous; with more pairs to come it is released (ZR1-31).
        if (!lower && patch_enabled) previous = core::BorderMeeting{};
      }
      if (closure && pass == passes) {
        // QC1 2.2: pull the cells around the border points of bad cells to one rank before the closure pass. PORT1A
        // (PORT1 plan 2.1 step 1): each round also pulls the border points that end a long edge (pull_long).
        meeting = core::BorderMeeting{};
        memo_charge.Add(memo_bound);
        budget.caller_bytes = transfer_memory::Add(budget.caller_bytes, memo_bound);
        for (unsigned round = 0; round < core::FocusShiftRounds; ++round) {
          const double focus_begin = report ? workers.seconds() : 0;
          const auto focus = core::FocusBorders(workers, working, budget, report, SIZE_MAX, /*pull_long=*/true);
          stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, budget.maximum_bytes);
          if (report) PrintLocalFocus(workers.rank, stage, round, focus, workers.seconds() - focus_begin);
        }
      }
    }
    if (report) {
      const auto error = [&](const char* reason) {
        try {
          std::ostringstream out;
          out << "NATIVE3D_LOCAL_SHORT rank=" << workers.rank << " stage=" << stage
              << " pass=0 checkpoint=shifted input_point_base=" << input_point_base
              << " error=" << std::quoted(reason) << '\n';
          std::cout << out.str() << std::flush;
        } catch (...) {}
      };
      try {
        const core::Mesh probe(working, workers.size > 1);
        PrintLocalShort(probe, workers.rank, stage, 0, "shifted", input_point_base);
      } catch (const std::exception& e) {
        error(e.what());
      } catch (...) {
        error("Unknown shifted mesh probe error");
      }
    }
    const bool installed =
        surface && InstallLocalSurface(preparation, working, trial, *surface, budget, exchange_seconds,
                                       patch_enabled || options.enable_surface_swap);
    return {installed, options.surface_collapses};
  }

  // Replaces the private stage donor snapshot only after the existing vote.
  bool SnapshotSource(WorkerMesh& mesh, WorkerTrial& trial, const std::vector<DonorCell>& supplied) {
    auto& working = mesh.working;
    auto& workers = trial.workers;
    auto& kernel = trial.kernel;
    auto& detail = trial.detail;
    auto& stage_source = trial.stage_source;
    CLocalFailure local;
    const auto live =
        transfer_memory::Add(kernel.caller_bytes, OwnedStorageBytes(working), transfer_memory::Bytes(stage_source));
    if (workers.maximum(std::any_of(working.begin(), working.end(),
                                    [](const Owned::value_type& row) { return !row.second.sensor_present; }))) {
      CavityMetricSource initialize(workers, working, control.timings);
      std::string why;
      if (!initialize.Build(supplied, why, kernel.memory_ceiling, live)) {
        detail = why;
        return false;
      }
      stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, initialize.Statistics().maximum_work_bytes);
    }
    std::vector<DonorCell> next;
    try {
      if (transfer_memory::Add(live, transfer_memory::Mul(working.size(), sizeof(DonorCell))) > kernel.memory_ceiling)
        throw std::length_error("Current stage metric snapshot exceeds working-storage admission.");
      next.reserve(working.size());
      for (const auto& row : working) {
        DonorCell d;
        d.cell = row.second.cell;
        d.sensor = row.second.sensor;
        for (const auto& value : d.sensor) ValidateTensor(value);
        next.push_back(d);
      }
    } catch (const std::exception& e) {
      local.Set(2, 0, e.what());
    }
    const auto elected = workers.elect(local);
    if (elected.any) {
      detail = elected.message;
      return false;
    }
    stage_source.swap(next);
    return true;
  }

  // Accepts first-row cells provisionally and charges their shared work.
  void ConstructRows(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh, WorkerTrial& trial) {
    auto& pending = preparation.pending;
    auto& composition = input.composition;
    auto& working = mesh.working;
    auto& workers = trial.workers;
    auto& kernel = trial.kernel;
    auto& worker_seconds = trial.worker_seconds;
    auto& worker_start = trial.worker_start;
    auto& valid = trial.valid;
    auto& detail = trial.detail;
    auto& stage_source = trial.stage_source;
    auto& begin = trial.begin;
    // FIRST_ROW publishes only a provisional private mesh into the shared distributed stages.
    stats.construction = true;
    if (kernel.shared_geometry_budget) kernel.memory_ceiling = target_event_budget.maximum_bytes;
    auto built =
        construction(workers, working, stage_source, pending->state, composition, kernel, stats.construction_report);
    stats.construction_stats = built.stats;
    valid = built.valid;
    if (valid && built.reference) pending->state.original = std::move(built.reference);
    detail = built.reason;
    working.swap(built.cells);
    Owned().swap(built.cells);
    AdjustPublicationCeiling(preparation, input, mesh, trial);
    if (built.stats.global_work > kernel.maximum_work) {
      valid = false;
      detail = "FIRST_ROW construction exhausted shared native work.";
    } else
      kernel.maximum_work -= built.stats.global_work;
    kernel.memory_ceiling = control.memory_ceiling;
    if (valid && control.maximum_seconds) {
      kernel.maximum_seconds = CPassiveComm::Allreduce(worker_seconds - (workers.seconds() - worker_start),
                                                       CPassiveComm::Op::MIN, workers.comm);
      if (!(kernel.maximum_seconds > 0)) {
        valid = false;
        detail = "Native3D elapsed deadline exhausted after first-row construction.";
      }
    }
    stats.phases[8] += workers.seconds() - begin;
  }

  // Accounts for first-row multiplication under the existing automatic cap.
  void AdjustPublicationCeiling(const ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                                WorkerTrial& trial) {
    auto& imported = input.imported;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    auto& valid = trial.valid;
    auto& detail = trial.detail;
    // DC-16: the construction multiplies the cell count (0.3M -> 1.2M on the ONERA M6 at h0 x32), so the fixed
    // 2 GiB ceiling rejected the publication (original donor transport). The publication ceiling becomes
    // max(2 GiB, 1.5 x the estimated need of this event), capped at 25 % of the node memory; above the cap the
    // event fails with that reason. Need = max(measured peak RSS of the event, live candidate + staged import
    // estimate). An explicit configured ceiling stays fixed and all subsequent stages admit against it.
    if (valid && !config.GetAdap_Native_MemoryLimit()) {
      const long pages = sysconf(_SC_PHYS_PAGES), page = sysconf(_SC_PAGESIZE);
      const size_t cap = pages > 0 && page > 0 ? size_t(uint64_t(pages) * uint64_t(page) / 4) : control.memory_ceiling;
      // measured: the event's own peak resident set (the construction and its inputs); estimated: the live
      // candidate plus the staged import (sorted donor copy, boxes, index, authority records sent and received)
      struct rusage usage {};
      getrusage(RUSAGE_SELF, &usage);
      const size_t measured = size_t(usage.ru_maxrss) * 1024;
      // staged import per original donor (DonorImport::Build): sorted copy, 6 box doubles, 256 B scratch, box
      // tree, 6 authority records with growth, their send/receive copies and the authority map: ~6 KiB
      const size_t estimated = transfer_memory::Add(
          Held(preparation), OwnedStorageBytes(working), transfer_memory::Bytes(migrated),
          transfer_memory::Bytes(imported.original), transfer_memory::Mul(6144, imported.original.size()));
      const size_t need = std::max(measured, estimated);
      const size_t wanted =
          std::max(control.geometry_workspace_bytes ? target_event_budget.maximum_bytes : control.memory_ceiling,
                   need >= SIZE_MAX / 2 ? SIZE_MAX : need + need / 2);  // never below the pre-construction ceiling
      std::cout << "DC16 publication memory: need " << need / (size_t(1) << 20) << " MiB (measured peak "
                << measured / (size_t(1) << 20) << ", estimated " << estimated / (size_t(1) << 20) << "), ceiling "
                << std::min(wanted, cap) / (size_t(1) << 20) << " MiB (default "
                << control.memory_ceiling / (size_t(1) << 20) << " MiB, cap 25 % of node memory "
                << cap / (size_t(1) << 20) << " MiB)" << std::endl;
      if (wanted > cap) {
        valid = false;
        detail = "FIRST_ROW publication needs an estimated " + std::to_string(need >> 20) +
                 " MiB x 1.5, above the 25 % node-memory cap (" + std::to_string(cap >> 20) + " MiB).";
      } else {
        control.memory_ceiling = wanted;
        if (control.geometry_workspace_bytes) {
          target_event_budget.maximum_bytes = wanted;
          control.memory_ceiling -= control.geometry_workspace_bytes;
          target_event_budget.caller_bytes = control.memory_ceiling;
        }
      }
    }
  }

  // Uses the remaining worker work and time budgets for strict metric adaptation.
  void ApplyMetric(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh, WorkerTrial& trial) {
    auto& pending = preparation.pending;
    auto& composition = input.composition;
    auto& working = mesh.working;
    auto& workers = trial.workers;
    auto& kernel = trial.kernel;
    auto& worker_seconds = trial.worker_seconds;
    auto& worker_start = trial.worker_start;
    auto& valid = trial.valid;
    auto& detail = trial.detail;
    auto& stage_source = trial.stage_source;
    const auto refine_begin = workers.seconds();
    if (kernel.shared_geometry_budget) kernel.memory_ceiling = target_event_budget.maximum_bytes;
    kernel.report_rejected_neighborhood = true;
    if (cert::active)
      cert::active->engine_charged_bytes = cert::active->atlas_charged_bytes = cert::active->Bytes();
    // MEM3: the engine takes `working` as its own map (no copy) and releases the stage snapshot after its last
    // reader; both are replaced or dead after this call (working takes the result, stage_source ends with the trial).
    auto refined =
        AdaptMetricHandover(workers, working, stage_source, *pending->state.original, composition, kernel);
    stats.refine = refined.stats;
    valid = refined.valid;
    if (valid && refined.reference) pending->state.original = std::move(refined.reference);
    detail = refined.reason;
    working.swap(refined.cells);
    Owned().swap(refined.cells);
    std::vector<SplitRecord>().swap(refined.splits);
    std::vector<Edge>().swap(refined.collapses);
    if (valid && CADRequested()) valid = CertifyCADSurface(mesh, trial, preparation);
    stats.phases[8] += workers.seconds() - refine_begin;
    if (valid) {
      kernel.maximum_work -= refined.stats.global_work;
      if (control.maximum_seconds) {
        kernel.maximum_seconds = CPassiveComm::Allreduce(worker_seconds - (workers.seconds() - worker_start),
                                                         CPassiveComm::Op::MIN, workers.comm);
        if (!(kernel.maximum_seconds > 0)) {
          valid = false;
          detail = "Native3D elapsed deadline exhausted after metric adaptation.";
        }
      }
    }
  }

  // Reuses the parent donor index for the correction proposal and later return packing.
  void Reassess(const ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                std::unique_ptr<DonorImport>& return_source, std::shared_ptr<const PreparedComplexity3D>& prepared) {
    auto& pending = preparation.pending;
    auto& imported = input.imported;
    auto& composition = input.composition;
    auto& normalizer = input.normalizer;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    auto& ready = mesh.ready;
    if (ready) {
      CLocalFailure failure;
      try {
        return_source = std::make_unique<DonorImport>(parent, control.timings);
      } catch (const std::exception& e) {
        failure.Set(3, 0, e.what());
      }
      ready = Vote(!failure.Failed(), failure.message);
      const auto live =
          transfer_memory::Add(Held(preparation), OwnedStorageBytes(working), transfer_memory::Bytes(migrated));
      const auto buildStart = parent.seconds();
      // MEM2: bounded authority rounds; imported.original stays the source's input (BuiltFrom for the return packing).
      if (ready) ready = return_source->BuildBounded(imported.original, reason, control.memory_ceiling, live);
      const auto sourceSeconds = parent.seconds() - buildStart;
      if (ready) {
        auto within = [this] { return WithinTime(); };
        ready = ReassessComplexity(parent, working, *return_source, *pending->state.original, composition,
                                   stats.complexity, reason, stats.reassessment, control.memory_ceiling,
                                   transfer_memory::Add(Held(preparation), transfer_memory::Bytes(migrated)), 8192,
                                   20261017, within, normalizer.propose ? &prepared : nullptr);
        stats.reassessment.source_seconds += sourceSeconds;
        stats.reassessment.total_seconds += sourceSeconds;
        result.complexity = {stats.complexity.value,          stats.complexity.uncertainty,
                             stats.complexity.standard_error, stats.complexity.block_standard_error,
                             stats.complexity.samples,        stats.complexity.estimated,
                             stats.complexity.reason};
      }
    }
  }

  // Keeps the correction source alive through both the proposal and application.
  bool Normalize(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                 std::unique_ptr<DonorImport>& return_source, std::shared_ptr<const PreparedComplexity3D>& prepared) {
    auto& imported = input.imported;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    now = parent.seconds();
    NormalizationProposal3D proposal;
    const bool nodal_correction = prepared->current_nodal;
    std::vector<DonorCell> correction_source;
    const auto normalization_live = transfer_memory::Add(
        Held(preparation), OwnedStorageBytes(working), transfer_memory::Bytes(imported.original),
        transfer_memory::Bytes(migrated), return_source->ResidentBytes(), prepared->ResidentBytes());
    if (!ProposeCorrection(preparation, input, mesh, prepared, proposal, nodal_correction, correction_source,
                           normalization_live))
      return false;
    return ApplyCorrection(preparation, input, mesh, return_source, prepared, proposal, nodal_correction);
  }

  // Agrees the proposal while the original metric timers and source are live.
  bool ProposeCorrection(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                         const std::shared_ptr<const PreparedComplexity3D>& prepared, NormalizationProposal3D& proposal,
                         bool nodal_correction, std::vector<DonorCell>& correction_source, size_t normalization_live) {
    auto& failure = preparation.failure;
    auto& normalizer = input.normalizer;
    auto& frozen_core = input.frozen_core;
    auto& imported = input.imported;
    auto& ready = mesh.ready;
    auto& working = mesh.working;
    if (nodal_correction &&
        !Admit(transfer_memory::Add(normalization_live, transfer_memory::Mul(working.size(), sizeof(DonorCell))))) {
      ready = false;
      return false;
    }
    try {
      if (nodal_correction) {
        correction_source.reserve(working.size());
        for (const auto& row : working) {
          if (!row.second.sensor_present) throw std::runtime_error("Normalization lost current nodal sensors.");
          DonorCell d;
          d.cell = row.second.cell;
          d.sensor = row.second.sensor;
          correction_source.push_back(d);
        }
      }
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    if (!Vote(!failure.Failed(), failure.message)) {
      ready = false;
      return false;
    }
    try {
      auto within = [this] { return WithinTime(); };
      SU2NativeTiming3D::PhaseScope normalization_phase(SU2NativeTiming3D::Phase::Metric);
      SU2NativeTiming3D::Scope normalization_timer(SU2NativeTiming3D::Operation::MetricNormalization);
      proposal = normalizer.propose(
          stats.complexity, *prepared, nodal_correction ? correction_source : imported.original, frozen_core, within,
          control.memory_ceiling, transfer_memory::Add(normalization_live, transfer_memory::Bytes(correction_source)));
    } catch (const std::exception& e) {
      proposal.valid = false;
      proposal.reason = e.what();
    }
    try {
      stats.normalization = proposal;
      stats.normalization.source_value = {};
    } catch (const std::exception& e) {
      failure.Set(3, 0, e.what());
    }
    if (!Vote(!failure.Failed(), failure.message)) {
      ready = false;
      return false;
    }
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, proposal.maximum_bytes);
    const int changed_low = CPassiveComm::Allreduce(int(proposal.changed), CPassiveComm::Op::MIN, parent.comm),
              changed_high = CPassiveComm::Allreduce(int(proposal.changed), CPassiveComm::Op::MAX, parent.comm);
    ready = Vote(proposal.valid && changed_low == changed_high,
                 proposal.reason.empty() ? "Native3D normalization stage differs across ranks." : proposal.reason);
    Phase(14);
    if (!ready || !proposal.changed) return false;
    return true;
  }

  // Releases assessment indexes before changing the current nodal field.
  bool ApplyCorrection(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                       std::unique_ptr<DonorImport>& return_source,
                       std::shared_ptr<const PreparedComplexity3D>& prepared, NormalizationProposal3D& proposal,
                       bool nodal_correction) {
    auto& failure = preparation.failure;
    auto& pending = preparation.pending;
    auto& retained = preparation.retained;
    auto& imported = input.imported;
    auto& base_caller = input.base_caller;
    auto& composition = input.composition;
    auto& frozen_core = input.frozen_core;
    auto& ready = mesh.ready;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    auto& repartition = mesh.repartition;
    ready = Vote(stats.cumulative_work < control.maximum_work,
                 "Native3D normalization correction exhausted shared mesh work.");
    if (!ready) return false;
    // Retire assessment indexes before updating the current nodal field.
    return_source.reset();
    prepared.reset();
    if (!Admit(transfer_memory::Add(Held(preparation), OwnedStorageBytes(working),
                                    transfer_memory::Bytes(imported.original), transfer_memory::Bytes(migrated),
                                    proposal.retained_bytes))) {
      ready = false;
      return false;
    }
    try {
      if (!proposal.source_value || !(proposal.core > 0) || !std::isfinite(proposal.core))
        throw std::runtime_error("Native3D normalization omitted its original source values/core.");
      if (nodal_correction) {
        for (auto& row : working)
          for (unsigned k = 0; k < 4; ++k) {
            row.second.sensor[k] = proposal.source_value(row.second.cell.v[k].id);
            ValidateTensor(row.second.sensor[k]);
          }
      } else
        for (auto& d : imported.original)
          for (unsigned k = 0; k < 4; ++k) {
            d.sensor[k] = proposal.source_value(d.cell.v[k].id);
            ValidateTensor(d.sensor[k]);
          }
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    ready = Vote(!failure.Failed(), failure.message);
    proposal.source_value = {};
    if (!ready) return false;
    const auto previous_policy = control.caller_bytes - base_caller;
    composition = {};
    control.edge_breakpoints = {};
    control.caller_bytes = base_caller;
    frozen_core = proposal.core;
    retained -= previous_policy;
    try {
      SU2NativeTiming3D::Scope target_timer(SU2NativeTiming3D::Operation::TargetComposition);
      if (config.GetnAdap_BL() && !UseModeSBL()) composition = compositionFactory(config, pending->state, proposal.core, control);
    } catch (const std::exception& e) {
      failure.Set(2, 0, e.what());
    }
    ready = Vote(!failure.Failed() && control.caller_bytes >= base_caller &&
                     (!config.GetnAdap_BL() || UseModeSBL() || (bool(composition) && bool(control.edge_breakpoints))),
                 "Native3D normalized geometric policy is invalid.");
    retained = transfer_memory::Add(retained, control.caller_bytes - base_caller);
    Phase(12);
    if (!ready) return false;
    std::vector<DonorCell>().swap(migrated);
    if (repartition)
      MigrateSource(input, mesh,
                    transfer_memory::Add(Held(preparation), OwnedStorageBytes(working),
                                         transfer_memory::Bytes(imported.original)));
    Phase(6);
    return true;
  }

  // Packs the private result and binds publication to CFD acceptance.
  void FinalizeMesh(ReferencePreparation& preparation, RemeshInput& input, WorkerMesh& mesh,
                    std::unique_ptr<DonorImport>& return_source) {
    auto& pending = preparation.pending;
    auto& imported = input.imported;
    auto& ready = mesh.ready;
    auto& working = mesh.working;
    auto& migrated = mesh.migrated;
    if (certificates && ready) {
      SU2NativeTiming3D::PhaseScope phase(SU2NativeTiming3D::Phase::FinalProof);
      CLocalFailure failure;
      if (certificate_comm) {
        World workers(*certificate_comm);
        const auto live = transfer_memory::Add(Held(preparation), OwnedStorageBytes(working),
            transfer_memory::Bytes(imported.original), transfer_memory::Bytes(migrated),
            return_source ? return_source->ResidentBytes() : 0);
        const auto gather_reason = certificates->Gather(workers, *pending->state.original->Parameters(),
                                                        live, control.memory_ceiling);
        if (!gather_reason.empty()) failure.Set(3, 0, gather_reason);
        else {
          try {
            if (!certificate_owner) certificate_owner = std::make_shared<cert::Owner>();
          } catch (const std::exception& error) {
            failure.Set(3, 0, error.what());
          }
        }
      }
      if (const auto elected = parent.elect(failure); elected.any) {
        ready = false;
        reason = elected.message;
      }
    }
    ReleaseCertificateComm();
    // Nominal complexity overshoot is diagnostic; physical and resource gates still govern publication.
    if (ready && stats.complexity.estimated &&
        stats.complexity.value - stats.complexity.uncertainty > SU2_TYPE::GetValue(config.GetAdap_Complexity())) {
      stats.normalization.reason = "nominal_complexity_overshoot: " + stats.normalization.reason;
    }
    // Transport only the original P1 sensor; geometric BL is recomposed at each subsequent query.
    if (ready) {
      std::shared_ptr<const PlanarReference> rebound;
      ready = ReaderSlices(parent, working, imported.original, pending->state, result.slices, reason, stats.returned,
                           {}, control.memory_ceiling,
                           transfer_memory::Add(Held(preparation), transfer_memory::Bytes(migrated)), control.timings,
                           return_source.get(), &rebound);
      if (ready && rebound) pending->state.original = std::move(rebound);
    }
    Phase(11);
    if (pending->state.original && pending->state.original->Parameters()) {
      const auto m18 = pending->state.original->Parameters()->Geometry().GeometryStatsSnapshot();
      stats.geometry_distinct_facets = m18.distinct_facets;
      stats.geometry_distinct_scope_keys = m18.distinct_scope_keys;
      stats.geometry_prepared_facet_mean_bytes = m18.prepared_facet_mean_bytes;
    }
    stats.maximum_native_bytes = std::max(
        {stats.maximum_native_bytes, stats.construction_stats.maximum_work_bytes, stats.refine.maximum_work_bytes,
         stats.coarsen.maximum_work_bytes, stats.returned.maximum_native_bytes, stats.reassessment.maximum_native_bytes,
         stats.parameter_return.maximum_native_bytes, parent.max_exchange_work_bytes});
    if (ready && control.maximum_seconds)
      ready = Vote(RemainingTime() > 0, "Native3D elapsed deadline exhausted after return-to-CFD packing.");
    if (ready) {
      result.markers = result.slices.markersWithElements;
      if (control.maximum_seconds) {
        const auto duration = std::chrono::duration<double>(control.maximum_seconds);
        result.beforeAcceptance = [deadline_start = deadline_start, duration]() {
          return std::chrono::steady_clock::now() - deadline_start < duration;
        };
      }
      result.status = CRemeshResult::Status::COMPLETE;
      result.reference_io_caller_bytes =
          transfer_memory::Add(control.caller_bytes, ReferenceStorageBytes(*reference), result.slices.ResidentBytes(),
                               transfer_memory::Bytes(result.markers), certificates && certificates->pending
                                   ? certificates->pending->Bytes() + sizeof(cert::Owner) + 4 * sizeof(void*) : 0);
      result.onAccepted = [state = reference, pending, accepted = constructionAccepted]() {
        if (!pending->published) {
          std::swap(*state, pending->state);
          pending->published = true;
          if (accepted) accepted();
        }
      };
      if (certificates && certificates->pending) {
        result.onAccepted = [publish = std::move(result.onAccepted), owner = certificate_owner,
                             snapshot = certificates->pending] {
          SU2NativeTiming3D::PhaseScope phase(SU2NativeTiming3D::Phase::Transfer);
          SU2NativeTiming3D::Scope transfer(SU2NativeTiming3D::Operation::Import);
          publish();
          owner->accepted = snapshot;
        };
      }
      stats.final_cells = result.slices.nElemGlobal;
      stats.complete = true;
    }
  }

  // Accounts for attempted work and applies the last whole-job memory check.
  void Finalize() {
    stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, target_event_budget.peak_bytes);
    if (certificates) stats.maximum_native_bytes = std::max(stats.maximum_native_bytes, certificates->maximum_bytes);
    // Capture attempted import/parent/worker work even when an earlier phase rejects the event.
    stats.parent_transport_bytes = parent.bytes_sent;
    stats.parent_transport_calls = parent.collective_calls;
    stats.parent_transport_seconds = parent.collective_seconds;
    stats.communication_bytes =
        stats.imported.tracked_bytes + stats.parent_transport_bytes + stats.worker_transport_bytes;
    stats.communication_calls =
        stats.imported.tracked_calls + stats.parent_transport_calls + stats.worker_transport_calls;
    stats.communication_seconds =
        stats.imported.tracked_collective_seconds + stats.parent_transport_seconds + stats.worker_transport_seconds;
    stats.process_cpu_seconds = double(std::clock() - cpu) / CLOCKS_PER_SEC;
    stats.total_seconds = parent.seconds() - start;
    stats.other_seconds = stats.total_seconds - std::accumulate(stats.phases.begin(), stats.phases.end(), 0.);
    stats.process_peak_rss_bytes = ProcessPeakRSS3D();
    stats.job_peak_rss_bytes = JobPeakRSS3D(parent.comm, stats.process_peak_rss_bytes);
    if (!CheckJobMemory(stats.job_peak_rss_bytes,
                        "Native3D whole-job peak RSS exceeds ADAP_NATIVE_JOB_MEMORY_LIMIT.")) {
      result.status = CRemeshResult::Status::INCOMPLETE_QUALITY;
      result.slices = {};
      result.markers.clear();
      result.beforeAcceptance = {};
      result.onAccepted = {};
      stats.complete = false;
      stats.final_cells = 0;
    }
    const auto& proof = stats.refine.final_proof_surface_faces ? stats.refine : stats.construction_stats;
    stats.final_proof_faces = proof.final_proof_faces;
    stats.final_proof_surface_faces = proof.final_proof_surface_faces;
    stats.job_peak_rss_lower_bytes = std::max({stats.construction_stats.job_peak_rss_lower,
                                               stats.refine.job_peak_rss_lower, stats.coarsen.job_peak_rss_lower});
  }
};
}  // namespace
