"""Instrument the integrated six-rank candidate at the same boundaries as 689564."""
from pathlib import Path
import hashlib

prior = Path("build_coordinate.py").read_bytes()
assert __debug__ and hashlib.sha256(prior).hexdigest()=="196b44a85277dbe4e2f460beb2e39ca0df941f0d9f06cb796584ce884f76858e"
# Reuse only the input checks and observers, before the experimental front predictor.
source = prior.decode()
exec(compile(source[:source.index("study = ")], "build_coordinate.py", "exec"))
manifest = {f:sha for sha,f in (s.split() for s in Path("candidate.sha256").read_text().splitlines())}
assert (build.parent/"src").samefile(Path("../goal_build1/src"))
surface = "extern unsigned study_core, study_pass;\n" + surface


def read_candidate(unit,sha):
    # The H8 observer's default pins are for the unmodified solver.
    return read(unit,manifest.get("Common/src/adaptation/"+unit,sha))


def annotated(unit,sha):
    text = instrument(unit,sha)
    if unit!=run:
        return text
    capture = prefix.split('          auto checkpoint = ')[1].split('""")')[0]
    capture = change(capture, "!control.job_memory_limit || peak > control.job_memory_limit",
                     "peak > (uint64_t(19073) << 20) || (control.job_memory_limit && peak > control.job_memory_limit)")
    text = insert(text, "          run_pre_bl_surface_adapt();\n          if (const auto* pre_params",
                  "          auto checkpoint = "+capture)
    for stage in (1,2):
        text = insert(text, f'dump_cavity_snapshot("pre_pass{stage}");', f'study_core = {stage};')
    return insert(text, "          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),",
                  "          study_pass = pass;")


def compile_observed(unit,text,tmp):
    if unit=="CNativeRemesher3D.cpp":
        text = "unsigned study_core = 0, study_pass = 0;\n"+text
        capture = prefix.split('engine = insert(engine, "  *reference=std::move(pending);", """')[1].split('""")')[0]
        text = insert(text, "  *reference=std::move(pending);", capture)
        objects = [compile_unit(file,code,tmp) for file,code in [(cad_cpp,cad),(surface_cpp,surface),(unit,text)]]
        subprocess.run(["ld","-r",*objects,"-o",str(tmp/"stage.o")],check=True)
        return str(tmp/"stage.o")
    return compile_unit(unit,text,tmp)


original = read_candidate
os.environ["CPLUS_INCLUDE_PATH"] = str(build.parent/"src/Common/include/adaptation")
observer.read = annotated
observer.compile_copy = compile_observed
observer.main()
