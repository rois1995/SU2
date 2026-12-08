"""F1 scratch-only verification hook (never staged, never committed into the tree).

Applied by scratch_chain.sh on top of the six staged F1 files in the tree, before the scratch build, and removed by the
restore (git checkout). It edits only Common/src/adaptation/CNativeBoundaryParameters3D.cpp:
  - with SU2_NATIVE_F1_VERIFY=1, every face whose bound the reverse proof takes from a held step-C value (design F1) is
    ALSO computed by EntityFaceError at the same place in the loop (the build-699 computation), and the bits are
    compared; the proof still uses the held value;
  - at the end of each OwnedFaceReverseBounds call one stderr row
    NATIVE3D_F1_VERIFY switch=<0|1> faces=<owned faces> shared=<0|1> step_c=<held values used> equal=<n> differ=<n>
    first_differ_face=<index or -1>
    (the switch-off row has step_c and zero comparisons; the row is printed only when options.timings is on, i.e. a
    timer session is live).
No decision reads any of it. Usage: apply_verify.py --root <tree root>  |  --check (dry text check on the staged copy)
"""
from argparse import ArgumentParser
from pathlib import Path

HERE = Path(__file__).resolve().parent
TARGET = 'Common/src/adaptation/CNativeBoundaryParameters3D.cpp'

INCLUDE_ANCHOR = '#include "../../include/adaptation/CNativeTimerTree3D.hpp"\n'
HELPER = '''#include <cstdlib>
#include <iostream>
// F1 scratch verify (never committed): held step-C bound vs the build-699 computation of the same face.
namespace F1Verify {
inline bool Switch() {
  static const bool on = [] { const char* v = std::getenv("SU2_NATIVE_F1_VERIFY"); return v && v[0] == '1'; }();
  return on;
}
struct Counts { long long step_c = 0, equal = 0, differ = 0, first = -1; };
inline thread_local Counts counts;
template <class F> void Check(bool step_c, double held, size_t index, F compute) {
  if (!step_c) return;
  ++counts.step_c;
  if (!Switch()) return;
  const double value = compute();
  if (::SU2Native3D::geometry_certificates::Bits(value) == ::SU2Native3D::geometry_certificates::Bits(held)) ++counts.equal;
  else { ++counts.differ; if (counts.first < 0) counts.first = (long long)index; }
}
inline void Report(size_t faces, bool shared) {
  if (SU2NativeTiming3D::current_frame != nullptr)
    std::cerr << "NATIVE3D_F1_VERIFY switch=" << int(Switch()) << " faces=" << faces << " shared=" << int(shared)
              << " step_c=" << counts.step_c << " equal=" << counts.equal << " differ=" << counts.differ
              << " first_differ_face=" << counts.first << std::endl;
  counts = {};
}
}  // namespace F1Verify
'''
CHECK_ANCHOR = '''    const double bound =
        reused   ? reused->bound
        : step_c ? (*held)[index]
                 : EntityFaceError(face.facet, bindings, points, &budget, SurfaceQueryNeed::Magnitude().ForMarker());
'''
CHECK = CHECK_ANCHOR + '''    F1Verify::Check(step_c, bound, index, [&] {  // F1 scratch verify
      return EntityFaceError(face.facet, bindings, points, &budget, SurfaceQueryNeed::Magnitude().ForMarker());
    });
'''
REPORT_ANCHOR = '''    reverse = std::isfinite(bound) && bound >= 0 ? std::max(reverse, bound) : INFINITY;
  }
  std::vector<double> result;
  result.reserve(bounds.size());
'''
REPORT = '''    reverse = std::isfinite(bound) && bound >= 0 ? std::max(reverse, bound) : INFINITY;
  }
  F1Verify::Report(owned_faces.size(), held != nullptr);  // F1 scratch verify
  std::vector<double> result;
  result.reserve(bounds.size());
'''


def patched(text):
    for anchor in (INCLUDE_ANCHOR, CHECK_ANCHOR, REPORT_ANCHOR):
        assert text.count(anchor) == 1, f'anchor not unique: {anchor[:60]!r}'
    text = text.replace(INCLUDE_ANCHOR, INCLUDE_ANCHOR + HELPER)
    text = text.replace(CHECK_ANCHOR, CHECK)
    return text.replace(REPORT_ANCHOR, REPORT)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--root')
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    if args.check:
        patched((HERE / 'staged_code' / Path(TARGET).name).read_text())
        print('apply_verify: anchors found in the staged copy')
    else:
        path = Path(args.root) / TARGET
        path.write_text(patched(path.read_text()))
        print(f'apply_verify: {TARGET} patched')
