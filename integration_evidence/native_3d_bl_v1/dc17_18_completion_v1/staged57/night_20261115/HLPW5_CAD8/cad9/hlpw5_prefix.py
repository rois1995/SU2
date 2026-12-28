"""Capture the fresh HLPW5 authority, the exact composed input and the first pass under six owners."""
from pathlib import Path
import shlex
import subprocess
import tempfile

from build_h8 import build, compile_copy, insert, read, root

assert __debug__ and not Path("run.log").exists() and not Path("prefix_cfd").exists()
cpp = "CNativeRemesher3D.cpp"
engine = read(cpp, "69de00059cf79ab1325fcddc2d2baeaa18331a881138ca865c60f7ca63efa9c1")
run = read("native_engine3d/NativeRemeshRun.inc", "9ac5134dd15b0d393a683cd1cb4dfa8f11c7e7d6c7ff3eca4d31c0ac2c3f396b")
engine = insert(engine, "  *reference=std::move(pending);", """
  if (loaded || !pending.original || !pending.original->Parameters() || !pending.original->Parameters()->CADAttachment())
    throw std::runtime_error("Expected a fresh CAD authority");
  SU2Native3D::WriteReference("initial.native_ref", pending, ceiling, held);
""")
stub = '"native_engine3d/NativeRemeshRun.inc"'
assert engine.count(stub) == 1
engine = engine.replace(stub, '"NativeRemeshRun.inc"')
# Stop before pass 2 without changing any pass-1 options, including the first ownership shift.
run = insert(run, "      // Pass 1 skips the patches (the border moves after it)", "      if (pass > 1) break;")
run = insert(run, "        // Pull any remaining long OR short surface rank-border edges", "        return;")
run = insert(run, "          run_pre_bl_surface_adapt();\n          if (const auto* pre_params", """
          auto checkpoint = [&](const char* path) {
            bl::BLFreeBase snap;
            snap.reference = preparation.pending->state.original;
            snap.wall_faces = count_wall_faces(working, *snap.reference);
            const auto cells = workers.reduce<uint64_t>(working.size(), CPassiveComm::Op::SUM);
            std::string err;
            snap.working.swap(working);
            const bool ok = bl::WriteBLFreeBase(workers, path, snap, err);
            snap.working.swap(working);
            const auto peak = workers.reduce<uint64_t>(ProcessPeakRSS3D(), CPassiveComm::Op::SUM);
            if (workers.rank == 0) std::cout << "PREFIX_CAPTURE file=" << path << " ok=" << ok
                << " faces=" << snap.wall_faces << " cells=" << cells << " peak=" << peak
                << " elapsed=" << workers.seconds() - t0 << std::endl;
            if (!ok) throw std::runtime_error(err);
            if (!control.job_memory_limit || peak > control.job_memory_limit)
              throw std::runtime_error("Prefix outside the job memory limit");
          };
          checkpoint("input.bin");
""")
run = insert(run, "          if (const auto* pre_params = preparation.pending->state.original->Parameters();", """
          checkpoint("after1.bin");
          trial.detail = "Stopped at the recorded first CAD surface pass.";
          return false;
""")
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build, text=True).splitlines()[-1])
assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
with tempfile.TemporaryDirectory(dir=root) as work:
    tmp = Path(work)
    (tmp / "NativeRemeshRun.inc").write_text(run)
    obj = compile_copy(cpp, engine, tmp)
    subprocess.run([link[0], "-o", str(root / "prefix_cfd"), obj, *link[3:]], cwd=build, check=True)
