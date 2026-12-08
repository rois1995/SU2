"""NP1 lab probe (coordinator order 2026-12-08): ONE combined print-only probe of the final proof (A) and the core
geometry_bound (B). SCRATCH, never committed to production. Modeled on N/SURF1A/gb2/apply_gb2.py.
Print-only: records only with options.timings (a live timer session on the thread) AND SU2_NATIVE_NP1=1; no decision
reads any value it records; it adds no timer operation and no field to a travelling row. The only collective is the
print-only Allgather / Allgatherv of the core certificate key hashes in the final-proof report (every rank).
Written against HEAD production = build 699 (source 17fffbd6fe = HEAD 15467cae94 for Common / SU2_CFD / UnitTests).

New headers (copied from this folder): Common/include/adaptation/CNativeNP1Probe3D.hpp (B, activation, contexts) and
Common/include/adaptation/CNativeNP1ProofProbe3D.hpp (A: step-C bits, FinishCore snapshot, proof rows, report).
Edited files:
  CNativeAffineReference.cpp          scope build (Close, TriangleUnion ctor, tree, BuildPlanes, plane counts,
                                      FinitePlaneReference ctor, ValidatePhysicalGraph), traversal (nodes, Upper, Seed,
                                      Candidates, plane bound, TriangleDistance pairs, lower-bound Distance)
  CNativeBoundary3D.cpp               PlanarReference ctor: total, validate, convexity loop, nonconvex pairwise check
  native_local/CNativeLocalSurfaceGeometry3D.cpp  WithinTolerance context + time; step-C push bound bits
  native_local/CNativeLocalCore3DCollapse.cpp     the collapse call site flag
  CNativeBoundaryParameters3D.cpp     OwnedFaceReverseBounds: proof context, one row per owned face (key, canonical
                                      key, skip / reuse / compute, seconds, bound bits)
  native_engine3d/NativeRemeshRun.inc after FinishCore: NATIVE3D_NP1_CORE + geometry rows (at=core_end)
  CNativeRemesher3D.cpp, CNativeEngine3D.cpp  include; ProveOwnedSurface: Report (collective) after the reverse timing
Asserts: each tracked file equals HEAD before the edit; each anchor occurs exactly once; the headers do not exist.
Usage: apply_np1.py [--list | --new | --diff] [--root <tree root>]"""
from argparse import ArgumentParser
import difflib
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
A = 'Common/src/adaptation'
L = A + '/native_local'
E = A + '/native_engine3d'
I = 'Common/include/adaptation'
NEW = {I + '/CNativeNP1Probe3D.hpp': HERE / 'CNativeNP1Probe3D.hpp',
       I + '/CNativeNP1ProofProbe3D.hpp': HERE / 'CNativeNP1ProofProbe3D.hpp'}
TAG = '  // NP1 probe (print-only, scratch)'

BASE_TOP = '#include "../../include/adaptation/CNativeNP1Probe3D.hpp"' + TAG + '\n'
PROOF_TOP = '#include "../../include/adaptation/CNativeNP1ProofProbe3D.hpp"' + TAG + '\n'
BASE_LOCAL = '#include "../../../include/adaptation/CNativeNP1Probe3D.hpp"' + TAG + '\n'
PROOF_LOCAL = '#include "../../../include/adaptation/CNativeNP1ProofProbe3D.hpp"' + TAG + '\n'
TIMER_TOP = '#include "../../include/adaptation/CNativeTimerTree3D.hpp"\n'
TIMER_LOCAL = '#include "../../../include/adaptation/CNativeTimerTree3D.hpp"\n'
CERT_TOP = '#include "../../include/adaptation/CNativeGeometryCertificates3D.hpp"\n'
CERT_LOCAL = '#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"\n'
MARKER_TOP = '#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"\n'

