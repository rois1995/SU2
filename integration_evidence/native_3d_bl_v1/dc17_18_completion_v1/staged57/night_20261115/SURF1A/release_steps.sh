#!/bin/bash
# SURF1A release steps. Copied from PORT1A/release_steps.sh (itself QC1's relabelled; Codex PORT1A pass 1 findings 1
# and 2 kept). Changed: labels; baseline = the PORT1A build-697 receipts; ONE new file (the include
# CNativeLocalCore3DSurfaceFlips.inc, handled as QC1 handled its rung include: absent before the copy, untracked until
# the production commit, part of the changed set); the scratch record has three replays (ST1 on today's sensor, SC1
# and SC2 on the cyl sensor), two expected meshes and the cyl rule; the CL12 report and rank-0 log get gzip copies for CL13.
# Run once after Codex returns "No blocker: release" for pass N (or the user release record of pass N).
# Verdict binding (Codex SURF1A pass 1, blocker 4): the release record must name the exact reviewed inputs. Whoever
# writes it (the caller's Codex run for reviews/codex_review_surf1a_passN.md, the user for
# reviews/user_release_passN.txt) MUST put these two lines in it, each on its own line:
#     order_sha256: <sha256 of SURF1A_PLAN.md, = field 1 of line 1 of reviews/order_passN.sha256>
#     staged_manifest_sha256: <sha256 of the file reviews/staged_code_passN.sha256>
# (a user release record also keeps its line "codex_review: codex_review_surf1a_passN.md sha256 <digest>"). Before
# anything is copied or installed, this script compares them with the live SURF1A_PLAN.md (and inputs/SURF1A_PLAN.md
# when it exists), the live manifest, and checks that staged_code/ holds exactly the manifest's files with its digests.
# build_fp3.verify_order checks the same binding. Also before any copy (Codex SURF1A pass 2, blocker 6): the scratch
# receipt (scratch_result.json, written by scratch_chain.sh from any reviews/staged_code_scratchN.sha256) must carry the
# reviewed manifest's digest and pins, and its replay launch digests must match the launch records on disk.
#   0. copy SURF1A_PLAN.md (written in this folder) to inputs/SURF1A_PLAN.md, the order that build_fp3.py pins; its
#      digest must be the one recorded when pass N started (reviews/order_passN.sha256);
#   1. copy the reviewed staged files (staged_code/: the section 2.6 table of the plan; rev 6: ten production files, one of them new, and the test file) into
#      the tree; refuse unless the tree was clean, the new file was absent, each copied file equals its staged file and
#      the staged set is the one reviewed (reviews/staged_code_passN.sha256 written when pass N started); a refusal
#      after the copy restores the tree (git checkout of the tracked targets, removal of the new file);
#   2. commit them (production commit; its parent is BASE);
#   3. write production.diff, fill BASE, PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA, ORDER_SHA and SOURCE_CHECK in
#      build_fp3.py;
#   4. commit the SURF1A scripts and evidence (git add -f; no .md, nothing of 1000 kB or more) and push.
# Usage: ./release_steps.sh N
set -eu
N=${1:?pass number}
cd "$(dirname "$0")"
S1A=$PWD
# (Codex SURF1A pass 3, blocker 3) The launch lock of the gate chain, A/B, scratch chain and CL13 is taken before
# anything is checked or changed, and held until this script ends: no scratch build or replay can read the tree while
# the release copies, commits or restores it. No release from inside a gated unit; no gated unit may be live.
. ./launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock
guard_wait_units
REPO=$(git rev-parse --show-toplevel)
REVIEW=reviews/codex_review_surf1a_pass$N.md
MANIFEST=reviews/staged_code_pass$N.sha256
# A release is a Codex verdict "No blocker: release", or (user decision 2026-12-03, stop rule) a user release record
# reviews/user_release_passN.txt that names this review's digest and ends with "Release by user decision".
DECISION=reviews/user_release_pass$N.txt
if [ "$(tail -n 1 "$REVIEW" | tr -d '\r')" = "No blocker: release" ]; then
  RECORD=$REVIEW
else
  [ -f "$DECISION" ] && [ "$(tail -n 1 "$DECISION" | tr -d '\r')" = "Release by user decision" ] \
    && tr -d '\r' < "$DECISION" | grep -qx "codex_review: codex_review_surf1a_pass$N.md sha256 $(sha256sum "$REVIEW" | cut -d' ' -f1)" \
    || { echo "pass $N is not a release"; exit 2; }
  RECORD=$DECISION
