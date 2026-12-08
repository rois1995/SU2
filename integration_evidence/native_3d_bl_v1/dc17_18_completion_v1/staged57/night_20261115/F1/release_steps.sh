#!/bin/bash
# F1 release steps. Copied from PREP1/release_steps.sh (SURF1A's, PORT1A's and QC1's relabelled); changed:
# - labels; baseline = the PREP1 build-699 receipts (already committed by PREP1: checked, never re-committed);
# - the release record is the SELF-REVIEW record reviews/self_release_passN.txt (the Codex review is suspended by the
#   user, 2026-12-08; there is no Codex verdict and no user release record). Its last line must be exactly
#       Release by self review (Codex review suspended by the user 2026-12-08; night order 2026-12-08)
#   and it must hold, each on its own line:
#       order_sha256: <sha256 of F1_PLAN.md, = field 1 of line 1 of reviews/order_passN.sha256>
#       staged_manifest_sha256: <sha256 of the file reviews/staged_code_passN.sha256>
#       readings_sha256: <sha256 of F1_READINGS.txt>
#   build_fp3.verify_order checks the same binding; the record's digest is the verdict digest (VERDICT_SHA,
#   reviews/verdict_passN.sha256);
# - the plan table (F1_PLAN.md section 3: `| name | destination | change |`, no digest column): its names and
#   destinations must equal staged_files.txt and the manifest's names; the digests are the manifest's;
# - the scratch receipt is results.json (passed, every check true) with scratch_chain2.log ("manifest
#   reviews/staged_code_scratch2.sha256 pinned: sha256 <digest>", "F1 SCRATCH PASSED"): the scratch manifest's rows
#   equal the reviewed manifest's rows, and the four replays FT1 / FT2 / FC1 / FC2 ran the logged scratch driver,
#   returned 0 and wrote the plan's meshes (EXPECTED_SCRATCH_MESH_TODAY / _CYL);
# - after the copy, `git diff` of the six targets must equal production.diff (the reviewed diff, byte for byte);
# - the PREP1 CL14 comparison evidence for CL15: gzip copies of CL14_699.json and of the CL14 rank-0 log (PREP1
#   committed the CL14 run.cfg and receipts);
# - no Markdown file is committed (F1_PLAN.md and inputs/F1_PLAN.md stay uncommitted; inputs/F1_PLAN.sha256 is).
# Steps:
#   A. the checks above (nothing changes);
#   B. the PREP1 build-699 receipts: committed at HEAD, unchanged, passed, build 699, the recorded digests;
#   0. copy F1_PLAN.md to inputs/F1_PLAN.md (the order build_fp3.py pins) and write its repository-relative sha file;
#   1. copy the six staged files into the tree; refuse unless the tree was clean, each target is tracked, each copied
#      file equals its staged file and the staged set is the reviewed one; a refusal after the copy restores the tree;
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff, fill BASE, PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA, ORDER_SHA and SOURCE_CHECK in
#      build_fp3.py;
#   4. commit the F1 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
F1=$PWD
S1A=$(cd ../SURF1A && pwd)
P1=$(cd ../PREP1 && pwd)
SELF_RELEASE='Release by self review (Codex review suspended by the user 2026-12-08; night order 2026-12-08)'
# The launch lock of the gate chains, A/B and CL runs (SURF1A's guard, the same lock file) is taken before anything is
# checked or changed, and held until this script ends. No release from inside a gated unit; no gated unit may be live.
. "$S1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock
guard_wait_units
REPO=$(git rev-parse --show-toplevel)
. ./staged_files.sh
staged_load || exit 2
RECORD=reviews/self_release_pass$N.txt
MANIFEST=reviews/staged_code_pass$N.sha256
# The verdict digest, read once; the verdict file and VERDICT_SHA are this value.
REVIEW_SHA=$(sha256sum "$RECORD" | cut -d' ' -f1) || { echo "cannot read $RECORD"; exit 2; }
[ "$(tail -n 1 "$RECORD" | tr -d '\r')" = "$SELF_RELEASE" ] || { echo "$RECORD does not end with the self-review release line"; exit 2; }
PLAN_SHA=$(sha256sum F1_PLAN.md | cut -d' ' -f1)
MANIFEST_DIGEST=$(sha256sum "$MANIFEST" | cut -d' ' -f1)
READINGS_SHA=$(sha256sum F1_READINGS.txt | cut -d' ' -f1)
[ "$(head -1 "reviews/order_pass$N.sha256" | cut -d' ' -f1)" = "$PLAN_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
[ ! -e inputs/F1_PLAN.md ] || [ "$(sha256sum inputs/F1_PLAN.md | cut -d' ' -f1)" = "$PLAN_SHA" ] \
  || { echo "inputs/F1_PLAN.md differs from the released plan"; exit 2; }
bound() { tr -d '\r' < "$RECORD" | grep -qxE "[[:space:]]*$1: $2[[:space:]]*"; }
bound order_sha256 "$PLAN_SHA" && bound staged_manifest_sha256 "$MANIFEST_DIGEST" && bound readings_sha256 "$READINGS_SHA" \
  || { echo "$RECORD is not bound to the live plan ($PLAN_SHA), manifest ($MANIFEST_DIGEST) and readings ($READINGS_SHA)"; exit 2; }
# The review manifest: exactly the seven rows of this folder (staged.py), verified from the repository root (the six
# staged files and production.diff), before anything is copied; then its normalized six rows {name: digest} are the
# reviewed set (REVIEWED).
REVIEWED_ROWS=$(python3 -B staged.py --manifest review "$MANIFEST") \
  || { echo "$MANIFEST is not the seven-row review manifest of this folder"; exit 2; }
(cd "$REPO" && sha256sum -c --quiet "$F1/$MANIFEST") || { echo "staged code or production.diff changed after pass $N"; exit 2; }
declare -A REVIEWED
while read -r digest name; do [ -n "$name" ] && REVIEWED[$name]=$digest; done <<< "$REVIEWED_ROWS"
[ "${#REVIEWED[@]}" = "$STAGED_COUNT" ] || { echo "the normalized manifest does not hold $STAGED_COUNT rows"; exit 2; }
[ "$(ls staged_code | sort)" = "$(printf '%s\n' "${!REVIEWED[@]}" | sort)" ] \
  || { echo "staged_code/ holds other files than $MANIFEST"; exit 2; }
# The plan table (F1_PLAN.md section 3, names and destinations) is staged_files.txt, and its names are the manifest's.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "the manifest or staged_files.txt differs from the released plan"; exit 2; }
import hashlib, re, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged
raw = Path('F1_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'F1_PLAN.md changed after the binding check'
rows = re.findall(r'^\| ([A-Za-z0-9_.]+) \| ((?:Common|UnitTests)/[A-Za-z0-9_./]+) \| ', raw.decode(), re.M)
table = dict(rows)
manifest = staged.manifest_rows(sys.argv[1], staged.REVIEW)
assert rows and len(table) == len(rows) == staged.COUNT, rows
assert sorted(manifest) == sorted(table), (sorted(manifest), sorted(table))
assert table == staged.table(), 'plan table != staged_files.txt'
PYEOF
# The scratch check passed on exactly the reviewed staged files (plus the env-gated verify hook of apply_verify.py,
# never staged), with the meshes the plan states.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, re, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
raw = Path('F1_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'F1_PLAN.md changed after the binding check'
plan = raw.decode()
TODAY = re.search(r'EXPECTED_SCRATCH_MESH_TODAY=([0-9a-f]{64})', plan).group(1)
CYL = re.search(r'EXPECTED_SCRATCH_MESH_CYL=([0-9a-f]{64})', plan).group(1)
record = json.loads(Path('results.json').read_text())
assert record['passed'] is True and record['checks'] and all(ok is True for ok, _ in record['checks']), 'results.json'
log = Path('scratch_chain2.log').read_text()
found = re.search(r'^manifest (reviews/staged_code_scratch[0-9A-Za-z_]+\.sha256) pinned: sha256 ([0-9a-f]{64})$', log, re.M)
assert found and sha(found.group(1)) == found.group(2), 'the scratch manifest on disk is not the one the scratch pinned'
assert re.search(r'^\S+ F1 SCRATCH PASSED$', log, re.M), 'scratch_chain2.log has no F1 SCRATCH PASSED line'
driver = re.search(r'^scratch test_driver ([0-9a-f]{64})$', log, re.M).group(1)
rows = staged.manifest_rows(sys.argv[1], staged.REVIEW)
assert staged.manifest_rows(found.group(1), staged.SCRATCH) == rows, 'the scratch pins are not the reviewed manifest rows'
assert all(sha(Path('staged_code') / name) == digest for name, digest in rows.items()), 'a staged file is not pinned'
meshes = {'FT1': TODAY, 'FT2': TODAY, 'FC1': CYL, 'FC2': CYL}
for label, mesh in meshes.items():
    launch = json.loads(Path(f'run_{label}/launch.json').read_text())
    assert launch['driver_sha256'] == driver and launch['returncode'] == 0, label
    assert json.loads(Path(f'run_{label}/construction_result.json').read_text())['accepted'] is True, label
    assert sha(f'run_{label}/frozen_geometry_accepted.su2') == mesh, label
    assert record['report'][label]['mesh'] == mesh, label
print('scratch receipt verified: FT1 / FT2', TODAY[:12], 'FC1 / FC2', CYL[:12], 'driver', driver[:12])
PYEOF
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
SRC699=$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source_commit'])" "$P1/build699/build_status.json")
[ -z "$(git diff --name-only "$SRC699" HEAD -- Common SU2_CFD UnitTests TestCases config_template.cfg AGENTS.md)" ] \
  || { echo "HEAD production tree differs from the build-699 source commit $SRC699"; exit 2; }
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
# Step B: the baseline receipts of build 699 (committed by PREP1): passed, build 699, the build-699 digests, unchanged.
BASE_BUILD=$(realpath -m --relative-to="$REPO" "$P1/build699")
python3 - "$P1/build699/build_status.json" <<'PYEOF' || { echo "the build-699 receipt is not a passed build 699"; exit 2; }
import json, sys
d = json.load(open(sys.argv[1]))
assert d['passed'] is True and d['build'] == 699 and d['state'] == 'terminal', d.get('state')
assert d['binary_sha256'] == '7c23785eca918ae400857aef7853fcea892a0cdbf42cc3dad4ec4d9db8696e85'
assert d['test_binary_sha256'] == '71397067032633d7566e7ec2cc8a246746be4f98a04e0a0353ab4d13de6efb97'
PYEOF
for f in build_status.json source_pins.json; do
  rel="$BASE_BUILD/$f"
  git cat-file -e "HEAD:$rel" 2>/dev/null || { echo "$rel is not committed (PREP1 committed it)"; exit 2; }
  git diff --quiet HEAD -- "$rel" || { echo "$rel is committed but changed in the working tree"; exit 2; }
done
cd "$F1"
# Only now is anything copied: the released order, bound by PLAN_SHA.
mkdir -p inputs && cp F1_PLAN.md inputs/F1_PLAN.md
ORDER_SHA=$(sha256sum inputs/F1_PLAN.md | cut -d' ' -f1)
[ "$ORDER_SHA" = "$PLAN_SHA" ] || { echo "the copied order differs from the released plan"; exit 2; }
(cd "$REPO" && sha256sum "${F1#$REPO/}/inputs/F1_PLAN.md") > inputs/F1_PLAN.sha256
# The verdict file names the digest read at the start; the record must not have changed.
[ "$(sha256sum "$RECORD" | cut -d' ' -f1)" = "$REVIEW_SHA" ] || { echo "$RECORD changed during the release"; exit 2; }
[ "$(sha256sum "$MANIFEST" | cut -d' ' -f1)" = "$MANIFEST_DIGEST" ] || { echo "$MANIFEST changed during the release"; exit 2; }
printf '%s  %s\n' "$REVIEW_SHA" "$RECORD" > "reviews/verdict_pass$N.sha256"
cd "$REPO"
[ "${#STAGED_TARGET[@]}" = "${#REVIEWED[@]}" ] || { echo "staged_files.txt and the reviewed manifest differ in size"; exit 2; }
FILES=()
COPIED=0
restore_tree() {
  [ $COPIED = 1 ] || return 0
  git checkout HEAD -- "${STAGED_PATHS[@]}"
  echo "release refused after the copy: production tree restored"
}
trap restore_tree EXIT
for dest in "${STAGED_PATHS[@]}"; do
  git ls-files --error-unmatch "$dest" >/dev/null 2>&1 || { echo "$dest is not a tracked file (F1 adds no file)"; exit 2; }
done
for name in "${!STAGED_TARGET[@]}"; do
  dest="${STAGED_TARGET[$name]}/$name"
  [ -n "${REVIEWED[$name]:-}" ] || { echo "$name is not in the reviewed manifest"; exit 2; }
  COPIED=1
  cp "$F1/staged_code/$name" "$dest"
  [ "$(sha256sum "$dest" | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] || { echo "installed $dest is not the reviewed file"; exit 2; }
  FILES+=("$dest")
done
# Tracked changes only (F1 adds no file; old untracked *.orig files of the checkout are never committed).
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
expected=$(printf '%s\n' "${FILES[@]}" | sort)
[ "$changed" = "$expected" ] || { echo "unexpected changed set (or a staged file equals HEAD): $changed"; exit 2; }
# The installed change is the reviewed production.diff, byte for byte (the scratch wrote it with the same command).
git diff -- "${STAGED_PATHS[@]}" | cmp -s - "$F1/production.diff" || { echo "the installed diff is not production.diff"; exit 2; }
git diff --stat -- "${FILES[@]}"
$GIT add "${FILES[@]}"
$GIT commit -q -m "F1: the final reverse proof reuses step-C bounds held on any rank

In a multi-rank stage with certificates, step C keeps each qualified bound it computes beside its ordered face query
(HeldBounds, one store per stage). Before the final reverse proof the ranks agree on the state face queries (one
digest collective) and share the held bounds with one MIN Allreduce; the proof uses a held value for an owned face
only when its query equals the face's query and the value is qualified, and counts it in proof_reused. Every other
face, every single-rank stage and every path without certificates computes the bound as before; a failed share
falls back to the old computation. The six files of F1/inputs/F1_PLAN.md (section 3). Identity item: meshes,
.native_ref, restart files and FINAL_CERT bounds unchanged (scratch FT1 / FC1 / FT2 / FC2 against the build-699
replays; held bounds bit-equal). Release by self review of pass $N (Codex review suspended by the user 2026-12-08).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
COPIED=0
trap - EXIT
BASE=$(git rev-parse --short=10 HEAD^)
[ "$(git diff --name-only HEAD^ HEAD | sort)" = "$expected" ] || { echo "production commit holds other paths"; exit 2; }
[ -z "$(git diff --name-only --diff-filter=AD HEAD^ HEAD)" ] || { echo "the production commit must add or delete nothing"; exit 2; }
for name in "${!STAGED_TARGET[@]}"; do
  [ "$(git show "HEAD:${STAGED_TARGET[$name]}/$name" | sha256sum | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] \
    || { echo "committed $name is not the reviewed file"; exit 2; }
done
cd "$F1"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
PRODUCTION=$(git -C "$REPO" rev-parse HEAD)
sed -i "s/^PRODUCTION_COMMIT = FILL_ME$/PRODUCTION_COMMIT = '$PRODUCTION'/" build_fp3.py
sed -i "s/^MANIFEST_SHA = FILL_ME$/MANIFEST_SHA = '$MANIFEST_DIGEST'/" build_fp3.py
sed -i "s/^VERDICT_SHA = FILL_ME$/VERDICT_SHA = '$REVIEW_SHA'/" build_fp3.py
sed -i "s/^ORDER_SHA = 'FILL_ORDER_SHA'/ORDER_SHA = '$ORDER_SHA'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / '$RECORD'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = \|^PRODUCTION_COMMIT = \|^MANIFEST_SHA = \|^VERDICT_SHA = " build_fp3.py
grep -q "^PRODUCTION_COMMIT = '$PRODUCTION'" build_fp3.py && ! grep -q '^[A-Z_]* = FILL_ME$' build_fp3.py || { echo "build_fp3.py constants not filled"; exit 2; }
grep -q "^BASE = '$BASE'" build_fp3.py && grep -q "^ORDER_SHA = '$ORDER_SHA'" build_fp3.py || { echo "build_fp3.py not filled"; exit 2; }
# One verdict digest everywhere: SOURCE_CHECK is $RECORD, and VERDICT_SHA, the verdict file (build_fp3.verdict_record)
# and the record agree; MANIFEST_SHA is the digest of the verified manifest.
grep -q "^SOURCE_CHECK = HERE / '$RECORD'\( \|$\)" build_fp3.py && grep -qx "VERDICT_SHA = '$REVIEW_SHA'" build_fp3.py \
  && grep -qx "MANIFEST_SHA = '$MANIFEST_DIGEST'" build_fp3.py \
  && [ "$(cut -d' ' -f1 "reviews/verdict_pass$N.sha256")" = "$REVIEW_SHA" ] \
  && [ "$(sha256sum "$RECORD" | cut -d' ' -f1)" = "$REVIEW_SHA" ] || { echo "the verdict binding of build_fp3.py differs"; exit 2; }
files=$(find . -type f ! -name '*.md' ! -path './run_*/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build700/*' ! -path './CL15/run/*' ! -path './CL15/repeat_same/*' ! -path './CL15/reports/*' \
        ! -path '*/__pycache__/*' ! -name '*.log' -size -1000k | sort)
for need in ./build_fp3.py ./staged.py ./staged_files.txt ./staged_files.sh ./run_controls_runtime.py ./run_full.py \
            ./check_prefix_identity.py ./gate_chain.sh ./.go_gate ./run_fixtures.py ./check_serial_fixtures.py \
            ./check_no_identity.py ./run_replay.py ./record_identity.py ./production.diff ./scratch_chain.sh \
            ./results.json ./F1_READINGS.txt ./inputs/F1_PLAN.sha256 ./ab_f1.sh ./release_steps.sh \
            "./reviews/verdict_pass$N.sha256" "./reviews/staged_code_pass$N.sha256" "./reviews/order_pass$N.sha256" \
            "./$RECORD" ./CL15/run_cl15.py ./CL15/finish_cl15.py ./CL15/cl14_report_sealed.json; do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
# The CL14 comparison evidence for CL15 (CL14 = the PREP1 run): gzip copies of its report and rank-0 log (they exceed
# the commit size rule; PREP1 did the same for CL13); each copy must decompress to the original bytes, and the report
# must be the sealed one (cl14_report_sealed.json). PREP1 committed the CL14 run.cfg and receipts.
CL14=$P1/CL14
for big in "$CL14/reports/CL14_699.json" "$CL14/run/rank_output/1/rank.0/stdout"; do
  [ -f "$big.gz" ] || gzip -kn9 "$big"
  [ "$(gzip -dc "$big.gz" | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$big" | cut -d' ' -f1)" ] \
    || { echo "$big.gz does not decompress to $big"; exit 2; }
  [ "$(stat -c %s "$big.gz")" -lt 1024000 ] || { echo "$big.gz is 1000 kB or more"; exit 2; }
done
python3 -c "import json,hashlib,sys; s=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==s['report_sha256']" \
  CL15/cl14_report_sealed.json "$CL14/reports/CL14_699.json" || { echo "the CL14 report differs from its sealed record"; exit 2; }
python3 -c "import json,hashlib,sys; d=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==d['config_sha256']" \
  "$CL14/run/launch.json" "$CL14/run/run.cfg" || { echo "the CL14 run.cfg is not the launched configuration"; exit 2; }
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/F1/${f#./}"; done
$GIT add -f $NIGHT/PREP1/CL14/reports/CL14_699.json.gz $NIGHT/PREP1/CL14/run/rank_output/1/rank.0/stdout.gz
# The evidence commit holds only night-folder evidence, no Markdown file and nothing of 1000 kB or more.
bad=$( (git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$') || true)
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
big=$(git diff --cached --name-only | while read -r f; do [ "$(stat -c %s "$f")" -lt 1024000 ] || echo "$f"; done)
[ -z "$big" ] || { echo "evidence commit would hold files of 1000 kB or more: $big"; exit 2; }
$GIT commit -q -m "F1 gate scripts and evidence (PREP1 harness relabelled for build 700, identity item, CL15 as a report; BASE $BASE)

Self-review release of pass $N (Codex review suspended by the user 2026-12-08): reviews/self_release_pass$N.txt binds
F1_PLAN.md, the staged manifest and F1_READINGS.txt (R4-9 .. R4-15). check_no_identity.py: the F1 report rule for the
final-proof work rows of NO / WOFF (R4-7, R4-9, R4-10), FINAL_CERT rows and proof_reused + proof_computed exact.

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -4
git -c push.recurseSubmodules=no push -q
echo "released: BASE=$BASE"
