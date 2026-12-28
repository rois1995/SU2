"""Build the private H6-H9 observer from verified copies of the three production translation units."""
from pathlib import Path
import hashlib
import json
import os
import shlex
import subprocess
import tempfile

root = Path.cwd()
build = Path(os.environ["STUDY"]) / "build"
src = build.parent / "src/Common/src/adaptation"
commands = json.loads((build / "compile_commands.json").read_text())
assert __debug__ and not (root / "run.log").exists() and not (root / "observe_cfd").exists()


def read(name, digest):
    data = (src / name).read_bytes()
    assert hashlib.sha256(data).hexdigest() == digest, name
    return data.decode()


def insert(text, target, added):
    assert text.count(target) == 1, target
    return text.replace(target, added + "\n" + target)


def compile_copy(name, text, tmp):
    unit = src / name
    entry, = [e for e in commands if e["file"].endswith("/" + unit.name)]
    assert (build / entry["file"]).samefile(unit)
    flags = shlex.split(entry["command"])
    source = tmp / unit.name
    source.write_text(text)
    obj = str(source.with_suffix(".o"))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(unit.parent), "-iquote", str(src / "native_engine3d"),
                   "-c", str(source), "-o", obj], cwd=build, check=True)
    return obj


def main():
    link = shlex.split(subprocess.check_output(
        ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build, text=True).splitlines()[-1])
    assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
    remesher = "CNativeRemesher3D.cpp"
    local = "native_local/CNativeLocalBL3D.cpp"
    measures = "native_local/CNativeLocalCore3DMeasures.cpp"
    engine = read(remesher, "69de00059cf79ab1325fcddc2d2baeaa18331a881138ca865c60f7ca63efa9c1")
    bl = read(local, "b55658a79e32fbf009173b792cd532f36b5ce7f97b4e16532dc9c74c4102b418")
    shape = read(measures, "32a80e005bca565c5d571f530e980e8e9419d04102871dd008ac02bb9d0ded5e")
    run = read("native_engine3d/NativeRemeshRun.inc", "9ac5134dd15b0d393a683cd1cb4dfa8f11c7e7d6c7ff3eca4d31c0ac2c3f396b")
    stub = '"native_engine3d/NativeRemeshRun.inc"'
    assert engine.count(stub) == 1
    engine = '#include "../../include/adaptation/CNativeLocalBL3D.hpp"\n' + """
namespace SU2NativeLocal3D {
void AuditExterior(const Owned&, const BLProtectionState&, int, const char*);
}
""" + engine.replace(stub, '"NativeRemeshRun.inc"')
    shape += "\n" + Path("measure_h8.inc").read_text()
    bl = insert(bl, "    // Advance front surface.\n", Path("measure_growth.inc").read_text())
    for tag, cells, target in (
        ("before", "outer_cells", "    if (!outer_cells.empty()) {\n      bl::Mesh outer_mesh"),
        ("after", "outer_cells", "    working.merge(outer_cells);"),
        ("final", "working", "    const auto audit = bl::VerifyBLFirstHeights("),
    ):
        run = insert(run, target, f'    bl::AuditExterior({cells}, protection, workers.rank, "{tag}");')
    if (root / "measure_front.inc").exists():
        shape += "\n" + Path("measure_front.inc").read_text()
        engine = insert(engine, "void AuditExterior(", "class Mesh;\nvoid AuditSkin(const WallSurfaceMesh&, const BLWallFrame&);\n"
                        "void AuditSizes(const std::unordered_map<Id, double>&, const BLProtectionState&, int);\n"
                        "void AuditEdges(const Mesh&, int, int);")
        run = insert(run, "      protection = ms.stitch.protection;",
                     "      if (workers.rank == 0) bl::AuditSkin(ms.extrusion.outer_skin, frame);")
        run = insert(run, "        apply_h_node(outer_cells);",
                     "        bl::AuditSizes(h_node, protection, workers.rank);\n"
                     "        bl::AuditEdges(bl::Mesh(outer_cells, true), workers.rank, 0);")
        run = insert(run, "    if (!outer_cells.empty()) {\n      bl::Mesh outer_mesh", """
    // Save the two disjoint volumes in the v2 layout for independent geometric checks, with no reference payload.
    auto snapshot = [&](const char* path, Owned& cells) {
      bl::BLFreeBase snap;
      std::string err;
      snap.working.swap(cells);
      const bool ok = bl::WriteBLFreeBase(workers, path, snap, err);
      snap.working.swap(cells);
      if (!ok) throw std::runtime_error(err);
      const auto peak = workers.reduce<uint64_t>(ProcessPeakRSS3D(), CPassiveComm::Op::SUM);
      if (workers.rank == 0) std::cout << "FRONT_GEOMETRY file=" << path << " peak=" << peak << std::endl;
    };
    snapshot("front-outer.bin", outer_cells);
    snapshot("front-protected.bin", working);
""")
        run = insert(run, "      bl::CoreOptions h8_opts;", "      bl::AuditEdges(outer_mesh, workers.rank, 1);")
        run = insert(run, "      outer_mesh.WriteBack(outer_cells, cids);",
                     "      bl::AuditEdges(outer_mesh, workers.rank, 2);")
    with tempfile.TemporaryDirectory(dir=root) as work:
        tmp = Path(work)
        (tmp / "NativeRemeshRun.inc").write_text(run)
        objects = [compile_copy(name, text, tmp) for name, text in
                   [(measures, shape), (local, bl), (remesher, engine)]]
        subprocess.run([link[0], "-o", str(root / "observe_cfd"), *objects, *link[3:]], cwd=build, check=True)


if __name__ == "__main__":
    main()
