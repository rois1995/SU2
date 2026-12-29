"""Rebind the surface refusal to the edge key for the single corrected HLPW5 replay."""
from pathlib import Path
import hashlib

raw = Path("build_wall.py").read_bytes()
assert __debug__ and hashlib.sha256(raw).hexdigest()=="71c351c1520142df201d01ffdd8acb2fd9ba6fb0199274e94dce77af53bdd0fb"
text = raw.decode()


def replace(old, new):
    global text
    assert text.count(old)==1
    text = text.replace(old, new)


replace("volume_wall.patch","active.patch")
replace('for part,sha in (("Patch.cpp",', '''for part,sha in (("Surface.cpp","c6d8b9d1276de6162b75a8ae619a788854f1072e27554c27782db3249db02fa2"),
                     ("Patch.cpp",''')
replace('    def link_exe(path, objects):','''    surface = "CNativeLocalCore3DSurface.cpp"
    surface_obj = compile_copy("native_local/"+surface,(tmp/surface).read_text(),tmp)
    def link_exe(path, objects):''')
replace('tests+[obj]', 'tests+[obj,surface_obj]')
replace('    link_exe("direct",[driver])','')
replace('[driver,obj]', '[driver,obj,surface_obj]')
exec(compile(text, "build_active_overlay.py", "exec"))
