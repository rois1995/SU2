"""Use the isolated wall replay, the 690061 layer accounting and the candidate's production growth."""
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
source=Path(sys.argv[1])
prev=Path(sys.argv[2])
def checked(file, signature):
    assert sha256(file.read_bytes()).hexdigest()==signature, file
    return file.read_text()
lines=checked(prev,'5d7fb9bbda2963dc99552e055ce808a0b7e0e1b5213a9085c270764d0f70ee30').splitlines(True)
def take(lo, hi):
    return ''.join(lines[lo-1:hi])
def insert(text, target, added):
    assert text.count(target) == 1, target
    return text.replace(target, added + "\n" + target)
bl=checked(source/'CNativeLocalBL3D.cpp','6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b')
rows=checked(source/'CNativeLocalBLRows.inc','f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')
rows = insert(rows, 'struct Vertex {', Path('ledger.inc').read_text())
rows = insert(rows, '        changes.before += check.any;', '        original.at(cells[begin].level).add(check, end - begin);')
rows = insert(rows, '      changes.before += prism.before.any;', '      original.at(source->level).add(prism.before, 3);')
rows = insert(rows, '    changes.after -= half.before.any;', '    retired.at(layer).add(half.before, 3);')
rows = insert(rows, '      ++changes.inserted;', '''
      OwnedCell measured = layers.at(id);
      for (unsigned j = 0; j < 4; ++j) measured.sensor[j] = half.v[tet[j]].metric;
      Quality check;
      check.Count(measured);
      inserted.at(layer).add(check, 1);''')
rows = insert(rows, '  BLRowChanges changes;', '''
  rows::original = {};
  rows::retired = {};
  rows::inserted = {};''')
rows = insert(rows, '  return changes;', '''
  static unsigned invocation = 0;
  std::ofstream log("layers-" + std::to_string(++invocation) + "-" + std::to_string(world.rank) + ".csv");
  log.exceptions(std::ios::failbit | std::ios::badbit);
  for (size_t i = 1; i < rows::original.size(); ++i)
    if (rows::original[i].count)
      log << i << rows::original[i] << rows::retired[i] << rows::inserted[i] << '\\n';
  log.close();''')
assert bl.count('#include "CNativeLocalBLRows.inc"') == 1
body=bl.replace('#include "CNativeLocalBLRows.inc"',rows)
driver=take(5630,5667)+Path('probe.inc').read_text()+take(5769,5783)+take(5785,5830)
driver+=take(5891,5896)+Path('rebuild.inc').read_text()+take(5897,6049)+'    {\n'+take(6051,6070)
driver+='      std::cout << std::setprecision(17);\n'
driver+=take(6080,6134).replace('throw std::runtime_error("Missing tolerances")','1.e-4')
driver+="""
        if (!pcert.within_tolerance || pcert.expected_cad_faces!=(metric?8u:27u) ||
            pcert.covered_cad_faces!=pcert.expected_cad_faces || !pcert.continuous_tiles ||
            pcert.mesh_triangles_checked!=wall.triangles.size() || pcert.unproven_mesh_triangles ||
            pcert.unproven_cad_cells || pcert.failed_projections || pcert.occt_exceptions)
          throw std::runtime_error("Incomplete pre-BL proof");
"""
driver+=take(6139,6300).replace('const auto ms = bl::Extrude','auto ms = bl::Extrude')
driver+=take(6302,6304).replace('const auto& protection','auto& protection')+take(6308,6315)
driver+=take(6356,6362).replace('Id max_point=0','Id max_point=p_base')+take(6364,6367)
driver+=insert(take(6370,6411),'    const auto start=world.seconds();','    const double start_total=start;')
driver+=Path('finish.inc').read_text()+take(6416,6422)
assert not any(k in driver for k in ('records.', 'bl::study','save(', 'Missing tolerances'))
assert driver.count('int main(')==1 and 'rows::original = {};' in body
Path('grow.cpp').write_text(body+'\n'+driver)