# ---- B: scope build and traversal (CNativeAffineReference.cpp) ---------------------------------------------------------
AFFINE = [
    (TIMER_TOP, TIMER_TOP + BASE_TOP),
    ("      } receipt{*geometry_stats,budget,budget.work,std::chrono::steady_clock::now()};\n",
     "      } receipt{*geometry_stats,budget,budget.work,std::chrono::steady_clock::now()};\n"
     "      SU2NativeNP1::ScopeBuild np1_scope;" + TAG + "\n"),
    ("        auto closed = witness::Close(prepared_model->triangles, resolution, budget);\n",
     "        const auto np1_close = SU2NativeNP1::Now();" + TAG + "\n"
     "        auto closed = witness::Close(prepared_model->triangles, resolution, budget);\n"
     "        SU2NativeNP1::OnClose(np1_close, prepared_model->triangles.size(), closed.chords.size());" + TAG + "\n"),
    ("      prepared_model->target=std::make_unique<TriangleUnion>(prepared_model->triangles,op,tolerance);\n",
     "      const auto np1_union = SU2NativeNP1::Now();" + TAG + "\n"
     "      prepared_model->target=std::make_unique<TriangleUnion>(prepared_model->triangles,op,tolerance);\n"
     "      SU2NativeNP1::OnUnionCtor(np1_union, prepared_model->triangles.size());" + TAG + "\n"),
    ("index=std::make_unique<CADTElemClass>(3,coordinates,connectivity,types,markers,ids,false);",
     "{SU2NativeNP1::Span np1_tree(SU2NativeNP1::Tree,SU2NativeNP1::Trees,true);"
     "index=std::make_unique<CADTElemClass>(3,coordinates,connectivity,types,markers,ids,false);}  /* NP1 probe */"),
    ("if(footprints)BuildPlanes(op);",
     "if(footprints){SU2NativeNP1::PlanesScope np1_planes;BuildPlanes(op);}  /* NP1 probe */"),
    (",count,groups.size(),planes.size(),invalid,refused,trimmed,trimmed_faces);\n",
     ",count,groups.size(),planes.size(),invalid,refused,trimmed,trimmed_faces);\n"
     "    SU2NativeNP1::OnPlanes(groups.size(),planes.size(),invalid,refused,trimmed);" + TAG + "\n"),
    ("FinitePlaneReference::FinitePlaneReference(AffineAuthority authority,const std::vector<SU2Native3D::Facet>& facets,"
     "size_t ceiling):chart(authority) {\n",
     "FinitePlaneReference::FinitePlaneReference(AffineAuthority authority,const std::vector<SU2Native3D::Facet>& facets,"
     "size_t ceiling):chart(authority) {\n"
     "  SU2NativeNP1::Span np1_fpr(SU2NativeNP1::Fpr,SU2NativeNP1::FprCalls,true,true);" + TAG + "\n"),
    ("  SU2NativeBoundary2D::ValidatePhysicalGraph(boundary);\n",
     "  {SU2NativeNP1::Span np1_vpg(SU2NativeNP1::Vpg,-1,true,true);"
     "SU2NativeBoundary2D::ValidatePhysicalGraph(boundary);}" + TAG + "\n"),
    ("  } traversal{*geometry_stats,budget,budget.work,std::chrono::steady_clock::now()};\n",
     "  } traversal{*geometry_stats,budget,budget.work,std::chrono::steady_clock::now()};\n"
     "  SU2NativeNP1::TraversalScope np1_traversal;" + TAG + "\n"),
    ("op.Work();double upper=0,diameter=0;",
     "SU2NativeNP1::Bump(SU2NativeNP1::Nodes);op.Work();double upper=0,diameter=0;  /* NP1 probe */"),
    ("if(++visit==0){std::fill(visited.begin(),visited.end(),0);visit=1;}",
     "SU2NativeNP1::UpperScope np1_upper;  /* NP1 probe */\n"
     "    if(++visit==0){std::fill(visited.begin(),visited.end(),0);visit=1;}"),
    ("visited[group]=visit;op.Work();return planes[group].Upper(hull,op,best);};",
     "visited[group]=visit;op.Work();"
     "SU2NativeNP1::Span np1_plane(SU2NativeNP1::PlaneBound,SU2NativeNP1::PlaneBoundCalls);  /* NP1 probe */\n"
     "      return planes[group].Upper(hull,op,best);};"),
    ("op.Work();const auto p=Values(BoxMiddle(box));",
     "SU2NativeNP1::SeedScope np1_seed;  /* NP1 probe */\n    op.Work();const auto p=Values(BoxMiddle(box));"),
    ("candidates.clear();if(!index){",
     "SU2NativeNP1::CandScope<decltype(candidates)> np1_cand(candidates);  /* NP1 probe */\n"
     "    candidates.clear();if(!index){"),
    ("auto b=TriangleDistance(p,triangles[i].points,op,lower_bound);",
     "SU2NativeNP1::OnTriangleDistance(p,&triangles[i]);  /* NP1 probe */\n"
     "    auto b=TriangleDistance(p,triangles[i].points,op,lower_bound);"),
    ("const auto distance=target.Distance(sample(domain,from_model),op);lower=std::max(lower,distance.lower);",
     "const auto distance=[&]{SU2NativeNP1::Span np1_distance(SU2NativeNP1::DistanceLB,SU2NativeNP1::DistanceLBCalls);"
     "  /* NP1 probe */\n          return target.Distance(sample(domain,from_model),op);}();"
     "lower=std::max(lower,distance.lower);"),
]

