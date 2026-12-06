#!/bin/bash
# SURF1A scratch check. Copied from PORT1A/scratch_chain.sh (QC1's adapted), with the preflight, the sensors and the
# new-file handling of SURF1/d1/s1d1_chain.sh. Changed: labels; the staged set (SURF1A rev 6) is ten tracked files plus ONE
# new file (CNativeLocalCore3DSurfaceFlips.inc), which is removed again on restore and by the EXIT trap; the restored binaries
# must be the build-697 ones (shas read from PORT1A/build697/build_status.json); the focused tests add
# [NativeLocalSurf1], [NativeLocalSurf1MPI] (2 ranks) and the serial surface tags [NativeLocalCoreSurfaceA] / [NativeLocalCoreSurfaceB]; three frozen G5
# event-1 replays instead of two: ST1 on today's sensor (FP0 case B), SC1 and SC2 on the cyl sensor (QC3/geo).
#   build the staged code as a scratch test driver -> restore the clean tree (git checkout + removal of the new file)
#   -> rebuild SU2_CFD + test_driver and verify the build-697 shas -> focused tests on the scratch driver -> ST1, SC1,
#   SC2 (run_replay.py --sensor, units su2-surf1a-<label>) -> SC1 = SC2, ST1 = EXPECTED_SCRATCH_MESH_TODAY and the cyl
#   rule SCRATCH_CYL_RULE=equal_unless_new_refusals (all three read from SURF1A_PLAN.md in this folder; cyl_rule.py):
#   the oversize / contact / height / remote_gap refusal counts of the NATIVE3D_LOCAL_SURF1 rows of SC1 (six ranks,
#   closure pass) summed: 0 -> SC1 = EXPECTED_SCRATCH_MESH_CYL (branch `equal`); > 0 -> the cyl mesh is a report and
#   the gate is SC1 = SC2 (branch `report`). A missing or malformed row refuses (never read as zero). The receipt
#   records the branch, the four counts, the stream digests and the mesh hash.
# Every step is enforced: the script exits non-zero (and writes scratch_result.json with passed=false) on a refused
# preflight, a failed build, restore, checksum, test or replay, on SC1 != SC2, on an ST1 mesh other than the expected one
# or on a failed or refused cyl rule (missing / malformed SURF1 rows; branch `equal` with another cyl mesh).
# On success it binds the result to the staged-file manifest $1, the scratch driver and the three replays.
# Rev 3 (Codex SURF1A pass 2, blockers 5 and 6):
# - launch_guard.sh (shared with gate_chain.sh and ab_surf1a.sh): exit 4 inside an su2-* unit; the exclusive launch
#   lock is taken BEFORE the preflight (a second scratch chain waits for it); every unit check is the strict guard
#   query (a failed query fails, deactivating units count as live); no other chain is exempt (only this PID);
# - the manifest is pinned once at the start: its bytes are copied to a private file and hashed once; every later
#   check uses that copy; each source copied into the tree is verified against the pinned digest BEFORE the build;
#   the receipt carries the pinned manifest digest, the per-file pins and the replay launch digests, which
#   release_steps.sh re-checks before it copies anything.
# Rev 4 (Codex SURF1A pass 3): blocker 4, the five replay inputs (m6.su2, m6.su2.native_ref, baseline_euler_seed.dat,
# run.cfg, sensor.bin) of both sensors are the SURF1 D1 fixture inputs before the replays, and each replay's recorded and
# copied inputs and effective settings match the D1 derivation (replay_auth.py; auth_<label>.json in the receipt);
# blocker 5, cyl_rule.py validates every SURF1 row (paired with the closure PORT1 row, reconciled) before the branch.
# Rev 4 (code fixes): the refusal code `orientation` joins the four new codes, and the closure-pass PATCH `contact`
# sum of SC1 (prototype 0) is the second trigger of the `report` branch (the flip cells enter the remote set).
# Rev 5: the SURF1 exchange_contacts sum is the third trigger; the closure PATCH row must be complete.
# Rev 9 (ORD1 in production form): the staged set adds two tracked files, EngineControl.cpp (shared engine: the fine
# repair of stuck q-bad cells before the optional metric cleanup) and CNativeDistributed3D_tests.cpp (test
# [NativeFineBeforeCleanup3D]); the focused tests add that tag (1 and 2 ranks) and [NativeMetricCleanupPhase3D]; the cyl
# rule is SCRATCH_CYL_RULE=equal_to_ord1_lab_unless_refusals_differ (cyl_rule.py rev 9: the branch against the counts
# of the ORD1 lab replay ord1/run_OC1, checked by `cyl_rule.py lab` in the preflight; the equal branch expects its
# mesh); ST1 still expects today's PORT1A mesh.
# Rev 10 (Codex pass 9): the staged set adds EngineRound.hpp (RoundState::fine_first_pending: the quality ownership
# migration waits for the fine moves that ORD1 reopened) and a second [NativeFineBeforeCleanup3D] case (two caps,
# DiagnosticAlways ownership); cyl_rule.py validates the shared flip bound and the height refusals. Expected meshes as
# rev 9 (the scratch-9 replays show no quality ownership evaluation in the ORD1 wait).
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/SURF1A && nohup ./scratch_chain.sh reviews/staged_code_scratchN.sha256 >> scratch_chainN.log 2>&1 &
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_scratchN.sha256}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
P=$NIGHT/SURF1A
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_surf1as
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
TRACKED="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
Common/include/adaptation/CNativeLocalContact3D.hpp Common/src/adaptation/native_local/CNativeLocalContact3D.cpp
Common/include/adaptation/CNativeMarkerTolerance3D.hpp
Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp Common/src/adaptation/native_engine3d/NativeRemeshRun.inc
UnitTests/Common/adaptation/CNativeLocalCore3DSurface_tests.cpp UnitTests/Common/adaptation/native_local_fixture_access.hpp
Common/src/adaptation/native_engine3d/EngineControl.cpp UnitTests/Common/adaptation/CNativeDistributed3D_tests.cpp
Common/src/adaptation/native_engine3d/EngineRound.hpp"
NEW=Common/src/adaptation/native_local/CNativeLocalCore3DSurfaceFlips.inc
fail() { echo "SCRATCH FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$P/scratch_result.json', 'w'))" "$*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$REPO/$NEW" ]; }
applied=0
PIN=
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED && rm -f -- "$NEW") && applied=0; fi; true; }
cleanup() { restore; [ -z "$PIN" ] || rm -f -- "$PIN"; }
trap cleanup EXIT
cd $P || exit 2
. ./launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # before the preflight: one scratch chain, gate chain or A/B at a time

