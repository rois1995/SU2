"""Observe the free pairs and signed wall support without replacing the production patch object."""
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
observer_site = "    size_t invalid = 0, walls = 0;"
log = r"""
    const auto& pairs = params->CADAttachment()->patch_pairs;
    std::cout << "M6_PAIR raw=" << model.FreeCurvePairs().size() << " witnessed=" << pairs.size() << std::endl;
    for (const auto& pair : pairs) {
      const auto a = surface->CADPatchFaces(pair.facet_a), b = surface->CADPatchFaces(pair.facet_b);
      std::cout << "M6_PAIR a=" << pair.a << " b=" << pair.b << " sign=" << pair.relative_sign
                << " votes=" << surface->CADFaceNormalSign(pair.a) << "/" << surface->CADFaceNormalSign(pair.b)
                << " same_entity=" << (params->Entity(pair.facet_a)==params->Entity(pair.facet_b))
                << " forward=" << std::count(a.begin(),a.end(),pair.b)
                << " reverse=" << std::count(b.begin(),b.end(),pair.a) << std::endl;
    }
"""
hook = "        stub.write_text("
code = change(code, hook, "        check = change(check, observer_site, log + observer_site)\n" + hook)
# Insert the diagnostic in a new private fixture header without touching the old reader.
header = Path("../m6_fixture.hpp").read_text()
assert hashlib.sha256(header.encode()).hexdigest()=="4992ef0d2aa6234a4abbc0162b0403450c6cdb34d177c0aa84ea0bd151075f39"
insert = "    const auto before = stats.surface.splits_distance;"
Path("test_fixture.hpp").write_text(change(header, insert, Path("../interior.inc").read_text()+insert))
code = change(code, 'Path("../m6_fixture.hpp")', 'Path("test_fixture.hpp")')
exec(compile(code, "support_build.py", "exec"))
