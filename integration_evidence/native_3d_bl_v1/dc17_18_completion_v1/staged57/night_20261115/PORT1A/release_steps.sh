#!/bin/bash
# PORT1A release steps (QC1/release_steps.sh relabelled), run once after Codex returns "No blocker: release" for pass N
# (or the user release record of pass N):
#   0. copy PORT1A_PLAN.md (written in this folder) to inputs/PORT1A_PLAN.md, the order that build_fp3.py pins; its
#      digest must be the one recorded when pass N started (reviews/order_passN.sha256);
#   1. copy the reviewed staged files (staged_code/: five production files, one test file; no new file) into the tree;
#      refuse unless the tree was clean and each copied file equals its staged file and the staged set is the one
#      reviewed (reviews/staged_code_passN.sha256 written when pass N started);
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff, fill BASE, PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA, ORDER_SHA and SOURCE_CHECK in
#      build_fp3.py;
#   4. commit the PORT1A scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
P1A=$PWD
REPO=$(git rev-parse --show-toplevel)
mkdir -p inputs && cp PORT1A_PLAN.md inputs/PORT1A_PLAN.md
REVIEW=reviews/codex_review_port1a_pass$N.md
# A release is a Codex verdict "No blocker: release", or (user decision 2026-12-03, stop rule) a user release record
# reviews/user_release_passN.txt that names this review's digest and ends with "Release by user decision".
DECISION=reviews/user_release_pass$N.txt
if [ "$(tail -n 1 "$REVIEW" | tr -d '\r')" != "No blocker: release" ]; then
  [ -f "$DECISION" ] && [ "$(tail -n 1 "$DECISION")" = "Release by user decision" ] \
    && grep -qx "codex_review: codex_review_port1a_pass$N.md sha256 $(sha256sum "$REVIEW" | cut -d' ' -f1)" "$DECISION" \
    || { echo "pass $N is not a release"; exit 2; }