fi
# (Codex SURF1A pass 1, blocker 4) The verdict binding, checked before anything is copied or installed: the release
# record names the live plan digest (= the order record of pass N) and the live staged-manifest digest, and the staged
# files are exactly the manifest's files with its digests.
PLAN_SHA=$(sha256sum SURF1A_PLAN.md | cut -d' ' -f1)
MANIFEST_DIGEST=$(sha256sum "$MANIFEST" | cut -d' ' -f1)
[ "$(head -1 "reviews/order_pass$N.sha256" | cut -d' ' -f1)" = "$PLAN_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
[ ! -e inputs/SURF1A_PLAN.md ] || [ "$(sha256sum inputs/SURF1A_PLAN.md | cut -d' ' -f1)" = "$PLAN_SHA" ] \
  || { echo "inputs/SURF1A_PLAN.md differs from the reviewed plan"; exit 2; }
bound() { tr -d '\r' < "$RECORD" | grep -qxE "[[:space:]]*$1: $2[[:space:]]*"; }
bound order_sha256 "$PLAN_SHA" && bound staged_manifest_sha256 "$MANIFEST_DIGEST" \
  || { echo "$RECORD is not bound to the live plan ($PLAN_SHA) and manifest ($MANIFEST_DIGEST)"; exit 2; }
(cd staged_code && sha256sum -c --quiet "../$MANIFEST") || { echo "staged code changed after pass $N"; exit 2; }
[ "$(ls staged_code | sort)" = "$(awk '{print $2}' "$MANIFEST" | sort)" ] \
  || { echo "staged_code/ holds other files than $MANIFEST"; exit 2; }
# (Codex QC1 pass 12, blocker 1) The reviewed digests, read once: every later check compares against these values.
declare -A REVIEWED
while read -r digest name; do REVIEWED[$name]=$digest; done < "$MANIFEST"
# (Codex PORT1A pass 1, finding 1) The reviewed manifest must hold exactly the file digests of the reviewed plan
# (section 2.6 table of SURF1A_PLAN.md, whose digest is the bound PLAN_SHA), so a later manifest cannot ride on this
# review.
PLAN_TARGETS=$(mktemp "${TMPDIR:-/tmp}/surf1a_plan_targets.XXXXXX")
python3 - "$MANIFEST" "$PLAN_SHA" "$PLAN_TARGETS" <<'PYEOF' || { echo "the manifest differs from the reviewed plan's file digests"; exit 2; }
import hashlib, re, sys
from pathlib import Path
raw = Path('SURF1A_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'SURF1A_PLAN.md changed after the binding check'
plan = raw.decode()
rows = re.findall(r'^\| `([A-Za-z0-9_.]+)` \| `([^`]+)` \| `([0-9a-f]{64})` \|$', plan, re.M)
table = {name: digest for name, _, digest in rows}
manifest = {name: digest for digest, name in (line.split() for line in Path(sys.argv[1]).read_text().splitlines() if line.strip())}
assert rows and len(table) == len(rows) and manifest == table, (table, manifest)
# The table's destinations, one line each, for the target-map check below.
Path(sys.argv[3]).write_text(''.join(f'{name} {destination}\n' for name, destination, _ in sorted(rows)))
PYEOF
# Section 7(b): the scratch check passed on exactly the reviewed staged files (Codex QC1 pass 3, blocker 3), with the
# meshes the plan states: EXPECTED_SCRATCH_MESH_TODAY for ST1 always; for SC1 = SC2 the plan's
# SCRATCH_CYL_RULE=equal_to_ord1_lab_unless_refusals_differ (rev 9, cyl_rule.py; refused when missing or different):
# the receipt's branch is re-derived from the SC1 rank streams and launch record (the five oversize / contact / height /
# remote_gap / orientation counts, the SURF1 exchange_contacts sum and the closure-pass PATCH contact sum all equal to
# those of the ORD1 lab replay, cyl_rule.LAB_BASELINE -> EXPECTED_SCRATCH_MESH_CYL = cyl_rule.LAB_MESH;
# otherwise report, SC1 = SC2; missing / malformed rows refuse).
# (Codex SURF1A pass 2, blocker 6) Checked BEFORE anything is copied: the receipt's pinned manifest digest (the copy
# the scratch build used) is the reviewed manifest's digest; its per-file pins are the reviewed rows and the digests of
# the staged files; each replay's launch record on disk has the recorded digest, the scratch driver and the sensor of
# the receipt; each replay's mesh and acceptance record on disk are the recorded ones.
python3 - "$MANIFEST" "$PLAN_SHA" <<'PYEOF' || { echo "no passed scratch check for the reviewed staged files"; exit 2; }
import hashlib, json, re, sys
from pathlib import Path
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
raw = Path('SURF1A_PLAN.md').read_bytes()
assert hashlib.sha256(raw).hexdigest() == sys.argv[2], 'SURF1A_PLAN.md changed after the binding check'
plan = raw.decode()
TODAY = re.search(r'EXPECTED_SCRATCH_MESH_TODAY=([0-9a-f]{64})', plan).group(1)
CYL = re.search(r'EXPECTED_SCRATCH_MESH_CYL=([0-9a-f]{64})', plan).group(1)
record = json.loads(Path('scratch_result.json').read_text())
reviewed = Path(sys.argv[1]).read_bytes()
rows = {name: digest for digest, name in (line.split() for line in reviewed.decode().splitlines() if line.strip())}
assert record['passed'] and Path(record['manifest']).read_bytes() == reviewed, record
assert record['manifest_sha256'] == hashlib.sha256(reviewed).hexdigest(), 'the scratch build pinned another manifest'
assert record['manifest_pins'] == rows, 'the scratch pins are not the reviewed manifest rows'
assert all(sha(Path('staged_code') / name) == digest for name, digest in rows.items()), 'a staged file is not pinned'
assert record['mesh_today_sha256'] == record['expected_mesh_today_sha256'] == TODAY, record
assert record['expected_mesh_cyl_sha256'] == CYL, record
assert sorted(record['replays']) == ['SC1', 'SC2', 'ST1'] and all(row['accepted'] for row in record['replays'].values()), record
assert record['replay_meshes']['ST1'] == TODAY, record  # ST1 = EXPECTED_SCRATCH_MESH_TODAY in both branches
sensors = {'ST1': record['sensors']['today']['sha256'], 'SC1': record['sensors']['cyl']['sha256'],
           'SC2': record['sensors']['cyl']['sha256']}
assert sorted(record['launch_sha256']) == ['SC1', 'SC2', 'ST1'], record['launch_sha256']
for label, digest in record['launch_sha256'].items():
    launch = Path(f'run_{label}/launch.json')
    assert sha(launch) == digest, f'{launch} differs from the scratch receipt'
    row = json.loads(launch.read_text())
    assert row['driver_sha256'] == record['scratch_test_driver_sha256'] and row['returncode'] == 0, launch
    assert row['inputs']['sensor.bin'] == sensors[label], f'{launch}: not the recorded sensor'
    assert sha(f'run_{label}/frozen_geometry_accepted.su2') == record['replay_meshes'][label], label
    assert json.loads(Path(f'run_{label}/construction_result.json').read_text()) == record['replays'][label], label
# (Codex SURF1A pass 3, blocker 4) The five inputs of every replay (the launch record and the files in its run folder)
# and its effective settings (ranks, environment, binary role, configuration) against the pinned SURF1 D1 fixture
# launch records (replay_auth.py, shipped in this folder), re-derived here and equal to the receipt's record.
sys.dont_write_bytecode = True
from importlib.util import module_from_spec, spec_from_file_location
spec = spec_from_file_location('surf1a_replay_auth', Path('replay_auth.py').resolve())
replay_auth = module_from_spec(spec)
spec.loader.exec_module(replay_auth)
for label in ('ST1', 'SC1', 'SC2'):
    auth = replay_auth.check_launch(label, Path(f'run_{label}'), record['scratch_test_driver_sha256'])
    assert record['replay_auth'][label] == auth, (label, auth, record['replay_auth'].get(label))
drivers = {json.loads(Path(f'run_{label}/launch.json').read_text())['driver'] for label in ('ST1', 'SC1', 'SC2')}
assert len(drivers) == 1, drivers
# The cyl rule (rev 3), re-derived from the SC1 rank streams and launch record with the reviewed include (cyl_rule.py,
# shipped in this folder): it must name the plan's rule and equal the receipt's decision (branch, four counts, stream
# and launch digests, meshes). Branch `equal`: SC1 = SC2 = CYL; branch `report` (sum > 0): SC1 = SC2, mesh recorded.
spec = spec_from_file_location('surf1a_cyl_rule', Path('cyl_rule.py').resolve())
cyl_rule = module_from_spec(spec)
spec.loader.exec_module(cyl_rule)
assert cyl_rule.plan_rule(plan) == cyl_rule.RULE == 'equal_to_ord1_lab_unless_refusals_differ', 'the plan rule changed'
assert CYL == cyl_rule.LAB_MESH, 'EXPECTED_SCRATCH_MESH_CYL is not the ORD1 lab mesh'
decision = cyl_rule.decide(Path('run_SC1'), record['replay_meshes']['SC1'], record['replay_meshes']['SC2'], CYL,
                           Path('staged_code/CNativeLocalCore3DSurfaceFlips.inc'),
                           rows['CNativeLocalCore3DSurfaceFlips.inc'])
assert decision['passed'] and record['cyl_rule'] == decision, (decision, record.get('cyl_rule'))
assert decision['launch_sha256'] == record['launch_sha256']['SC1'], 'the cyl rule read another SC1 launch'
assert record['mesh_cyl_sha256'] == decision['mesh_cyl_sha256'] == record['replay_meshes']['SC1'] \
    == record['replay_meshes']['SC2'], record
assert decision['baseline'] == cyl_rule.LAB_BASELINE, decision  # (rev 9) the branch is taken against the ORD1 lab
if decision['branch'] == 'equal':
    assert not cyl_rule.differs(decision, cyl_rule.LAB_BASELINE) \
        and record['replay_meshes'] == {'ST1': TODAY, 'SC1': CYL, 'SC2': CYL}, record
else:  # a refusal count, the exchange-caused refusals or the closure-pass PATCH contact differ from the ORD1 lab's
    assert decision['branch'] == 'report' and cyl_rule.differs(decision, cyl_rule.LAB_BASELINE), decision
print('cyl rule:', decision['branch'], decision['counts'], 'exchange contacts', decision['exchange_contacts_sum'],
      'closure patch contact', decision['closure_patch_contact_sum'], 'mesh', decision['mesh_cyl_sha256'][:12])
PYEOF
# Only now is anything copied: the reviewed order, bound by PLAN_SHA.
mkdir -p inputs && cp SURF1A_PLAN.md inputs/SURF1A_PLAN.md
ORDER_SHA=$(sha256sum inputs/SURF1A_PLAN.md | cut -d' ' -f1)
[ "$ORDER_SHA" = "$PLAN_SHA" ] || { echo "the copied order differs from the reviewed plan"; exit 2; }
# The order digest file that build_fp3.verify_order reads (repository-relative name).
(cd "$REPO" && sha256sum "${S1A#$REPO/}/inputs/SURF1A_PLAN.md") > inputs/SURF1A_PLAN.sha256
# The verdict's digest (the verdict is Markdown and stays local; its digest is committed and verified by build_fp3).
sha256sum "$REVIEW" > "reviews/verdict_pass$N.sha256"
cd "$REPO"
git diff --quiet -- Common SU2_CFD UnitTests || { echo "production tree not clean"; exit 2; }
# (Codex PORT1A pass 1, finding 2) The release base must carry the production tree and AGENTS.md of the build-697
# source commit, checked before the first copy (an intervening production commit refuses the release).
SRC697=$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source_commit'])" "$S1A/../PORT1A/build697/build_status.json")
[ -z "$(git diff --name-only "$SRC697" HEAD -- Common SU2_CFD UnitTests TestCases config_template.cfg AGENTS.md)" ] \
  || { echo "HEAD production tree differs from the build-697 source commit $SRC697"; exit 2; }
# (Codex QC1 pass 10, blocker 1) Nothing may be staged before the release: each commit holds only its own paths.
git diff --cached --quiet || { echo "the index holds staged changes; release refused"; exit 2; }
# The SURF1A baseline: build_fp3.from_base reads the PORT1A build-697 receipts at BASE (= HEAD now), so they must be
# committed at HEAD and unchanged.
BASE_BUILD=${S1A#$REPO/}/../PORT1A/build697
for f in build_status.json source_pins.json; do
  rel=$(realpath -m --relative-to="$REPO" "$REPO/$BASE_BUILD/$f")
  git cat-file -e "HEAD:$rel" 2>/dev/null && git diff --quiet HEAD -- "$rel" \
    || { echo "$rel must be committed at HEAD (baseline of build 698)"; exit 2; }
done
declare -A TARGET=(
  [CNativeLocalCore3D.hpp]=Common/include/adaptation
  [CNativeLocalCore3DPass.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DPatch.cpp]=Common/src/adaptation/native_local
  [CNativeLocalContact3D.hpp]=Common/include/adaptation
  [CNativeLocalContact3D.cpp]=Common/src/adaptation/native_local
  [CNativeMarkerTolerance3D.hpp]=Common/include/adaptation
  [CNativeLocalCore3DSurface.cpp]=Common/src/adaptation/native_local
  [CNativeLocalCore3DSurfaceFlips.inc]=Common/src/adaptation/native_local
  [NativeRemeshRun.inc]=Common/src/adaptation/native_engine3d
  [CNativeLocalCore3DSurface_tests.cpp]=UnitTests/Common/adaptation
  [native_local_fixture_access.hpp]=UnitTests/Common/adaptation
  [EngineControl.cpp]=Common/src/adaptation/native_engine3d
  [CNativeDistributed3D_tests.cpp]=UnitTests/Common/adaptation
  [EngineRound.hpp]=Common/src/adaptation/native_engine3d
)
# The target map is the plan's section 2.6 table (names and destinations) and the reviewed manifest (rev 6: eleven;
# rev 9: thirteen, ORD1 adds EngineControl.cpp and CNativeDistributed3D_tests.cpp; rev 10: fourteen, EngineRound.hpp).
[ "$(for name in "${!TARGET[@]}"; do echo "$name ${TARGET[$name]}"; done | sort)" = "$(sort "$PLAN_TARGETS")" ] \
  || { echo "the target map differs from the plan table"; exit 2; }
[ "${#TARGET[@]}" = "${#REVIEWED[@]}" ] || { echo "the target map and the reviewed manifest differ in size"; exit 2; }
# The one new file (untracked until the production commit): absent from the tree and from the index before the copy.
NEW=Common/src/adaptation/native_local/CNativeLocalCore3DSurfaceFlips.inc
[ ! -e "$NEW" ] && ! git ls-files --error-unmatch "$NEW" >/dev/null 2>&1 \
  || { echo "$NEW exists before the release (it must be the one new file)"; exit 2; }
FILES=()
TRACKED=()
COPIED=0
# A refusal between the first copy and the production commit restores the tree and the index: the tracked targets
# from HEAD, the new file unstaged and removed. Disarmed once the production commit exists.
restore_tree() {
  [ $COPIED = 1 ] || return 0
  [ ${#TRACKED[@]} = 0 ] || git checkout HEAD -- "${TRACKED[@]}"
  git rm -q --cached --ignore-unmatch -- "$NEW" >/dev/null
  rm -f -- "$NEW"
  echo "release refused after the copy: production tree restored"
}
trap restore_tree EXIT
for name in "${!TARGET[@]}"; do
  dest="${TARGET[$name]}/$name"
  [ -n "${REVIEWED[$name]:-}" ] || { echo "$name is not in the reviewed manifest"; exit 2; }
  if [ "$dest" = "$NEW" ]; then
    :  # the new file: checked absent above
  else
    git ls-files --error-unmatch "$dest" >/dev/null 2>&1 || { echo "$dest is not a tracked file (only $NEW is new)"; exit 2; }
    TRACKED+=("$dest")
  fi
  COPIED=1
  cp "$S1A/staged_code/$name" "$dest"
  [ "$(sha256sum "$dest" | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] || { echo "installed $dest is not the reviewed file"; exit 2; }
  FILES+=("$dest")
done
[ "${#TRACKED[@]}" = $(( ${#TARGET[@]} - 1 )) ] || { echo "all targets but the new file must be tracked, found ${#TRACKED[@]}"; exit 2; }
# The changed set is exactly the targets: the tracked diff plus the one untracked new file (QC1 pattern; other
# untracked files of the checkout, e.g. old *.orig files, are not part of any commit and are not listed).
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- "$NEW") | sort)
expected=$(printf '%s\n' "${FILES[@]}" | sort)
[ "$changed" = "$expected" ] || { echo "unexpected changed set: $changed"; exit 2; }
git diff --stat -- "${TRACKED[@]}"
GIT="git -c diff.ignoreSubmodules=all -c status.submoduleSummary=false"
$GIT add "${FILES[@]}"
$GIT commit -q -m "SURF1A: closure pass flips the long surface edges before the PORT1A splits

In the PORT1A closure pass only (closure branch, the same scope as the PORT1A pass-6 splits), a new surface
sweep runs before those splits: 2-2 flips of long surface edges (new include
CNativeLocalCore3DSurfaceFlips.inc). The flips run the patch contact screen (shared
Mesh::FreshCellsTouch) and, with a remote set, the height / remote_gap rules;
RemoteSurface::FromFaces for fixtures; MarkerTolerance3D::Loosest. Every other path is unchanged. Tests: [NativeLocalSurf1] and the
other tests listed in SURF1A/inputs/SURF1A_PLAN.md. Print-only (timings): row NATIVE3D_LOCAL_SURF1 per
rank for the closure pass, after NATIVE3D_LOCAL_PORT1. ORD1 (shared engine, EngineControl.cpp): when the
optional metric cleanup would start and only q-bad shape cells remain (no J, size, geometry or height debt), the fine
vertex moves of the stuck cells are tried first; the cleanup starts only when no rank reopens one, and the quality
ownership migration waits until the reopened moves are tried (RoundState::fine_first_pending). Tests
[NativeFineBeforeCleanup3D]; print-only rows NATIVE3D_ORD1 and NATIVE3D_ORD1_DEFER (timings). Changes the ordinary S mesh (two-run rule). Design
SURF1A/inputs/SURF1A_PLAN.md; release record of pass $N (Codex verdict or user release record).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
COPIED=0
trap - EXIT
BASE=$(git rev-parse --short=10 HEAD^)
# The production commit holds exactly the reviewed files, byte for byte; the new file is added by it.
[ "$(git diff --name-only HEAD^ HEAD | sort)" = "$expected" ] || { echo "production commit holds other paths"; exit 2; }
[ "$(git diff --name-only --diff-filter=A HEAD^ HEAD)" = "$NEW" ] || { echo "the production commit must add exactly $NEW"; exit 2; }
for name in "${!TARGET[@]}"; do
  [ "$(git show "HEAD:${TARGET[$name]}/$name" | sha256sum | cut -d' ' -f1)" = "${REVIEWED[$name]}" ] \
    || { echo "committed $name is not the reviewed file"; exit 2; }
done
cd "$S1A"
git -C "$REPO" diff --no-ext-diff "$BASE" -- Common SU2_CFD UnitTests TestCases config_template.cfg > production.diff
sed -i "s/^BASE = FILL_ME$/BASE = '$BASE'/" build_fp3.py
PRODUCTION=$(git -C "$REPO" rev-parse HEAD)
sed -i "s/^PRODUCTION_COMMIT = FILL_ME$/PRODUCTION_COMMIT = '$PRODUCTION'/" build_fp3.py
sed -i "s/^MANIFEST_SHA = FILL_ME$/MANIFEST_SHA = '$(sha256sum reviews/staged_code_pass$N.sha256 | cut -d' ' -f1)'/" build_fp3.py
sed -i "s/^VERDICT_SHA = FILL_ME$/VERDICT_SHA = '$(sha256sum "$REVIEW" | cut -d' ' -f1)'/" build_fp3.py
sed -i "s/^ORDER_SHA = 'FILL_ORDER_SHA'/ORDER_SHA = '$ORDER_SHA'/" build_fp3.py
sed -i "s#^SOURCE_CHECK = HERE / 'reviews/FILL_RELEASE.md'#SOURCE_CHECK = HERE / 'reviews/codex_review_surf1a_pass$N.md'#" build_fp3.py
grep -n "^BASE = \|^SOURCE_CHECK = \|^ORDER_SHA = \|^PRODUCTION_COMMIT = \|^MANIFEST_SHA = \|^VERDICT_SHA = " build_fp3.py
grep -q "^PRODUCTION_COMMIT = '$PRODUCTION'" build_fp3.py && ! grep -q '^[A-Z_]* = FILL_ME$' build_fp3.py || { echo "build_fp3.py constants not filled"; exit 2; }
grep -q "^BASE = '$BASE'" build_fp3.py && grep -q "^ORDER_SHA = '$ORDER_SHA'" build_fp3.py \
  && grep -q "codex_review_surf1a_pass$N.md" build_fp3.py || { echo "build_fp3.py not filled"; exit 2; }
files=$(find . -type f ! -name '*.md' ! -path './run_*/*' ! -path './ord1/run_*/*' ! -path './controls/*' ! -path './G5/*' \
        ! -path './build698/*' ! -path './CL13/run/*' ! -path './CL13/repeat_same/*' ! -path './CL13/reports/*' \
        ! -path '*/__pycache__/*' -size -1000k | sort)
for need in ./build_fp3.py ./run_controls_runtime.py ./run_full.py ./zr2_config.py ./compare_rows_strict.py \
            ./clock_fields_learned.json ./check_prefix_identity.py ./runtime_pins.py ./gate_chain.sh ./run_fixtures.py \
            ./check_serial_fixtures.py ./check_no_identity.py ./run_replay.py ./adopt_reference.py ./production.diff \
            ./scratch_chain.sh ./scratch_result.json ./inputs/SURF1A_PLAN.sha256 ./ab_surf1a.sh ./launch_guard.sh ./cyl_rule.py ./replay_auth.py \
            ./identity_selfcheck.json "./reviews/verdict_pass$N.sha256" "./reviews/staged_code_pass$N.sha256" \
            "./reviews/order_pass$N.sha256" ./CL13/run_cl13.py ./CL13/finish_cl13.py ./CL13/cap_checks.py \
            ./CL13/cl12_report_sealed.json \
            $( [ -f "reviews/user_release_pass$N.txt" ] && echo "./reviews/user_release_pass$N.txt" ); do
  printf '%s\n' $files | grep -qx "$need" || { echo "release list misses $need"; exit 2; }
done
# The CL12 comparison evidence for CL13 (CL12 = the PORT1A run, a report beside CL11, CL10 and CL8): the CL12 report
# and its rank-0 log exceed the commit size rule, so a gzip copy is committed (as PORT1A did for CL11); each copy must
# decompress to the sealed bytes (cl12_report_sealed.json for the report).
CL12=$S1A/../PORT1A/CL12
for big in "$CL12/reports/CL12_697.json" "$CL12/run/rank_output/1/rank.0/stdout"; do
  [ -f "$big.gz" ] || gzip -kn9 "$big"
  [ "$(gzip -dc "$big.gz" | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$big" | cut -d' ' -f1)" ] \
    || { echo "$big.gz does not decompress to $big"; exit 2; }
  [ "$(stat -c %s "$big.gz")" -lt 1024000 ] || { echo "$big.gz is 1000 kB or more"; exit 2; }
done
python3 -c "import json,hashlib,sys; s=json.load(open(sys.argv[1])); assert hashlib.sha256(open(sys.argv[2],'rb').read()).hexdigest()==s['report_sha256']" \
  CL13/cl12_report_sealed.json "$CL12/reports/CL12_697.json" || { echo "the CL12 report differs from its sealed record"; exit 2; }
cd "$REPO"
NIGHT=integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
for f in $files; do $GIT add -f "$NIGHT/SURF1A/${f#./}"; done
$GIT add -f $NIGHT/PORT1A/CL12/reports/CL12_697.json.gz $NIGHT/PORT1A/CL12/run/rank_output/1/rank.0/stdout.gz
$GIT add -f $NIGHT/progress.md
# The evidence commit holds only night-folder evidence, and no Markdown file but progress.md.
bad=$( (git diff --cached --name-only | grep -v "^$NIGHT/" ; git diff --cached --name-only | grep '\.md$' | grep -v "^$NIGHT/progress.md$") || true)
[ -z "$bad" ] || { echo "evidence commit would hold: $bad"; exit 2; }
$GIT commit -q -m "SURF1A gate scripts and evidence (PORT1A harness relabelled for build 698, two-run rule, identity checks vs build 697, CL13; BASE $BASE)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_013BK58iXL3UYPZ6gJvxR1wW"
git log --oneline -3
git push -q
echo "released: BASE=$BASE"
