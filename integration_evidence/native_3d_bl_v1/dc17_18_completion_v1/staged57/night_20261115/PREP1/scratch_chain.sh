#!/bin/bash
# PREP1 scratch check. Copied from SURF1A/scratch_chain.sh (PORT1A's adapted, QC1's before it); changed:
# - labels (PREP1, scratch driver zr_drv/test_driver_prep1s, replay units su2-prep1-<label>);
# - the staged set is the one table staged_files.txt (eight files, all tracked at HEAD; PREP1 adds NO file, so the
#   restore is a git checkout of the eight targets, also by the EXIT trap);
# - the restored binaries must be the build-698 ones (shas read from SURF1A/build698/build_status.json, the build
#   whose source commit the tree must carry);
# - focused tests: SURF1A's list plus the PREP1 tags: [NativePrep1] serial; [NativePrep1MPI] with mpirun -n 1, 2 and 4;
#   the hidden [.][NativePrep1M6] with mpirun -n 2 and 4 (SU2_NATIVE_PREP1_REFERENCE = FP0 case B m6.su2.native_ref,
#   SU2_NATIVE_PREP1_ANGLE=60, SU2_NATIVE_PREP1_HAUSD=1e-4: the split preparation equals the serial one byte for
#   byte); the existing hidden [.][NativeFX2Memo] serial (the policy memo semantics);
# - TWO frozen G5 event-1 replays of the scratch driver instead of three: ST1 on today's sensor (FP0 case B) and SC1 on
#   the cyl sensor (QC3/geo). PREP1 is an identity item: no cyl rule. ST1 must give the mesh
#   EXPECTED_SCRATCH_MESH_TODAY and SC1 EXPECTED_SCRATCH_MESH_CYL exactly (prep_identity.EXPECTED_MESH; PREP1_PLAN.md
#   must carry the same two lines); and prep_identity.py checks each replay against the SURF1A replay of the same inputs
#   (SURF1A/run_ST1, run_SC1, sealed in reference_streams.json): (a) the rank-0 `Native3D curved mobility:` line
#   (setup_work) identical; (b) on every rank the preparation timer rows of mobility_policy and geometry_preparation
#   with the same calls at each boundary; (c) the hand-over NATIVE3D_STAGE stage=length_collapse_exit geometry_bad per
#   rank equal. The preparation exclusive seconds per rank beside SURF1A are a report (prep_identity_<label>.json).
# Every step is enforced: the script exits non-zero (and writes scratch_result.json with passed=false) on a refused
# preflight, a failed build, restore, checksum, test or replay, on a mesh other than the expected one, or on a failed
# or refused identity check. On success it binds the result to the staged-file manifest $1, its pins, the scratch
# driver, the two replays (launch digests, replay_auth records) and the identity decisions.
# Kept from SURF1A (Codex SURF1A passes 2 and 3): the shared launch_guard.sh of SURF1A (the SAME lock file, so a PREP1
# chain never overlaps a SURF1A-type chain; exit 4 inside an su2-* unit; strict unit query before each launch); the
# manifest pinned once (bytes copied to a private file, hashed once, every later check uses the copy); each copied
# source verified against the pinned digest BEFORE the build; replay inputs and settings authenticated against the
# SURF1 D1 fixture launches (replay_auth.py, PREP1 copy: unit su2-prep1-<label>, driver test_driver_prep1s).
# Expected run length: ~25 min (2 builds ~6 min, focused tests ~5 min, 2 replays ~12 min, margin).
# Memory incident 2026-12-07 (rev 1b): the hidden M6 test at 2 ranks reached 58-60 GB and systemd-oomd closed the
# user's session twice. Rule since then: every heavy launch runs in its own transient user unit with
# --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 (capped() below: the two builds and every test-driver run; the replays
# through run_replay.py), and the chain itself runs in a unit, never under setsid / nohup from our process tree.
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B), with the launcher
# .go_sN of the manifest (it execs this script and appends to scratch_chainN.log):
#   systemd-run --user --unit=prep1-scratchN --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<PREP1> <PREP1>/.go_sN
# launch_guard.sh refuses only inside an su2-* unit, and its unit wait counts only su2-*.service units, so the chain's
# own prep1-* unit is neither refused nor waited for. The capped units are named su2-prep1-s-*: another guarded
# script sees them as live.
# (Codex PREP1 pass 1, blocker 7) The two hidden M6 runs keep the standing job memory gate: their capped unit's shell
# writes the unit's cgroup memory.peak before it ends (run_fixtures.UNIT_PEAK_WRAP), each rank runs under /usr/bin/time
# (run_fixtures.RANK_PEAK_WRAP: maxrss KiB per rank), and run_fixtures.py --m6-memory decides: the sum of the rank peaks
# <= 19073 MiB and the unit peak <= 19073 MiB; a miss or a missing number fails the chain. Both numbers per rank count
# are in the M6 MEMORY log line and in scratch_result.json (m6_memory; release_steps.sh re-derives the decision).
# The manifest argument is any reviews/staged_code_scratchN.sha256 (eight bare-name rows; staged.py checks the format).
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_scratchN.sha256}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
P=$NIGHT/PREP1
STATUS=$NIGHT/SURF1A/build698/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_prep1s
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
M6_REFERENCE=$NIGHT/FP0/cases/B/m6.su2.native_ref
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
fail() { echo "SCRATCH FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$P/scratch_result.json', 'w'))" "$*"; exit 1; }
# capped UNIT CMD...: run CMD in the transient user unit UNIT (nice 19, 19 GiB, no swap), wait for it, pass its
# output and exit code through. The unit gets the thread and TMPDIR variables of this shell and its working directory.
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests; }
cd $P || exit 2
. ./staged_files.sh || exit 2
staged_load || exit 2
TRACKED="${STAGED_PATHS[*]}"
applied=0
PIN=
M6MEM=
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED) && applied=0; fi; true; }
cleanup() { restore; [ -z "$PIN" ] || rm -f -- "$PIN"; [ -z "$M6MEM" ] || rm -rf -- "$M6MEM"; }
trap cleanup EXIT
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock  # before the preflight: one scratch chain, gate chain or A/B at a time (shared with SURF1A's scripts)