fi
ORDER_SHA=$(sha256sum inputs/PORT1A_PLAN.md | cut -d' ' -f1)
[ "$(cut -d' ' -f1 reviews/order_pass$N.sha256)" = "$ORDER_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
(cd staged_code && sha256sum -c --quiet "../reviews/staged_code_pass$N.sha256") || { echo "staged code changed after pass $N"; exit 2; }
# (Codex QC1 pass 12, blocker 1) The reviewed digests, read once: every later check compares against these values.
declare -A REVIEWED
while read -r digest name; do REVIEWED[$name]=$digest; done < "reviews/staged_code_pass$N.sha256"
[ "${#REVIEWED[@]}" = 6 ] || { echo "the reviewed manifest must hold six files"; exit 2; }
# (Codex PORT1A pass 1, finding 1) The reviewed manifest must hold exactly the six file digests of the reviewed plan
# (section 2.6 table of inputs/PORT1A_PLAN.md), so a later manifest cannot ride on this review.
python3 - "reviews/staged_code_pass$N.sha256" <<'PYEOF' || { echo "the manifest differs from the reviewed plan's file digests"; exit 2; }
import re, sys
from pathlib import Path
plan = Path('inputs/PORT1A_PLAN.md').read_text()
table = dict(re.findall(r'^\| `([A-Za-z0-9_.]+)` \| `[^`]+` \| `([0-9a-f]{64})` \|$', plan, re.M))
manifest = {name: digest for digest, name in (line.split() for line in Path(sys.argv[1]).read_text().splitlines() if line.strip())}
assert len(table) == 6 and manifest == table, (table, manifest)
PYEOF
# Section 7(b): the scratch check passed on exactly the reviewed staged files (Codex QC1 pass 3, blocker 3).
python3 - "$N" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, re, sys
from pathlib import Path
plan = Path('inputs/PORT1A_PLAN.md').read_text()
EXPECTED_MESH = re.search(r'EXPECTED_SCRATCH_MESH=([0-9a-f]{64})', plan).group(1)
record = json.loads(Path('scratch_result.json').read_text())
reviewed = Path(f'reviews/staged_code_pass{sys.argv[1]}.sha256').read_bytes()
assert record['passed'] and Path(record['manifest']).read_bytes() == reviewed, record
assert record['manifest_sha256'] == hashlib.sha256(reviewed).hexdigest(), record
# The replay mesh the plan states for the reviewed code (EXPECTED_SCRATCH_MESH in PORT1A_PLAN.md), from the two scratch
# replays PS1 and PS2 of the reviewed staged code.
assert record['replay_mesh_sha256'] == record['expected_mesh_sha256'] == EXPECTED_MESH, record
assert sorted(record['replays']) == ['PS1', 'PS2'] and all(row['accepted'] for row in record['replays'].values()), record
PYEOF
# The order digest file that build_fp3.verify_order reads (repository-relative name).
(cd "$REPO" && sha256sum "${P1A#$REPO/}/inputs/PORT1A_PLAN.md") > inputs/PORT1A_PLAN.sha256
# The verdict's digest (the verdict is Markdown and stays local; its digest is committed and verified by build_fp3).
sha256sum "$REVIEW" > "reviews/verdict_pass$N.sha256"
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
# (Codex PORT1A pass 1, finding 2) The release base must carry the production tree and AGENTS.md of the build-696
# source commit, checked before the first copy (an intervening production commit refuses the release).
SRC696=$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source_commit'])" "$P1A/../QC1/build696/build_status.json")
[ -z "$(git diff --name-only "$SRC696" HEAD -- Common SU2_CFD UnitTests TestCases config_template.cfg AGENTS.md)" ] \
  || { echo "HEAD production tree differs from the build-696 source commit $SRC696"; exit 2; }
# (Codex QC1 pass 10, blocker 1) Nothing may be staged before the release: each commit holds only its own paths.
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
# The PORT1A baseline: build_fp3.from_base reads the QC1 build-696 receipts at BASE (= HEAD now), so they must be
# committed at HEAD and unchanged (QC1 left QC1/build696 git-ignored; commit it with `git add -f` before the release).
BASE_BUILD=${P1A#$REPO/}/../QC1/build696
for f in build_status.json source_pins.json; do
  rel=$(realpath -m --relative-to="$REPO" "$REPO/$BASE_BUILD/$f")
  git cat-file -e "HEAD:$rel" 2>/dev/null && git diff --quiet HEAD -- "$rel" \
    || { echo "$rel must be committed at HEAD (baseline of build 697)"; exit 2; }
done
declare -A TARGET=(
  [CNativeLocalCore3D.hpp]=Common/include/adaptation
  [CNativeLocalCore3DMeasures.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DShift.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DPass.cpp]=Common/src/adaptation/native_local
  [NativeRemeshRun.inc]=Common/src/adaptation/native_engine3d
  [CNativeLocalCore3DShift_tests.cpp]=UnitTests/Common/adaptation
)
[ "${#TARGET[@]}" = 6 ] || { echo "the target map must hold six files"; exit 2; }
FILES=()
for name in "${!TARGET[@]}"; do
  dest="${TARGET[$name]}/$name"
  [ -n "${REVIEWED[$name]:-}" ] || { echo "$name is not in the reviewed manifest"; exit 2; }
  git ls-files --error-unmatch "$dest" >/dev/null 2>&1 || { echo "$dest is not a tracked file (PORT1A adds no file)"; exit 2; }
  cp "$P1A/staged_code/$name" "$dest"
  [ "$(sha256sum "$dest" | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] || { echo "installed $dest is not the reviewed file"; exit 2; }
  FILES+=("$dest")
done
# PORT1A adds no file: every target is tracked (checked above); the changed set is exactly the six targets.
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
expected=$(printf '%s\n' "${FILES[@]}" | sort)
[ "$changed" = "$expected" ] || { echo "unexpected changed set: $changed"; exit 2; }
git diff --stat -- "${FILES[@]}"
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
$GIT add "${FILES[@]}"
$GIT commit -q -m "PORT1A: core localizes and splits the long edges before the closure quality sweep

PORT1 Part A, only in the QC1 closure branch (core patch repair on, more than one rank). The two focus
rounds after pass 5 also pull to the lower rank the meeting points that are endpoints of long edges of owned
cells (best effort; every cell keeps one destination). Closure pass 6 then runs the existing split sweeps on
the long edges whose local ring is closed and not blocked, before the quality sweep; physical, still
distributed, blocked and refused edges are left to the engine. New point tensor, patch decisions and every
other path unchanged. Print-only (timings): row NATIVE3D_LOCAL_PORT1 per rank for pass 6 and the field
long_marked in NATIVE3D_LOCAL_FOCUS. Changes the ordinary S mesh (two-run rule). Design
PORT1A/inputs/PORT1A_PLAN.md; release record of pass $N (Codex verdict or user release record).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
BASE=$(git rev-parse --short=10 HEAD^)
# The production commit holds exactly the six reviewed files, byte for byte.
[ "$(git diff --name-only HEAD^ HEAD | sort)" = "$expected" ] || { echo "production commit holds other paths"; exit 2; }
for name in "${!TARGET[@]}"; do
  [ "$(git show "HEAD:${TARGET[$name]}/$name" | sha256sum | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] \
    || { echo "committed $name is not the reviewed file"; exit 2; }
done
cd "$P1A"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
PRODUCTION=$(git -C "$REPO" rev-parse HEAD)
sed -i "s/^PRODUCTION_COMMIT = FILL_ME$/PRODUCTION_COMMIT = '$PRODUCTION'/" build_fp3.py
sed -i "s/^MANIFEST_SHA = FILL_ME$/MANIFEST_SHA = '$(sha256sum reviews/staged_code_pass$N.sha256 | cut -d' ' -f1)'/" build_fp3.py
sed -i "s/^VERDICT_SHA = FILL_ME$/VERDICT_SHA = '$(sha256sum "$REVIEW" | cut -d' ' -f1)'/" build_fp3.py
sed -i "s/^ORDER_SHA = 'FILL_ORDER_SHA'/ORDER_SHA = '$ORDER_SHA'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_port1a_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = \|^PRODUCTION_COMMIT = \|^MANIFEST_SHA = \|^VERDICT_SHA = " build_fp3.py
grep -q "^PRODUCTION_COMMIT = '$PRODUCTION'" build_fp3.py && ! grep -q '^[A-Z_]* = FILL_ME$' build_fp3.py || { echo "build_fp3.py constants not filled"; exit 2; }
grep -q "^BASE = '$BASE'" build_fp3.py && grep -q "^ORDER_SHA = '$ORDER_SHA'" build_fp3.py \
  && grep -q "codex_review_port1a_pass$N.md" build_fp3.py || { echo "build_fp3.py not filled"; exit 2; }
files=$(find . -type f ! -name '*.md' ! -path './run_*/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build697/*' ! -path './CL12/run/*' ! -path './CL12/repeat_same/*' ! -path './CL12/reports/*' \
        ! -path '*/__pycache__/*' -size -1000k | sort)
for need in ./build_fp3.py ./run_controls_runtime.py ./run_full.py ./zr2_config.py ./compare_rows_strict.py \
            ./clock_fields_learned.json ./check_prefix_identity.py ./runtime_pins.py ./gate_chain.sh ./run_fixtures.py \
            ./check_serial_fixtures.py ./check_no_identity.py ./run_replay.py ./adopt_reference.py ./production.diff \
            ./scratch_chain.sh ./scratch_result.json ./inputs/PORT1A_PLAN.sha256 ./ab_port1a.sh \
            ./identity_selfcheck.json "./reviews/verdict_pass$N.sha256" "./reviews/staged_code_pass$N.sha256" \
            "./reviews/order_pass$N.sha256" ./CL12/run_cl12.py ./CL12/finish_cl12.py ./CL12/cap_checks.py \
            ./CL12/cl11_report_sealed.json \
            $( [ -f "reviews/user_release_pass$N.txt" ] && echo "./reviews/user_release_pass$N.txt" ); do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
# The CL11 comparison evidence for CL12 (CL11 = the QC1 run, a report beside CL10 and CL8): the CL11 report and its
# rank-0 log exceed the commit size rule, so a gzip copy is committed (as QC1 did for CL10); each copy must decompress
# to the sealed bytes (cl11_report_sealed.json for the report).
CL11=$P1A/../CL11
for big in "$CL11/reports/CL11_696.json" "$CL11/run/rank_output/1/rank.0/stdout"; do
  [ -f "$big.gz" ] || gzip -kn9 "$big"
  [ "$(gzip -dc "$big.gz" | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$big" | cut -d' ' -f1)" ] \
    || { echo "$big.gz does not decompress to $big"; exit 2; }
  [ "$(stat -c %s "$big.gz")" -lt 1024000 ] || { echo "$big.gz is 1000 kB or more"; exit 2; }
done
python3 -c "import json,hashlib,sys; s=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==s['report_sha256']" \
  CL12/cl11_report_sealed.json "$CL11/reports/CL11_696.json" || { echo "the CL11 report differs from its sealed record"; exit 2; }
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/PORT1A/${f#./}"; done
$GIT add -f $NIGHT/CL11/reports/CL11_696.json.gz $NIGHT/CL11/run/rank_output/1/rank.0/stdout.gz
$GIT add -f $NIGHT/progress.md
# The evidence commit holds only night-folder evidence, and no Markdown file but progress.md.
bad=$( (git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$' | grep -v "^$NIGHT/progress.md$") || true)
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
$GIT commit -q -m "PORT1A gate scripts and evidence (QC1 harness relabelled for build 697, two-run rule, identity checks vs build 696, CL12; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -3
git push -q
echo "released: BASE=$BASE"