# ---- B: PlanarReference constructor (CNativeBoundary3D.cpp) -------------------------------------------------------------
BOUNDARY = [
    (MARKER_TOP, MARKER_TOP + BASE_TOP),
    ("    : analytic(std::move(curved)),affine(std::move(planes)) {\n",
     "    : analytic(std::move(curved)),affine(std::move(planes)) {\n"
     "  SU2NativeNP1::Span np1_pr(SU2NativeNP1::PrCtor,SU2NativeNP1::PrCalls,true,true);" + TAG + "\n"),
    ("    bool valid = true;\n    try {\n      ValidateSurfaceTopology(triangles, false, SIZE_MAX,nullptr,true);\n",
     "    const auto np1_validate = SU2NativeNP1::Now();" + TAG + "\n"
     "    bool valid = true;\n    try {\n      ValidateSurfaceTopology(triangles, false, SIZE_MAX,nullptr,true);\n"),
    ("    bool convex=true;\n",
     "    SU2NativeNP1::OnValidate(np1_validate);" + TAG + "\n"
     "    const auto np1_convex = SU2NativeNP1::Now();\n    bool convex=true;\n"),
    ("      if(!convex)break;\n    }\n",
     "      if(!convex)break;\n    }\n"
     "    SU2NativeNP1::OnConvex(np1_convex, border.size(), vertices.size());" + TAG + "\n"
     "    const auto np1_nonconvex = SU2NativeNP1::Now();\n"
     "    const bool np1_nonconvex_runs = !convex && valid;\n"),
    ("    if (!valid) continue;\n",
     "    SU2NativeNP1::OnNonconvex(np1_nonconvex, np1_nonconvex_runs, border.size());" + TAG + "\n"
     "    if (!valid) continue;\n"),
]

# ---- A + B context: WithinTolerance (CNativeLocalSurfaceGeometry3D.cpp) ------------------------------------------------
SURFACE = [
    (TIMER_LOCAL, TIMER_LOCAL + PROOF_LOCAL),
    ("bool StateSurfaceGeometry::WithinTolerance(const SurfaceFace& face) {\n  Scope timing(Operation::GeometryBound);\n",
     "bool StateSurfaceGeometry::WithinTolerance(const SurfaceFace& face) {\n  Scope timing(Operation::GeometryBound);\n"
     "  SU2NativeNP1::BoundScope np1_bound;" + TAG + "\n"),
    ("    event->Push(event->core, {cert::FaceKey(state, facet, bindings, points), cert::Origin::StepC},\n"
     "                Add(impl_->budget.caller_bytes, event->core_live_extra), impl_->budget.maximum_bytes);\n",
     "    event->Push(event->core, {cert::FaceKey(state, facet, bindings, points), cert::Origin::StepC},\n"
     "                Add(impl_->budget.caller_bytes, event->core_live_extra), impl_->budget.maximum_bytes);\n"
     "    SU2NativeNP1::OnStepC(event->core.back().key, bound);" + TAG + ": the bound bits of this record\n"),
]
COLLAPSE = [
    (CERT_LOCAL, CERT_LOCAL + BASE_LOCAL),
    ("      if (report) ++counters.c_bound_queries;\n      return geometry.WithinTolerance(face);\n",
     "      if (report) ++counters.c_bound_queries;\n      SU2NativeNP1::CollapseSite np1_site;" + TAG + "\n"
     "      return geometry.WithinTolerance(face);\n"),
]

