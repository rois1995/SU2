"""PP1 lab probe (coordinator order 2026-12-07, after N/SURF1A/PREP_STUDY.txt; plan: PP1_PLAN.txt).
SCRATCH, never committed. Print-only: the probe records and writes only with SU2_NATIVE_PP1=1 AND options.timings (armed
by the remesh session); no decision reads any value it records; it adds no collective, no timer operation and no field
to a travelling row. Written against HEAD production = the build-698 source.

The script writes the new header Common/include/adaptation/CNativePP1Probe3D.hpp (the text of pp1_header.hpp) and
edits six tracked files:
  CNativeAffineReference.cpp        BuildMobilityPolicy: parts setup / edge loop (24 index blocks, bisection steps) /
                                    corners / union-find / hash; content digest of the authority; PP1_B row
  CNativeBoundaryParameters3D.cpp   WithMobilityPolicy: build / coverage / copy, deadline, memo recorded (PP1_W);
                                    WithEntityGeometry: copy / trace resolve / trace normalize / faces / features with
                                    blocks (PP1_E); the constructor's memo lookup of a persisted policy: the live memo
                                    owners, content digests, byte comparisons of the encoded policies (PP1_M)
  CNativeRemesher3D.cpp             PrepareMobility: total, full or early return (PP1_P)
  native_engine3d/NativeRemeshRun.inc  Arm(control.timings) before the first PrepareMobility
  CNativeReferenceIO3D.cpp          EncodeReference: the output authority, its registration, encode and validation
                                    seconds (PP1_O)
  UnitTests .../CNativeRemesher3D_tests.cpp  the frozen replay, with SU2_NATIVE_PP1=1 only and after the measured event
                                    and its mesh: the driver's mesh output of the event (onAccepted publishes the
                                    reference as ReplaceMesh does, then WriteReference under the mesh_output timer root,
                                    as WriteAdaptedMesh does) to pp1_output.su2.native_ref
Files (run folder = rank cwd): pp1_r<rank>.txt (rows; columns: PP1_PLAN.txt).
Asserts: each tracked file equals HEAD before the edit; each anchor occurs exactly once; the header does not exist.
Usage: apply_pp1.py [--list | --new | --diff] [--root <tree root>]"""
from argparse import ArgumentParser
import difflib
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
A = 'Common/src/adaptation'
E = A + '/native_engine3d'
T = 'UnitTests/SU2_CFD/adaptation/CNativeRemesher3D_tests.cpp'
NEW = 'Common/include/adaptation/CNativePP1Probe3D.hpp'
HEADER = (HERE / 'pp1_header.hpp').read_text()
TOP_INCLUDE = '#include "../../include/adaptation/CNativePP1Probe3D.hpp"  // PP1 probe (print-only, scratch)\n'
TIMER_TOP = '#include "../../include/adaptation/CNativeTimerTree3D.hpp"\n'
P = '  // PP1 probe (print-only, scratch)'

# ---- BuildMobilityPolicy (CNativeAffineReference.cpp) -------------------------------------------------------------------
B_START_OLD = """    AtlasOps op{budget,__func__};op.Storage(MobilityPolicyStorageBytes());
"""
B_START_NEW = B_START_OLD + f"""    SU2NativePP1::Build pp1_build(edges.size());{P}
"""
B_LOOP_OLD = """    for(size_t e=0;e<edges.size();++e) {
      op.Work();const auto& incident=edge_facets[e];bool protect=incident.size()!=2;
"""
B_LOOP_NEW = f"""    pp1_build.Mark(SU2NativePP1::Setup);{P}
    for(size_t e=0;e<edges.size();++e) {{
      pp1_build.Edge(e);{P}
      op.Work();const auto& incident=edge_facets[e];bool protect=incident.size()!=2;
"""
B_STEPS_OLD = """        protect=protect||!pending.empty();
"""
B_STEPS_NEW = B_STEPS_OLD + f"""        pp1_build.steps+=edge_work;{P}
"""
B_TANGENT_OLD = """    auto tangent=[&](size_t index,Id vertex) {
"""
B_TANGENT_NEW = f"""    pp1_build.Mark(SU2NativePP1::EdgeLoop);{P}
""" + B_TANGENT_OLD
B_CHAINS_OLD = """    std::map<Id,Id> chains;for(const auto& edge:policy.features)chains.emplace(edge.second,edge.second);
"""
B_CHAINS_NEW = f"""    pp1_build.Mark(SU2NativePP1::Corners);{P}
""" + B_CHAINS_OLD
B_HASH_OLD = """    uint64_t hash=1469598103934665603ull;auto word="""
B_HASH_NEW = f"""    pp1_build.Mark(SU2NativePP1::UnionFind);{P}
""" + B_HASH_OLD
B_DONE_OLD = """    policy.identity=hash?hash:1;result=std::move(policy);reason.clear();return true;
"""
B_DONE_NEW = f"""    policy.identity=hash?hash:1;
    pp1_build.Mark(SU2NativePP1::Hash);{P}
    pp1_build.Done(*this,policy.identity,policy.features.size(),policy.corners.size());{P}
    result=std::move(policy);reason.clear();return true;
"""