# ---- The manifest, pinned once (its bytes and digest; nothing re-reads $MANIFEST after this) ---------------------
PIN=$(mktemp "$TMPDIR/prep1_scratch_manifest.XXXXXX") || fail "cannot create the manifest pin"
cp -- "$P/$MANIFEST" "$PIN" || fail "cannot read $MANIFEST"
MANIFEST_SHA=$(sha256sum < "$PIN" | cut -d' ' -f1)
declare -A PINNED
while read -r digest name; do [ -n "$name" ] && PINNED[$name]=$digest; done < "$PIN"
[ "${#PINNED[@]}" = $STAGED_COUNT ] && [ "$(grep -c . "$PIN")" = $STAGED_COUNT ] \
  || fail "the manifest must hold the $STAGED_COUNT staged files"
# (Codex PREP1 pass 1, blocker 5) The pinned copy is the scratch format (eight bare names = the staged table).
python3 -B $P/staged.py --manifest scratch "$PIN" > /dev/null || fail "$MANIFEST is not a scratch manifest of the staged table"
echo "manifest $MANIFEST pinned: sha256 $MANIFEST_SHA"

# ---- Preflight ------------------------------------------------------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
# Other chains (this script included): pgrep runs as the command substitution itself; only this PID is exempt.
listed=$(pgrep -af '_chain\.sh|ab_[a-z0-9]*\.sh|_matrix\.sh|night_queue')
others=$(printf '%s\n' "$listed" | awk -v me=$$ 'NF && $1 != me')
[ -z "$others" ] || fail "another chain runs: $others"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE BUILDNO < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'],d['build'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] && [ "$BUILDNO" = 698 ] || fail "the build-698 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-698 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] && [ -f "$M6_REFERENCE" ] || fail "sensor or M6 reference missing"
# The five replay inputs of both sensors are the SURF1 D1 fixture inputs (replay_auth.py).
python3 -B $P/replay_auth.py sources "$SENSOR_TODAY" "$SENSOR_CYL" || fail "the replay inputs are not the D1 fixture inputs"
# The expected meshes: prep_identity.EXPECTED_MESH, and PREP1_PLAN.md names the same two digests.
read -r EXPECTED_TODAY EXPECTED_CYL < <(python3 -B -c "import prep_identity as p;print(p.EXPECTED_MESH['ST1'],p.EXPECTED_MESH['SC1'])") \
  || fail "cannot read prep_identity.EXPECTED_MESH"
PLAN_TODAY=$(sed -n 's/.*EXPECTED_SCRATCH_MESH_TODAY=\([0-9a-f]\{64\}\).*/\1/p' $P/PREP1_PLAN.md | head -1)
PLAN_CYL=$(sed -n 's/.*EXPECTED_SCRATCH_MESH_CYL=\([0-9a-f]\{64\}\).*/\1/p' $P/PREP1_PLAN.md | head -1)
[ "$PLAN_TODAY" = "$EXPECTED_TODAY" ] && [ "$PLAN_CYL" = "$EXPECTED_CYL" ] \
  || fail "PREP1_PLAN.md must name EXPECTED_SCRATCH_MESH_TODAY=$EXPECTED_TODAY and EXPECTED_SCRATCH_MESH_CYL=$EXPECTED_CYL"
