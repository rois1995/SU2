#!/bin/bash
# PREP1 release steps. Copied from SURF1A/release_steps.sh (PORT1A's and QC1's relabelled; Codex PORT1A pass 1
# findings 1 and 2 and the Codex SURF1A blockers kept). Changed: labels; baseline = the SURF1A build-698 receipts; NO
# new file (all eight staged files are tracked; the target map is the one table staged_files.txt, which must equal the
# plan's section 2.6 table); the scratch record has two replays (ST1 on today's sensor, SC1 on the cyl sensor), two
# expected meshes and NO cyl rule (exact identity), plus the preparation identity decisions of prep_identity.py, which
# are re-derived here; the SURF1A CL13 run.cfg and gzip copies of the CL13 report and rank-0 log are committed for CL14;
# no Markdown file is committed (progress.md included).
# Baseline receipts: build_fp3.from_base reads SURF1A/build698/build_status.json and source_pins.json at BASE. The
# folder is git-ignored and was not committed by SURF1A, so step B below commits exactly these two files (git add -f,
# an evidence-only commit, after checking them against the build tree and the scratch receipt) BEFORE the production
# commit; BASE is then that commit.
# Run once after Codex returns "No blocker: release" for pass N (or the user release record of pass N).
# Verdict binding (Codex SURF1A pass 1, blocker 4): the release record must name the exact reviewed inputs. Whoever
# writes it (the caller's Codex run for reviews/codex_review_prep1_passN.md, the user for
# reviews/user_release_passN.txt) MUST put these two lines in it, each on its own line:
#     order_sha256: <sha256 of PREP1_PLAN.md, = field 1 of line 1 of reviews/order_passN.sha256>
#     staged_manifest_sha256: <sha256 of the file reviews/staged_code_passN.sha256>
# (a user release record also keeps its line "codex_review: codex_review_prep1_passN.md sha256 <digest>"). Before
# anything is copied or installed, this script compares them with the live PREP1_PLAN.md (and inputs/PREP1_PLAN.md
# when it exists), the live manifest, and checks that staged_code/ holds exactly the manifest's files with its digests.
# build_fp3.verify_order checks the same binding. Also before any copy: the scratch receipt (scratch_result.json,
# written by scratch_chain.sh from any reviews/staged_code_scratchN.sha256) must carry the reviewed manifest's digest
# and pins, and its replay launch digests and identity decisions must match the records on disk.
# (Codex PREP1 pass 1, blocker 5) The review manifest reviews/staged_code_passN.sha256 has nine repository-relative
# rows: <this folder>/production.diff and the eight <this folder>/staged_code/<name>. It is verified with sha256sum -c
# from the repository root BEFORE anything is copied (step 3 writes production.diff again after the production commit,
# so its row is checked only here; build_fp3.py never re-checks it). Everywhere else the script uses its normalized
# eight rows {name: digest} (staged.py manifest_rows), and the scratch receipt is compared by those rows (its own
# bare-name scratch manifest, whose bytes must hash to the receipt's manifest_sha256), never by the manifest bytes.
# The verdict is bound to its actual digest: reviews/verdict_passN.sha256 and VERDICT_SHA in build_fp3.py are the
# digest of reviews/codex_review_prep1_passN.md read once below (REVIEW_SHA), the file build_fp3.verify_order checks
# as SOURCE_CHECK.
# (Codex PREP1 pass 1, blocker 7) The scratch receipt must also carry the passed M6 memory record (the unit peak and the
# sum of the rank peaks of the hidden [.][NativePrep1M6] runs at 2 and 4 ranks, each <= 19073 MiB).
#   A. the checks above (nothing changes);
#   B. commit the SURF1A build-698 baseline receipts when they are not yet committed (evidence-only commit);
#   0. copy PREP1_PLAN.md (written in this folder) to inputs/PREP1_PLAN.md, the order that build_fp3.py pins;
#   1. copy the eight reviewed staged files into the tree; refuse unless the tree was clean, each target is tracked,
#      each copied file equals its staged file and the staged set is the one reviewed; a refusal after the copy
#      restores the tree (git checkout of the targets);
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff, fill BASE, PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA, ORDER_SHA and SOURCE_CHECK in
#      build_fp3.py;
#   4. commit the PREP1 scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
P1=$PWD
S1A=$(cd ../SURF1A && pwd)
# (Codex SURF1A pass 3, blocker 3) The launch lock of the gate chain, A/B, scratch chain and CL14 (SURF1A's guard, the
# same lock file) is taken before anything is checked or changed, and held until this script ends. No release from
# inside a gated unit; no gated unit may be live.
. "$S1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock
guard_wait_units
REPO=$(git rev-parse --show-toplevel)
. ./staged_files.sh
staged_load || exit 2
REVIEW=reviews/codex_review_prep1_pass$N.md
MANIFEST=reviews/staged_code_pass$N.sha256
DECISION=reviews/user_release_pass$N.txt
# (Codex PREP1 pass 1, blocker 5) The verdict digest, read once; the verdict file and VERDICT_SHA are this value.
REVIEW_SHA=$(sha256sum "$REVIEW" | cut -d' ' -f1) || { echo "cannot read $REVIEW"; exit 2; }
if [ "$(tail -n 1 "$REVIEW" | tr -d '\r')" = "No blocker: release" ]; then
  RECORD=$REVIEW