# ---- memo view, constructor lookup, WithMobilityPolicy, WithEntityGeometry (CNativeBoundaryParameters3D.cpp) -----------
VIEW_OLD = """BoundaryParameterState::BoundaryParameterState(std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> authority,
"""
VIEW_NEW = """namespace {
// PP1 probe (print-only, scratch): the policy memo seen from a decoded authority. It reads the memo under its mutex and
// never changes it; no decision reads the view.
SU2NativePP1::MemoView Pp1MemoView(SU2NativePP1::Decode& decode, const MobilityPolicy* rebuilt,
                                   const MobilityPolicy* persisted) {
  SU2NativePP1::MemoView view;
  const auto probe_start = SU2NativePP1::Clock::now();
  try {
    const auto rebuilt_bytes = rebuilt ? EncodeBoundaryAtlas({}, *rebuilt) : std::vector<char>{};
    const auto persisted_bytes = persisted ? EncodeBoundaryAtlas({}, *persisted) : std::vector<char>{};
    view.rebuilt_eq_persisted = rebuilt && persisted && rebuilt_bytes == persisted_bytes;
    const auto env = CurrentPolicyEnvironment();
    auto& memo = MobilityPolicyMemo();
    std::lock_guard<std::mutex> lock(memo.mutex);
    for (const auto& owner : memo.entries) {
      const auto alive = owner.first.lock();
      if (!alive) {
        ++view.owners_expired;
        continue;
      }
      ++view.owners_alive;
      view.entries += owner.second.size();
      if (alive.get() == SU2NativePP1::output_object) {
        ++view.output_object_alive;
        view.output_object_entries += owner.second.size();
      }
      if (alive.get() == decode.Object()) {
        ++view.owner_found;
        continue;
      }
      uint64_t content = SU2NativePP1::RegisteredContent(alive.get());
      if (!content) content = SU2NativePP1::ContentDigest(*alive);
      const bool equal = content == decode.Content();
      if (equal) ++view.other_equal_content;
      for (const auto& entry : owner.second) {
        if (equal && persisted && entry.Matches(entry.object, *persisted, env)) ++view.content_matches;
        if (rebuilt && entry.encoded == rebuilt_bytes) ++view.rebuilt_eq_cached;
        if (persisted && entry.encoded == persisted_bytes) ++view.persisted_eq_cached;
      }
    }
  } catch (...) {}
  decode.probe_s += SU2NativePP1::Since(probe_start);
  return view;
}

// PP1 probe (print-only, scratch): whether the memo holds an entry for this authority object.
bool Pp1MemoHas(const MappedFacetReference* object) {
  auto& memo = MobilityPolicyMemo();
  std::lock_guard<std::mutex> lock(memo.mutex);
  for (const auto& owner : memo.entries)
    if (const auto alive = owner.first.lock(); alive && alive.get() == object) return !owner.second.empty();
  return false;
}
}  // namespace

""" + VIEW_OLD
LOOKUP_OLD = """    auto& budget = *reservation;
    bool mismatch;
    if (const auto replay = FindMobilityPolicyReplay(geometry, mobility, budget)) {
"""
LOOKUP_NEW = f"""    auto& budget = *reservation;
    bool mismatch;
    SU2NativePP1::Decode pp1_decode(geometry, bool(budget.within_time), budget.time_exhausted,
                                    budget.work_exhausted);{P}
    if (pp1_decode.On()) pp1_decode.Before(Pp1MemoView(pp1_decode, nullptr, &mobility));{P}
    if (const auto replay = FindMobilityPolicyReplay(geometry, mobility, budget)) {{
      pp1_decode.hit = true;{P}
"""
REBUILD_OLD = """      const bool built = geometry->BuildMobilityPolicy(mobility.angle, mobility.roles, expected, budget, reason);
      if (built && !budget.within_time) RecordMobilityPolicy(geometry, expected, env, budget.work - before);
      mismatch = !built || EncodeBoundaryAtlas({}, expected) != EncodeBoundaryAtlas({}, mobility);
"""
REBUILD_NEW = f"""      pp1_decode.StartBuild();{P}
      const bool built = geometry->BuildMobilityPolicy(mobility.angle, mobility.roles, expected, budget, reason);
      pp1_decode.Built();{P}
      if (built && !budget.within_time) RecordMobilityPolicy(geometry, expected, env, budget.work - before);
      mismatch = !built || EncodeBoundaryAtlas({{}}, expected) != EncodeBoundaryAtlas({{}}, mobility);
      if (pp1_decode.On() && built) pp1_decode.After(Pp1MemoView(pp1_decode, &expected, &mobility));{P}
"""
POLICY_OLD = """  AtlasStorage scope(&reservation,live,ceiling);MobilityPolicy policy;std::string reason;
  const auto env = CurrentPolicyEnvironment();
  const size_t before = reservation.work;
  if(!geometry->BuildMobilityPolicy(angle,roles,policy,reservation,reason))throw std::invalid_argument(reason);
  if (!reservation.within_time) RecordMobilityPolicy(geometry, policy, env, reservation.work - before);
"""
POLICY_NEW = f"""  AtlasStorage scope(&reservation,live,ceiling);MobilityPolicy policy;std::string reason;
  SU2NativePP1::Policy pp1_policy(geometry);{P}
  const auto env = CurrentPolicyEnvironment();
  const size_t before = reservation.work;
  if(!geometry->BuildMobilityPolicy(angle,roles,policy,reservation,reason))throw std::invalid_argument(reason);
  if (!reservation.within_time) RecordMobilityPolicy(geometry, policy, env, reservation.work - before);
  if (SU2NativePP1::Active())
    pp1_policy.Built(bool(reservation.within_time), !reservation.within_time, Pp1MemoHas(geometry.get()),
                     reservation.work - before);{P}
"""
COVER_OLD = """    CheckPolicyCoverage(face.facet,cover,policy,*geometry,reservation,reason);
"""
COVER_NEW = f"""    ++pp1_policy.coverage_faces;{P}
""" + COVER_OLD
PEAK_OLD = """  const auto peak=transfer_memory::Add(live,PolicyBytes(policy),ResidentBytes());
"""
PEAK_NEW = f"""  pp1_policy.Covered();{P}
""" + PEAK_OLD
ENTITY_OLD = """  SU2NativeTiming3D::Scope timer(SU2NativeTiming3D::Operation::GeometryPreparation);
"""
ENTITY_NEW = ENTITY_OLD + f"""  SU2NativePP1::Entity pp1_entity;{P}
"""
COPY_OLD = """  AtlasStorage storage(&budget,live,ceiling);auto next=std::make_shared<BoundaryParameterState>(*this);
"""
COPY_NEW = COPY_OLD + f"""  pp1_entity.Lap(SU2NativePP1::Copy);{P}
"""
TRACES_OLD = """  else for(const auto& row:edge_incident) {
    EdgeTrace trace;if(!ResolveTrace(row.first,row.second,trace,budget,reason))throw std::invalid_argument(reason);
    std::optional<Id> chain;if(!NormalizeFeatureTrace(*geometry,mobility,trace,chain,budget,reason))throw std::invalid_argument(reason);
    if(chain)fresh.traces.emplace(row.first,std::move(trace));
  }
"""
TRACES_NEW = f"""  else for(const auto& row:edge_incident) {{
    pp1_entity.Item(false,edge_incident.size());{P}
    EdgeTrace trace;if(!ResolveTrace(row.first,row.second,trace,budget,reason))throw std::invalid_argument(reason);
    pp1_entity.Lap(SU2NativePP1::Resolve);{P}
    std::optional<Id> chain;if(!NormalizeFeatureTrace(*geometry,mobility,trace,chain,budget,reason))throw std::invalid_argument(reason);
    pp1_entity.Lap(SU2NativePP1::Normalize);{P}
    if(chain)++pp1_entity.chains;{P}
    if(chain)fresh.traces.emplace(row.first,std::move(trace));
  }}
  pp1_entity.EndLoop(false);{P}
"""
FACES_OLD = """  for(const auto& row:surface){std::array<BoundaryPoint,3> p;"""
FACES_NEW = """  for(const auto& row:surface){pp1_entity.Item(true,surface.size());std::array<BoundaryPoint,3> p;"""
FEATURES_OLD = """  next->ValidateEntityFeatures(budget);return next;
"""
FEATURES_NEW = f"""  pp1_entity.EndLoop(true);pp1_entity.Lap(SU2NativePP1::Faces);{P}
  next->ValidateEntityFeatures(budget);
  pp1_entity.Lap(SU2NativePP1::Features);{P}
  return next;
"""

