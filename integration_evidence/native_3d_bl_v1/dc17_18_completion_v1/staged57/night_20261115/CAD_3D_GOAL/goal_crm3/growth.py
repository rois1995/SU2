"""Insert the same private observer into the continuous and isolated executables."""
from pathlib import Path
assert __debug__

def instrument(text):
    def before(anchor,s):
        nonlocal text
        assert text.count(anchor)==1, anchor
        text=text.replace(anchor,s+'\n'+anchor)
    before('  for (unsigned layer = 1; layer <= options.max_layers; ++layer) {',Path('stage.inc').read_text())
    before('    if (n_cand == 0) break;', '''    record(layer,0,"scheduled",step_active);
    record(layer,0,"steps",actual_step);''')
    before('    // Assign tentative global IDs for this layer.', '''    record(layer,0,"collision",step_active);
    record(layer,0,"candidate",cand_top);''')
    before('      if (any_stopped) continue;', '''      record(layer,retry,"prisms",step_active);''')
    before('      // Keep every constraint reached during this displacement,', '''      record(layer,retry,"elastic",du);''')
    before('      std::vector<uint8_t> stop_wall_local(nv, 0);', '''      record(layer,retry,"corrected",du);''')
    before('      uint64_t bad_vol_global = bad_vol_local;', '''      record(layer,retry,"local_stop",stop_wall_local);
      stopped(layer,retry,'L',stop_wall_local);''')
    before('        size_t newly_stopped = 0;', '''        record(layer,retry,"global_stop",stop_wall_global);
        stopped(layer,retry,'G',stop_wall_global);''')
    before('    if (still_active == 0) break;', '''    record(layer,0,"kept",step_active);
    record(layer,0,"top",cand_top);
    record(layer,0,"motion",du);''')
    before('  result.generated_tets = size_t(next_cid - cell_id_base - reserved);\n  res.outer_skin', '''  phases.close();
  stops.close();''')
    return '#include <type_traits>\n'+text

if __name__=='__main__':
    import sys
    source=Path(sys.argv[1]).read_text()
    observed=instrument(source)
    assert len(observed)>len(source) and observed.count('record(layer,')==12
