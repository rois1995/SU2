#!/usr/bin/env python3
"""Apply the WW1 scratch prototype patch (env-gated by SU2_NATIVE_WW1=0/V1/V2/V3).
Mode S initial partition only; OFF and CORE are untouched."""
from pathlib import Path

REPO = Path('/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated')

def patch_file(rel, old, new):
    p = REPO / rel
    text = p.read_text()
    assert text.count(old) == 1, f'Expected 1 occurrence in {rel}, found {text.count(old)}'
    p.write_text(text.replace(old, new, 1))
    print(f'Patched {rel}')

# 1. NativeRemeshRun.inc: Mode S initial partition uses Mixed when SU2_NATIVE_WW1 in {V1, V2, V3}
patch_file(
    'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc',
    """    } else if (ready && repartition)
      ready = WorkingWeights(
          parent, working, source, weights, reason, stats.weights, composition, control.memory_ceiling,
          transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original)), control.timings,
          pending->state.original.get(), control.surface_tolerance, &geometry_weights, PartitionWorkPhase::Coarsening);""",
    """    } else if (ready && repartition) {
      const char* ww1_env = std::getenv("SU2_NATIVE_WW1");
      const bool ww1_active = config.GetAdap_Native_Local_Core() && config.GetAdap_Native_Local_Surface() &&
                              ww1_env && (std::string(ww1_env) == "V1" || std::string(ww1_env) == "V2" ||
                                          std::string(ww1_env) == "V3");
      const auto work_phase = ww1_active ? PartitionWorkPhase::Mixed : PartitionWorkPhase::Coarsening;
      ready = WorkingWeights(
          parent, working, source, weights, reason, stats.weights, composition, control.memory_ceiling,
          transfer_memory::Add(Held(preparation), transfer_memory::Bytes(imported.original)), control.timings,
          pending->state.original.get(), control.surface_tolerance, &geometry_weights, work_phase);
    }"""
)

# 2. CNativeImport3D.cpp: V2/V3 cap geometry outlier range in EstimateGeometryWorkImpl (Mixed phase only)
patch_file(
    'Common/src/adaptation/CNativeImport3D.cpp',
    '#include <cmath>',
    '#include <cmath>\n#include <cstdlib>'
)

patch_file(
    'Common/src/adaptation/CNativeImport3D.cpp',
    """        const double ratio=std::clamp(16*structure.control_deviation/tolerance,1.,1048576.);
        const double predicted=std::pow(4.,std::ceil(std::log(ratio)/std::log(4.)));""",
    """        const char* ww1_env = std::getenv("SU2_NATIVE_WW1");
        const bool ww1_cap = phase == PartitionWorkPhase::Mixed && ww1_env &&
                             (std::string(ww1_env) == "V2" || std::string(ww1_env) == "V3");
        const double ratio_cap = ww1_cap ? 64. : 1048576.;
        const double ratio=std::clamp(16*structure.control_deviation/tolerance,1.,ratio_cap);
        const double predicted=std::pow(4.,std::ceil(std::log(ratio)/std::log(4.)));"""
)

patch_file(
    'Common/src/adaptation/CNativeImport3D.cpp',
    """      total_pieces*=std::clamp(chart_span*chart_span,1.,1048576.);
      pieces=std::max(1.,total_pieces);""",
    """      const char* ww1_env2 = std::getenv("SU2_NATIVE_WW1");
      const bool ww1_cap2 = phase == PartitionWorkPhase::Mixed && ww1_env2 &&
                            (std::string(ww1_env2) == "V2" || std::string(ww1_env2) == "V3");
      total_pieces*=std::clamp(chart_span*chart_span,1.,ww1_cap2 ? 16. : 1048576.);
      pieces=std::max(1.,ww1_cap2 ? std::min(total_pieces, 1024.) : total_pieces);"""
)

# 3. CNativePartition3D.cpp: V1/V2 relax input-cell ubvec on initial partition; V3 uses ncon=2 combined scalar work
patch_file(
    'Common/src/adaptation/CNativePartition3D.cpp',
    '#include <cmath>',
    '#include <cmath>\n#include <cstdlib>'
)

