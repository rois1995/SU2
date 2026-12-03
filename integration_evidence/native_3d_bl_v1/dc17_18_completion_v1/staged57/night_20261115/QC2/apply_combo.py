"""QC2 combined prototype (scratch only): the QC1 staged code (focus shifts + closure pass, DecidePatch) plus the QC2
surface-vertex move rung before the optimizer in every patch pass; a move is decided with the closure rules (far-face
excess bound and debt rule), as M4. Switch: SU2_NATIVE_QC2_MOVE=1 enables the moves (0 = the QC1 staged code alone).
Run from the repository root after the seven QC1 staged files were copied into the tree."""
from pathlib import Path
import re
src = Path(__file__).resolve().parent / 'apply_move.py'
move = src.read_text()
# The member functions block of the move rung, taken verbatim from apply_move.py.
start = move.index('bool PatchRepair::MoveRung(Slot seed) {')
end = move.index('  FinalFaces(patch);\n}', start) + len('  FinalFaces(patch);\n}')
functions = move[start:end].replace('\\\\n', '\\n')
p = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp'); t = p.read_text()
def rep(a, b):
    global t
    assert t.count(a) == 1, (a[:80], t.count(a)); t = t.replace(a, b)
rep("""    bool skin_changed = false;
  };""", """    bool skin_changed = false;
    bool move = false;  // QC2 prototype: a single surface-vertex move
  };""")
rep("""  PatchRefusal Optimize(Attempt& patch);""", """  PatchRefusal Optimize(Attempt& patch);
  // QC2 prototype
  bool MoveRung(Slot seed);
  PatchRefusal RepairMove(Slot vertex, long double step);
  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
  PatchRefusal FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context);
  void StageMoveCells(Attempt& patch, Transaction& transaction);
  size_t qc2_tries_ = 0, qc2_accepted_ = 0, qc2_seeds_ = 0, qc2_seeds_fixed_ = 0;
  double qc2_seconds_ = 0;
  std::array<size_t, PatchRefusalCount> qc2_refused_{};""")
rep("""    ++attempts;
    if (report_) ++counts_.attempts;
    Repair(seed->cell);
  }
}""", """    ++attempts;
    if (report_) ++counts_.attempts;
    if (QC2Move() && MoveRung(seed->cell)) continue;
    Repair(seed->cell);
  }
  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES closure=%d seeds=%zu seeds_fixed=%zu tries=%zu accepted=%zu seconds=%.3f refused=",
                 int(mesh_.options_.closure), qc2_seeds_, qc2_seeds_fixed_, qc2_tries_, qc2_accepted_, qc2_seconds_);
    for (auto n : qc2_refused_) std::fprintf(stderr, "%zu,", n);
    std::fprintf(stderr, "\\n");
  }
}

""" + functions)
rep("""      if (mesh_.options_.closure) patch.old_faces.back().excess = SampledExcess(geometry_, face);""",
    """      if (mesh_.options_.closure || patch.move) patch.old_faces.back().excess = SampledExcess(geometry_, face);""")
rep("""  const bool closure = mesh_.options_.closure;""", """  const bool closure = mesh_.options_.closure || patch.move;""")
rep("""// ---- Seeds (ZR1 2.5)""", """int QC2Move() {
  static const int value = [] { const char* v = std::getenv("SU2_NATIVE_QC2_MOVE"); return v ? std::atoi(v) : 0; }();
  return value;
}

// ---- Seeds (ZR1 2.5)""")
for inc in ('#include <cstdio>\n', '#include <cstdlib>\n'):
    if inc not in t:
        t = t.replace('#include <algorithm>\n', '#include <algorithm>\n' + inc, 1)
p.write_text(t); print('QC2 combined prototype applied')