# ---- The manifest, pinned once (its bytes and digest; nothing re-reads $MANIFEST after this) ---------------------
PIN=$(mktemp "$TMPDIR/surf1a_scratch_manifest.XXXXXX") || fail "cannot create the manifest pin"
cp -- "$P/$MANIFEST" "$PIN" || fail "cannot read $MANIFEST"
MANIFEST_SHA=$(sha256sum < "$PIN" | cut -d' ' -f1)
declare -A PINNED
while read -r digest name; do [ -n "$name" ] && PINNED[$name]=$digest; done < "$PIN"
STAGED=$(( $(echo $TRACKED | wc -w) + 1 ))  # the tracked targets and the one new file (rev 6: eleven; rev 9: thirteen; rev 10: fourteen)
[ "${#PINNED[@]}" = $STAGED ] && [ "$(grep -c . "$PIN")" = $STAGED ] || fail "the manifest must hold the $STAGED staged files"
echo "manifest $MANIFEST pinned: sha256 $MANIFEST_SHA"

# ---- Preflight (SURF1/d1/s1d1_chain.sh) ------------------------------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
# Other chains (this script included): pgrep runs as the command substitution itself; only this PID is exempt.
listed=$(pgrep -af '_chain\.sh|ab_[a-z0-9]*\.sh|_matrix\.sh|night_queue')
others=$(printf '%s\n' "$listed" | awk -v me=$$ 'NF && $1 != me')
[ -z "$others" ] || fail "another chain runs: $others"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] || fail "the build-697 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-697 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || fail "sensor missing"
# (Codex SURF1A pass 3, blocker 4) The five replay inputs of both sensors are the SURF1 D1 fixture inputs (replay_auth.py).
python3 -B $P/replay_auth.py sources "$SENSOR_TODAY" "$SENSOR_CYL" || fail "the replay inputs are not the D1 fixture inputs"
EXPECTED_TODAY=$(sed -n 's/.*EXPECTED_SCRATCH_MESH_TODAY=\([0-9a-f]\{64\}\).*/\1/p' $P/SURF1A_PLAN.md | head -1)
EXPECTED_CYL=$(sed -n 's/.*EXPECTED_SCRATCH_MESH_CYL=\([0-9a-f]\{64\}\).*/\1/p' $P/SURF1A_PLAN.md | head -1)
[ ${#EXPECTED_TODAY} = 64 ] && [ ${#EXPECTED_CYL} = 64 ] || fail "SURF1A_PLAN.md names no EXPECTED_SCRATCH_MESH_TODAY / _CYL"
CYL_RULE=$(python3 -B $P/cyl_rule.py rule $P/SURF1A_PLAN.md) && [ "$CYL_RULE" = equal_to_ord1_lab_unless_refusals_differ ] \
  || fail "SURF1A_PLAN.md must carry SCRATCH_CYL_RULE=equal_to_ord1_lab_unless_refusals_differ"
# (rev 9) The baseline of the cyl branch: the counts and the mesh of the ORD1 lab replay; the equal branch expects it.
python3 -B $P/cyl_rule.py lab $P/staged_code/CNativeLocalCore3DSurfaceFlips.inc || fail "the ORD1 lab baseline does not verify"
[ "$EXPECTED_CYL" = "$(python3 -B -c "import importlib.util as u,sys; s=u.spec_from_file_location('c',sys.argv[1]); m=u.module_from_spec(s); s.loader.exec_module(m); print(m.LAB_MESH)" $P/cyl_rule.py)" ] \
  || fail "EXPECTED_SCRATCH_MESH_CYL is not the ORD1 lab mesh"
echo "expected meshes: today ${EXPECTED_TODAY:0:12} cyl ${EXPECTED_CYL:0:12}"
cd $P/staged_code && sha256sum -c --quiet "$PIN" || fail "staged files differ from the pinned $MANIFEST"
[ "$(printf '%s\n' "${!PINNED[@]}" | sort)" = "$(printf '%s\n' $TRACKED $NEW | xargs -n1 basename | sort)" ] \
  || fail "the pinned manifest does not name exactly the $STAGED targets"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests, or $NEW exists)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-697 source commit $SOURCE"
for label in ST1 SC1 SC2; do [ ! -e "$P/run_$label" ] || fail "$P/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver of the staged code, restore, rebuild build 697 ---------------------------------------------------
echo "$(date '+%T') start $(host)"
applied=1
for f in $TRACKED $NEW; do cp $P/staged_code/$(basename $f) $f; done
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- "$NEW") | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED $NEW | sort)" ] || fail "the copy changed other files: $changed"
# The bytes in the tree, before the build, are the pinned ones.
for f in $TRACKED $NEW; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "${PINNED[$(basename $f)]}" ] || fail "$f in the tree is not the pinned file"
done
echo "$(date '+%T') the $STAGED copied sources match the pinned manifest"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $P/scratch_build.log 2>&1; rc=$?; echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "sources restored clean" || fail "restore"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $P/scratch_restore.log 2>&1 || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-697 shas verified" || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $P/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Focused tests on the scratch driver ------------------------------------------------------------------------------
cd $TMPDIR
for spec in "1 [NativeLocalSurf1]" "2 [NativeLocalSurf1MPI]" "1 [NativeLocalCoreSurfaceA]" "1 [NativeLocalCoreSurfaceB]" \
            "1 [NativeFineBeforeCleanup3D]" "2 [NativeFineBeforeCleanup3D]" "1 [NativeMetricCleanupPhase3D]" \
            "2 [NativeLocalPort1Split]" "4 [NativeLocalPort1Split]" "1 [NativeLocalPatch3D]" "2 [NativeLocalPatch3DMPI]" \
            "2 [NativeLocalCore3DShift]" "4 [NativeLocalCore3DShift]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]"; do
  n=${spec%% *}; tag=${spec#* }
  if [ $n = 1 ]; then out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 $DRIVER "$tag" 2>&1); trc=$?
  else out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 mpirun --bind-to none -n $n -x OMPI_MCA_osc -x TMPDIR $DRIVER "$tag" 2>&1); trc=$?; fi
  echo "$(date '+%T') TEST n=$n $tag rc=$trc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'SURF1A_FIXTURE|PORT1A_FIXTURE|QC1_FIXTURE|FAILED|with expansion|REQUIRE|CHECK' | head -40
  [ $trc = 0 ] && echo "$out" | grep -q 'All tests passed' || fail "test n=$n $tag"
