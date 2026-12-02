#!/bin/bash
# CO2 release steps (CO1/release_steps.sh adapted: two production files, CO2 labels), run once after Codex returns "No blocker: release" for pass N (argument):
#   1. apply the production change (the reviewed shortcut file) and check that the diff is exactly section 2;
#   2. commit it (production commit; its parent is BASE);
#   3. write production.diff, fill BASE and SOURCE_CHECK in build_fp3.py;
#   4. commit the CO2 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
CO2=$PWD
REPO=$(git rev-parse --show-toplevel)
REVIEW=reviews/codex_review_co2_pass$N.md
[ "$(tail -n 1 "$REVIEW" | tr -d '\r')" = "No blocker: release" ] || { echo "pass $N is not a release"; exit 2; }
[ "$(cut -d' ' -f1 reviews/order_pass$N.sha256)" = "$(sha256sum inputs/CO2_PLAN.md | cut -d' ' -f1)" ] || { echo "plan changed after pass $N"; exit 2; }
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
A=Common/src/adaptation/CNativeAffineReference.cpp
H=Common/src/adaptation/CNativeAdjacent_internal.hpp
cp "$CO2/scratch_src/CNativeAffineReference.inline.cpp" "$A"
cp "$CO2/scratch_src/CNativeAdjacent_internal.inline.hpp" "$H"
a=$(git diff --numstat -- "$A" | awk '{print $1" "$2}'); h=$(git diff --numstat -- "$H" | awk '{print $1" "$2}')
[ "$a" = "5 5" ] && [ "$h" = "1 1" ] || { echo "unexpected diff size: $a / $h"; git checkout -- "$A" "$H"; exit 2; }
git diff -- "$A" "$H"
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
$GIT add "$A" "$H"
$GIT commit -q -m "CO2: force-inline the interval operations of the certified surface bound (identical results)

Add/Multiply/Subtract of Range and detail::Adjacent were separate calls (about 28 % of rank-0 samples after
CO1). [[gnu::always_inline]] keeps the same operations and order (no fast math, no contraction; long double
is the 80-bit type in registers too). Design CO2/inputs/CO2_PLAN.md, Codex pass $N release.

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
BASE=$(git rev-parse --short=10 HEAD^)
cd "$CO2"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_co2_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = " build_fp3.py
files=$(find . -type f ! -name '*.md' ! -path './run_[A-Z]*/*' ! -path './scratch_src/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build695/*' -size -1000k | sort)
for need in ./build_fp3.py ./run_controls_runtime.py ./run_full.py ./zr2_config.py ./compare_rows_strict.py \
            ./clock_fields_learned.json ./check_prefix_identity.py ./runtime_pins.py ./gate_chain.sh; do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
cd "$REPO"
for f in $files; do $GIT add -f "integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO2/${f#./}"; done
$GIT add -f integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/progress.md
$GIT commit -q -m "CO2 gate scripts and evidence (CO1 harness relabelled for build 695; A/B replays; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -3
git push -q
echo "released: BASE=$BASE"
