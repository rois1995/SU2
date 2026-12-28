"""Build BL-6 and the isolated M6 event from the same candidate overlay, without changing the CFDHub build."""
from pathlib import Path
import hashlib
import json
import os
import shlex
import subprocess
import tempfile
import build_h8 as observer

root, build = observer.root, observer.build
assert __debug__ and hashlib.sha256(Path("build_h8.py").read_bytes()).hexdigest() == "9d7ffeb3d2fa138c24ec48e34ea7f0d74323686872e21eb66830aed2e1e05a55"
insert = observer.insert
original = observer.read
compile_unit = observer.compile_copy
overlay = root / "candidate"
header = "CNativeLocalBL3D.hpp"
run = "native_engine3d/NativeRemeshRun.inc"
bl = "native_local/CNativeLocalBL3D.cpp"


def include(text, prefix):
    old = '#include "' + prefix + header + '"'
    assert text.count(old) == 1
    return text.replace(old, '#include "' + str(overlay / header) + '"')


def instrument(name, sha):
    baseline = original(name, sha)
    if name not in (run, bl):
        return baseline
    text = include((overlay / Path(name).name).read_text(), "../../../include/adaptation/")
    if name == bl:
        return text
    text = insert(text, "    if (!pre_has_bl) {", """
    if (control.timings && !workers.rank)
      std::cout << "HEIGHT_ENTRY variable=" << config.GetAdap_BL_AdaptFirstHeight()
                << " existing=" << pre_has_bl << " faces=" << wing_faces_before << std::endl;
""")
    columns = Path("columns.inc").read_text().replace("wall_vol_alt_cap", "altitudes")
    text = insert(text, "      protection = ms.stitch.protection;", columns)
    text = insert(text, "        apply_h_node(outer_cells);", r"""
        if (control.timings) {
          std::ofstream out("sizes-" + std::to_string(workers.rank) + ".csv");
          out.exceptions(std::ios::badbit | std::ios::failbit);
          out << std::setprecision(17);
          for (const auto& entry : h_node)
            if (protection.outer_skin_vertices.count(entry.first))
              out << entry.first << ',' << entry.second << '\n';
          out.close();
        }
""")
    text = insert(text, "    const bool cad_ok = CertifyCADSurface(mesh, trial, preparation);", """
    {
      bl::BLFreeBase observed;
      observed.reference = preparation.pending->state.original;
      observed.wall_faces = wall.triangles.size();
      observed.working.swap(working);
      std::string err;
      const bool ok = bl::WriteBLFreeBase(workers, "after_h9.bin", observed, err);
      observed.working.swap(working);
      if (!ok) throw std::runtime_error(err);
      const auto peak = workers.reduce<uint64_t>(ProcessPeakRSS3D(), CPassiveComm::Op::SUM);
      if (workers.rank == 0) std::cout << "HEIGHT_STOP peak=" << peak << " h9=" << audit.passed << std::endl;
      if (peak > (uint64_t(19073) << 20) || workers.maximum(WithinTime() ? 0 : 1))
        throw std::runtime_error("Height experiment outside the event budget");
    }
""")
    return insert(text, "    if (!cad_ok) return false;", """
    if (audit.passed && cad_ok) {
      trial.detail = "Stopped at the recorded projection and CAD audit.";
      return false;
    }
""")


def tests(tmp, bl_obj):
    name = "CNativeLocalBL3D_tests.cpp"
    source = tmp / name
    source.write_text(include((overlay / name).read_text(), "../../../Common/include/adaptation/"))
    cmd, = [e for e in observer.commands if e["file"].endswith("/" + name)]
    flags = shlex.split(cmd["command"])
    obj = source.with_suffix(".o")
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote",str((build/cmd["file"]).resolve().parent),
                   "-c", str(source), "-o", str(obj)], cwd=build, check=True)
    link = shlex.split(subprocess.check_output(
        ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
    subprocess.run([link[0], "-o", str(root/"projection_tests"), "UnitTests/test_driver.p/test_driver.cpp.o",
                    str(obj), bl_obj, *link[link.index("-Wl,--as-needed"):]], cwd=build, check=True)


replay = Path("replay_m6.py").read_bytes()
assert hashlib.sha256(replay).hexdigest() == "bb6cec08c82b3abb9c6ca8627e13dbee2b0c470e82c11f2e67dcdf7b8c049988"
code = "def link_replay():" + replay.decode().split("def build():")[1].split("if __name__")[0]
assert code.count("dest, obj]") == 1
exec(compile(code.replace("dest, obj]", "dest, obj, *objects]"), "replay_m6.py", "exec"))
objects = []


def compile_observed(name, text, tmp):
    if name == "CNativeRemesher3D.cpp":
        text = include(text, "../../include/adaptation/")
    obj = compile_unit(name, text, tmp)
    objects.append(obj)
    if name == bl:
        tests(tmp, obj)
    if len(objects) == 3:
        link_replay()
    return obj


# The overlay header uses the unchanged sibling headers of the pinned CFDHub tree.
os.environ["CPLUS_INCLUDE_PATH"] = str(build.parent / "src/Common/include/adaptation")
observer.read = instrument
observer.compile_copy = compile_observed
observer.main()