echo "expected meshes: today ${EXPECTED_TODAY:0:12} cyl ${EXPECTED_CYL:0:12} (identity, no cyl rule)"
# (Codex PREP1 pass 1, blocker 7) The two memory wraps of the M6 runs, from run_fixtures.py (one text for both chains),
# and a private folder for their raw numbers (removed at exit; the numbers go into the receipt).
UNIT_PEAK_WRAP=$(python3 -B -c "import sys; sys.path.insert(0, sys.argv[1]); import run_fixtures as r; print(r.UNIT_PEAK_WRAP)" "$P") \
  && RANK_PEAK_WRAP=$(python3 -B -c "import sys; sys.path.insert(0, sys.argv[1]); import run_fixtures as r; print(r.RANK_PEAK_WRAP)" "$P") \
  && [ -n "$UNIT_PEAK_WRAP" ] && [ -n "$RANK_PEAK_WRAP" ] || fail "cannot read the M6 memory wraps of run_fixtures.py"
M6MEM=$(mktemp -d "$TMPDIR/prep1_scratch_m6_memory.XXXXXX") || fail "cannot create the M6 memory folder"
# The identity references (SURF1A replays of the same inputs) are unchanged since they were sealed.
python3 -B $P/prep_identity.py --self-check || fail "the identity references or the identity checker do not verify"
cd $P/staged_code && sha256sum -c --quiet "$PIN" || fail "staged files differ from the pinned $MANIFEST"
[ "$(printf '%s\n' "${!PINNED[@]}" | sort)" = "$(printf '%s\n' "${!STAGED_TARGET[@]}" | sort)" ] \
  || fail "the pinned manifest does not name exactly the $STAGED_COUNT targets of staged_files.txt"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-698 source commit $SOURCE"
for f in $TRACKED; do git ls-files --error-unmatch "$f" >/dev/null 2>&1 || fail "$f is not tracked (PREP1 adds no file)"; done
for label in ST1 SC1; do [ ! -e "$P/run_$label" ] || fail "$P/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver of the staged code, restore, rebuild build 698 ---------------------------------------------------
echo "$(date '+%T') start $(host)"
applied=1
for f in $TRACKED; do cp $P/staged_code/$(basename $f) $f; done
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED | sort)" ] || fail "the copy changed other files (or a staged file equals HEAD): $changed"
# The bytes in the tree, before the build, are the pinned ones.
for f in $TRACKED; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "${PINNED[$(basename $f)]}" ] || fail "$f in the tree is not the pinned file"
done
echo "$(date '+%T') the $STAGED_COUNT copied sources match the pinned manifest"
capped su2-prep1-s-build $NINJA -C $B -j 3 UnitTests/test_driver > $P/scratch_build.log 2>&1; rc=$?; echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "sources restored clean" || fail "restore"
# R1: sample the host load and the available memory immediately before the restore build (Codex PREP1 pass 4, blocker 3).
echo "$(date '+%T') restore build start $(host)"
capped su2-prep1-s-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $P/scratch_restore.log 2>&1 \
  || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-698 shas verified" || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $P/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Focused tests on the scratch driver ------------------------------------------------------------------------------
