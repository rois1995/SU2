#!/bin/bash
# MEM release steps (build 702 = MEM1..MEM4). Copied from GB3/release_steps.sh; changed:
# - labels; baseline = the GB3 build-701 receipts (committed by GB3: checked, never re-committed);
# - the order is MEM_ORDER.txt (a .txt; committed, as inputs/MEM_ORDER.txt with inputs/MEM_ORDER.sha256); the readings
#   are MEM_READINGS.txt; the self-review record's last line is exactly
#       Release by self review (Codex review suspended by the user 2026-12-08)
# - MEM adds NO production file: the 25 staged files are all tracked; the production commit changes exactly these 25
#   and adds and deletes nothing; a refusal after the copy restores the tracked files (git checkout);
# - the scratch receipt is the MEM4 chain: MEM4/chain.log ends "MEM4 CHAIN PASSED" with "replay failures: none; unit
#   failures: none", MEM4/staged_code.sha256 (bare names) equals the reviewed manifest rows, and the MEM4 replays
#   TP / T1 (today) and C1 (cyl) were accepted with the meshes of GB3's BT1 / BC1 (3ef2a8ae6d40 / a667a6c1e267);
# - the GB3 CL16 comparison evidence for CL17: gzip copies of CL16_701.json and of the CL16 rank-0 log (GB3 committed
#   the CL16 run.cfg and receipts);
# - no Markdown file is committed.
# The GB3 text follows (read GB3 -> MEM, F1 700 -> GB3 701, GB3_PLAN.md -> MEM_ORDER.txt, seven -> 25 files).
# GB3 release steps. Copied from F1/release_steps.sh (PREP1's, SURF1A's, PORT1A's and QC1's relabelled); changed:
# - labels; baseline = the F1 build-700 receipts (already committed by F1: checked, never re-committed);
# - the release record is the SELF-REVIEW record reviews/self_release_passN.txt (the Codex review is suspended by the
#   user, 2026-12-08; there is no Codex verdict and no user release record). Its last line must be exactly
#       Release by self review (Codex review suspended by the user 2026-12-08; night order 2026-12-08)
#   and it must hold, each on its own line:
#       order_sha256: <sha256 of GB3_PLAN.md, = field 1 of line 1 of reviews/order_passN.sha256>
#       staged_manifest_sha256: <sha256 of the file reviews/staged_code_passN.sha256>
#       readings_sha256: <sha256 of GB3_READINGS.txt>
#   build_fp3.verify_order checks the same binding; the record's digest is the verdict digest (VERDICT_SHA,
#   reviews/verdict_passN.sha256);
# - GB3_PLAN.md has no section-3 table: build_fp3.order_table checks that the plan names every staged file (the new
#   ones by their full path); the names and destinations are staged_files.txt and the manifest's names;
# - GB3 ADDS two production files (the `new` rows of staged_files.txt): each must be absent (not tracked, not on disk,
#   not git-ignored) before the copy, is copied, and the production commit must add exactly these two and delete
#   nothing; a refusal after the copy restores the tracked files (git checkout) and deletes the two new files (their
#   literal paths);
# - the scratch receipt is results.json (passed, every check true; BT1 / BC1 meshes equal to F1's FT1 / FC1 and every
#   stdout row identical) with scratch_chain2.log ("manifest reviews/staged_code_scratch2.sha256 pinned: sha256
#   <digest>", "scratch test_driver <digest>", "replay failures: none") and unit_rerun.log (the same scratch driver,
#   rc=0 "All tests passed" for [GB3], [.][GB3M6] and [NativeAffineGeometry]). scratch_chain2.log ends "GB3 SCRATCH
#   FAILED" only because its unit launches lacked OMPI_MCA_osc=pt2pt (rc 53 before any test ran; R3 harness fix,
#   unit_rerun.sh; GB3_READINGS.txt);
# - before the copy, make_diff.sh (staged files against HEAD = BASE, new files against /dev/null) must reproduce the
#   reviewed production.diff byte for byte (its output is kept as release_make_diff.diff); after the copy each
#   installed file equals its reviewed staged file;
# - the F1 CL15 comparison evidence for CL16: gzip copies of CL15_700.json and of the CL15 rank-0 log (F1 committed the
#   CL15 run.cfg and receipts);
# - no Markdown file is committed (GB3_PLAN.md and inputs/GB3_PLAN.md stay uncommitted; inputs/GB3_PLAN.sha256 is).
# Steps:
#   A. the checks above (nothing changes);
#   B. the F1 build-700 receipts: committed at HEAD, unchanged, passed, build 700, the recorded digests;
#   0. copy GB3_PLAN.md to inputs/GB3_PLAN.md (the order build_fp3.py pins) and write its repository-relative sha file;
#   1. copy the seven staged files into the tree; refuse unless the tree was clean, each tracked target is tracked and
#      each new target absent, each copied file equals its staged file and the staged set is the reviewed one;
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff (git diff BASE), fill BASE, PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA, ORDER_SHA and
#      SOURCE_CHECK in build_fp3.py;
#   4. commit the GB3 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
MEM=$PWD
S1A=$(cd ../SURF1A && pwd)
GB3=$(cd ../GB3 && pwd)
MEM4=$(cd ../MEM4 && pwd)
SELF_RELEASE='Release by self review (Codex review suspended by the user 2026-12-08)'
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
PLAN_SHA=$(sha256sum MEM_ORDER.txt | cut -d' ' -f1)
MANIFEST_DIGEST=$(sha256sum "$MANIFEST" | cut -d' ' -f1)
READINGS_SHA=$(sha256sum MEM_READINGS.txt | cut -d' ' -f1)
[ "$(head -1 "reviews/order_pass$N.sha256" | cut -d' ' -f1)" = "$PLAN_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
[ ! -e inputs/MEM_ORDER.txt ] || [ "$(sha256sum inputs/MEM_ORDER.txt | cut -d' ' -f1)" = "$PLAN_SHA" ] \
  || { echo "inputs/MEM_ORDER.txt differs from the released order"; exit 2; }
bound() { tr -d '\r' < "$RECORD" | grep -qxE "[[:space:]]*$1: $2[[:space:]]*"; }
bound order_sha256 "$PLAN_SHA" && bound staged_manifest_sha256 "$MANIFEST_DIGEST" && bound readings_sha256 "$READINGS_SHA" \
  || { echo "$RECORD is not bound to the live plan ($PLAN_SHA), manifest ($MANIFEST_DIGEST) and readings ($READINGS_SHA)"; exit 2; }
# The review manifest: exactly the eight rows of this folder (staged.py), verified from the repository root (the seven
# staged files and production.diff), before anything is copied; then its normalized seven rows {name: digest} are the
# reviewed set (REVIEWED).
REVIEWED_ROWS=$(python3 -B staged.py --manifest review "$MANIFEST") \
  || { echo "$MANIFEST is not the eight-row review manifest of this folder"; exit 2; }
(cd "$REPO" && sha256sum -c --quiet "$MEM/$MANIFEST") || { echo "staged code or production.diff changed after pass $N"; exit 2; }
declare -A REVIEWED
while read -r digest name; do [ -n "$name" ] && REVIEWED[$name]=$digest; done <<< "$REVIEWED_ROWS"
[ "${#REVIEWED[@]}" = "$STAGED_COUNT" ] || { echo "the normalized manifest does not hold $STAGED_COUNT rows"; exit 2; }
[ "$(ls staged_code | sort)" = "$(printf '%s\n' "${!REVIEWED[@]}" | sort)" ] \
  || { echo "staged_code/ holds other files than $MANIFEST"; exit 2; }
# The plan names every staged file (build_fp3.order_table on GB3_PLAN.md; the new files by their full path), and the
# manifest's names are staged_files.txt's.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "the manifest or staged_files.txt differs from the released plan"; exit 2; }
import hashlib, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged, build_fp3
raw = Path('MEM_ORDER.txt').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'MEM_ORDER.txt changed after the binding check'
table = build_fp3.order_table(raw.decode())
manifest = staged.manifest_rows(sys.argv[1], staged.REVIEW)
assert len(table) == staged.COUNT and sorted(manifest) == sorted(table), (sorted(manifest), sorted(table))
assert tuple(sorted(staged.new_paths())) == build_fp3.NEW_FILES, staged.new_paths()
PYEOF
# The scratch check (the MEM4 chain) passed on exactly the reviewed staged files: MEM4/chain.log "MEM4 CHAIN PASSED"
# with no replay or unit failure; MEM4/staged_code.sha256 = the reviewed rows; the MEM4 replays accepted with the
# meshes of GB3's scratch replays BT1 / BC1 (build-701 code; 3ef2a8ae6d40 / a667a6c1e267).
python3 - "$MANIFEST" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
order = Path('MEM_ORDER.txt').read_text()
assert '58e119f332ecdf4a375dd27cb0bb5adf785369eda114c839c52a48c1c3172a8c' in order, 'the order does not bind MEM4/staged_code.sha256'
assert sha('../MEM4/staged_code.sha256') == '58e119f332ecdf4a375dd27cb0bb5adf785369eda114c839c52a48c1c3172a8c'
TODAY = sha('../GB3/run_BT1/frozen_geometry_accepted.su2')
CYL = sha('../GB3/run_BC1/frozen_geometry_accepted.su2')
assert TODAY.startswith('3ef2a8ae6d40') and CYL.startswith('a667a6c1e267'), (TODAY, CYL)
log = Path('../MEM4/chain.log').read_text().rstrip().splitlines()
assert log[-1].endswith('MEM4 CHAIN PASSED'), log[-1]
assert any(line.endswith('replay failures: none; unit failures: none') for line in log[-3:]), log[-3:]
rows = staged.manifest_rows(sys.argv[1], staged.REVIEW)
assert staged.manifest_rows('../MEM4/staged_code.sha256', staged.SCRATCH) == rows, 'MEM4 staged rows differ from the review'
assert all(sha(Path('staged_code') / name) == digest for name, digest in rows.items()), 'a staged file is not pinned'
for label, mesh in {'TP': TODAY, 'T1': TODAY, 'C1': CYL}.items():
    run = Path(f'../MEM4/S/run_{label}')
    launch = json.loads((run / 'launch.json').read_text())
    assert launch['returncode'] == 0, label
    assert json.loads((run / 'construction_result.json').read_text())['accepted'] is True, label
    assert sha(run / 'frozen_geometry_accepted.su2') == mesh, label
results = json.loads(Path('../MEM4/results.json').read_text())
assert results['status'] == 'staged, not released', results['status']
print('scratch receipt verified: MEM4 TP / T1', TODAY[:12], 'C1', CYL[:12], '; chain.log MEM4 CHAIN PASSED')
PYEOF
# The reviewed production.diff is make_diff.sh's output for these staged files against HEAD (= BASE); the output is
# kept beside it as release_make_diff.diff (evidence; overwritten by each release attempt).
bash ./make_diff.sh "$MEM/release_make_diff.diff" > /dev/null && cmp -s release_make_diff.diff production.diff \
  || { echo "make_diff.sh does not reproduce production.diff"; exit 2; }
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
SRC701=$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source_commit'])" "$GB3/build701/build_status.json")
[ -z "$(git diff --name-only "$SRC701" HEAD -- Common SU2_CFD UnitTests TestCases config_template.cfg AGENTS.md)" ] \
  || { echo "HEAD production tree differs from the build-701 source commit $SRC701"; exit 2; }
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
# Step B: the baseline receipts of build 701 (committed by GB3): passed, build 701, the build-701 digests, unchanged.
BASE_BUILD=$(realpath -m --relative-to="$REPO" "$GB3/build701")
python3 - "$GB3/build701/build_status.json" <<'PYEOF' || { echo "the build-701 receipt is not a passed build 701"; exit 2; }
import json, sys
d = json.load(open(sys.argv[1]))
assert d['passed'] is True and d['build'] == 701 and d['state'] == 'terminal', d.get('state')
assert d['binary_sha256'] == 'a5fa0af37d63d3be2eb851b5989ca04b878945aa81d2c03d9a1cbec6ef9207e4'
assert d['test_binary_sha256'] == 'fdc6644bf265bfcdefd014f13ea0f801f31bd227e02f1c35502152b5ca9b5438'
PYEOF
for f in build_status.json source_pins.json; do
  rel="$BASE_BUILD/$f"
  git cat-file -e "HEAD:$rel" 2>/dev/null || { echo "$rel is not committed (GB3 committed it)"; exit 2; }
  git diff --quiet HEAD -- "$rel" || { echo "$rel is committed but changed in the working tree"; exit 2; }
done
# MEM adds no file: every staged row is tracked.
[ "${#STAGED_NEW[@]}" = 0 ] || { echo "staged_files.txt has new rows: ${STAGED_NEW[*]} (MEM adds no file)"; exit 2; }
for dest in "${STAGED_TRACKED[@]}"; do
  git ls-files --error-unmatch "$dest" >/dev/null 2>&1 || { echo "$dest is not a tracked file"; exit 2; }
done
cd "$MEM"
# Only now is anything copied: the released order, bound by PLAN_SHA.
mkdir -p inputs && cp MEM_ORDER.txt inputs/MEM_ORDER.txt
ORDER_SHA=$(sha256sum inputs/MEM_ORDER.txt | cut -d' ' -f1)
[ "$ORDER_SHA" = "$PLAN_SHA" ] || { echo "the copied order differs from the released order"; exit 2; }
(cd "$REPO" && sha256sum "${MEM#$REPO/}/inputs/MEM_ORDER.txt") > inputs/MEM_ORDER.sha256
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
  cd "$REPO" || return 1
  git checkout HEAD -- "${STAGED_TRACKED[@]}"
  echo "release refused after the copy: production tree restored (tracked files checked out)"
}
trap restore_tree EXIT
for name in "${!STAGED_TARGET[@]}"; do
  dest="${STAGED_TARGET[$name]}/$name"
  [ -n "${REVIEWED[$name]:-}" ] || { echo "$name is not in the reviewed manifest"; exit 2; }
  COPIED=1
  cp "$MEM/staged_code/$name" "$dest"
  [ "$(sha256sum "$dest" | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] || { echo "installed $dest is not the reviewed file"; exit 2; }
  FILES+=("$dest")
done
# Tracked changes = the 25 tracked staged files (old untracked *.orig files of the checkout are never committed: only
# the named paths are added).
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
expected_tracked=$(printf '%s\n' "${STAGED_TRACKED[@]}" | sort)
[ "$changed" = "$expected_tracked" ] || { echo "unexpected changed set (or a staged file equals HEAD): $changed"; exit 2; }
expected=$(printf '%s\n' "${FILES[@]}" | sort)
git diff --stat -- "${STAGED_TRACKED[@]}"
$GIT add -- "${FILES[@]}"
[ "$(git diff --cached --name-only | sort)" = "$expected" ] || { echo "the index holds other paths than the staged files"; exit 2; }
$GIT commit -q -m "MEM (MEM1..MEM4): lean memory in the native 3D engine (identity: meshes, decisions, timer calls)

MEM1: bounded ownership exchange (World::exchange_bounded: agreed rounds, the same per-peer chunks on both sides) for
the CachedRow and Directory exchanges, Directory::PrepareRows reads the owned map in place, the validation Directory of
RepartitionInto / PartitionCells is scoped, dead buffers released. MEM2: lean reassessment donor sources (DonorImport
built from the moved snapshot, exact authority-bucket reservation, bounded donor exchanges). MEM3: the caller's
accepted map handed over (swap), the stage donor snapshot released at SeedAndRun, compact census vertex stars (sorted
vectors), migrated CachedRow buckets and restored records released. MEM4: malloc_trim(0) once at the old-engine exit
before Reassess (glibc only). No new timer operation, no new field in Session / CellState / a travelling row,
fixedstorage=4120. Changed rows only: modelled bytes of the bounded exchanges and collective counters (MEM1 R-5, MEM2
R-13). Scratch: MEM4 chain passed (meshes 3ef2a8ae6d40 / a667a6c1e267, job peak 8.9 -> 5.9 GiB today). The 25 files of
MEM/inputs/MEM_ORDER.txt. Release by self review of pass $N (Codex review suspended by the user 2026-12-08).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
COPIED=0
trap - EXIT
BASE=$(git rev-parse --short=10 HEAD^)
[ "$(git diff --name-only HEAD^ HEAD | sort)" = "$expected" ] || { echo "production commit holds other paths"; exit 2; }
[ -z "$(git diff --name-only --diff-filter=D HEAD^ HEAD)" ] || { echo "the production commit must delete nothing"; exit 2; }
[ -z "$(git diff --name-only --diff-filter=A HEAD^ HEAD)" ] || { echo "the production commit must add nothing"; exit 2; }
for name in "${!STAGED_TARGET[@]}"; do
  [ "$(git show "HEAD:${STAGED_TARGET[$name]}/$name" | sha256sum | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] \
    || { echo "committed $name is not the reviewed file"; exit 2; }
done
cd "$MEM"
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
        ! -path './build702/*' ! -path './CL17/run/*' ! -path './CL17/repeat_same/*' ! -path './CL17/reports/*' \
        ! -path './staged_code/*.orig' \
        ! -path '*/__pycache__/*' ! -name '*.log' -size -1000k | sort)
for need in ./build_fp3.py ./staged.py ./staged_files.txt ./staged_files.sh ./run_controls_runtime.py ./run_full.py \
            ./check_prefix_identity.py ./gate_chain.sh ./.go_gate ./run_fixtures.py ./check_serial_fixtures.py \
            ./check_no_identity.py ./run_replay.py ./record_identity.py ./production.diff ./mem_rule.py \
            ./mem_scoped_readings.py ./make_diff.sh ./MEM_ORDER.txt ./MEM_READINGS.txt ./inputs/MEM_ORDER.txt \
            ./inputs/MEM_ORDER.sha256 ./ab_mem.sh \
            ./release_steps.sh "./reviews/verdict_pass$N.sha256" "./reviews/staged_code_pass$N.sha256" \
            "./reviews/order_pass$N.sha256" "./$RECORD" ./CL17/run_cl17.py ./CL17/finish_cl17.py \
            ./CL17/cl16_report_sealed.json; do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
# The CL16 comparison evidence for CL17 (CL16 = the GB3 run): gzip copies of its report and rank-0 log (GB3 did the
# same for CL15); each copy must decompress to the original bytes, and the report must be the sealed one
# (cl16_report_sealed.json). GB3 committed the CL16 run.cfg and receipts.
CL15=$GB3/CL16
for big in "$CL15/reports/CL16_701.json" "$CL15/run/rank_output/1/rank.0/stdout"; do
  [ -f "$big.gz" ] || gzip -kn9 "$big"
  [ "$(gzip -dc "$big.gz" | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$big" | cut -d' ' -f1)" ] \
    || { echo "$big.gz does not decompress to $big"; exit 2; }
  [ "$(stat -c %s "$big.gz")" -lt 1024000 ] || { echo "$big.gz is 1000 kB or more"; exit 2; }
done
python3 -c "import json,hashlib,sys; s=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==s['report_sha256']" \
  CL17/cl16_report_sealed.json "$CL15/reports/CL16_701.json" || { echo "the CL16 report differs from its sealed record"; exit 2; }
python3 -c "import json,hashlib,sys; d=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==d['config_sha256']" \
  "$CL15/run/launch.json" "$CL15/run/run.cfg" || { echo "the CL16 run.cfg is not the launched configuration"; exit 2; }
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/MEM/${f#./}"; done
$GIT add -f $NIGHT/GB3/CL16/reports/CL16_701.json.gz $NIGHT/GB3/CL16/run/rank_output/1/rank.0/stdout.gz
# The evidence commit holds only night-folder evidence, no Markdown file and nothing of 1000 kB or more.
bad=$( (git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$') || true)
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
big=$(git diff --cached --name-only | while read -r f; do [ "$(stat -c %s "$f")" -lt 1024000 ] || echo "$f"; done)
[ -z "$big" ] || { echo "evidence commit would hold files of 1000 kB or more: $big"; exit 2; }
$GIT commit -q -m "MEM gate scripts and evidence (GB3 harness relabelled for build 702, MEM report rule, CL17 as a report; BASE $BASE)

Self-review release of pass $N (Codex review suspended by the user 2026-12-08): reviews/self_release_pass$N.txt binds
MEM_ORDER.txt, the staged manifest and MEM_READINGS.txt. MEM adds no production file. The MEM report rule (mem_rule.py,
MEM_READINGS.txt RM-2: modelled bytes of the bounded exchanges and collective counters) applies in the prefix and
unchanged-path identities and re-decides failed scoped G2 / GQ controls (mem_scoped_readings.py); every other field
stays exact. The focused tests add the MEM unit runs ([NativeConstructionSweep3D] 2 / 4 ranks against build 701).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -4
git -c push.recurseSubmodules=no push -q
echo "released: BASE=$BASE"
