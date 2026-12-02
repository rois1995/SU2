"""QC0 prototype edits (scratch only; the chain restores the clean files from scratch_src/ after the build).

Variant 1 (SU2_NATIVE_QC=1): after the last core pass, two rounds of targeted Lower shifts around the border points of
bad cells, then one closure pass (quality sweep + patch repair).
Variant 3 (QCV=3) also counts a new face beyond the tolerance as off instead of refusing (closure pass only).
Variant 2 adds, in the closure pass only: patch acceptance on lower shape debt (bad count and off count not up) and an
attempt cap of 400 instead of 80.
Run from the repository root: python3 apply_qc.py
"""
from pathlib import Path


def edit(name, reps):
    p = Path(name)
    t = p.read_text()
    for a, b in reps:
        assert t.count(a) == 1, (name, a[:80], t.count(a))
        t = t.replace(a, b)
    p.write_text(t)


edit('Common/include/adaptation/CNativeLocalCore3D.hpp', [
    ("  bool patch_repair = false, patch_skip = false, patch_only = false;",
     "  bool patch_repair = false, patch_skip = false, patch_only = false;\n"
     "  bool qc_quality = false;  // QC0 prototype: the closure pass (quality sweep, debt acceptance, cap 400)")])

edit('Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp', [
    ("    if (patch) PatchWork(*surface, point_ids, cell_limit, stats, remote);\n  } else {",
     "    if (options.qc_quality) QualityWork(point_ids, cell_limit, stats);\n"
     "    if (patch) PatchWork(*surface, point_ids, cell_limit, stats, remote);\n  } else {")])

edit('Common/src/adaptation/native_engine3d/NativeRemeshRun.inc', [
    ("    const unsigned passes = workers.size == 1 ? 1 : patch_enabled ? core::PatchPassCount : core::PassCount;",
     "    const unsigned passes = workers.size == 1 ? 1 : patch_enabled ? core::PatchPassCount : core::PassCount;\n"
     "    const bool qc = patch_enabled && passes > 1 && std::getenv(\"SU2_NATIVE_QC\") && std::getenv(\"SU2_NATIVE_QC\")[0] == '1';\n"
     "    const unsigned all_passes = qc ? passes + 1 : passes;"),
    ("    for (unsigned pass = 1; pass <= passes; ++pass) {\n      const double begin = report ? workers.seconds() : 0;",
     "    for (unsigned pass = 1; pass <= all_passes; ++pass) {\n      const double begin = report ? workers.seconds() : 0;"),
    ("      options.patch_only = patch_enabled && passes > core::PassCount && pass == passes;",
     "      options.patch_only = patch_enabled && passes > core::PassCount && pass >= passes;\n"
     "      options.qc_quality = qc && pass > passes;"),
    ("      if (passes > 1 && !options.patch_only) {\n        // Lower after odd passes",
     "      if (qc && pass == passes) QcClosureShifts(workers, working, budget, report);\n"
     "      if (passes > 1 && !options.patch_only) {\n        // Lower after odd passes"),
    ("  LocalCoreOutcome RunLocalCore(WorkerMesh& mesh, WorkerTrial& trial, ReferencePreparation& preparation,\n"
     "                               bool enable_surface) {",
     """  void QcClosureShifts(World& workers, Owned& working, SU2NativeLocal3D::MemoryBudget& budget, bool report) {
    namespace core = SU2NativeLocal3D;
    for (unsigned round = 0; round < 2; ++round) {
      const double start = workers.seconds();
      auto meeting = core::MeetBorderPoints(workers, working, budget, 0, false);
      std::vector<std::vector<core::BorderPoint>> outgoing(workers.size);
      std::set<Id> pull;
      size_t bad = 0;
      for (const auto& entry : working) {
        if (!(core::NodalMargin(entry.second) < core::BadMargin)) continue;
        ++bad;
        for (const auto& node : entry.second.cell.v)
          if (const auto* point = meeting.Find(node.id); point && pull.insert(node.id).second) {
            if (point->lower != workers.rank) outgoing[point->lower].push_back(*point);
            if (point->upper != workers.rank) outgoing[point->upper].push_back(*point);
          }
      }
      const auto received = workers.exchange(outgoing);
      for (const auto& point : received) pull.insert(point.id);
      core::BorderMeeting filtered;
      for (const auto& point : meeting.points)
        if (pull.count(point.id)) {
          filtered.points.push_back(point);
          filtered.rendezvous.push_back(point.id);
        }
      const auto shift = core::ShiftBorders(workers, working, filtered, core::Direction::Lower, budget, nullptr, true);
      if (report)
        std::cout << "QC0_SHIFT rank=" << workers.rank << " round=" << round << " bad=" << bad << " pull=" << pull.size()
                  << " border_points=" << meeting.points.size() << " sent=" << shift.sent << " received=" << shift.received
                  << " cells_after=" << shift.cells_after << " seconds=" << workers.seconds() - start << std::endl;
    }
  }

  LocalCoreOutcome RunLocalCore(WorkerMesh& mesh, WorkerTrial& trial, ReferencePreparation& preparation,
                               bool enable_surface) {"""),
])