# ---- PrepareMobility (CNativeRemesher3D.cpp) and the arm (NativeRemeshRun.inc) -------------------------------------------
PREPARE_OLD = """  SU2NativeTiming3D::Scope mobility_timer(SU2NativeTiming3D::Operation::MobilityPolicy);
"""
PREPARE_NEW = PREPARE_OLD + f"""  SU2NativePP1::Prepare pp1_prepare;{P}
"""
FULL_OLD = """  state.original=state.original->WithParameterState(std::move(prepared));
"""
FULL_NEW = f"""  pp1_prepare.full=true;{P}
""" + FULL_OLD
ARM_OLD = """    try {
      PrepareMobility(config, pending->state, control.memory_ceiling,
                      transfer_memory::Add(retained, CertificateBytes(), ToleranceBytes()), active_marker_tolerance);
"""
ARM_NEW = f"""    SU2NativePP1::Arm(control.timings);{P}
""" + ARM_OLD

# ---- EncodeReference (CNativeReferenceIO3D.cpp) ---------------------------------------------------------------------------
ATLAS_TOP = '#include "../../include/adaptation/CNativeCurvedAtlas3D.hpp"\n'
ENCODE_OLD = """std::string EncodeReference(const ReferenceState& state,size_t ceiling,size_t caller_bytes) {
"""
ENCODE_NEW = ENCODE_OLD + f"""  SU2NativePP1::Output pp1_output;{P}
"""
VALIDATE_OLD = """  size_t decoded_peak=0;DecodeReferenceImpl(bytes,ceiling-retained,decoded_peak,0);
"""
VALIDATE_NEW = f"""  pp1_output.Validate(parameters?static_cast<const void*>(&parameters->Geometry()):nullptr);{P}
""" + VALIDATE_OLD

