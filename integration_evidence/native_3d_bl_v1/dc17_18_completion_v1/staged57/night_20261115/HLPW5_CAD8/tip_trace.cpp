// Query the initial reference by original endpoint IDs. Final rank-local facet numbers must never be reused.
#include "adaptation/CNativeLocalBL3D.hpp"
#include "adaptation/CNativeAffineReference.hpp"
#include "adaptation/CNativeLocalSurface3D.hpp"
#include "adaptation/CNativeCADReference3D.hpp"
#include "adaptation/CNativeBoundaryParameters3D.hpp"
#include "adaptation/CNativeReferenceIO3D.hpp"
#include "parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <sys/resource.h>

using namespace SU2Native3D;

static void inspect(const char* path, const char* step) {
  ReferenceState state;
  bool loaded = false;
  size_t peak = 0;
  std::string reason;
  // Match NativeRemeshRun's explicit job memory ceiling on this single-rank fixture.
  struct rlimit job;
  if (getrlimit(RLIMIT_AS, &job) || job.rlim_cur != (size_t(19073) << 20))
    throw std::runtime_error("missing job memory limit");
  if (!LoadReference(path, state, loaded, reason, job.rlim_cur, 0, peak, true) || !loaded)
    throw std::runtime_error("load failed at " + std::to_string(peak) + " bytes " + reason);
  std::cout << "job_bytes=" << job.rlim_cur << " modelled_load_bytes=" << peak << std::endl;
  std::set<int> planes, excluded;
  for (size_t i = 0; i < state.marker_names.size(); ++i) {
    if (state.marker_names[i]=="Symmetry") planes.insert(i);
    if (state.marker_names[i]=="Farfield") excluded.insert(i);
  }
  if (planes.size()!=1 || excluded.size()!=1 || state.facets.size()!=85104)
    throw std::runtime_error("unexpected marker/facet inventory");
  auto ref = SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,step,"IN",excluded);
  auto params = ref->Parameters();
  if (!params || !params->CADAttachment()) throw std::runtime_error("no CAD attachment");
  SU2NativeGeometry::AtlasBudget budget;
  // Three queries need only the 4096-unit floor from the default, with the same atlas multiplier.
  budget.maximum_work = size_t(4096) * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
  budget.maximum_bytes = ReferenceStorageLimit3D;
  budget.maximum_integer_bits = SU2NativeLocal3D::SurfaceAtlasIntegerBits();
  SU2NativeLocal3D::StateSurfaceGeometry surface(ref,budget);
  std::cout << std::setprecision(17) << "facets=" << state.facets.size() << " atlas_work_limit=" << budget.maximum_work << " tol=" << surface.Tolerance() << '\n';
  if (surface.Tolerance()!=0.005) throw std::runtime_error("unexpected reference tolerance");
  std::ofstream out("proposals.txt");
  out.exceptions(std::ios::badbit | std::ios::failbit);
  out << std::setprecision(17);
  for (auto e: {Edge{8235,8236}, Edge{25525,25526}, Edge{25523,25524}}) {
    const auto* a=params->Find(e[0]);
    const auto* b=params->Find(e[1]);
    auto parents=params->IncidentFaces(e);
    if (!a || !b || !parents[0] || !parents[1]) throw std::runtime_error("missing reference edge");
    const auto f=parents[0]->facet, g=parents[1]->facet;
    auto u=a->node.p, v=b->node.p;
    Node mid{1000000000+e[0],{(u.x+v.x)/2,(u.y+v.y)/2,(u.z+v.z)/2}};
    auto split=SU2NativeCAD::ProjectCurveSplit(*params,*a,*b,f,g,mid);
    std::cout << "seed " << e[0] << " " << e[1] << " trace=" << bool(surface.FindTrace(e))
              << " f=" << f << " g=" << g << " interval=" << bool(split.interval)
              << " projected=" << bool(split.point) << std::endl;
    auto proposal=surface.Place({a->node,b->node},{*parents[0],*parents[1]},mid.id);
    std::cout << "edge " << e[0] << " " << e[1] << " trace=" << bool(surface.FindTrace(e))
              << " feature=" << surface.Feature(e) << " frozen=" << surface.FrozenSeamEdge(e)
              << " faces=" << surface.CADFaceForFacet(f) << "/" << surface.CADFaceForFacet(g)
              << " marker=" << state.marker_names.at(ref->Get(f).marker) << "/" << state.marker_names.at(ref->Get(g).marker)
              << " interval=" << bool(split.interval) << " projected=" << bool(split.point)
              << " refusal=" << int(proposal.refusal) << " reason=" << std::quoted(proposal.reason);
    if (split.point && proposal.Accepted()) {
      auto q=split.point->node.p, p=proposal.point.node.p;
      if (p.x!=q.x || p.y!=q.y || p.z!=q.z) throw std::runtime_error("inconsistent CAD binding");
    }
    const auto* chosen=proposal.Accepted()? &proposal.point : (split.point ? &*split.point : nullptr);
    if (chosen) {
      auto p=chosen->node.p;
      std::cout << " binding=" << chosen->binding.version << "/" << int(chosen->binding.dimension) << "/"
                << chosen->binding.feature << " t=" << chosen->binding.u;
      out << e[0] << ' ' << e[1] << ' ' << proposal.Accepted();
      for (auto x : {u,v,p}) out << ' ' << x.x << ' ' << x.y << ' ' << x.z;
      out << '\n';
    }
    std::cout << std::endl;
  }
  out.close();
  if (surface.SkinEdits()) throw std::runtime_error("mutating trace query");
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  int result=0;
  try {
    if (argc!=3) throw std::runtime_error("expected original reference and STEP");
    inspect(argv[1],argv[2]);
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    result=1;
  }
  SU2_MPI::Finalize();
  return result;
}
