"""QC2 research probe (scratch only; the chain restores the clean file): print-only stderr row for each engine move
trial (ladder kind 0): whether the moved vertex lies on the surface, whether the trial was certified, the step index
and the cavity size. Run from the repository root."""
from pathlib import Path
p = Path('Common/src/adaptation/native_engine3d/EngineTrial.cpp'); t = p.read_text()
a = """    if (participating)
      trial_checks.NoteLadder(move_trial ? 0 : 2, valid, trial_started, geometry_before, height_before);"""
b = """    if (participating && move_trial) {
      bool on_surface = false;
      for (const auto& face : slot_state.old->surface)
        on_surface |= std::find(face.v.begin(), face.v.end(), vertex) != face.v.end();
      std::fprintf(stderr, "QC2_MOVE surface=%d valid=%d trial=%u cells=%zu repairing=%d\\n", int(on_surface),
                   int(valid), trial, slot_state.old->cells.size(), int(repairing));
    }
    if (!move_trial && participating)
      std::fprintf(stderr, "QC2_TOPO valid=%d trial=%u\\n", int(valid), trial);
    if (participating)
      trial_checks.NoteLadder(move_trial ? 0 : 2, valid, trial_started, geometry_before, height_before);"""
assert t.count(a) == 1; t = t.replace(a, b)
t = t.replace('#include "EngineLegacyWall.hpp"\n', '#include "EngineLegacyWall.hpp"\n#include <cstdio>\n', 1)
p.write_text(t); print('probe applied')