else
  [ -f "$DECISION" ] && [ "$(tail -n 1 "$DECISION" | tr -d '\r')" = "Release by user decision" ] \
    && tr -d '\r' < "$DECISION" | grep -qx "codex_review: codex_review_prep1_pass$N.md sha256 $REVIEW_SHA" \
    || { echo "pass $N is not a release"; exit 2; }
  RECORD=$DECISION
fi
PLAN_SHA=$(sha256sum PREP1_PLAN.md | cut -d' ' -f1)
MANIFEST_DIGEST=$(sha256sum "$MANIFEST" | cut -d' ' -f1)
[ "$(head -1 "reviews/order_pass$N.sha256" | cut -d' ' -f1)" = "$PLAN_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
[ ! -e inputs/PREP1_PLAN.md ] || [ "$(sha256sum inputs/PREP1_PLAN.md | cut -d' ' -f1)" = "$PLAN_SHA" ] \
  || { echo "inputs/PREP1_PLAN.md differs from the reviewed plan"; exit 2; }
bound() { tr -d '\r' < "$RECORD" | grep -qxE "[[:space:]]*$1: $2[[:space:]]*"; }
bound order_sha256 "$PLAN_SHA" && bound staged_manifest_sha256 "$MANIFEST_DIGEST" \
  || { echo "$RECORD is not bound to the live plan ($PLAN_SHA) and manifest ($MANIFEST_DIGEST)"; exit 2; }
# (Codex PREP1 pass 1, blocker 5) The review manifest: exactly the nine rows of this folder (staged.py), verified from
# the repository root (the eight staged files and production.diff), before anything is copied; then its normalized
# eight rows {name: digest} are the reviewed set (REVIEWED).
REVIEWED_ROWS=$(python3 -B staged.py --manifest review "$MANIFEST") \
  || { echo "$MANIFEST is not the nine-row review manifest of this folder"; exit 2; }
(cd "$REPO" && sha256sum -c --quiet "$P1/$MANIFEST") || { echo "staged code or production.diff changed after pass $N"; exit 2; }
declare -A REVIEWED
while read -r digest name; do [ -n "$name" ] && REVIEWED[$name]=$digest; done <<< "$REVIEWED_ROWS"
[ "${#REVIEWED[@]}" = "$STAGED_COUNT" ] || { echo "the normalized manifest does not hold $STAGED_COUNT rows"; exit 2; }
[ "$(ls staged_code | sort)" = "$(printf '%s\n' "${!REVIEWED[@]}" | sort)" ] \
  || { echo "staged_code/ holds other files than $MANIFEST"; exit 2; }
# (Codex PORT1A pass 1, finding 1) The reviewed manifest holds exactly the file digests of the reviewed plan (section
# 2.6 table of PREP1_PLAN.md), and the plan table's names and destinations are the rows of staged_files.txt.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "the manifest or staged_files.txt differs from the reviewed plan"; exit 2; }
import hashlib, re, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged
raw = Path('PREP1_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'PREP1_PLAN.md changed after the binding check'
rows = re.findall(r'^\| `([A-Za-z0-9_.]+)` \| `([^`]+)` \| `([0-9a-f]{64})` \|$', raw.decode(), re.M)
table = {name: digest for name, _, digest in rows}
manifest = staged.manifest_rows(sys.argv[1], staged.REVIEW)  # the normalized eight rows (Codex PREP1 pass 1, blocker 5)
assert rows and len(table) == len(rows) and manifest == table, (table, manifest)
assert {name: destination for name, destination, _ in rows} == staged.table(), 'plan table != staged_files.txt'
PYEOF
# The scratch check passed on exactly the reviewed staged files, with the meshes the plan states (both exact: PREP1 has
# no cyl rule), and the preparation identity decisions re-derive from the run folders and the sealed SURF1A references.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, re, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import staged
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
raw = Path('PREP1_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'PREP1_PLAN.md changed after the binding check'
plan = raw.decode()
TODAY = re.search(r'EXPECTED_SCRATCH_MESH_TODAY=([0-9a-f]{64})', plan).group(1)
CYL = re.search(r'EXPECTED_SCRATCH_MESH_CYL=([0-9a-f]{64})', plan).group(1)
record = json.loads(Path('scratch_result.json').read_text())
labels = ['SC1', 'ST1']
assert record['passed'] and record['item'] == 'PREP1', record
# (Codex PREP1 pass 1, blocker 5) The scratch receipt against the normalized rows: the review manifest's eight staged
# rows equal the receipt's pins and the rows of the scratch manifest the receipt names (a bare-name scratch manifest
# whose bytes hash to the receipt's manifest_sha256), never a byte comparison of the two manifest files.
rows = staged.manifest_rows(sys.argv[1], staged.REVIEW)
scratch_manifest = record['manifest']
assert re.fullmatch(r'reviews/staged_code_scratch[0-9A-Za-z_]+\.sha256', scratch_manifest), scratch_manifest
assert sha(scratch_manifest) == record['manifest_sha256'], 'the scratch manifest on disk is not the one the scratch build pinned'
assert staged.manifest_rows(scratch_manifest, staged.SCRATCH) == record['manifest_pins'], 'the scratch pins are not its manifest rows'
assert record['manifest_pins'] == rows, 'the scratch pins are not the reviewed manifest rows'
assert all(sha(Path('staged_code') / name) == digest for name, digest in rows.items()), 'a staged file is not pinned'
# (Codex PREP1 pass 1, blocker 7) The hidden M6 runs at 2 and 4 ranks kept the job memory gate (19073 MiB): the unit
# peak and the sum of the rank peaks, re-derived from the raw numbers of the receipt (run_fixtures.m6_memory_decision).
from importlib.util import module_from_spec, spec_from_file_location
_spec = spec_from_file_location('prep1_release_fixtures', Path('run_fixtures.py').resolve())
fixtures = module_from_spec(_spec)
_spec.loader.exec_module(fixtures)
memory = record['m6_memory']
assert sorted(memory) == ['2', '4'], sorted(memory)
for ranks, row in memory.items():
    again = fixtures.m6_memory_decision(int(ranks), {int(k): v for k, v in row['rank_peak_kib'].items()},
                                        row['unit_peak_bytes'])
    assert again == row and row['passed'], (ranks, row, again)
assert record['replay_meshes'] == {'ST1': TODAY, 'SC1': CYL}, record['replay_meshes']
assert record['expected_mesh_today_sha256'] == TODAY and record['expected_mesh_cyl_sha256'] == CYL, record
assert sorted(record['replays']) == labels and all(row['accepted'] for row in record['replays'].values()), record
sensors = {'ST1': record['sensors']['today']['sha256'], 'SC1': record['sensors']['cyl']['sha256']}
assert sorted(record['launch_sha256']) == labels, record['launch_sha256']
for label, digest in record['launch_sha256'].items():
    launch = Path(f'run_{label}/launch.json')
    assert sha(launch) == digest, f'{launch} differs from the scratch receipt'
    row = json.loads(launch.read_text())
    assert row['driver_sha256'] == record['scratch_test_driver_sha256'] and row['returncode'] == 0, launch
    assert row['inputs']['sensor.bin'] == sensors[label], f'{launch}: not the recorded sensor'
    assert sha(f'run_{label}/frozen_geometry_accepted.su2') == record['replay_meshes'][label], label
    assert json.loads(Path(f'run_{label}/construction_result.json').read_text()) == record['replays'][label], label
def load(name, path):
    spec = spec_from_file_location(name, Path(path).resolve())
    module = module_from_spec(spec)
    spec.loader.exec_module(module)
    return module
replay_auth = load('prep1_replay_auth', 'replay_auth.py')
for label in labels:
    auth = replay_auth.check_launch(label, Path(f'run_{label}'), record['scratch_test_driver_sha256'])
    assert record['replay_auth'][label] == auth, (label, auth, record['replay_auth'].get(label))
drivers = {json.loads(Path(f'run_{label}/launch.json').read_text())['driver'] for label in labels}
assert len(drivers) == 1, drivers
# The preparation identity (setup_work line, preparation timer calls, hand-over geometry_bad) re-derived now.
assert record['reference_streams_sha256'] == sha('reference_streams.json'), 'reference_streams.json changed'
identity = load('prep1_identity', 'prep_identity.py')
for label in labels:
    saved = Path(f'prep_identity_{label}.json')
    assert sha(saved) == record['prep_identity_sha256'][label], f'{saved} differs from the scratch receipt'
    again = identity.check(label, f'run_{label}')
    assert again['passed'] and json.loads(saved.read_text()) == json.loads(json.dumps(again, sort_keys=True)), label
print('scratch receipt verified: ST1', TODAY[:12], 'SC1', CYL[:12], '; preparation identity re-derived for', labels)
PYEOF
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
SRC698=$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source_commit'])" "$S1A/build698/build_status.json")
[ -z "$(git diff --name-only "$SRC698" HEAD -- Common SU2_CFD UnitTests TestCases config_template.cfg AGENTS.md)" ] \
  || { echo "HEAD production tree differs from the build-698 source commit $SRC698"; exit 2; }
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
# Step B: the baseline receipts of build 698 at BASE. The receipt must be passed, build 698, and name the build-tree
# binaries that the scratch chain verified (its restore rebuild checks the same digests).
BASE_BUILD=$(realpath -m --relative-to="$REPO" "$S1A/build698")
python3 - "$S1A/build698/build_status.json" <<'PYEOF' || { echo "the build-698 receipt is not a passed build 698"; exit 2; }
import json, sys
d = json.load(open(sys.argv[1]))
assert d['passed'] is True and d['build'] == 698 and d['state'] == 'terminal', d.get('state')
assert d['binary_sha256'] == '780089bc558d43d8e14ee5853ebfd7bab6f3dc9b11b50654f3f035205f75b669'
assert d['test_binary_sha256'] == 'e0847573288281a4ad4b0f6e762878312b5c68868366af80eb93ebb41034a2be'
PYEOF
missing=()
for f in build_status.json source_pins.json; do
  rel="$BASE_BUILD/$f"
  if git cat-file -e "HEAD:$rel" 2>/dev/null; then
    git diff --quiet HEAD -- "$rel" || { echo "$rel is committed but changed in the working tree"; exit 2; }
  else
    missing+=("$rel")
  fi
done
if [ ${#missing[@]} -gt 0 ]; then
  $GIT add -f -- "${missing[@]}"
  [ "$(git diff --cached --name-only | sort)" = "$(printf '%s\n' "${missing[@]}" | sort)" ] || { echo "baseline commit would hold other paths"; exit 2; }
  $GIT commit -q -m "SURF1A build-698 receipts (baseline of PREP1 build 699)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
  echo "baseline receipts committed: ${missing[*]}"
fi
cd "$P1"
# Only now is anything copied: the reviewed order, bound by PLAN_SHA.
mkdir -p inputs && cp PREP1_PLAN.md inputs/PREP1_PLAN.md
ORDER_SHA=$(sha256sum inputs/PREP1_PLAN.md | cut -d' ' -f1)
[ "$ORDER_SHA" = "$PLAN_SHA" ] || { echo "the copied order differs from the reviewed plan"; exit 2; }
(cd "$REPO" && sha256sum "${P1#$REPO/}/inputs/PREP1_PLAN.md") > inputs/PREP1_PLAN.sha256
# (Codex PREP1 pass 1, blocker 5) The verdict file names the digest read at the start; the review must not have changed.
[ "$(sha256sum "$REVIEW" | cut -d' ' -f1)" = "$REVIEW_SHA" ] || { echo "$REVIEW changed during the release"; exit 2; }
[ "$(sha256sum "$MANIFEST" | cut -d' ' -f1)" = "$MANIFEST_DIGEST" ] || { echo "$MANIFEST changed during the release"; exit 2; }
printf '%s  %s\n' "$REVIEW_SHA" "$REVIEW" > "reviews/verdict_pass$N.sha256"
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
  git ls-files --error-unmatch "$dest" >/dev/null 2>&1 || { echo "$dest is not a tracked file (PREP1 adds no file)"; exit 2; }
done
for name in "${!STAGED_TARGET[@]}"; do
  dest="${STAGED_TARGET[$name]}/$name"
  [ -n "${REVIEWED[$name]:-}" ] || { echo "$name is not in the reviewed manifest"; exit 2; }
  COPIED=1
  cp "$P1/staged_code/$name" "$dest"
  [ "$(sha256sum "$dest" | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] || { echo "installed $dest is not the reviewed file"; exit 2; }
  FILES+=("$dest")
done
# Tracked changes only (PREP1 adds no file; old untracked *.orig files of the checkout are never committed).
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
expected=$(printf '%s\n' "${FILES[@]}" | sort)
[ "$changed" = "$expected" ] || { echo "unexpected changed set (or a staged file equals HEAD): $changed"; exit 2; }
git diff --stat -- "${FILES[@]}"
$GIT add "${FILES[@]}"
$GIT commit -q -m "PREP1: shared geometry preparation over the ranks, policy reuse in the output validation

P1: the validation decode of the mesh output reuses the recorded mobility policy of the authority it encodes
(bitwise equal policy inputs), instead of rebuilding it. P2: the ranks of a remesh job split the policy edge loop,
the trace resolve and the face checks into contiguous blocks and allgather them in rank order; one rank runs the
serial preparation. The eight files of PREP1/inputs/PREP1_PLAN.md (section 2.6). Identity item: every
standing output is unchanged (G5 S payloads identical to the SURF1A reference). Tests [NativePrep1],
[NativePrep1MPI] (1 / 2 / 4 ranks) and the hidden [.][NativePrep1M6]. Release record of pass $N (Codex verdict or
user release record).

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
cd "$P1"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
PRODUCTION=$(git -C "$REPO" rev-parse HEAD)
sed -i "s/^PRODUCTION_COMMIT = FILL_ME$/PRODUCTION_COMMIT = '$PRODUCTION'/" build_fp3.py
sed -i "s/^MANIFEST_SHA = FILL_ME$/MANIFEST_SHA = '$MANIFEST_DIGEST'/" build_fp3.py
sed -i "s/^VERDICT_SHA = FILL_ME$/VERDICT_SHA = '$REVIEW_SHA'/" build_fp3.py
sed -i "s/^ORDER_SHA = 'FILL_ORDER_SHA'/ORDER_SHA = '$ORDER_SHA'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_prep1_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = \|^PRODUCTION_COMMIT = \|^MANIFEST_SHA = \|^VERDICT_SHA = " build_fp3.py
grep -q "^PRODUCTION_COMMIT = '$PRODUCTION'" build_fp3.py && ! grep -q '^[A-Z_]* = FILL_ME$' build_fp3.py || { echo "build_fp3.py constants not filled"; exit 2; }
grep -q "^BASE = '$BASE'" build_fp3.py && grep -q "^ORDER_SHA = '$ORDER_SHA'" build_fp3.py \
  && grep -q "codex_review_prep1_pass$N.md" build_fp3.py || { echo "build_fp3.py not filled"; exit 2; }
# (Codex PREP1 pass 1, blocker 5) One verdict digest everywhere: SOURCE_CHECK is $REVIEW, and VERDICT_SHA, the verdict
# file (build_fp3.verdict_record) and the review file agree; MANIFEST_SHA is the digest of the verified manifest.
grep -q "^SOURCE_CHECK = HERE / '$REVIEW'\( \|$\)" build_fp3.py && grep -qx "VERDICT_SHA = '$REVIEW_SHA'" build_fp3.py \
  && grep -qx "MANIFEST_SHA = '$MANIFEST_DIGEST'" build_fp3.py \
  && [ "$(cut -d' ' -f1 "reviews/verdict_pass$N.sha256")" = "$REVIEW_SHA" ] \
  && [ "$(sha256sum "$REVIEW" | cut -d' ' -f1)" = "$REVIEW_SHA" ] || { echo "the verdict binding of build_fp3.py differs"; exit 2; }
files=$(find . -type f ! -name '*.md' ! -path './run_*/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build699/*' ! -path './CL14/run/*' ! -path './CL14/repeat_same/*' ! -path './CL14/reports/*' \
        ! -path '*/__pycache__/*' ! -name '*.log' -size -1000k | sort)
for need in ./build_fp3.py ./staged.py ./staged_files.txt ./staged_files.sh ./run_controls_runtime.py ./run_full.py \
            ./check_prefix_identity.py ./prep_identity.py ./reference_streams.json ./gate_chain.sh ./run_fixtures.py \
            ./check_serial_fixtures.py ./check_no_identity.py ./run_replay.py ./replay_auth.py ./record_identity.py \
            ./production.diff ./scratch_chain.sh ./scratch_result.json ./prep_identity_ST1.json ./prep_identity_SC1.json \
            ./auth_ST1.json ./auth_SC1.json ./inputs/PREP1_PLAN.sha256 ./ab_prep1.sh ./syntax_check.py \
            "./reviews/verdict_pass$N.sha256" "./reviews/staged_code_pass$N.sha256" "./reviews/order_pass$N.sha256" \
            ./CL14/run_cl14.py ./CL14/finish_cl14.py ./CL14/cl13_report_sealed.json \
            $( [ -f "reviews/user_release_pass$N.txt" ] && echo "./reviews/user_release_pass$N.txt" ); do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
# The CL13 comparison evidence for CL14 (CL13 = the SURF1A run): its run.cfg (git-ignored, read by run_cl14 as a
# committed file) and gzip copies of its report and rank-0 log (they exceed the commit size rule; SURF1A did the same
# for CL12); each copy must decompress to the sealed bytes (cl13_report_sealed.json for the report).
CL13=$S1A/CL13
for big in "$CL13/reports/CL13_698.json" "$CL13/run/rank_output/1/rank.0/stdout"; do
  [ -f "$big.gz" ] || gzip -kn9 "$big"
  [ "$(gzip -dc "$big.gz" | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$big" | cut -d' ' -f1)" ] \
    || { echo "$big.gz does not decompress to $big"; exit 2; }
  [ "$(stat -c %s "$big.gz")" -lt 1024000 ] || { echo "$big.gz is 1000 kB or more"; exit 2; }
done
python3 -c "import json,hashlib,sys; s=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==s['report_sha256']" \
  CL14/cl13_report_sealed.json "$CL13/reports/CL13_698.json" || { echo "the CL13 report differs from its sealed record"; exit 2; }
python3 -c "import json,hashlib,sys; d=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==d['config_sha256']" \
  "$CL13/run/launch.json" "$CL13/run/run.cfg" || { echo "the CL13 run.cfg is not the launched configuration"; exit 2; }
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/PREP1/${f#./}"; done
$GIT add -f $NIGHT/SURF1A/CL13/reports/CL13_698.json.gz $NIGHT/SURF1A/CL13/run/rank_output/1/rank.0/stdout.gz \
  $NIGHT/SURF1A/CL13/run/run.cfg
# The evidence commit holds only night-folder evidence, no Markdown file and nothing of 1000 kB or more.
bad=$( (git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$') || true)
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
big=$(git diff --cached --name-only | while read -r f; do [ "$(stat -c %s "$f")" -lt 1024000 ] || echo "$f"; done)
[ -z "$big" ] || { echo "evidence commit would hold files of 1000 kB or more: $big"; exit 2; }
$GIT commit -q -m "PREP1 gate scripts and evidence (SURF1A harness relabelled for build 699, identity item, CL14 as a report; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -4
git push -q
echo "released: BASE=$BASE"