# ---- A: the final proof (CNativeBoundaryParameters3D.cpp) -----------------------------------------------------------------
PARAMETERS = [
    (TIMER_TOP, TIMER_TOP + PROOF_TOP),
    ('  if (!EntityGeometry()) throw std::invalid_argument("Owned face proof requires entity geometry.");\n',
     '  if (!EntityGeometry()) throw std::invalid_argument("Owned face proof requires entity geometry.");\n'
     '  SU2NativeNP1::ProofScope np1_proof;' + TAG + '\n'),
    ("    if (geometry->ReferenceComponents() || reverse > limit) continue;\n",
     "    // NP1 probe (print-only, scratch): the face row with the key the proof builds, before the skip.\n"
     "    const bool np1_on = SU2NativeNP1::On();\n"
     "    SU2NativeNP1::FaceRow np1_row;\n"
     "    if (np1_on) {\n"
     "      try {\n"
     "        std::array<Point, 3> np1_points;\n"
     "        std::array<SurfaceBinding, 3> np1_bindings;\n"
     "        for (unsigned k = 0; k < 3; ++k) {\n"
     "          const auto& point = records.at(face.v[k]).point;\n"
     "          np1_points[k] = point.node.p;\n"
     "          np1_bindings[k] = point.binding;\n"
     "        }\n"
     "        np1_row.key = SU2NativeNP1::KeyHash(cert::FaceKey(*this, face.facet, np1_bindings, np1_points));\n"
     "        np1_row.canon = SU2NativeNP1::KeyHash(\n"
     "            cert::FaceKey(*this, Geometry().Canonical(face.facet), np1_bindings, np1_points));\n"
     "      } catch (...) {\n"
     "        np1_row.key = np1_row.canon = 0;\n"
     "      }\n"
     "      np1_row.limit = limit;\n"
     "      np1_row.skipped = geometry->ReferenceComponents() || reverse > limit;\n"
     "      if (np1_row.skipped) SU2NativeNP1::PushRow(np1_row);\n"
     "    }\n"
     "    if (geometry->ReferenceComponents() || reverse > limit) continue;\n"),
    ("    const double bound = reused ? reused->bound\n"
     "        : EntityFaceError(face.facet, bindings, points, &budget, SurfaceQueryNeed::Magnitude().ForMarker());\n",
     "    const auto np1_start = SU2NativeNP1::Now();" + TAG + "\n"
     "    const double bound = reused ? reused->bound\n"
     "        : EntityFaceError(face.facet, bindings, points, &budget, SurfaceQueryNeed::Magnitude().ForMarker());\n"
     "    if (np1_on) {" + TAG + "\n"
     "      np1_row.seconds = SU2NativeNP1::Since(np1_start);\n"
     "      np1_row.bits = cert::Bits(bound);\n"
     "      np1_row.reused = reused != nullptr;\n"
     "      np1_row.computed = reused == nullptr;\n"
     "      SU2NativeNP1::PushRow(np1_row);\n"
     "    }\n"),
]

# ---- A: FinishCore and the report -------------------------------------------------------------------------------------
REMESHER = [(CERT_TOP, CERT_TOP + PROOF_TOP)]
RUN = [
    ("            stage_certificates->FinishCore(kernel.close_construction_collapse);\n",
     "            stage_certificates->FinishCore(kernel.close_construction_collapse);\n"
     "            if (control.timings) SU2NativeNP1::OnFinishCore(*stage_certificates, workers.rank);" + TAG + "\n"),
]
ENGINE = [
    (CERT_TOP, CERT_TOP + PROOF_TOP),
    ("    report.reverse_seconds = std::chrono::duration<double>(Clock::now() - start).count();\n  }\n",
     "    report.reverse_seconds = std::chrono::duration<double>(Clock::now() - start).count();\n  }\n"
     "  if (timings) SU2NativeNP1::Report(world);" + TAG + "; collective on every rank\n"),
]

EDITS = {
    A + '/CNativeAffineReference.cpp': AFFINE,
    A + '/CNativeBoundary3D.cpp': BOUNDARY,
    L + '/CNativeLocalSurfaceGeometry3D.cpp': SURFACE,
    L + '/CNativeLocalCore3DCollapse.cpp': COLLAPSE,
    A + '/CNativeBoundaryParameters3D.cpp': PARAMETERS,
    A + '/CNativeRemesher3D.cpp': REMESHER,
    E + '/NativeRemeshRun.inc': RUN,
    A + '/CNativeEngine3D.cpp': ENGINE,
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
        print('\n'.join(sorted(NEW)))
        return 0
    files = edited()
    if args.diff:
        for path, (head, text) in files.items():
            sys.stdout.writelines(difflib.unified_diff(head.splitlines(True), text.splitlines(True), f'a/{path}',
                                                       f'b/{path}'))
        for path, source in sorted(NEW.items()):
            sys.stdout.writelines(difflib.unified_diff([], source.read_text().splitlines(True), '/dev/null',
                                                       f'b/{path}'))
        return 0
    root = Path(args.root).resolve()
    for path, (head, _) in files.items():
        assert (root / path).read_text() == head, f'{root / path} is not the HEAD file'
    for path in NEW:
        assert not (root / path).exists(), f'{root / path} exists already'
    for path, (_, text) in files.items():
        (root / path).write_text(text)
    for path, source in NEW.items():
        (root / path).write_text(source.read_text())
    print(f'NP1 applied to {root}: {len(files)} edited files + {len(NEW)} headers')
    for path in sorted(files):
        print(f'  {path} sha256 {sha(files[path][1].encode())[:16]}')
    for path, source in sorted(NEW.items()):
        print(f'  {path} sha256 {sha(source.read_bytes())[:16]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
