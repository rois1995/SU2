"""Replay only the initial p-curve visits behind the exception counter of 688969."""
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
here = Path(__file__).resolve().parent
src = next(e for e in json.loads((build / 'compile_commands.json').read_text())
           if e['file'].endswith('/CNativeCADReference3D.cpp'))
cpp = (build / src['file']).resolve()
code = cpp.read_text()
begin = code.index('// A thin trimmed region')
end = code.index('    const double du0 = ', begin)
piece = code[begin:end]
assert piece.count('++loc_occt_exc;') == 3
labels = [
    '"bad pcurve"',
    '(st == TopAbs_OUT ? "OUT" : "UNKNOWN") << " t=" << t << " lo=" << lo << " hi=" << hi << " u=" << uv.X() << " v=" << uv.Y()',
    '"Standard_Failure"'
]
parts = piece.split('++loc_occt_exc;')
piece = parts[0]
for label, text in zip(labels, parts[1:]):
    piece += '++loc_occt_exc; std::cout << std::setprecision(17) << "trim face=" << fi << " " << ' + label + ' << std::endl;' + text
code = '#include <iomanip>\n#include <iostream>\n' + code[:begin] + piece + '    continue;\n' + code[end:]
main = (here / 'full_cert.cpp').read_text()
i = main.index('    const auto start =')
j = main.index('    const double seconds =', i)
main = (main[:i] + '    tris.resize(1); tol.resize(1);\n' + main[i:j] +
        '    std::cout << "trim events=" << c.occt_exceptions << std::endl;\n' +
        main[main.index('  } catch (const std::exception& e)'):])
flags = shlex.split(src['command'])
link = shlex.split(subprocess.check_output(['../src/ninja', '-t', 'commands', 'UnitTests/test_driver'],
                                          cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=here) as tmp:
    path = Path(tmp) / 'trim_events.cpp'
    path.write_text(code + '\n' + main)
    cmd = flags[:flags.index('-MD')] + ['-iquote', str(cpp.parent), '-I../src/Common/include/adaptation',
                                         str(path), '-o', str(here / 'trim_events')]
    subprocess.run(cmd + link[link.index('-Wl,--as-needed'):], check=True, cwd=build)