patch_reps = [
    ("""    ++attempts;
    if (report_) ++counts_.attempts;
    Repair(seed->cell);
  }
}""", """    ++attempts;
    if (report_) ++counts_.attempts;
    Repair(seed->cell);
  }
  size_t qc0[3] = {0, 0, 0};
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live || !(mesh_.Margin(mesh_.cells_[cell].vertices) < BadMargin)) continue;
    bool border = false, surface = false;
    for (auto v : mesh_.cells_[cell].vertices) { border |= mesh_.points_[v].border; surface |= mesh_.points_[v].surface; }
    ++qc0[border ? 0 : surface ? 1 : 2];
  }
  std::fprintf(stderr, "QC0_PROBE_BAD sweep=%u border=%zu surface=%zu interior=%zu\\n", unsigned(mesh_.sweep_), qc0[0], qc0[1], qc0[2]);
}"""),
    ("    if (attempts == PatchAttemptsPerPass) {",
     "    if (attempts == (mesh_.options_.qc_quality && QcVariant() >= 2 ? size_t(400) : PatchAttemptsPerPass)) {"),
    ("""  const bool fewer_off = patch.off_after < patch.off_before && patch.bad_after <= patch.bad_before;
  const bool fewer_bad = patch.off_after <= patch.off_before && patch.bad_after < patch.bad_before;
  if (fewer_off || fewer_bad) return PatchRefusal::None;""",
     """  const bool fewer_off = patch.off_after < patch.off_before && patch.bad_after <= patch.bad_before;
  const bool fewer_bad = patch.off_after <= patch.off_before && patch.bad_after < patch.bad_before;
  if (fewer_off || fewer_bad) return PatchRefusal::None;
  if (mesh_.options_.qc_quality && QcVariant() >= 2 && patch.off_after <= patch.off_before &&
      patch.bad_after <= patch.bad_before) {
    // QC0 variant 2: lower shape debt (sum of 1 - margin over the bad cells) is progress too.
    double before = 0, after = 0;
    for (auto cell : patch.region) before += std::max(0.0, 1.0 - mesh_.Margin(mesh_.cells_[cell].vertices));
    for (const auto& vertices : patch.fresh) after += std::max(0.0, 1.0 - mesh_.Margin(vertices));
    if (after < before * (1 - 1e-6)) return PatchRefusal::None;
  }"""),
    ("// ---- Seeds (ZR1 2.5)",
     "int QcVariant() {\n  static const int value = [] { const char* v = std::getenv(\"SU2_NATIVE_QC_VARIANT\"); return v ? std::atoi(v) : 1; }();\n  return value;\n}\n\n// ---- Seeds (ZR1 2.5)"),
    ("""          if (!geometry_.WithinTolerance(query) || !geometry_.OnEntityFace(query)) {
            inside = false;
            return;
          }
          new_off += OffSurface(geometry_, query);""",
     """          const bool within = geometry_.WithinTolerance(query);
          if ((!within && !(mesh_.options_.qc_quality && QcVariant() >= 3)) || !geometry_.OnEntityFace(query)) {
            inside = false;
            return;
          }
          // QC0 variant 3: a new face beyond the tolerance counts as off (as engine geometry debt) instead of refusing.
          new_off += !within || OffSurface(geometry_, query);"""),
]
p = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp')
t = p.read_text()
for a, b in patch_reps:
    assert t.count(a) == 1, a[:80]
    t = t.replace(a, b)
if '#include <cstdio>' not in t:
    t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cstdio>\n', 1)
p.write_text(t)
print('QC0 prototype edits applied')
