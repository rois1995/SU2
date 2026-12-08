#!/bin/bash
# DRY (rev 6b / pass 7): the checksum and pairing checks of release_steps.sh only; no guard lock, no release record, no copy, no commit.
set -eu
N=${1:?pass number}
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/PREP1
P1=$PWD
S1A=$(cd ../SURF1A && pwd)
REPO=$(git rev-parse --show-toplevel)
. ./staged_files.sh
staged_load || exit 2
REVIEW=reviews/codex_review_prep1_pass$N.md
MANIFEST=reviews/staged_code_pass$N.sha256
DECISION=reviews/user_release_pass$N.txt
# (Codex PREP1 pass 1, blocker 5) The verdict digest, read once; the verdict file and VERDICT_SHA are this value.
REVIEW_SHA=$(sha256sum "$REVIEW" | cut -d' ' -f1) || { echo "cannot read $REVIEW"; exit 2; }
echo "release record check skipped (no release yet: $(tail -n 1 "$REVIEW"))"
PLAN_SHA=$(sha256sum PREP1_PLAN.md | cut -d' ' -f1)
MANIFEST_DIGEST=$(sha256sum "$MANIFEST" | cut -d' ' -f1)
[ "$(head -1 "reviews/order_pass$N.sha256" | cut -d' ' -f1)" = "$PLAN_SHA" ] || { echo "plan changed after pass $N"; exit 2; }
[ ! -e inputs/PREP1_PLAN.md ] || [ "$(sha256sum inputs/PREP1_PLAN.md | cut -d' ' -f1)" = "$PLAN_SHA" ] \
  || { echo "inputs/PREP1_PLAN.md differs from the reviewed plan"; exit 2; }
echo "binding check (order_sha256 / staged_manifest_sha256 in the release record) skipped: plan $PLAN_SHA, manifest $MANIFEST_DIGEST"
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
echo "DRY RELEASE CHECKS PASSED for pass $N"
