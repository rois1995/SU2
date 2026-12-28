"""Compile a private, measurement-only copy of the M->S pass in the configured SU2 build."""
import hashlib
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
here = Path(__file__).resolve().parent
db = json.loads((build / "compile_commands.json").read_text())
src = next(item for item in db if item["file"].endswith("/CNativeCADReference3D.cpp"))
cpp = (build / src["file"]).resolve()
print("CAD source SHA256", hashlib.sha256(cpp.read_bytes()).hexdigest(), flush=True)
code = cpp.read_text()


def inject(start, extra):
    global code
    if code.count(start) != 1:
        raise RuntimeError("Review diagnostic instrumentation for " + start)
    code = code.replace(start, extra + "\n" + start)


# Record the winning witness (0 centroid, 1..3 vertices, 4..6 edges, 7..12 interior).
# No distance formula, search, sample, threshold or evaluation order changes.
recorded = '    uint8_t sample = 0;' in code
inject('    auto eval_weight = [&](const std::array<double, 3>& w) {', ('' if recorded else '    int sample = 0;') + '''
    int winner = 0;
    Point witness = centroid, target = pc.point;
    double vertex_err = 0.0, edge_err = 0.0;
    int max_edge = -1;
''')
if not recorded:
    inject('      const auto pr = query_point_dist(q, tri_hint, tol_i, pt);', '      ++sample;')
condition = 'pr.distance > tri_max || tri_ptype == 2' if recorded else 'pr.distance > tri_max'
inject('        if (' + condition + ') {', '''
        if (sample <= 3) vertex_err = std::max(vertex_err, pr.distance);
        if (sample >= 4 && sample <= 6 && pr.distance > edge_err) {
          edge_err = pr.distance;
          max_edge = sample - 4;
        }
        if (''' + condition + ''') {
          winner = sample;
          witness = q;
          target = pr.point;
        }
''')
inject('    loc_m2s[i] = tri_max;', ('''
    if (winner != loc_winner[i]) throw std::runtime_error("Mismatched winning witness");
''' if recorded else '') + r'''
    if (tri_has_valid && tri_max > tol_i)
      std::fprintf(probe_output, "%zu,%d,%d,%.17g,%.17g,%.17g,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n",
                   i, tri_face, winner, tri_max, vertex_err, edge_err, max_edge,
                   witness.x, witness.y, witness.z, target.x, target.y, target.z);
''')
coverage = ''
if recorded:
    coverage = '  if (mpi_rank == 0) std::cout << "M2S_UNPROVEN " << cert.unproven_mesh_triangles << std::endl;\n'
inject('  // 2. S -> M via deterministic error-bounded UV reference sampling of every trimmed TopoDS_Face.',
       coverage + '  return cert; // End diagnostic after M->S. This program never returns a CAD verdict.')
code = '#include <cstdio>\nstatic FILE* probe_output;\n' + code + (here / 'probe_main.inc').read_text()
flags = shlex.split(src['command'])
flags = flags[:flags.index('-MD')]
# Reuse the exact linker inputs of the configured build, without any test-driver objects.
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=here) as tmp:
    path = Path(tmp) / 'probe.cpp'
    path.write_text(code)
    cmd = flags + ['-iquote', str(cpp.parent), str(path), '-o', str(here / 'probe')]
    cmd += link[link.index('-Wl,--as-needed'):]
    subprocess.run(cmd, check=True, cwd=build)