# Spec "<ranks> <tag>": ranks 1 = one process without mpirun, m1 = mpirun -n 1; "M6" after the tag sets the three
# SU2_NATIVE_PREP1_* variables of the M6 comparison (exported to every rank).
cd $TMPDIR
M6_ENV=(SU2_NATIVE_PREP1_REFERENCE="$M6_REFERENCE" SU2_NATIVE_PREP1_ANGLE=60 SU2_NATIVE_PREP1_HAUSD=1e-4)
test_no=0
for spec in "1 [NativePrep1]" "m1 [NativePrep1MPI]" "2 [NativePrep1MPI]" "4 [NativePrep1MPI]" \
            "2 [.][NativePrep1M6] M6" "4 [.][NativePrep1M6] M6" "1 [.][NativeFX2Memo]" \
            "1 [NativeLocalSurf1]" "2 [NativeLocalSurf1MPI]" "1 [NativeLocalCoreSurfaceA]" "1 [NativeLocalCoreSurfaceB]" \
            "1 [NativeFineBeforeCleanup3D]" "2 [NativeFineBeforeCleanup3D]" "1 [NativeMetricCleanupPhase3D]" \
            "2 [NativeLocalPort1Split]" "4 [NativeLocalPort1Split]" "1 [NativeLocalPatch3D]" "2 [NativeLocalPatch3DMPI]" \
            "2 [NativeLocalCore3DShift]" "4 [NativeLocalCore3DShift]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]"; do
  read -r n tag m6 <<< "$spec"
  test_no=$((test_no + 1))
  env_args=(OMPI_MCA_osc=pt2pt)
  exports=(-x OMPI_MCA_osc -x TMPDIR)
  if [ "${m6:-}" = M6 ]; then
    env_args+=("${M6_ENV[@]}")
    exports+=(-x SU2_NATIVE_PREP1_REFERENCE -x SU2_NATIVE_PREP1_ANGLE -x SU2_NATIVE_PREP1_HAUSD)
  fi
  memory=
  # R1 (Codex PREP1 pass 5, blocker 4): the host load and the available memory just before each test launch.
  echo "$(date '+%T') test $test_no start n=$n $tag ${m6:-} $(host)"
  if [ "$n" = 1 ]; then
    out=$(capped su2-prep1-s-test$test_no env "${env_args[@]}" timeout 3600 $DRIVER "$tag" 2>&1); trc=$?
  elif [ "${m6:-}" = M6 ]; then
    # (Codex PREP1 pass 1, blocker 7) The unit shell writes the unit peak; each rank writes its maxrss.
    ranks=${n#m}
    mem=$M6MEM/n$ranks
    mkdir "$mem" || fail "M6 memory folder $mem exists"
    out=$(capped su2-prep1-s-test$test_no sh -c "$UNIT_PEAK_WRAP" sh "$mem/unit_peak" \
      env "${env_args[@]}" timeout 3600 mpirun --bind-to none -n $ranks "${exports[@]}" \
      sh -c "$RANK_PEAK_WRAP" sh "$mem/rank" $DRIVER "$tag" 2>&1); trc=$?
    memory=$(python3 -B $P/run_fixtures.py --m6-memory "$mem" $ranks); mrc=$?
    echo "$memory" > "$M6MEM/n$ranks.json"
  else
    ranks=${n#m}
    out=$(capped su2-prep1-s-test$test_no env "${env_args[@]}" timeout 3600 mpirun --bind-to none -n $ranks "${exports[@]}" \
      $DRIVER "$tag" 2>&1); trc=$?
  fi
  echo "$(date '+%T') TEST n=$n $tag ${m6:-} rc=$trc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'PREP1_M6 |PREP1_FIXTURE|SURF1A_FIXTURE|PORT1A_FIXTURE|QC1_FIXTURE|FAILED|with expansion|REQUIRE|CHECK' | head -40
  if [ "${m6:-}" = M6 ]; then  # (Codex PREP1 pass 1, blocker 7) the job memory gate of this run
    echo "$(date '+%T') M6 MEMORY n=$ranks (limit 19073 MiB): ${memory:-refused (see the message above)}"
    [ $mrc = 0 ] || fail "M6 memory n=$ranks: rc=$mrc (1: over 19073 MiB; 2: missing / malformed numbers) $memory"
  fi
  [ $trc = 0 ] && echo "$out" | grep -q 'All tests passed' && ! echo "$out" | grep -q 'No test cases matched' \
    || fail "test n=$n $tag"
done

# ---- Frozen G5 event-1 replays of the scratch driver ------------------------------------------------------------------
cd $P
for spec in "ST1 $SENSOR_TODAY" "SC1 $SENSOR_CYL"; do
  label=${spec%% *}; sensor=${spec#* }
  guard_wait_units  # strict query; waits until every su2-* unit is terminal
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor > launch_$label.log 2>&1 || fail "replay $label launch"
  python3 -c "import json,sys; d=json.load(open('run_$label/construction_result.json')); sys.exit(0 if d['accepted'] else 1)" || fail "replay $label not accepted"
  [ -s run_$label/frozen_geometry_accepted.su2 ] || fail "replay $label wrote no mesh"
  # The five inputs (recorded and in the run folder) and the effective settings against the D1 fixture derivation.
  python3 -B $P/replay_auth.py launch $label run_$label "$DRIVER" "$DRV" > auth_$label.json \
    || fail "replay $label: inputs or settings are not the D1 fixture derivation"
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
done
mt=$(sha256sum run_ST1/frozen_geometry_accepted.su2 | cut -d' ' -f1)
mc=$(sha256sum run_SC1/frozen_geometry_accepted.su2 | cut -d' ' -f1)
[ "$mt" = "$EXPECTED_TODAY" ] || fail "ST1 mesh $mt is not the expected $EXPECTED_TODAY"
[ "$mc" = "$EXPECTED_CYL" ] || fail "SC1 mesh $mc is not the expected $EXPECTED_CYL"
# The preparation identity against the SURF1A replays (exit 1 = a difference; 2 = missing / malformed rows).
for label in ST1 SC1; do
  nice -n 19 python3 -B $P/prep_identity.py check $label run_$label > prep_identity_$label.json; irc=$?
  [ $irc = 0 ] || fail "prep identity $label rc=$irc (1: setup_work / timer calls / hand-over differ; 2: rows missing or references changed)"
  echo "$(date '+%T') prep identity $label: identical; preparation seconds rank 0 (PREP1 vs SURF1A): $(python3 -c "
import json,sys; d=json.load(open(sys.argv[1]))['preparation_seconds_report']['0']
print(', '.join(f\"{k} {v['candidate']:.2f}/{v['reference']:.2f}\" for k, v in d.items()))" prep_identity_$label.json)"
done
python3 - "$MANIFEST" "$DRV" "$mt" "$mc" "$EXPECTED_TODAY" "$EXPECTED_CYL" "$SENSOR_TODAY" "$SENSOR_CYL" "$PIN" "$MANIFEST_SHA" "$M6MEM" <<'PYEOF' || fail "receipt"
import hashlib, json, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, '.')
import run_fixtures, staged
manifest, driver, today, cyl, expected_today, expected_cyl, sensor_today, sensor_cyl, pin, pinned_sha, m6mem = sys.argv[1:]
assert today == expected_today and cyl == expected_cyl
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
assert sha(pin) == pinned_sha, 'the private manifest copy changed'
# (Codex PREP1 pass 1, blocker 5) The pins are the normalized rows of the scratch manifest (the form release_steps.sh
# compares with the review manifest).
pins = staged.manifest_rows(pin, staged.SCRATCH)
# (Codex PREP1 pass 1, blocker 7) The M6 memory decisions, re-derived from the raw files of both rank counts.
m6_memory = {}
for ranks in (2, 4):
    decision = run_fixtures.m6_memory(Path(m6mem) / f'n{ranks}', ranks)
    assert decision['passed'] and json.loads(Path(m6mem, f'n{ranks}.json').read_text()) == decision, (ranks, decision)
    m6_memory[str(ranks)] = decision
labels = ('ST1', 'SC1')
identity = {label: json.loads(Path(f'prep_identity_{label}.json').read_text()) for label in labels}
assert all(row['passed'] and row['identical'] and row['label'] == label for label, row in identity.items()), identity
# The manifest digest and pins are the ones pinned at the start (the copy the build used), never a re-read of $MANIFEST.
record = {'passed': True, 'item': 'PREP1', 'manifest': manifest, 'manifest_sha256': pinned_sha, 'manifest_pins': pins,
          'scratch_test_driver_sha256': driver,
          'mesh_today_sha256': today, 'expected_mesh_today_sha256': expected_today,
          'mesh_cyl_sha256': cyl, 'expected_mesh_cyl_sha256': expected_cyl,
          'sensors': {'today': {'path': sensor_today, 'sha256': sha(sensor_today)},
                      'cyl': {'path': sensor_cyl, 'sha256': sha(sensor_cyl)}},
          'replay_meshes': {label: sha(f'run_{label}/frozen_geometry_accepted.su2') for label in labels},
          'replays': {label: json.loads(Path(f'run_{label}/construction_result.json').read_text()) for label in labels},
          'launch_sha256': {label: sha(f'run_{label}/launch.json') for label in labels},
          'replay_auth': {label: json.loads(Path(f'auth_{label}.json').read_text()) for label in labels},
          'prep_identity_sha256': {label: sha(f'prep_identity_{label}.json') for label in labels},
          'reference_streams_sha256': sha('reference_streams.json'),
          'm6_memory': m6_memory}
assert record['replay_meshes'] == {'ST1': expected_today, 'SC1': expected_cyl}, record['replay_meshes']
assert all(record['replay_auth'][label]['launch_sha256'] == record['launch_sha256'][label] for label in labels)
assert all(json.loads(Path(f'run_{label}/launch.json').read_text())['driver_sha256'] == driver for label in labels)
Path('scratch_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('SCRATCH PASSED today', today[:12], 'cyl', cyl[:12], 'preparation identity ST1 and SC1 against SURF1A; M6 memory',
      {ranks: (row['ranks_sum_mib'], row['unit_peak_mib']) for ranks, row in m6_memory.items()})
PYEOF
