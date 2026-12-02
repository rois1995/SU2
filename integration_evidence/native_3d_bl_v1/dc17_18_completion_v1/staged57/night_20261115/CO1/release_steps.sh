#!/bin/bash
# CO1 release steps, run once after Codex returns "No blocker: release" for pass N (argument):
#   1. apply the production change (the reviewed shortcut file) and check that the diff is exactly section 2;
#   2. commit it (production commit; its parent is BASE);
#   3. write production.diff, fill BASE and SOURCE_CHECK in build_fp3.py;
#   4. commit the CO1 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
CO1=$PWD
REPO=$(git rev-parse --show-toplevel)
REVIEW=reviews/codex_review_co1_pass$N.md
[ "$(tail -n 1 "$REVIEW" | tr -d '\r')" = "No blocker: release" ] || { echo "pass $N is not a release"; exit 2; }
[ "$(cut -d' ' -f1 reviews/order_pass$N.sha256)" = "$(sha256sum inputs/CO1_PLAN.md | cut -d' ' -f1)" ] || { echo "plan changed after pass $N"; exit 2; }
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
TARGET=Common/src/adaptation/CNativePredicates3D.cpp
cp "$CO1/scratch_src/CNativePredicates3D.shortcut.cpp" "$TARGET"
added=$(git diff --numstat -- "$TARGET" | awk '{print $1" "$2}')
[ "$added" = "8 0" ] || { echo "unexpected diff size: $added"; git checkout -- "$TARGET"; exit 2; }
git diff -- "$TARGET"
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
$GIT add "$TARGET"
$GIT commit -q -m "CO1: exact-zero shortcut in the 3D orientation determinant (identical results)

Determinant() fell to the big-integer path for exactly degenerate inputs (flat chart triangles in the
PlanarReference area checks: 98 % of the exact calls). When all six products are exactly zero (no
underflow is possible for binary64 differences in the 80-bit long double, guarded at compile time),
the exact determinant is zero; return +0 as Rounded(0) does. Counters unchanged. Replay A/B of the G5
event 1: 512.2 s -> 458.6 s, same mesh. Design CO1/inputs/CO1_PLAN.md, Codex pass $N release.

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
BASE=$(git rev-parse --short=10 HEAD^)
cd "$CO1"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_co1_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = " build_fp3.py
files=$(find . -type f ! -name '*.md' ! -path './run_[A-Z]*/*' ! -path './scratch_src/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build694/*' -size -1000k | sort)
for need in ./build_fp3.py ./run_controls_runtime.py ./run_full.py ./zr2_config.py ./compare_rows_strict.py \
            ./clock_fields_learned.json ./check_prefix_identity.py ./runtime_pins.py ./gate_chain.sh \
            ./runtime_20261202b/loaded_runtime_pins.json ./runtime_20261202b/change_record.json; do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
cd "$REPO"
for f in $files; do $GIT add -f "integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/${f#./}"; done
$GIT add -f integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/progress.md
$GIT commit -q -m "CO1 gate scripts and evidence (strict row comparator, G2/GQ prefix identity, coverage margin, cumulative runtime manifest 20261202b, build 694 setup; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -3
git push -q
echo "released: BASE=$BASE"
