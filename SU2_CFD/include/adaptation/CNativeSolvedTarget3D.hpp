/*!
 * \file CNativeSolvedTarget3D.hpp
 * \brief Steady donor metric and ordered wall samples before native 3D adaptation.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#pragma once

#include <climits>
#include <numeric>
#include "CNativeTargetCheckpoint3D.hpp"
#include "CNativeBLPipeline3D.hpp"
#include "../../../Common/include/adaptation/CMeshGather.hpp"
#include "../../../Common/include/adaptation/CDistributedSearch.hpp"

namespace SU2NativeSolvedTarget3D {
using SU2NativeTargetCheckpoint3D::RecordStream;
using SU2NativeTargetCheckpoint3D::detail::Checksum;
using Sample = std::array<double, 4>;
using Samples = std::vector<Sample>;

struct Target {
  std::vector<su2double> metric;
  Samples samples;
  std::vector<size_t> counts;
};

// Keep one record per donor point in the same global order as the CFD restart.
// Sample order matters at seams even when two occurrences have identical XYZ.
struct Header {
  uint64_t magic = 0x5355324d45543301ULL, points = 0, policy = 0, donor = 0, ranks = 0, samples = 0;
  std::array<uint64_t, 5> files{};
  template <class Stream>
  void Fields(Stream& s) { s(magic, points, policy, donor, ranks, samples, files); }

  size_t Bytes() const {
    return transfer_memory::Mul(8, transfer_memory::Add(7 + files.size(), ranks, transfer_memory::Mul(points, 6),
                                                       transfer_memory::Mul(samples, 4)));
  }
};

inline double Finite(double value) {
  if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite native adaptation input.");
  return value == 0. ? 0. : value;
}

inline uint64_t Policy(const CConfig& cfg, const CSolver& flow, const CSolver* turbulence) {
  std::vector<char> bytes;
  RecordStream s(bytes);
  const auto scalar = [&](su2double value) { auto x = Finite(SU2_TYPE::GetValue(value)); s(x); };
  const auto text = [&](std::string value) {
    SU2NativeTargetCheckpoint3D::detail::String(s, value, false, value.size());
  };
  auto solver = uint64_t(cfg.GetKind_Solver());
  auto n = flow.GetnVar(), nt = turbulence ? turbulence->GetnVar() : static_cast<unsigned short>(0);
  auto complexity = cfg.GetAdap_Complexity();
  auto layers = cfg.GetnAdap_BL();
  bool variable = cfg.GetAdap_BL_AdaptFirstHeight();
  s(solver, n, nt, complexity, layers, variable);
  auto sensors = cfg.GetnAdap_Sensor();
  auto custom = cfg.GetAdap_CustomSensors().size();
  auto patch = cfg.GetAdap_Native_Local_Patch(), repartition = cfg.GetAdap_Native_Repartition();
  auto surface = cfg.GetAdap_Surface(), corners = cfg.GetAdap_Iso_Corner();
  auto workers = cfg.GetAdap_Native_Ranks();
  s(sensors, custom, patch, repartition, surface, corners, workers);
  for (unsigned short j = 0; j < sensors; ++j) text(cfg.GetAdap_Sensor(j));
  for (const auto& entry : cfg.GetAdap_CustomSensors()) {
    text(entry.first);
    text(entry.second);
  }
  text(cfg.GetAdap_CAD_Unit());
  scalar(cfg.GetAdap_Hessian_Noise());
  scalar(cfg.GetAdap_Hmin());
  scalar(cfg.GetAdap_Hmax());
  scalar(cfg.GetAdap_ARmax());
  scalar(cfg.GetAdap_Hgrad());
  scalar(cfg.GetAdap_Norm());
  scalar(cfg.GetAdap_Angle());
  scalar(cfg.GetAdap_Geom_Angle());
  scalar(cfg.GetAdap_Hausd());
  auto aniso = cfg.GetAdap_Hausd_Aniso();
  auto markers = cfg.GetAdap_MarkerHausd().size();
  s(aniso, markers);
  for (const auto& entry : cfg.GetAdap_MarkerHausd()) {
    text(entry.first);
    scalar(entry.second);
  }
  scalar(cfg.GetAdap_BL_FirstHeightTol());
  if (variable) {
    scalar(cfg.GetAdap_BL_FirstHeightMax());
    scalar(cfg.GetAdap_BL_YPlusTarget());
  }
  for (unsigned short j = 0; j < layers; ++j) {
    auto layer = cfg.GetAdap_BL(j);
    text(layer.marker);
    scalar(layer.firstHeight);
    scalar(layer.growth);
    scalar(layer.thickness);
  }
  return Checksum(bytes, bytes.size());
}

// Include global indices before summing independent records, so a change of
// partition does not change the check on the CFD state paired with this file.
inline uint64_t LocalDonor(const CGeometry& geometry, const CSolver& flow, const CSolver* turbulence) {
  std::vector<char> bytes;
  uint64_t sum = 0;
  for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
    bytes.clear();
    RecordStream s(bytes);
    auto id = geometry.nodes->GetGlobalIndex(i);
    s(id);
    for (unsigned j = 0; j < 3; ++j) {
      auto x = Finite(SU2_TYPE::GetValue(geometry.nodes->GetCoord(i, j)));
      s(x);
    }
    for (const auto* solver : {&flow, turbulence}) {
      if (!solver) continue;
      for (unsigned short j = 0; j < solver->GetnVar(); ++j) {
        auto value = Finite(SU2_TYPE::GetValue(solver->GetNodes()->GetSolution(i, j)));
        s(value);
      }
    }
    sum += Checksum(bytes, bytes.size());
  }
  return sum;
}

inline void Check(const Header& h, const Target& t) {
  size_t n = 0;
  for (auto count : t.counts) n = transfer_memory::Add(n, count);
  if (!h.points || !h.ranks || t.metric.size() != transfer_memory::Mul(h.points, 6) ||
      t.samples.size() != n || n != h.samples || t.counts.size() != h.ranks)
    throw std::invalid_argument("Invalid native adaptation target counts.");
  for (const auto& a : t.samples) {
    for (auto x : a) Finite(x);
    if (!(a[3] > 0.)) throw std::invalid_argument("Invalid native wall height.");
  }
}

inline std::vector<char> Encode(Header h, Target& t) {
  h.ranks = t.counts.size();
  h.samples = t.samples.size();
  Check(h, t);
  std::vector<char> bytes;
  bytes.reserve(h.Bytes());
  RecordStream s(bytes);
  s(h);
  for (auto n : t.counts) s(n);
  for (auto& sample : t.samples) s(sample);
  for (const auto& value : t.metric) {
    auto x = SU2_TYPE::GetValue(value);
    Finite(x);
    s(x);
  }
  auto digest = Checksum(bytes, bytes.size());
  s(digest);
  if (bytes.size() != h.Bytes()) throw std::logic_error("Native target size mismatch.");
  return bytes;
}

inline Target Decode(const Header& expected, const std::vector<char>& bytes) {
  RecordStream s(bytes);
  Header h;
  s(h);
  if (h.magic != expected.magic || h.points != expected.points || h.policy != expected.policy ||
      h.donor != expected.donor || h.files != expected.files || h.Bytes() != bytes.size())
    throw std::invalid_argument("Native target does not match the mesh, solution or adaptation settings.");
  Target result;
  result.counts.resize(h.ranks);
  for (auto& n : result.counts) s(n);
  result.samples.resize(h.samples);
  for (auto& sample : result.samples) s(sample);
  result.metric.resize(6 * h.points);
  for (auto& value : result.metric) {
    double x;
    s(x);
    value = Finite(x);
  }
  auto digest = Checksum(bytes, s.Size());
  uint64_t stored;
  s(stored);
  if (!s.End() || digest != stored) throw std::invalid_argument("Corrupt native adaptation target.");
  Check(h, result);
  return result;
}

inline Samples Slice(const Target& t, size_t rank, size_t ranks) {
  // A different rank count still keeps the concatenation in CFD owner order.
  const auto cut = [&](size_t i) {
    if (ranks != t.counts.size()) return (t.samples.size() / ranks) * i + std::min(i, t.samples.size() % ranks);
    return std::accumulate(t.counts.begin(), t.counts.begin() + i, size_t(0));
  };
  return Samples(t.samples.begin() + cut(rank), t.samples.begin() + cut(rank + 1));
}

inline void Checkpoint(const std::string& path, const std::string& donor, bool load, const CConfig& cfg,
                       const CGeometry& geometry,
                       CSolver& flow, const CSolver* turbulence, Samples& samples) {
  const CMeshGather gather(geometry);
  auto& metric = flow.GetNodes()->GetMetric();
  const auto ceiling = cfg.GetAdap_Native_MemoryLimit() ? cfg.GetAdap_Native_MemoryLimit()
                                                         : SU2Native3D::ReferenceStorageLimit3D;
  Header h;
  h.points = gather.GetnPointGlobal();
  CLocalFailure failure;
  try {
    if (geometry.GetnDim() != 3 || metric.rows() != geometry.GetnPoint() || (metric.rows() && metric.cols() != 6) ||
        h.points > INT_MAX / 6 || transfer_memory::Mul(h.Bytes(), 3) > ceiling)
      throw std::invalid_argument("Native adaptation target dimensions or storage exceed admission.");
    h.policy = Policy(cfg, flow, turbulence);
    h.donor = LocalDonor(geometry, flow, turbulence);
  } catch (const std::exception& e) { failure.Set(1, 0, e.what()); }
  CollectiveFailure(failure, CURRENT_FUNCTION);
  h.donor = CPassiveComm::Allreduce(h.donor, CPassiveComm::Op::SUM);
  Target t;
  if (!load) {
    t.metric = gather.Gather(metric.data(), 6);
    t.samples = CPassiveComm::Gatherv(samples, MASTER_NODE, &t.counts);
  }
  if (gather.IsRoot()) {
    try {
      // The same points can have a different connectivity or a different stripped base.
      const auto stamp = [](const std::string& file) { return SU2NativeBLPipeline3D::FileFingerprint(file).second; };
      h.files = {stamp(donor), stamp(donor + ".native_ref"), stamp(donor + ".native_bl_base"), 0, 0};
      const auto& cad = cfg.GetAdap_CAD_File();
      if (!cad.empty() && cad != "NONE") h.files[3] = stamp(cad);
      const auto& symmetry = cfg.GetAdap_Native_Symmetry_Reference();
      if (!symmetry.empty() && symmetry != "NONE") h.files[4] = stamp(symmetry);
      const auto check_wall = [&] {
        if (cfg.GetAdap_BL_AdaptFirstHeight() == t.samples.empty())
          throw std::invalid_argument("Native wall samples do not match the first-height setting.");
      };
      if (load) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        const auto length = input.tellg();
        if (length < 0 || uint64_t(length) > ceiling / 3)
          throw std::runtime_error("Missing or oversized native adaptation target " + path);
        std::vector<char> bytes(size_t(length), char(0));
        input.seekg(0);
        if (!input.read(bytes.data(), bytes.size())) throw std::runtime_error("Incomplete native adaptation target.");
        t = Decode(h, bytes);
        check_wall();
      } else {
        check_wall();
        h.samples = t.samples.size();
        h.ranks = t.counts.size();
        if (h.Bytes() > ceiling / 3) throw std::length_error("Native adaptation target exceeds storage admission.");
        SU2NativeTargetCheckpoint3D::Write(path, Encode(h, t));
      }
    } catch (const std::exception& e) { failure.Set(1, 0, e.what()); }
  }
  CollectiveFailure(failure, CURRENT_FUNCTION);
  if (load) {
    CPassiveComm::Bcast(t.counts, MASTER_NODE);
    CPassiveComm::Bcast(t.samples, MASTER_NODE);
    samples = Slice(t, SU2_MPI::GetRank(), SU2_MPI::GetSize());
    gather.Scatter(t.metric, 6, metric.data());
    CMeshGather::ExchangeHalo(geometry, metric.data(), 6);
  }
}
}  // namespace SU2NativeSolvedTarget3D