patch_file(
    'Common/src/adaptation/CNativePartition3D.cpp',
    """  const size_t constraints=2+size_t(total_geometry!=0)+size_t(total_quality_debt!=0);""",
    """  const char* ww1_env = std::getenv("SU2_NATIVE_WW1");
  const bool ww1_relax = !bounded && total_quality_debt == 0 && ww1_env &&
                         (std::string(ww1_env) == "V1" || std::string(ww1_env) == "V2");
  const bool ww1_v3 = !bounded && total_quality_debt == 0 && total_geometry != 0 && ww1_env &&
                      std::string(ww1_env) == "V3";
  const size_t constraints = ww1_v3 ? 2 : (2+size_t(total_geometry!=0)+size_t(total_quality_debt!=0));"""
)

patch_file(
    'Common/src/adaptation/CNativePartition3D.cpp',
    """  std::vector<GraphIndex> xadj, adjacency, vwgt, part;
  try {
    xadj.resize(input.size()+1); part.resize(input.size()); adjacency.reserve(neighbors.size()); vwgt.reserve(transfer_memory::Mul(constraints,input.size()));
    size_t next = 0;
    for (size_t i=0;i<input.size();++i) {
      while (next<neighbors.size() && neighbors[next].local==i) { adjacency.push_back(GraphIndex(neighbors[next].global)); ++next; }
      xadj[i+1]=GraphIndex(adjacency.size()); vwgt.push_back(GraphIndex(weights[i])); vwgt.push_back(1);
      if(total_geometry)vwgt.push_back(GraphIndex(geometry_weights.empty()?0:geometry_weights[i]));
      if(total_quality_debt)vwgt.push_back(GraphIndex(quality_debt_weights.empty()?0:quality_debt_weights[i]));
    }""",
    """  std::vector<uint32_t> v3_combined;
  if (ww1_v3) {
    double local_max = 0.;
    for (size_t i = 0; i < input.size(); ++i) {
      const double r = double(weights[i]) / double(total_work) +
                       double(geometry_weights.empty() ? 0 : geometry_weights[i]) / double(total_geometry);
      if (r > local_max) local_max = r;
    }
    const double global_max = CPassiveComm::Allreduce(local_max, CPassiveComm::Op::MAX, world.comm);
    v3_combined.resize(input.size(), 1);
    if (global_max > 0.) {
      for (size_t i = 0; i < input.size(); ++i) {
        const double r = double(weights[i]) / double(total_work) +
                         double(geometry_weights.empty() ? 0 : geometry_weights[i]) / double(total_geometry);
        v3_combined[i] = uint32_t(std::clamp(std::ceil((r / global_max) * double(MaximumPartitionWeight)), 1.,
                                             double(MaximumPartitionWeight)));
      }
    }
  }
  std::vector<GraphIndex> xadj, adjacency, vwgt, part;
  try {
    xadj.resize(input.size()+1); part.resize(input.size()); adjacency.reserve(neighbors.size()); vwgt.reserve(transfer_memory::Mul(constraints,input.size()));
    size_t next = 0;
    for (size_t i=0;i<input.size();++i) {
      while (next<neighbors.size() && neighbors[next].local==i) { adjacency.push_back(GraphIndex(neighbors[next].global)); ++next; }
      xadj[i+1]=GraphIndex(adjacency.size());
      if (ww1_v3) {
        vwgt.push_back(GraphIndex(v3_combined[i]));
        vwgt.push_back(GraphIndex(weights[i]));
      } else {
        vwgt.push_back(GraphIndex(weights[i])); vwgt.push_back(1);
        if(total_geometry)vwgt.push_back(GraphIndex(geometry_weights.empty()?0:geometry_weights[i]));
        if(total_quality_debt)vwgt.push_back(GraphIndex(quality_debt_weights.empty()?0:quality_debt_weights[i]));
      }
    }"""
)

patch_file(
    'Common/src/adaptation/CNativePartition3D.cpp',
    """    idx_t ncon=idx_t(constraints),nparts=parts,edgecut=0; real_t tolerance[4]{1.15,1.15,1.15,1.15}; int error=METIS_OK;""",
    """    idx_t ncon=idx_t(constraints),nparts=parts,edgecut=0;
    real_t tolerance[4]{1.15, ww1_relax ? real_t(1.60) : (ww1_v3 ? real_t(1.35) : real_t(1.15)), 1.15, 1.15};
    int error=METIS_OK;"""
)

print('WW1 patch applied successfully.')
