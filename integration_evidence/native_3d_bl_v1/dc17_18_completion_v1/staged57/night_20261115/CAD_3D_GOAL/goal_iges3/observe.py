"""Instrument the two remeshing units. Keep the CFD, solver driver and transfer objects."""
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

from build_h8 import build, compile_copy, insert, read, root

assert __debug__ and sys.argv[1:] in ([], ['--sources'])
cpp = 'CNativeRemesher3D.cpp'
local = 'native_local/CNativeLocalBL3D.cpp'
engine = read(cpp, '69de00059cf79ab1325fcddc2d2baeaa18331a881138ca865c60f7ca63efa9c1')
bl = read(local, '6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b')
run = read('native_engine3d/NativeRemeshRun.inc', 'a58157f16c7450a84e0ead87047f59c04b8c41a47728bda91d52cec88ec37b4c')
rows = read('native_local/CNativeLocalBLRows.inc', 'f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')
engine = insert(engine, '  *reference=std::move(pending);', '''
  if (!loaded) SU2Native3D::WriteReference("initial.native_ref", pending, ceiling, held);''')
engine = '''#include "../../include/adaptation/CNativeLocalBL3D.hpp"
namespace SU2NativeLocal3D {
void AuditExterior(const Owned&, int, const std::string&);
}
''' + engine.replace('"native_engine3d/NativeRemeshRun.inc"', '"NativeRemeshRun.inc"')
run = insert(run, '    if (!pre_has_bl) {', '''
    const std::string event = pre_has_bl ? "2" : "1";
    if (bl_wall_h0_samples) {
      std::ofstream out("height-" + event + "-" + std::to_string(workers.rank) + ".bin", std::ios::binary);
      out.exceptions(std::ios::failbit | std::ios::badbit);
      for (const auto& xyz_h : *bl_wall_h0_samples)
        out.write(reinterpret_cast<const char*>(xyz_h.data()), sizeof(xyz_h));
      out.close();
    }
    const auto checkpoint = [&](const std::string& path) {
      const auto start = workers.seconds();
      bl::BLFreeBase snap;
      snap.reference = preparation.pending->state.original;
      snap.wall_faces = count_wall_faces(working, *snap.reference);
      std::string error;
      snap.working.swap(working);
      const bool ok = bl::WriteBLFreeBase(workers, path, snap, error);
      snap.working.swap(working);
      if (!ok) throw std::runtime_error(error);
      const auto peak = workers.reduce<uint64_t>(ProcessPeakRSS3D(), CPassiveComm::Op::SUM);
      if (workers.rank == 0) std::cout << "BASE_SAVED file=" << path << " faces=" << snap.wall_faces
          << " peak=" << peak << " elapsed=" << workers.seconds() - start << std::endl;
    };''')
assert run.count('  run_pre_bl_surface_adapt();') == 2
run = run.replace('  run_pre_bl_surface_adapt();', '''  checkpoint("input-" + event + ".bin");
          run_pre_bl_surface_adapt();
          checkpoint("prebl-" + event + ".bin");''')
for tag, site in [('before', '    if (!outer_cells.empty()) {\n      bl::Mesh outer_mesh'),
                  ('after', '    // Use H8\'s final identifier ranges.')]:
    run = insert(run, site, f'    bl::AuditExterior(outer_cells, workers.rank, "outer-{tag}-" + event);')

# Keep before, retired and inserted rows disjoint. No branch in the solver consults the counts.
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
rows += Path('exterior.inc').read_text()
assert bl.count('#include "CNativeLocalBLRows.inc"') == 1
with tempfile.TemporaryDirectory(dir=root) as temp:
    tmp = Path(temp)
    (tmp/'NativeRemeshRun.inc').write_text(run)
    (tmp/'CNativeLocalBLRows.inc').write_text(rows)
    assert 'bl::AuditExterior(' in run and 'checkpoint("prebl-"' in run
    if sys.argv[1:]:
        sys.exit(0)
    link = shlex.split(subprocess.check_output(
        ['../src/ninja', '-f', 'candidate.ninja', '-t', 'commands', 'SU2_CFD/src/SU2_CFD'],
        cwd=build, universal_newlines=True).splitlines()[-1])
    assert link[1:3] == ['-o', 'SU2_CFD/src/SU2_CFD']
    objects = [compile_copy(cpp, engine, tmp), compile_copy(local, bl, tmp)]
    subprocess.run([link[0], '-o', str(root/'observe_cfd'), *objects, *link[3:]], cwd=build, check=True)