done

# ---- Frozen G5 event-1 replays of the scratch driver ------------------------------------------------------------------
cd $P
for spec in "ST1 $SENSOR_TODAY" "SC1 $SENSOR_CYL" "SC2 $SENSOR_CYL"; do
  label=${spec%% *}; sensor=${spec#* }
  guard_wait_units  # strict query; waits until every su2-* unit is terminal
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor > launch_$label.log 2>&1 || fail "replay $label launch"
  python3 -c "import json,sys; d=json.load(open('run_$label/construction_result.json')); sys.exit(0 if d['accepted'] else 1)" || fail "replay $label not accepted"
  [ -s run_$label/frozen_geometry_accepted.su2 ] || fail "replay $label wrote no mesh"
  # The five inputs (recorded and in the run folder) and the effective settings against the D1 fixture derivation.
  python3 -B $P/replay_auth.py launch $label run_$label "$DRIVER" "$DRV" > auth_$label.json \
    || fail "replay $label: inputs or settings are not the D1 fixture derivation"
  rows=$(cat run_$label/rank_output/1/rank.*/stdout 2>/dev/null | grep -c 'NATIVE3D_LOCAL_SURF1 ')
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) SURF1 rows=$rows load=$(cut -d' ' -f1 /proc/loadavg)"
done
mt=$(sha256sum run_ST1/frozen_geometry_accepted.su2 | cut -d' ' -f1)
m1=$(sha256sum run_SC1/frozen_geometry_accepted.su2 | cut -d' ' -f1); m2=$(sha256sum run_SC2/frozen_geometry_accepted.su2 | cut -d' ' -f1)
[ -n "$m1" ] && [ "$m1" = "$m2" ] || fail "SC1 and SC2 meshes differ or are missing"
[ "$mt" = "$EXPECTED_TODAY" ] || fail "ST1 mesh $mt is not the expected $EXPECTED_TODAY"
# The cyl rule (rev 3): the staged include is the pinned one; exit 1 = gate failed, 2 = missing / malformed rows.
python3 -B $P/cyl_rule.py decide run_SC1 "$m1" "$m2" "$EXPECTED_CYL" $P/staged_code/CNativeLocalCore3DSurfaceFlips.inc \
  "${PINNED[CNativeLocalCore3DSurfaceFlips.inc]}" > cyl_rule_SC1.json; crc=$?
