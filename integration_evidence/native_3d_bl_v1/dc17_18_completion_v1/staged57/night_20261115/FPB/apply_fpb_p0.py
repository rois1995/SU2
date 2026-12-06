"""FPB P0 scratch prototype (FPB_PLAN.md rev 3, section 6). Scratch only: p0_chain.sh restores the exact files with
`git checkout` afterwards. Never staged, never released.

1. Verifies the rev-3 staged files against `reviews/staged_code_rev3.sha256` and the tree files against HEAD
   (each tree file must equal `git show HEAD:<path>`, and HEAD must hold the production files of `9f080d5b94`).
2. Copies the five staged production files into the tree (the staged test file is left out: P0 needs only the
   engine; the FPB unit tests are compiled in the release build).
3. Two scratch edits in the tree copy of CNativeEngine3D.cpp, each with an asserted unique anchor:
   - `SU2_NATIVE_FPB_CHUNK=K` overrides `ReverseProofChunk` in the share call (unset: the staged constant 32);
   - one stderr row per rank and event after the completeness test:
       FPB_P0 rank=<r> chunk=<K> path=fast|fallback
     (print-only; it counts how often the fallback path ran).
Usage: apply_fpb_p0.py [root]   (root = the repository root; default: the current directory).
"""
import hashlib
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
STAGED = HERE / 'staged_code'
MANIFEST = HERE / 'reviews/staged_code_rev3.sha256'
BASE = '9f080d5b94'
FILES = {
    'CNativeAffineReference.hpp': 'Common/include/adaptation/CNativeAffineReference.hpp',
    'CNativeAffineReference.cpp': 'Common/src/adaptation/CNativeAffineReference.cpp',
    'CNativeBoundaryParameters3D.hpp': 'Common/include/adaptation/CNativeBoundaryParameters3D.hpp',
    'CNativeBoundaryParameters3D.cpp': 'Common/src/adaptation/CNativeBoundaryParameters3D.cpp',
    'CNativeEngine3D.cpp': 'Common/src/adaptation/CNativeEngine3D.cpp',
}
ENGINE = FILES['CNativeEngine3D.cpp']

CHUNK_HELPER_ANCHOR = '/*! FPB fast path (several ranks):'
CHUNK_HELPER = '''// FPB P0 scratch only (never staged): SU2_NATIVE_FPB_CHUNK=K overrides ReverseProofChunk; 0 or text is refused by the
// share (std::invalid_argument inside the elected block).
size_t FpbP0Chunk() {
  const char* value = std::getenv("SU2_NATIVE_FPB_CHUNK");
  if (!value || !*value) return BoundaryParameterState::ReverseProofChunk;
  return static_cast<size_t>(std::strtoull(value, nullptr, 10));
}

'''
SHARE_CALL = '''    bounds = state.SharedFaceReverseBounds(faces, budget,
                                           {static_cast<unsigned>(world.rank), static_cast<unsigned>(world.size)});
'''
SHARE_CALL_P0 = '''    bounds = state.SharedFaceReverseBounds(faces, budget,
                                           {static_cast<unsigned>(world.rank), static_cast<unsigned>(world.size)},
                                           FpbP0Chunk());
'''
BRANCH = '''  if (complete) return true;
  // An entity is over its limit: the owner path decides, with the records that HEAD writes.
'''
BRANCH_P0 = '''  std::fprintf(stderr, "FPB_P0 rank=%d chunk=%zu path=%s\\n", world.rank, FpbP0Chunk(),
               complete ? "fast" : "fallback");  // FPB P0 scratch print
  if (complete) return true;
  // An entity is over its limit: the owner path decides, with the records that HEAD writes.
'''


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def git(root, *args):
    return subprocess.run(['git', '-C', str(root), *args], check=True, capture_output=True).stdout


def main():
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.')
    pins = {}
    for line in MANIFEST.read_text().splitlines():
        digest, name = line.split(None, 1)
        pins[name.strip()] = digest
    for name, target in FILES.items():
        assert sha(STAGED / name) == pins[name], f'{name}: staged file differs from the rev-3 manifest'
        tree = root / target
        assert tree.read_bytes() == git(root, 'show', f'HEAD:{target}'), f'{target}: tree differs from HEAD'
        assert git(root, 'show', f'HEAD:{target}') == git(root, 'show', f'{BASE}:{target}'), \
            f'{target}: HEAD differs from the staging base {BASE}'
    for name, target in FILES.items():
        (root / target).write_bytes((STAGED / name).read_bytes())
    engine = root / ENGINE
    text = engine.read_text()
    for old, new in ((CHUNK_HELPER_ANCHOR, CHUNK_HELPER + CHUNK_HELPER_ANCHOR), (SHARE_CALL, SHARE_CALL_P0),
                     (BRANCH, BRANCH_P0)):
        assert text.count(old) == 1, f'{ENGINE}: anchor not unique or missing:\n{old}'
        text = text.replace(old, new)
    assert '#include <cstdlib>' in text and '#include <cstdio>' in text
    engine.write_text(text)
    print('FPB P0 applied:', ', '.join(FILES.values()))


if __name__ == '__main__':
    main()