# ---- the frozen replay: the driver's mesh output of the event (UnitTests) ------------------------------------------------
TEST_INCLUDE_OLD = '#include "../../../Common/include/adaptation/CNativeReferenceIO3D.hpp"\n'
TEST_INCLUDE_NEW = TEST_INCLUDE_OLD + \
    '#include "../../../Common/include/adaptation/CNativePP1Probe3D.hpp"  // PP1 probe (print-only, scratch)\n'
OUTPUT_OLD = """  if(stats.complete) {
    MeshSolution candidate(&driver.Config(),result.slices,0);
    CMeshOutput::WriteMesh(&driver.Config(),&candidate.Fine(),"frozen_geometry_accepted");
  }
  driver.Finalize();
"""
OUTPUT_NEW = """  if(stats.complete) {
    MeshSolution candidate(&driver.Config(),result.slices,0);
    CMeshOutput::WriteMesh(&driver.Config(),&candidate.Fine(),"frozen_geometry_accepted");
  }
  // PP1 replay (scratch): the driver's mesh output of this event, after the measured event and its mesh. ReplaceMesh
  // publishes the reference (onAccepted); WriteAdaptedMesh writes its sidecar under the mesh_output timer root.
  if(stats.complete && SU2NativePP1::Enabled()) {
    if(result.onAccepted)result.onAccepted();
    SU2NativeTiming3D::Session timer_tree(driver.Config().GetWrt_Performance(),"mesh_output",world.rank,world.size,
                                          SU2NativeTiming3D::Phase::Output);
    SU2NativeTiming3D::Scope output_timer(SU2NativeTiming3D::Operation::Output);
    const auto ceiling=SU2Native3D::NativeMemoryCeiling(driver.Config(),driver.Geometry(),
        SU2Native3D::ReferenceStorageLimit3D,false,SU2_MPI::GetComm());
    SU2Native3D::WriteReference("pp1_output.su2.native_ref",driver.Reference(),ceiling,result.reference_io_caller_bytes);
  }
  driver.Finalize();
"""

