"""Private instrumented M6 checkpoint run. Use the existing observer build and H6/H8 measures."""
from pathlib import Path
import hashlib
import build_h8 as observer

assert __debug__ and hashlib.sha256(Path("build_h8.py").read_bytes()).hexdigest() == "9d7ffeb3d2fa138c24ec48e34ea7f0d74323686872e21eb66830aed2e1e05a55"
original = observer.read
insert = observer.insert


def instrument(name, sha):
    text = original(name, sha)
    if not name.endswith("/NativeRemeshRun.inc"):
        return text
    text = insert(text, "    if (!pre_has_bl) {", """
    if (control.timings && !workers.rank)
      std::cout << "HEIGHT_ENTRY variable=" << config.GetAdap_BL_AdaptFirstHeight()
                << " existing=" << pre_has_bl << " faces=" << wing_faces_before << std::endl;
""")
    text = insert(text, "    std::vector<double> wall_vol_alt_cap;", """
    if (std::getenv("STUDY_EQUAL_SAMPLES")) {
      if (specs.size() != 1 || all_h0_samples.empty()) throw std::runtime_error("Need samples and one nominal height");
      for (auto& sample : all_h0_samples) sample.h0 = specs.front().h0;
    }
""")
    text = insert(text, "      protection = ms.stitch.protection;", Path("columns.inc").read_text())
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
    if (std::getenv("STUDY_STOP_AFTER_H9")) {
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
      trial.detail = "Stopped at the recorded H9 audit.";
      return false;
    }
""")
    return text


# Reuse the isolated driver against the same three private observer objects.
import json
import os
import shlex
import subprocess
import tempfile

replay = Path("replay_m6.py").read_bytes()
assert hashlib.sha256(replay).hexdigest()=="bb6cec08c82b3abb9c6ca8627e13dbee2b0c470e82c11f2e67dcdf7b8c049988"
code = "def build():" + replay.decode().split("def build():")[1].split("if __name__")[0]
assert code.count("dest, obj]")==1
exec(compile(code.replace("dest, obj]","dest, obj, *observed]"),"replay_m6.py","exec"))
observed = []
compile_unit = observer.compile_copy


def save_object(name, text, tmp):
    result = compile_unit(name,text,tmp)
    observed.append(result)
    if len(observed)==3:
        build()
    return result


observer.read = instrument
observer.compile_copy = save_object
observer.main()
