#!/bin/bash
# QC1 release steps (CO2/release_steps.sh adapted), run once after Codex returns "No blocker: release" for pass N:
#   1. copy the reviewed staged files (staged_code/: five production files, two test files) into the tree; refuse
#      unless the tree was clean and each copied file equals its staged file and the staged set is the one reviewed
#      (staged_code.sha256 written when pass N started);
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff, fill BASE, ORDER_SHA and SOURCE_CHECK in build_fp3.py;
#   4. commit the QC1 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
QC1=$PWD
REPO=$(git rev-parse --show-toplevel)
REVIEW=reviews/codex_review_qc1_pass$N.md
[ "$(tail -n 1 "$REVIEW" | tr -d '\r')" = "No blocker: release" ] || { echo "pass $N is not a release"; exit 2; }
ORDER_SHA=$(sha256sum inputs/QC1_PLAN.md | cut -d' ' -f1)
[ "$(cut -d' ' -f1 reviews/order_pass$N.sha256)" = "$ORDER_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
(cd staged_code && sha256sum -c --quiet "../reviews/staged_code_pass$N.sha256") || { echo "staged code changed after pass $N"; exit 2; }
# Section 7(b): the scratch check passed on exactly the reviewed staged files (Codex QC1 pass 3, blocker 3).
python3 - "$N" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, re, sys
from pathlib import Path
plan = Path('inputs/QC1_PLAN.md').read_text()
EXPECTED_MESH = re.search(r'EXPECTED_SCRATCH_MESH=([0-9a-f]{64})', plan).group(1)
record = json.loads(Path('scratch_result.json').read_text())
reviewed = Path(f'reviews/staged_code_pass{sys.argv[1]}.sha256').read_bytes()
assert record['passed'] and Path(record['manifest']).read_bytes() == reviewed, record
assert record['manifest_sha256'] == hashlib.sha256(reviewed).hexdigest(), record
# The replay mesh the plan states for the reviewed code (QC1_PLAN.md section 7(c)).
assert record['replay_mesh_sha256'] == record['expected_mesh_sha256'] == EXPECTED_MESH, record
PYEOF
# The order digest file that build_fp3.verify_order reads (repository-relative name).
(cd "$REPO" && sha256sum "${QC1#$REPO/}/inputs/QC1_PLAN.md") > inputs/QC1_PLAN.sha256
# The verdict's digest (the verdict is Markdown and stays local; its digest is committed and verified by build_fp3).
sha256sum "$REVIEW" > "reviews/verdict_pass$N.sha256"
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
# (Codex QC1 pass 10, blocker 1) Nothing may be staged before the release: each commit holds only its own paths.
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
declare -A TARGET=(
  [CNativeLocalCore3D.hpp]=Common/include/adaptation
  [CNativeLocalCore3DShift.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DPass.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DPatch.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DPatchRungs.inc]=Common/src/adaptation/native_local
  [NativeRemeshRun.inc]=Common/src/adaptation/native_engine3d
  [CNativeLocalCore3DShift_tests.cpp]=UnitTests/Common/adaptation
  [CNativeLocalCore3DPatch_tests.cpp]=UnitTests/Common/adaptation
)
FILES=()
for name in "${!TARGET[@]}"; do
  dest="${TARGET[$name]}/$name"
  cp "$QC1/staged_code/$name" "$dest"
  cmp -s "$QC1/staged_code/$name" "$dest" || { echo "copy mismatch $dest"; exit 2; }
  FILES+=("$dest")
done
NEW=Common/src/adaptation/native_local/CNativeLocalCore3DPatchRungs.inc  # the one new file (untracked until the commit)
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- "$NEW") | sort)
expected=$(printf '%s\n' "${FILES[@]}" | sort)
[ "$changed" = "$expected" ] || { echo "unexpected changed set: $changed"; exit 2; }
git diff --stat -- "${FILES[@]}"
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
$GIT add "${FILES[@]}"
$GIT commit -q -m "QC1: core closure of the rank-border leftovers (focus shifts + one closure pass)

After the patch-only pass 5, two focus shifts pull the cells around the border points of bad cells to the
lower rank (each stage admitted; the round scratch released before the migration), then closure pass 6 runs
the quality sweep and the patches with the closure rules: 400 attempts, debt acceptance, and a face beyond
the tolerance counted as off with its sampled excess bounded by the faces it replaces (DecidePatch). Only
with the core patch repair on and more than one rank; every other path is unchanged. Changes the ordinary
S mesh (two-run rule). Design QC1/inputs/QC1_PLAN.md, Codex pass $N release.

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
BASE=$(git rev-parse --short=10 HEAD^)
# The production commit holds exactly the eight reviewed files, byte for byte.
[ "$(git diff --name-only HEAD^ HEAD | sort)" = "$expected" ] || { echo "production commit holds other paths"; exit 2; }
for name in "${!TARGET[@]}"; do
  git show "HEAD:${TARGET[$name]}/$name" | cmp -s - "$QC1/staged_code/$name" || { echo "committed $name differs"; exit 2; }
done
cd "$QC1"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
sed -i "s/^ORDER_SHA = 'FILL_ORDER_SHA'/ORDER_SHA = '$ORDER_SHA'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_qc1_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = " build_fp3.py
grep -q "^BASE = '$BASE'" build_fp3.py && grep -q "^ORDER_SHA = '$ORDER_SHA'" build_fp3.py \
  && grep -q "codex_review_qc1_pass$N.md" build_fp3.py || { echo "build_fp3.py not filled"; exit 2; }
files=$(find . -type f ! -name '*.md' ! -path './run_*/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build696/*' -size -1000k | sort)
for need in ./build_fp3.py ./run_controls_runtime.py ./run_full.py ./zr2_config.py ./compare_rows_strict.py \
            ./clock_fields_learned.json ./check_prefix_identity.py ./runtime_pins.py ./gate_chain.sh ./run_fixtures.py \
            ./check_serial_fixtures.py ./check_no_identity.py ./run_replay.py ./adopt_reference.py ./production.diff \
            ./scratch_chain.sh ./scratch_result.json ./scratch_counters.json ./inputs/QC1_PLAN.sha256 \
            ./identity_selfcheck.json "./reviews/verdict_pass$N.sha256"; do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/QC1/${f#./}"; done
$GIT add -f $NIGHT/CL11/run_cl11.py $NIGHT/CL11/finish_cl11.py $NIGHT/CL11/cap_checks.py $NIGHT/CL10/run/run.cfg \
  $NIGHT/CL11/cl10_report_sealed.json $NIGHT/CL10/reports/CL10_693.json.gz $NIGHT/CL10/run/rank_output/1/rank.*/stdout.gz \
  $NIGHT/ZR2/G5/build693/S1/trial1/full693_run1/run.cfg
# The replay streams and launch records the identity self-check reads (each stream < 1000 kB; meshes sealed instead).
for case in run_FAB2B run_FAB3B run_FAB4A; do
  $GIT add -f $NIGHT/QC2/$case/launch.json $NIGHT/QC2/$case/rank_output/1/rank.*/stdout
done
$GIT add -f $NIGHT/progress.md
# The evidence commit holds only night-folder evidence, and no Markdown file but progress.md.
bad=$(git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$' | grep -v "^$NIGHT/progress.md$")
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
$GIT commit -q -m "QC1 gate scripts and evidence (CO2 harness relabelled for build 696, two-run rule, identity checks; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -3
git push -q
echo "released: BASE=$BASE"