EDITS = {
    A + '/CNativeAffineReference.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (B_START_OLD, B_START_NEW), (B_LOOP_OLD, B_LOOP_NEW),
        (B_STEPS_OLD, B_STEPS_NEW), (B_TANGENT_OLD, B_TANGENT_NEW), (B_CHAINS_OLD, B_CHAINS_NEW),
        (B_HASH_OLD, B_HASH_NEW), (B_DONE_OLD, B_DONE_NEW)],
    A + '/CNativeBoundaryParameters3D.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (VIEW_OLD, VIEW_NEW), (LOOKUP_OLD, LOOKUP_NEW),
        (REBUILD_OLD, REBUILD_NEW), (ENTITY_OLD, ENTITY_NEW), (COPY_OLD, COPY_NEW), (TRACES_OLD, TRACES_NEW),
        (FACES_OLD, FACES_NEW), (FEATURES_OLD, FEATURES_NEW), (POLICY_OLD, POLICY_NEW), (COVER_OLD, COVER_NEW),
        (PEAK_OLD, PEAK_NEW)],
    A + '/CNativeRemesher3D.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (PREPARE_OLD, PREPARE_NEW), (FULL_OLD, FULL_NEW)],
    E + '/NativeRemeshRun.inc': [(ARM_OLD, ARM_NEW)],
    A + '/CNativeReferenceIO3D.cpp': [
        (ATLAS_TOP, ATLAS_TOP + TOP_INCLUDE), (ENCODE_OLD, ENCODE_NEW), (VALIDATE_OLD, VALIDATE_NEW)],
    T: [(TEST_INCLUDE_OLD, TEST_INCLUDE_NEW), (OUTPUT_OLD, OUTPUT_NEW)],
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def head_text(path):
    return subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{path}'], capture_output=True, text=True,
                          check=True).stdout


def edited():
    """{path: (HEAD text, edited text)}; each anchor exactly once, in order."""
    out = {}
    for path, pairs in EDITS.items():
        head = text = head_text(path)
        for old, new in pairs:
            assert text.count(old) == 1, f'{path}: anchor occurs {text.count(old)} times: {old.splitlines()[0]!r}'
            text = text.replace(old, new)
        out[path] = (head, text)
    return out


def main():
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--new', action='store_true')
    parser.add_argument('--diff', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    if args.list:
        print('\n'.join(sorted(EDITS)))
        return 0
    if args.new:
        print(NEW)
        return 0
    files = edited()
    if args.diff:
        for path, (head, text) in files.items():
            sys.stdout.writelines(difflib.unified_diff(head.splitlines(True), text.splitlines(True), f'a/{path}',
                                                       f'b/{path}'))
        sys.stdout.writelines(difflib.unified_diff([], HEADER.splitlines(True), '/dev/null', f'b/{NEW}'))
        return 0
    root = Path(args.root).resolve()
    for path, (head, _) in files.items():
        assert (root / path).read_text() == head, f'{root / path} is not the HEAD file'
    assert not (root / NEW).exists(), f'{root / NEW} exists already'
    for path, (_, text) in files.items():
        (root / path).write_text(text)
    (root / NEW).write_text(HEADER)
    print(f'PP1 applied to {root}: {len(files)} edited files + {NEW} (header sha256 {sha(HEADER.encode())[:16]})')
    for path, (_, text) in sorted(files.items()):
        print(f'  {path} sha256 {sha(text.encode())[:16]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
