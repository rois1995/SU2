"""Replay the captured M6 mesh with the current patch code, exposing the existing interface refusal."""
from pathlib import Path
import hashlib
import sys


def change(text, before, after):
    assert text.count(before) == 1, before
    return text.replace(before, after)


assert __debug__ and sys.argv[1:] == ["--m6-stage"]
code = Path("../support_build.py").read_text()
assert hashlib.sha256(code.encode()).hexdigest()=="945d383c851098c5bfda2fa0a63f47f94ea901bb5bcb463c483727354988f6b6"
code = change(code, "2a4221c252de487462a240754e5324b7667049f2828b160bd3e386bbe30a8834",
              "69de00059cf79ab1325fcddc2d2baeaa18331a881138ca865c60f7ca63efa9c1")
code = change(code, "91aac4de82cc8b838af51261903eed1c9ef1cff81a43f4e159ff5579bc31b5ac",
              "898929e1d4dac4e885721a73ccad4e0d6a36d444f520e01bd13468329cafb343")
code = change(code, "    objs = [obj]", r'''
    patch = cpp.parent/"native_local/CNativeLocalCore3DPatch.cpp"
    assert hashlib.sha256(patch.read_bytes()).hexdigest()=="866924ac73d658fb8bfd1b35e053946155f759ea1129dceed03d43e9b4d49c21"
    body = change(patch.read_text(), "return SU2Native3D::ValidatePrescribedInterface(old, patch.proposal.cells, skin,",
                  "auto valid = SU2Native3D::ValidatePrescribedInterface(old, patch.proposal.cells, skin,")
    body = change(body, "? PatchRefusal::None\n             : PatchRefusal::Interface;",
        """;
    if (!valid) {
      std::cout << "M6_INTERFACE cells=" << old.size() << " reason=" << reason << " old=";
      for (const auto& cell : old) {
        for (const auto& v : cell.v) std::cout << v.id << ",";
        std::cout << "/";
      }
      std::cout << std::endl;
    }
    return valid ? PatchRefusal::None : PatchRefusal::Interface;""")
    temp = Path(tmp)/patch.name
    temp.write_text(body)
    objs = [obj, str(temp.with_suffix(".o"))]
    flags = shlex.split(next(e["command"] for e in json.loads((build/"compile_commands.json").read_text())
                             if e["file"].endswith("/"+patch.name)))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(patch.parent),
                   "-c", str(temp), "-o", objs[-1]], cwd=build, check=True)''')
exec(compile(code, "support_build.py", "exec"))