[ $crc = 0 ] || fail "cyl rule rc=$crc (1: SC1/SC2 mesh $m1 fails its branch; 2: SURF1 rows missing or malformed)"
echo "$(date '+%T') cyl rule: $(python3 -c "import json; d=json.load(open('cyl_rule_SC1.json')); print(d['branch'], d['counts'], d['mesh_cyl_sha256'][:12])")"
python3 - "$MANIFEST" "$DRV" "$mt" "$m1" "$EXPECTED_TODAY" "$EXPECTED_CYL" "$SENSOR_TODAY" "$SENSOR_CYL" "$PIN" "$MANIFEST_SHA" <<'PYEOF' || fail "receipt"
import hashlib, json, sys
from pathlib import Path
manifest, driver, today, cyl, expected_today, expected_cyl, sensor_today, sensor_cyl, pin, pinned_sha = sys.argv[1:]
cyl_rule = json.loads(Path('cyl_rule_SC1.json').read_text())
assert today == expected_today and cyl_rule['passed'] and cyl_rule['mesh_cyl_sha256'] == cyl, cyl_rule
assert cyl_rule['expected_mesh_cyl_sha256'] == expected_cyl and cyl_rule['branch'] in ('equal', 'report'), cyl_rule
# (rev 9) The branch against the ORD1 lab baseline that the decision carries (cyl_rule.LAB_BASELINE).
base = cyl_rule['baseline']
triggered = (cyl_rule['counts'] != base['counts'] or cyl_rule['exchange_contacts_sum'] != base['exchange_contacts_sum'] or
             cyl_rule['closure_patch_contact_sum'] != base['closure_patch_contact_sum'])
assert (cyl == expected_cyl and not triggered) if cyl_rule['branch'] == 'equal' else triggered, cyl_rule
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
assert sha(pin) == pinned_sha, 'the private manifest copy changed'
pins = {name: digest for digest, name in (line.split() for line in Path(pin).read_text().splitlines() if line.strip())}
labels = ('ST1', 'SC1', 'SC2')
# The manifest digest and pins are the ones pinned at the start (the copy the build used), never a re-read of $MANIFEST.
record = {'passed': True, 'manifest': manifest, 'manifest_sha256': pinned_sha, 'manifest_pins': pins,
          'scratch_test_driver_sha256': driver,
          'mesh_today_sha256': today, 'expected_mesh_today_sha256': expected_today,
          'mesh_cyl_sha256': cyl, 'expected_mesh_cyl_sha256': expected_cyl, 'cyl_rule': cyl_rule,
          'sensors': {'today': {'path': sensor_today, 'sha256': sha(sensor_today)},
                      'cyl': {'path': sensor_cyl, 'sha256': sha(sensor_cyl)}},
          'replay_meshes': {label: sha(f'run_{label}/frozen_geometry_accepted.su2') for label in labels},
          'replays': {label: json.loads(Path(f'run_{label}/construction_result.json').read_text()) for label in labels},
          'launch_sha256': {label: sha(f'run_{label}/launch.json') for label in labels},
          'replay_auth': {label: json.loads(Path(f'auth_{label}.json').read_text()) for label in labels}}
assert all(record['replay_auth'][label]['launch_sha256'] == record['launch_sha256'][label] for label in labels)
assert all(json.loads(Path(f'run_{label}/launch.json').read_text())['driver_sha256'] == driver for label in labels)
Path('scratch_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('SCRATCH PASSED today', today[:12], 'cyl', cyl[:12], 'cyl branch', cyl_rule['branch'], cyl_rule['counts'])
PYEOF
