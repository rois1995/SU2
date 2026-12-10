// Borrows canonical inputs and groups owner storage; never copies an active payload.
#pragma once
#include "ContextValue.hpp"
#include "EngineControl.hpp"
#include "EngineCensus.hpp"
#include "EngineQueues.hpp"
#include "EngineExchange.hpp"
#include "EngineCommit.hpp"
#include "EngineOwnership.hpp"
#include "EngineRound.hpp"
#include "EngineSlot.hpp"





struct EngineSetup;
// MEM3: caller objects that AdaptMetricHandover hands to the engine; both null when the caller keeps its inputs.
struct EngineHandover {
  Owned* accepted = nullptr;                   // becomes the working map at setup, without a copy
  std::vector<DonorCell>* original = nullptr;  // released after its last reader (EngineRun::ReleaseStageSource)
};
struct EngineContext {
  EngineSetup& setup;
  World& world;
  const Owned& accepted;
  const std::vector<DonorCell>& original;
  const PlanarReference& geometry;
  MetricComposition& composition;
  EngineOptions& options;
  MetricChange& intent;
  bool& bidirectional;
  BoundaryMetric& surface_target;
  EngineHandover handover;
  // Modelled bytes of `original`, fixed at entry: the byte models keep them after a handed-over snapshot is released.
  const size_t original_bytes;
  EngineControl control;
  EngineCensus census;
  EngineQueues queues;
  EngineExchange exchange;
  EngineCommit commit;
  EngineOwnership ownership;

  EngineContext(EngineSetup&, World&, const Owned&, const std::vector<DonorCell>&, const PlanarReference&,
                MetricComposition&, EngineOptions&, MetricChange&, bool&, BoundaryMetric&, EngineHandover = {});
  ~EngineContext();
  EngineContext(const EngineContext&) = delete;
  EngineContext& operator=(const EngineContext&) = delete;
  EngineContext(EngineContext&&) = delete;
  EngineContext& operator=(EngineContext&&) = delete;
};
