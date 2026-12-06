"""GQA rev 1 prototype (GQA_PLAN.md section 7): put the staged code (GQA/staged_code, manifest staged_code.sha256) into
the tree and replace its enablement by a SCRATCH environment switch, so one prototype driver runs every variant:

  SU2_NATIVE_GQA unset or 0   rules off; the print-only row NATIVE3D_LOCAL_GQA (stall census) on   (variant 0)
  bit 1                       2.2 split rule on                                                   (variant S)
  bit 2                       2.3 far-face count rule on                                          (variant F)
  3                           both                                                                (variant SF)

Every switch is ANDed with QC1's `closure` branch, as in the staged code. The scratch switch is never committed: the
chain restores the exact files with `git checkout` (also from its EXIT trap). Asserts: every target file equals HEAD
before the copy, every staged file has its manifest sha256, each anchor occurs exactly once.
Usage: apply_gqa_proto.py [--list] [--root <repo root>]  (--list prints the changed files, one per line)."""
from argparse import ArgumentParser
import hashlib
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
STAGED = HERE / 'staged_code'
MANIFEST = HERE / 'staged_code.sha256'
TARGETS = {
    'CNativeLocalCore3D.hpp': 'Common/include/adaptation/CNativeLocalCore3D.hpp',
    'CNativeLocalSurface3D.hpp': 'Common/include/adaptation/CNativeLocalSurface3D.hpp',
    'CNativeLocalCore3DPatch.cpp': 'Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp',
    'CNativeLocalCore3DSurface.cpp': 'Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp',
    'CNativeLocalSurfaceGeometry3D.cpp': 'Common/src/adaptation/native_local/CNativeLocalSurfaceGeometry3D.cpp',
    'NativeRemeshRun.inc': 'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc',
}
REMESHER = 'Common/src/adaptation/CNativeRemesher3D.cpp'  # prototype only: <cstdlib> for std::getenv

ENABLE_OLD = """      options.split_bound = closure;
      options.far_bound = closure;
      options.gqa_rows = closure;
"""
ENABLE_NEW = """      // GQA PROTOTYPE (scratch, never committed): SU2_NATIVE_GQA bit 1 = split rule, bit 2 = far-face count rule.
      options.split_bound = closure && (GqaPrototypeBits() & 1u);
      options.far_bound = closure && (GqaPrototypeBits() & 2u);
      options.gqa_rows = closure;
"""
BITS_ANCHOR = """  // Print-only row of GQA (R11):"""
BITS_NEW = """  // GQA PROTOTYPE (scratch, never committed): the variant bits of SU2_NATIVE_GQA (the same value on every rank).
  static unsigned GqaPrototypeBits() {
    const char* value = std::getenv("SU2_NATIVE_GQA");
    return value ? static_cast<unsigned>(std::strtoul(value, nullptr, 10)) : 0u;
  }

  // Print-only row of GQA (R11):"""
INCLUDE_ANCHOR = '#include <chrono>\n'
INCLUDE_NEW = '#include <chrono>\n#include <cstdlib>  // GQA PROTOTYPE (scratch): std::getenv\n'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def replace_once(text, old, new, where):
    assert text.count(old) == 1, f'{where}: anchor occurs {text.count(old)} times: {old[:60]!r}'
    return text.replace(old, new)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    files = sorted(list(TARGETS.values()) + [REMESHER])
    if args.list:
        print('\n'.join(files))
        return
    root = Path(args.root)
    manifest = dict(line.split()[::-1] for line in MANIFEST.read_text().splitlines() if line.strip())
    for name, target in TARGETS.items():
        assert sha(STAGED / name) == manifest[name], f'staged {name} differs from its manifest'
    for target in files:
        head = subprocess.run(['git', '-C', str(root), 'show', f'HEAD:{target}'], capture_output=True, check=True).stdout
        assert (root / target).read_bytes() == head, f'{target} differs from HEAD'
    for name, target in TARGETS.items():
        text = (STAGED / name).read_text()
        if name == 'NativeRemeshRun.inc':
            text = replace_once(text, ENABLE_OLD, ENABLE_NEW, name)
            text = replace_once(text, BITS_ANCHOR, BITS_NEW, name)
        (root / target).write_text(text)
    remesher = root / REMESHER
    remesher.write_text(replace_once(remesher.read_text(), INCLUDE_ANCHOR, INCLUDE_NEW, REMESHER))
    print(f'GQA prototype applied ({len(files)} files)')


if __name__ == '__main__':
    main()
