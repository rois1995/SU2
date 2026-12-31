/*!
 * \file CNativeGeometryBackend3D_tests.cpp
 * \brief Existing cubic authority exercised through immutable geometry queries.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativeGeometryBackend3D.hpp"
#include "../../../Common/include/adaptation/CNativeCADReference3D.hpp"
#include "../../../Common/include/adaptation/CNativeCurvedReference.hpp"
#include "../../../Common/include/adaptation/CNativeCurvedAtlas3D.hpp"
#include "../../../Common/include/adaptation/CNativeBoundary3D.hpp"
#include "../../../Common/include/adaptation/CNativeDistributed3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../Common/include/adaptation/CNativeReferenceIO3D.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <cfenv>
#include <fstream>
#include <iomanip>
#if defined(__SSE2__)
#include <xmmintrin.h>
#endif
using namespace SU2NativeGeometry;
namespace {
AtlasBudget BackendBudget(){return {size_t(1)<<22,size_t(1)<<28,4096};}
struct BackendFixture {
  std::vector<SU2Native3D::Facet> facets;
  std::shared_ptr<const SU2Native3D::PlanarReference> reference;
  std::shared_ptr<MappedFacetReference> geometry;
  MobilityPolicy policy;
  explicit BackendFixture(bool second_body=false,bool cubic=true,bool shear=false) {
    using namespace SU2Native3D;
    const std::array<Face,12> faces{{{0,2,3},{0,3,1},{4,5,7},{4,7,6},{0,4,6},{0,6,2},{1,3,7},{1,7,5},{0,1,5},{0,5,4},{2,6,7},{2,7,3}}};
    for(unsigned body=0;body<(second_body?2u:1u);++body){std::array<Node,8> nodes;
      for(unsigned i=0;i<8;++i)nodes[i]={100*body+i,{double(i&1)+10*body,double((i>>1)&1),double((i>>2)&1)}};
      if(shear)for(auto& node:nodes)node.p.y+=.37*node.p.x+.61*node.p.z;
      for(unsigned i=0;i<faces.size();++i){const auto& f=faces[i];facets.push_back({100*body+i,0,{nodes[f[0]],nodes[f[1]],nodes[f[2]]}});}}
    reference=std::make_shared<PlanarReference>(facets);MappedFacetReference::CurvedNets nets;std::map<Id,double> errors;
    const unsigned power[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
    for(const auto& f:facets){errors.emplace(f.id,1e-12);if(!cubic)continue;auto& net=nets[f.id];
      for(unsigned q=0;q<10;++q){long double x=0,y=0,z=0;for(unsigned k=0;k<3;++k){x+=power[q][k]*(long double)f.v[k].p.x;y+=power[q][k]*(long double)f.v[k].p.y;z+=power[q][k]*(long double)f.v[k].p.z;}net[q]={double(x/3),double(y/3),double(z/3)};}
      if(f.id%100<2)net[9].z-=.03;
    }
    geometry=std::make_shared<MappedFacetReference>(reference,errors,57,SIZE_MAX,false,nets);
    auto budget=BackendBudget();std::string reason;REQUIRE(geometry->BuildMobilityPolicy(60,{{0,2}},policy,budget,reason));
  }
};
}
TEST_CASE("Native backend shares sided cubic differentials and separates physical support", "[NativeGeometryBackend3D]") {
  BackendFixture fixture;NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);auto budget=BackendBudget();std::string reason;
  const auto binding=fixture.geometry->FacetPoint(0,.25,.25);GeometryEvaluation position,sided;
  REQUIRE(backend.Evaluate(binding,std::nullopt,position,budget,reason));CHECK_FALSE(position.differential_available);
  REQUIRE(backend.AssociationValid(binding,position.point,reason));REQUIRE(backend.Evaluate(binding,0,sided,budget,reason));
  CHECK(sided.differential_available);CHECK(sided.normal.z<0);CHECK(std::abs(sided.curvature1)+std::abs(sided.curvature2)>0);
  const auto closest=fixture.geometry->ClosestCurved(0,position.point,1e-8,16384);
  CHECK(sided.normal.x==closest.normal.x);CHECK(sided.normal.y==closest.normal.y);CHECK(sided.normal.z==closest.normal.z);
  CHECK(sided.curvature1==closest.curvature1);CHECK(sided.curvature2==closest.curvature2);
  const auto seam=fixture.geometry->EdgePoint({0,3},.5);GeometrySupport support;
  REQUIRE(backend.Support(seam,0,support,budget,reason));CHECK(seam.dimension==1);CHECK(support.mobility==2);CHECK(support.body==0);CHECK(support.sheet==0);
  const auto crease=fixture.geometry->EdgePoint({0,2},.5);GeometryEvaluation bottom,left;
  REQUIRE(backend.Evaluate(crease,0,bottom,budget,reason));REQUIRE(backend.Evaluate(crease,5,left,budget,reason));
  CHECK(bottom.tangent_available);CHECK(left.tangent_available);CHECK(bottom.tangent.y>0);CHECK(left.tangent.y>0);
  CHECK(bottom.normal.x*left.normal.x+bottom.normal.y*left.normal.y+bottom.normal.z*left.normal.z<.5);
  auto saved=sided;CHECK_FALSE(backend.Evaluate(binding,2,sided,budget,reason));CHECK(sided.point.z==saved.point.z);
  auto stale=binding;++stale.version;CHECK_FALSE(backend.AssociationValid(stale,position.point,reason));
  auto limited=BackendBudget();limited.maximum_work=0;CHECK_FALSE(backend.Evaluate(binding,std::nullopt,sided,limited,reason));
}
TEST_CASE("Native projection requires a body and refuses sheet and feature escapes", "[NativeGeometryBackend3D]") {
  BackendFixture fixture(true);NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);auto budget=BackendBudget();std::string reason;
  GeometryProjectionScope scope;scope.body=0;scope.hint=0;scope.previous=fixture.geometry->FacetPoint(0,.25,.25);scope.sheet=fixture.policy.sheets.at(0);scope.absolute_error=1e-6;
  GeometryEvaluation evaluation;REQUIRE(backend.Evaluate(scope.previous,0,evaluation,budget,reason));
  Point query{evaluation.point.x+.001*evaluation.normal.x,evaluation.point.y+.001*evaluation.normal.y,evaluation.point.z+.001*evaluation.normal.z};
  GeometryProjection result;INFO(reason);REQUIRE(backend.Project(query,scope,result,budget,reason));
  auto invalid_query=BackendBudget();const auto saved=result;GeometryProjectionFailure failure;
  CHECK_FALSE(backend.Project({std::numeric_limits<double>::quiet_NaN(),0,0},scope,result,invalid_query,reason,&failure));CHECK(failure==GeometryProjectionFailure::Failure);
  CHECK_FALSE(invalid_query.work_exhausted);CHECK(invalid_query.work<invalid_query.maximum_work);
  CHECK(result.binding.feature==saved.binding.feature);CHECK(result.binding.u==saved.binding.u);CHECK(result.binding.v==saved.binding.v);
  GeometrySupport support;REQUIRE(backend.Support(result.binding,result.surface,support,budget,reason));CHECK(support.body==0);CHECK(support.sheet==*scope.sheet);
  CHECK(result.distance_lower<=.001);CHECK(result.distance_upper>=.001-1e-10);
  auto other_body=scope;other_body.body=100;CHECK_FALSE(backend.Project(query,other_body,result,budget,reason));
  REQUIRE(backend.Project({-.001,.5,.5},scope,result,budget,reason));
  REQUIRE(backend.Support(result.binding,result.surface,support,budget,reason));CHECK(support.sheet==*scope.sheet);
  auto feature=scope;feature.previous=fixture.geometry->EdgePoint({0,2},.5);REQUIRE(backend.Support(feature.previous,0,support,budget,reason));feature.feature=std::make_pair(support.mobility,support.feature);
  CHECK_FALSE(backend.Project(query,feature,result,budget,reason,&failure));CHECK(failure==GeometryProjectionFailure::Unavailable);CHECK(reason.find("feature")!=std::string::npos);
  REQUIRE(backend.Project(query,scope,result,budget,reason,&failure));CHECK(failure==GeometryProjectionFailure::None);CHECK(budget.geometry_failure.empty());
  auto far_budget=BackendBudget();REQUIRE(backend.Project({10.25,.5,-.001},scope,result,far_budget,reason));
  REQUIRE(backend.Support(result.binding,result.surface,support,far_budget,reason));CHECK(support.body==0);CHECK(result.evaluation.point.x<=1+1e-12);
  auto failed_budget=BackendBudget();const auto before_failure=result;const auto huge=std::numeric_limits<double>::max();
  CHECK_FALSE(backend.Project({huge,huge,huge},scope,result,failed_budget,reason));
  CHECK(failed_budget.work>0);CHECK(failed_budget.work<failed_budget.maximum_work/2);
  CHECK(result.binding.feature==before_failure.binding.feature);CHECK(result.binding.u==before_failure.binding.u);CHECK(result.binding.v==before_failure.binding.v);
  BackendFixture faceted(false,false);NativeMappedGeometryBackend3D flat(faceted.geometry,faceted.policy);auto flat_budget=BackendBudget();
  GeometryEvaluation plane;REQUIRE(flat.Evaluate(scope.previous,0,plane,flat_budget,reason));CHECK(plane.curvature1==0);CHECK(plane.curvature2==0);
  CHECK_FALSE(flat.Project(query,scope,result,flat_budget,reason));CHECK(reason.find("unavailable")!=std::string::npos);
}
TEST_CASE("Native backend region certificates and full authority survive existing persistence", "[NativeGeometryBackend3D]") {
  using namespace SU2Native3D;BackendFixture fixture;NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);auto budget=BackendBudget();std::string reason;
  const auto& f=fixture.facets[0];std::array<SurfaceBinding,3> bindings;std::array<Point,3> flat;
  for(unsigned k=0;k<3;++k){bindings[k]=fixture.geometry->Vertex(f.v[k].id);flat[k]=f.v[k].p;}
  FaceCoverage coverage;REQUIRE(fixture.geometry->ResolveSingleChart(0,bindings,coverage,budget,reason));GeometryRegionBounds bounds;
  REQUIRE(backend.RegionErrorBounds(coverage,flat,bounds,budget,reason));CHECK(bounds.maximum_error>1e-3);CHECK(bounds.bounds[0].z<0);
  GeometryEvaluation evaluation;const auto binding=fixture.geometry->FacetPoint(0,.25,.25);REQUIRE(backend.Evaluate(binding,std::nullopt,evaluation,budget,reason));CHECK(bounds.bounds[0].z<=evaluation.point.z);
  BoundaryPoints points;std::vector<SurfaceFace> surface;
  for(const auto& facet:fixture.facets){surface.push_back({{facet.v[0].id,facet.v[1].id,facet.v[2].id},facet.id});for(auto n:facet.v)points.emplace(n.id,BoundaryPoint{n,fixture.geometry->Vertex(n.id)});}
  auto parameters=std::make_shared<BoundaryParameterState>(fixture.geometry,points,surface);
  ReferenceState state{PlanarReference::WithParameters(fixture.reference,parameters),fixture.facets,{"wall"},0};
  const auto encoded=EncodeReference(state);CHECK(encoded.find("SU2_NATIVE_REFERENCE_3D 7\n")==0);const auto restored=DecodeReference(encoded);CHECK(EncodeReference(restored)==encoded);
  NativeMappedGeometryBackend3D reloaded(restored.original->Parameters()->Authority(),restored.original->Parameters()->Mobility());
  CHECK(reloaded.Identity().version==backend.Identity().version);CHECK(reloaded.Identity().association_schema==1);CHECK(reloaded.Identity().declaration!=backend.Identity().declaration);
  GeometryEvaluation again;REQUIRE(reloaded.Evaluate(binding,std::nullopt,again,budget,reason));CHECK(again.point.x==evaluation.point.x);CHECK(again.point.y==evaluation.point.y);CHECK(again.point.z==evaluation.point.z);
  auto changed=fixture.geometry->Curves();changed[0][9].z-=.01;
  auto different=std::make_shared<MappedFacetReference>(fixture.reference,fixture.geometry->Errors(),57,SIZE_MAX,false,changed);
  MobilityPolicy changed_policy;REQUIRE(different->BuildMobilityPolicy(60,{{0,2}},changed_policy,budget,reason));
  NativeMappedGeometryBackend3D changed_backend(different,changed_policy);
  CHECK(changed_backend.Identity().version==backend.Identity().version);CHECK(changed_backend.Identity().declaration!=backend.Identity().declaration);
  CHECK_FALSE(changed_backend.AssociationValid(binding,evaluation.point,reason));
  const auto saved=bounds.maximum_error;CHECK_FALSE(backend.RegionErrorBounds({},flat,bounds,budget,reason));CHECK(bounds.maximum_error==saved);
}

TEST_CASE("Native contraction policy follows physical sheets across original seams", "[NativeGeometryBackend3D][NativeGeometryContraction3D]") {
  BackendFixture fixture(true);NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);const auto& g=*fixture.geometry;
  const auto surface=g.FacetPoint(0,.25,.25),seam=g.EdgePoint({0,3},.5);
  REQUIRE(seam.dimension==1);REQUIRE(g.MobilityDimension(seam,fixture.policy)==2);
  REQUIRE(fixture.policy.sheets.at(0)==fixture.policy.sheets.at(1));
  REQUIRE(fixture.policy.sheets.at(0)!=fixture.policy.sheets.at(2));
  auto check=[&](const SurfaceBinding& removed,const SurfaceBinding& retained,bool expected) {
    auto budget=BackendBudget();std::string reason="previous failure";bool allowed=!expected;
    const bool queried=backend.ContractionAllowed(removed,retained,allowed,budget,reason);INFO(reason);REQUIRE(queried);
    CHECK(allowed==expected);CHECK(reason.empty());
  };
  check(seam,g.FacetPoint(1,.25,.25),true);
  check(surface,g.FacetPoint(1,.25,.25),true);
  // These supports are incident to the same physical sheet across the original diagonal.
  check(surface,g.EdgePoint({1,3},.5),true);
  check(surface,g.Vertex(1),true);
  check(seam,g.EdgePoint({0,2},.5),true);
  check(surface,g.FacetPoint(2,.25,.25),false);
  check(surface,g.Vertex(7),false);
  check(surface,g.FacetPoint(100,.25,.25),false);
  check(seam,g.Vertex(100),false);
  check(g.Vertex(0),surface,false);
  check(g.Vertex(0),g.Vertex(2),false);
}

TEST_CASE("Native contraction policy preserves genuine curve chains and incident corners", "[NativeGeometryBackend3D][NativeGeometryContraction3D]") {
  BackendFixture fixture(true);NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);const auto& g=*fixture.geometry;
  const auto curve=g.EdgePoint({0,2},.5);
  REQUIRE(g.MobilityDimension(curve,fixture.policy)==1);
  REQUIRE(g.MobilityDimension(g.Vertex(0),fixture.policy)==0);
  REQUIRE(g.MobilityDimension(g.Vertex(2),fixture.policy)==0);
  REQUIRE(fixture.policy.features.at(SU2Native3D::Edge{0,2})!=fixture.policy.features.at(SU2Native3D::Edge{2,3}));
  auto check=[&](const SurfaceBinding& retained,bool expected) {
    auto budget=BackendBudget();std::string reason="previous failure";bool allowed=!expected;
    const bool queried=backend.ContractionAllowed(curve,retained,allowed,budget,reason);INFO(reason);REQUIRE(queried);
    CHECK(allowed==expected);CHECK(reason.empty());
  };
  check(g.EdgePoint({0,2},.75),true);
  check(g.Vertex(0),true);check(g.Vertex(2),true);
  check(g.Vertex(7),false);
  check(g.EdgePoint({2,3},.5),false);
  check(g.FacetPoint(0,.25,.25),false);
  check(g.EdgePoint({0,3},.5),false);
  check(g.EdgePoint({100,102},.5),false);
  check(g.Vertex(100),false);
}

TEST_CASE("Native contraction query distinguishes refusal from a topology veto", "[NativeGeometryBackend3D][NativeGeometryContraction3D]") {
  BackendFixture fixture;NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);const auto& g=*fixture.geometry;
  const auto removed=g.EdgePoint({0,3},.5),retained=g.FacetPoint(1,.25,.25);
  for(bool initial:{false,true}) {
    auto exhausted=BackendBudget();exhausted.maximum_work=0;std::string reason;bool allowed=initial;
    CHECK_FALSE(backend.ContractionAllowed(removed,retained,allowed,exhausted,reason));
    CHECK(allowed==initial);CHECK_FALSE(reason.empty());
    auto budget=BackendBudget();auto stale=removed;++stale.version;reason.clear();
    CHECK_FALSE(backend.ContractionAllowed(stale,retained,allowed,budget,reason));
    CHECK(allowed==initial);CHECK_FALSE(reason.empty());
  }
}

TEST_CASE("Certified point separation conservatively screens curved boundary samples", "[NativeGeometryBackend3D]") {
  using namespace SU2Native3D;
  BackendFixture fixture;NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);
  auto budget=BackendBudget();std::string reason;GeometryEvaluation sample;
  REQUIRE(backend.Evaluate(fixture.geometry->FacetPoint(0,.25,.25),std::nullopt,sample,budget,reason));
  const auto& f=fixture.facets[0];const std::array<Point,3> flat{{f.v[0].p,f.v[1].p,f.v[2].p}};
  const std::array<Point,3> point{{sample.point,sample.point,sample.point}};
  const double distance=std::abs(sample.point.z);REQUIRE(distance>0);
  const double low=std::nextafter(distance*.25+sample.realization_error,INFINITY);
  const double high=std::nextafter(distance*2+sample.realization_error,INFINITY);
  CHECK(SourceFacesSeparated(point,flat,low));CHECK_FALSE(SourceFacesSeparated(point,flat,high));
  CHECK_FALSE(SourceFacesSeparated(point,point,low));
  const double margin=std::nextafter(distance+sample.realization_error,INFINITY);
  CHECK_FALSE(SourceFacesSeparated(point,flat,margin));
  auto near=flat;for(auto& p:near)p.z=sample.point.z;
  CHECK_FALSE(SourceFacesSeparated(point,near,low));
  const bool all_far=SourceFacesSeparated(point,flat,low) && SourceFacesSeparated(point,near,low);
  CHECK_FALSE(all_far); // A single nearby face makes the union test inconclusive.
}

TEST_CASE("Backend bounds both directions of a complete unpartitioned surface union", "[NativeGeometryBackend3D]") {
  using namespace SU2Native3D;
  BackendFixture flat(true,false),curved(false,true);std::string reason;
  auto triangles=[](const BackendFixture& fixture,Id body){std::vector<std::array<Point,3>> result;
    for(const auto& facet:fixture.facets)if((facet.id>=100)==(body==100))
      result.push_back({facet.v[0].p,facet.v[1].p,facet.v[2].p});return result;};
  auto square=triangles(flat,0);REQUIRE(square.size()==12);
  // Replace the bottom square's diagonal without changing its oriented union.
  const auto a=flat.facets[0].v[0].p,b=flat.facets[0].v[1].p,c=flat.facets[0].v[2].p,d=flat.facets[1].v[2].p;
  square[0]={a,b,d};square[1]={b,c,d};
  GeometrySupport scope;scope.body=flat.geometry->Body(0);scope.marker=0;scope.sheet=UINT64_MAX;
  NativeMappedGeometryBackend3D backend(flat.geometry,flat.policy);auto budget=BackendBudget();
  MappedFacetReference::SurfaceUnionBounds bounds;
  bool ok=backend.PatchErrorBounds(scope,square,1e-4,bounds,budget,reason);INFO(reason);REQUIRE(ok);
  CHECK(bounds.within_tolerance);CHECK_FALSE(bounds.outside_tolerance);
  CHECK(bounds.model_to_mesh<=1e-4);CHECK(bounds.mesh_to_model<=1e-4);
  CHECK(bounds.model_pieces>0);CHECK(bounds.physical_pieces>0);
  // A source enclosure may ignore an extra distant mesh face; final acceptance must detect it.
  auto extra=square;auto distant=square.front();for(auto& p:distant)p.x+=5;extra.push_back(distant);
  auto enclosure_budget=BackendBudget();
  REQUIRE(backend.PatchErrorBounds(scope,extra,1e-4,bounds,enclosure_budget,reason,GeometryErrorDirection::ModelToMesh));
  CHECK(bounds.model_to_mesh<=1e-4);CHECK(bounds.model_pieces==0);CHECK_FALSE(bounds.within_tolerance);
  auto final_budget=BackendBudget();REQUIRE(backend.PatchErrorBounds(scope,extra,1e-4,bounds,final_budget,reason));
  CHECK(bounds.outside_tolerance);CHECK_FALSE(bounds.within_tolerance);CHECK(bounds.mesh_to_model>1);
  auto missing=square;missing.erase(missing.begin());auto hole_budget=BackendBudget();
  ok=backend.PatchErrorBounds(scope,missing,1e-4,bounds,hole_budget,reason);INFO(reason);REQUIRE(ok);CHECK(bounds.outside_tolerance);CHECK_FALSE(bounds.within_tolerance);CHECK(bounds.model_to_mesh>1e-3);
  auto wrong=triangles(flat,100);auto body_budget=BackendBudget();
  ok=backend.PatchErrorBounds(scope,wrong,1e-4,bounds,body_budget,reason);INFO(reason);REQUIRE(ok);
  CHECK(bounds.outside_tolerance);CHECK_FALSE(bounds.within_tolerance);
  CHECK(bounds.model_to_mesh>1);CHECK(bounds.mesh_to_model>1);
  NativeMappedGeometryBackend3D cubic(curved.geometry,curved.policy);auto bump=triangles(curved,0);auto curved_budget=BackendBudget();
  scope.body=curved.geometry->Body(0);ok=cubic.PatchErrorBounds(scope,bump,1e-4,bounds,curved_budget,reason);INFO(reason);REQUIRE(ok);
  CHECK(bounds.outside_tolerance);CHECK_FALSE(bounds.within_tolerance);
  CHECK(bounds.model_to_mesh>.006);CHECK(bounds.mesh_to_model>0);
  MappedFacetReference::SurfaceUnionBounds sentinel;sentinel.model_to_mesh=17;sentinel.mesh_to_model=19;sentinel.model_pieces=23;sentinel.physical_pieces=29;
  auto unchanged=[&](){CHECK(sentinel.model_to_mesh==17);CHECK(sentinel.mesh_to_model==19);CHECK(sentinel.model_pieces==23);CHECK(sentinel.physical_pieces==29);};
  auto no_work=BackendBudget();no_work.maximum_work=0;
  CHECK_FALSE(cubic.PatchErrorBounds(scope,bump,1e-4,sentinel,no_work,reason));CHECK(no_work.work_exhausted);unchanged();
  auto no_storage=BackendBudget();no_storage.maximum_bytes=0;
  CHECK_FALSE(cubic.PatchErrorBounds(scope,bump,1e-4,sentinel,no_storage,reason));unchanged();
}

TEST_CASE("Prepared curved footprints jointly cover original facet seams", "[NativeGeometryBackend3D][NativeSurfaceMemo3D]") {
  BackendFixture fixture;
  // The top charts are planar cubic maps; the working diagonal crosses their original seam.
  std::vector<std::array<Point,3>> physical{{{{0,0,1},{1,0,1},{0,1,1}}},{{{1,0,1},{1,1,1},{0,1,1}}}};
  auto budget=BackendBudget();budget.maximum_work=16384;
  const auto bounds=fixture.geometry->BoundSurfaceUnion({2,3},physical,1e-4,budget);
  CHECK(bounds.within_tolerance);CHECK_FALSE(bounds.outside_tolerance);
  CHECK(bounds.model_to_mesh<=1e-4);CHECK(bounds.mesh_to_model<=1e-4);
  for(auto& triangle:physical)for(auto& p:triangle)p.z+=2e-4;
  auto outside=BackendBudget();outside.maximum_work=16384;
  const auto separated=fixture.geometry->BoundSurfaceUnion({2,3},physical,1e-4,outside);
  CHECK(separated.outside_tolerance);CHECK_FALSE(separated.within_tolerance);
}

TEST_CASE("Curved target uncertainty refines without relaxing surface tolerance", "[NativeGeometryBackend3D][NativeSurfaceMemo3D]") {
  BackendFixture fixture;
  const auto center=fixture.geometry->Realize(fixture.geometry->FacetPoint(0,1./3,1./3));
  constexpr double tolerance=1e-4;
  auto physical=[&](double gap){return std::vector<std::array<Point,3>>{{{{center.x,center.y,center.z-gap},
      {center.x+1e-6,center.y,center.z-gap},{center.x,center.y+1e-6,center.z-gap}}}};};
  // The known center witnesses the whole small triangle; it is also the cubic's minimum z.
  auto inside=BackendBudget();
  CHECK(fixture.geometry->BoundSurfaceUnion({0},physical(.99*tolerance),tolerance,inside).mesh_to_model<=tolerance);
  auto outside=BackendBudget();
  CHECK(fixture.geometry->BoundSurfaceUnion({0},physical(1.01*tolerance),tolerance,outside).mesh_to_model>tolerance);
  BackendFixture limited;auto budget=BackendBudget();budget.maximum_work=inside.work-1;
  CHECK_THROWS(limited.geometry->BoundSurfaceUnion({0},physical(.99*tolerance),tolerance,budget));
  CHECK(budget.work_exhausted);

  BackendFixture guidance;auto upper_budget=BackendBudget();
  auto triangles=physical(.99*tolerance);auto easy=physical(.9*tolerance);triangles.push_back(easy.front());
  const auto upper=guidance.geometry->BoundPhysicalSurface({0},triangles,tolerance,upper_budget);
  // This safe bound may reject a feasible edit; it never claims an outside-distance lower bound.
  CHECK(upper>tolerance);CHECK(upper>=.99*tolerance);CHECK(upper_budget.work<inside.work);
  std::reverse(triangles.begin(),triangles.end());auto reordered=BackendBudget();
  CHECK(guidance.geometry->BoundPhysicalSurface({0},triangles,tolerance,reordered)>=.99*tolerance);
}

TEST_CASE("One-sided near-tolerance magnitudes need no model refinement", "[NativeGeometryBackend3D][NativeGeometryMagnitude3D]") {
  using Purpose=MappedFacetReference::SurfaceBoundPurpose;
  constexpr double tolerance=1e-4;
  auto query=[](BackendFixture& fixture,double gap,Purpose purpose) {
    const auto center=fixture.geometry->Realize(fixture.geometry->FacetPoint(0,1./3,1./3));
    const std::array<Point,3> triangle{{{center.x,center.y,center.z-gap},
        {center.x+1e-6,center.y,center.z-gap},{center.x,center.y+1e-6,center.z-gap}}};
    auto budget=BackendBudget();
    return fixture.geometry->BoundPhysicalSurface({0},{triangle},tolerance,budget,purpose,2*tolerance);
  };
  for(auto purpose:{Purpose::ErrorMagnitude,Purpose::ErrorLimit}) {
    BackendFixture far;query(far,30*tolerance,purpose);
    const auto baseline=far.geometry->GeometryStatsSnapshot();
    REQUIRE(baseline.upper_refinements==0);
    for(double gap:{.99*tolerance,tolerance,1.01*tolerance}) {
      BackendFixture near;const auto before=near.geometry->GeometryStatsSnapshot();
      const auto value=query(near,gap,purpose);const auto after=near.geometry->GeometryStatsSnapshot();
      INFO("gap="<<gap<<" purpose="<<int(purpose));
      CHECK(after.upper_refinements==before.upper_refinements);
      CHECK(after.facet_build_work-before.facet_build_work<=baseline.facet_build_work);
      CHECK(value>=gap);CHECK(value<=gap+tolerance);
      CHECK(after.upper_calls==after.classification_calls+after.magnitude_calls+after.limit_calls);
      CHECK(after.upper_work==after.classification_work+after.magnitude_work+after.limit_work);
      if(purpose==Purpose::ErrorMagnitude)CHECK(after.magnitude_calls==1);
      else CHECK(after.limit_calls==1);
    }
  }
  std::ofstream scan("p6c_gap_scan.jsonl");REQUIRE(bool(scan));scan<<std::setprecision(17);
  for(unsigned step=170;step<=200;++step) {
    const double gap=step*.005*tolerance;
    BackendFixture fixture;const auto before=fixture.geometry->GeometryStatsSnapshot();
    const auto value=query(fixture,gap,Purpose::ErrorMagnitude);const auto after=fixture.geometry->GeometryStatsSnapshot();
    INFO("scan gap/tolerance="<<gap/tolerance);
    CHECK(after.upper_refinements==before.upper_refinements);
    CHECK(value>=gap);CHECK(value<=gap+tolerance);
    scan<<"{\"gap_over_tolerance\":"<<gap/tolerance<<",\"value_over_tolerance\":"<<value/tolerance
        <<",\"upper_refinements\":"<<after.upper_refinements-before.upper_refinements
        <<",\"upper_deferred_bounds\":"<<after.upper_deferred_bounds-before.upper_deferred_bounds<<"}\n";
  }
  REQUIRE(bool(scan));
}

TEST_CASE("Geometry magnitude bounds retain complete domains and separate classification memo", "[NativeGeometryBackend3D][NativeSurfaceMemo3D][NativeGeometryMagnitude3D]") {
  BackendFixture fixture(true), recomputed(true);
  using Purpose=MappedFacetReference::SurfaceBoundPurpose;
  const auto center=fixture.geometry->Realize(fixture.geometry->FacetPoint(0,1./3,1./3));
  constexpr double tolerance=1e-4;
  auto triangle=[&](double gap){return std::array<Point,3>{{{center.x,center.y,center.z-gap},
      {center.x+1e-6,center.y,center.z-gap},{center.x,center.y+1e-6,center.z-gap}}};};
  std::vector<std::array<Point,3>> physical{triangle(4*tolerance),triangle(30*tolerance)};
  auto fast=BackendBudget();const auto classification=fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,fast);
  const auto before=fixture.geometry->GeometryStatsSnapshot();
  auto measured=BackendBudget();const auto upper=fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,measured,Purpose::ErrorMagnitude);
  CHECK(upper>=30*tolerance);CHECK(upper<=31*tolerance+2e-6);
  auto after=fixture.geometry->GeometryStatsSnapshot();CHECK(after.memo_union_misses==before.memo_union_misses+1);
  auto warm=BackendBudget();CHECK(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,warm,Purpose::ErrorMagnitude)==upper);
  CHECK(fixture.geometry->GeometryStatsSnapshot().memo_union_hits==after.memo_union_hits+1);
  auto cold=BackendBudget();const auto oracle=recomputed.geometry->BoundPhysicalSurface({0},physical,tolerance,cold,Purpose::ErrorMagnitude);
  CHECK(oracle==Approx(upper).margin(1e-12));
  auto unchanged=BackendBudget();CHECK(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,unchanged)==classification);
  auto changed=physical;changed.front().front().z=std::nextafter(changed.front().front().z,-INFINITY);
  const auto identity_before=fixture.geometry->GeometryStatsSnapshot();auto coordinates=BackendBudget();
  CHECK(fixture.geometry->BoundPhysicalSurface({0},changed,tolerance,coordinates,Purpose::ErrorMagnitude)>=30*tolerance);
  auto tighter=BackendBudget();
  CHECK(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance/2,tighter,Purpose::ErrorMagnitude)>=30*tolerance);
  CHECK(fixture.geometry->GeometryStatsSnapshot().memo_union_misses==identity_before.memo_union_misses+2);
  std::reverse(physical.begin(),physical.end());auto reordered=BackendBudget();
  const auto reverse=fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,reordered,Purpose::ErrorMagnitude);
  CHECK(reverse>=30*tolerance);CHECK(reverse<=31*tolerance+2e-6);
  for(const auto gap:{.99*tolerance,1.01*tolerance}) {
    auto budget=BackendBudget();const auto value=fixture.geometry->BoundPhysicalSurface({0},{triangle(gap)},tolerance,budget,Purpose::ErrorMagnitude);
    CHECK(value>=gap);CHECK(value-gap<=tolerance);
  }
  auto different_body=BackendBudget();
  CHECK(fixture.geometry->BoundPhysicalSurface({100},{triangle(4*tolerance)},tolerance,different_body,Purpose::ErrorMagnitude)>9);
  auto exhausted=BackendBudget();exhausted.maximum_work=0;
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,exhausted,Purpose::ErrorMagnitude));
  CHECK(exhausted.work_exhausted);CHECK(exhausted.caller_bytes==0);
  auto storage=BackendBudget();storage.maximum_bytes=1;
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,storage,Purpose::ErrorMagnitude));
  CHECK(storage.caller_bytes==0);
  auto expired=BackendBudget();expired.within_time=[] {return false;};
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface({0},physical,tolerance,expired,Purpose::ErrorMagnitude));
  CHECK(expired.time_exhausted);
}

TEST_CASE("Physical surface bounds reuse only identical immutable queries", "[NativeGeometryBackend3D][NativeSurfaceMemo3D]") {
  BackendFixture fixture(true,true);const auto& f=fixture.facets.front();
  const std::vector<SU2Native3D::Id> facets{0,1};
  const std::vector<std::array<Point,3>> physical{{{f.v[0].p,f.v[1].p,f.v[2].p}}};
  auto budget=BackendBudget();const auto bound=fixture.geometry->BoundPhysicalSurface(facets,physical,.01,budget);
  REQUIRE(std::isfinite(bound));REQUIRE(bound<=.01);REQUIRE(budget.work>0);
  const auto work=budget.work;const auto query_work=3+facets.size()+9*physical.size()+9;
  budget.maximum_work=work+query_work;
  CHECK(fixture.geometry->BoundPhysicalSurface(facets,physical,.01,budget)==bound);
  CHECK(budget.work==work+query_work);CHECK_FALSE(budget.work_exhausted);
  auto none=budget;CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,physical,.01,none));CHECK(none.work_exhausted);
  budget.maximum_work+=query_work;
  auto sticky=budget;sticky.work_exhausted=true;
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,physical,.01,sticky));CHECK(sticky.work==budget.work);
  auto exceeded=budget;exceeded.work=exceeded.maximum_work+1;
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,physical,.01,exceeded));CHECK(exceeded.work_exhausted);
  auto changed=physical;changed[0][0].x=std::nextafter(changed[0][0].x,-INFINITY);
  auto coordinates=budget;CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,changed,.01,coordinates));CHECK(coordinates.work_exhausted);
  auto tolerance=budget;CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,physical,.02,tolerance));CHECK(tolerance.work_exhausted);
  auto support=budget;CHECK_THROWS(fixture.geometry->BoundPhysicalSurface({0},physical,.01,support));CHECK(support.work_exhausted);
  auto body=budget;CHECK_THROWS(fixture.geometry->BoundPhysicalSurface({100,101},physical,.01,body));CHECK(body.work_exhausted);
  auto storage=budget;storage.maximum_bytes=0;
  CHECK_THROWS(fixture.geometry->BoundPhysicalSurface(facets,physical,.01,storage));
  auto fresh=BackendBudget();CHECK(fixture.geometry->BoundPhysicalSurface({100,101},physical,.01,fresh)>9);
}

TEST_CASE("Prepared surface geometry is reused across distinct physical queries", "[NativeGeometryBackend3D][NativeSurfaceMemo3D]") {
  BackendFixture warm, fresh, overlapping, different_tolerance, tighter_tolerance;
  const auto& f=warm.facets.front();
  const std::vector<std::array<Point,3>> physical{{{f.v[0].p,f.v[1].p,f.v[2].p}}};
  auto shifted=physical;for(auto& point:shifted[0])point.z+=.001;
  auto warmup=BackendBudget();warm.geometry->BoundPhysicalSurface({0,1},physical,.01,warmup);
  auto reused=BackendBudget(), cold=BackendBudget();
  const auto actual=warm.geometry->BoundPhysicalSurface({0,1},shifted,.01,reused);
  const auto expected=fresh.geometry->BoundPhysicalSurface({0,1},shifted,.01,cold);
  CHECK(actual==expected);CHECK(reused.work<cold.work);

  auto other=physical;for(auto& point:other[0])point.z+=.002;
  auto reused_overlap=BackendBudget(), cold_overlap=BackendBudget();
  const auto actual_overlap=warm.geometry->BoundPhysicalSurface({0,1,2},other,.01,reused_overlap);
  const auto expected_overlap=overlapping.geometry->BoundPhysicalSurface({0,1,2},other,.01,cold_overlap);
  CHECK(actual_overlap==expected_overlap);CHECK(reused_overlap.work<cold_overlap.work);

  auto reused_tolerance=BackendBudget(), cold_tolerance=BackendBudget();
  const auto actual_tolerance=warm.geometry->BoundPhysicalSurface({0,1},shifted,.02,reused_tolerance);
  const auto expected_tolerance=different_tolerance.geometry->BoundPhysicalSurface({0,1},shifted,.02,cold_tolerance);
  CHECK(actual_tolerance==expected_tolerance);

  auto tight=physical;for(auto& point:tight[0])point.z-=.001;
  auto reused_tight=BackendBudget(), cold_tight=BackendBudget();
  const auto actual_tight=warm.geometry->BoundPhysicalSurface({0,1},tight,.005,reused_tight);
  const auto expected_tight=tighter_tolerance.geometry->BoundPhysicalSurface({0,1},tight,.005,cold_tight);
  CHECK(actual_tight==expected_tight);
}

TEST_CASE("Hot surface-union memo entries survive direct-query churn", "[NativeGeometryBackend3D][NativeSurfaceMemo3D][NativeFaceMemo3D]") {
  BackendFixture fixture;const auto& geometry=*fixture.geometry;
  std::vector<Id> facets;std::vector<std::array<Point,3>> physical;
  for(const auto& face:fixture.facets) {
    facets.push_back(face.id);physical.push_back({face.v[0].p,face.v[1].p,face.v[2].p});
  }
  const double tolerance=1e-4;
  auto hot_budget=BackendBudget();const auto hot=geometry.BoundPhysicalSurface(facets,physical,tolerance,hot_budget);
  for(unsigned refresh=0;refresh<8;++refresh) {
    auto budget=BackendBudget();CHECK(geometry.BoundPhysicalSurface(facets,physical,tolerance,budget)==hot);
  }
  const auto warm=geometry.GeometryStatsSnapshot();REQUIRE(warm.memo_union_misses==1);

  // Distinct exact direct keys compete for the same fixed memo. Keep refreshing the costly
  // union answer while cold, single-facet cubic errors enter; no wall-clock claim is needed.
  const Id facet=fixture.facets[10].id;
  bool direct_finite=true;
  for(unsigned i=0;i<20000;++i) {
    const double u=.05+double(i)*1e-5;
    const std::array<SurfaceBinding,3> bindings{{geometry.FacetPoint(facet,u,.15),
        geometry.FacetPoint(facet,.3,.2),geometry.FacetPoint(facet,.2,.35)}};
    const std::array<Point,3> realized{{geometry.Realize(bindings[0]),geometry.Realize(bindings[1]),geometry.Realize(bindings[2])}};
    direct_finite &= std::isfinite(geometry.SurfaceError(facet,bindings,realized));
    if(i%1024==1023) {
      auto refresh=BackendBudget();CHECK(geometry.BoundPhysicalSurface(facets,physical,tolerance,refresh)==hot);
    }
  }
  CHECK(direct_finite);
  const auto churn=geometry.GeometryStatsSnapshot();
  CHECK(churn.memo_direct_misses>=20000);CHECK(churn.memo_union_hits>=8);
  CHECK(churn.memo_union_misses==1);CHECK(churn.upper_work==warm.upper_work);
  CHECK(churn.memo_evictions>0);CHECK(churn.memo_evicted_bytes>0);
  CHECK(churn.memo_maintenance_work>0);
  CHECK(churn.memo_direct_entries>0);CHECK(churn.memo_union_entries>0);
  CHECK(churn.memo_bytes<=churn.memo_limit);CHECK(churn.memo_limit>0);

  MappedFacetReference uncached(fixture.reference,geometry.Errors(),57,SIZE_MAX,false,geometry.Curves(),0);
  auto oracle_budget=BackendBudget();const auto oracle=uncached.BoundPhysicalSurface(facets,physical,tolerance,oracle_budget);
  CHECK(hot==oracle);
  const auto retained=geometry.GeometryStatsSnapshot(true);
  CHECK(retained.memo_union_entries>0);CHECK(retained.memo_bytes<=retained.memo_limit);
  const auto reset=geometry.GeometryStatsSnapshot();
  CHECK(reset.memo_direct_hits==0);CHECK(reset.memo_direct_misses==0);CHECK(reset.memo_union_hits==0);
  CHECK(reset.memo_union_misses==0);CHECK(reset.memo_evictions==0);CHECK(reset.memo_bytes==retained.memo_bytes);
  CHECK(reset.memo_direct_entries==retained.memo_direct_entries);CHECK(reset.memo_union_entries==retained.memo_union_entries);
  const auto upper_work=reset.upper_work;auto retained_budget=BackendBudget();
  CHECK(geometry.BoundPhysicalSurface(facets,physical,tolerance,retained_budget)==oracle);
  const auto after_hit=geometry.GeometryStatsSnapshot();
  CHECK(after_hit.memo_union_hits==1);CHECK(after_hit.upper_work==upper_work);

  // Direct SurfaceError hits require exact associations and coordinates. The altered
  // association and perturbed realized coordinate are both finite valid query inputs.
  const std::array<SurfaceBinding,3> face_bindings{{geometry.FacetPoint(facet,.2,.2),
      geometry.FacetPoint(facet,.25,.2),geometry.FacetPoint(facet,.2,.25)}};
  const std::array<Point,3> face_points{{geometry.Realize(face_bindings[0]),geometry.Realize(face_bindings[1]),geometry.Realize(face_bindings[2])}};
  const auto first_error=geometry.SurfaceError(facet,face_bindings,face_points);
  CHECK(first_error==uncached.SurfaceError(facet,face_bindings,face_points));
  CHECK(geometry.SurfaceError(facet,face_bindings,face_points)==first_error);
  auto changed_association=face_bindings;changed_association[0]=geometry.FacetPoint(facet,.22,.2);
  auto changed_association_points=face_points;changed_association_points[0]=geometry.Realize(changed_association[0]);
  const auto associated_error=geometry.SurfaceError(facet,changed_association,changed_association_points);
  CHECK(std::isfinite(associated_error));CHECK(associated_error==uncached.SurfaceError(facet,changed_association,changed_association_points));
  auto changed_points=face_points;changed_points[0].x=std::nextafter(changed_points[0].x,INFINITY);
  const auto perturbed_error=geometry.SurfaceError(facet,face_bindings,changed_points);
  CHECK(std::isfinite(perturbed_error));CHECK(perturbed_error==uncached.SurfaceError(facet,face_bindings,changed_points));
  CHECK(geometry.SurfaceError(facet,face_bindings,changed_points)==perturbed_error);
  const auto direct=geometry.GeometryStatsSnapshot();
  CHECK(direct.memo_direct_hits>=2);CHECK(direct.memo_direct_misses>=3);
}

TEST_CASE("Surface union bounds span a noncoplanar triangulated graph without filling holes", "[NativeGeometryBackend3D]") {
  const bool shear=GENERATE(false,true);BackendFixture fixture(false,true,shear);
  std::vector<std::array<Point,3>> physical;
  constexpr unsigned n=8;
  for(Id facet:{Id(0),Id(1)}) {
    auto point=[&](unsigned u,unsigned v){
      const auto& f=fixture.reference->Get(facet);const std::array<unsigned,3> weights{n-u-v,u,v};
      std::vector<unsigned> nonzero;for(unsigned k=0;k<3;++k)if(weights[k])nonzero.push_back(k);
      if(nonzero.size()==1)return fixture.geometry->Realize(fixture.geometry->Vertex(f.v[nonzero[0]].id));
      if(nonzero.size()==2){unsigned a=nonzero[0],b=nonzero[1];if(f.v[a].id>f.v[b].id)std::swap(a,b);
        return fixture.geometry->Realize(fixture.geometry->EdgePoint({f.v[a].id,f.v[b].id},double(weights[b])/n));}
      return fixture.geometry->Realize(fixture.geometry->FacetPoint(facet,double(u)/n,double(v)/n));};
    for(unsigned u=0;u<n;++u)for(unsigned v=0;v<n-u;++v) {
      physical.push_back({point(u,v),point(u+1,v),point(u,v+1)});
      if(u+v+2<=n)physical.push_back({point(u+1,v),point(u+1,v+1),point(u,v+1)});
    }
  }
  SECTION("complete graph") {
    auto budget=BackendBudget();budget.maximum_work=size_t(1)<<20;
    const auto bounds=fixture.geometry->BoundSurfaceUnion({0,1},physical,.001,budget);
    CHECK(bounds.within_tolerance);CHECK_FALSE(bounds.outside_tolerance);
    CHECK(bounds.model_to_mesh<=.001);CHECK(bounds.mesh_to_model<=.001);
  }
  SECTION("missing physical coverage") {
    physical.erase(physical.begin()+23);auto budget=BackendBudget();
    const auto bounds=fixture.geometry->BoundSurfaceUnion({0,1},physical,.001,budget);
    CHECK(bounds.outside_tolerance);CHECK_FALSE(bounds.within_tolerance);CHECK(bounds.model_to_mesh>.001);
  }
}

TEST_CASE("Finite triangular graph envelopes bound the whole source face", "[NativeGeometryBackend3D][NativeSurfaceEnvelope3D]") {
  using namespace SU2Native3D;
  const unsigned axis=GENERATE(0u,1u,2u);const bool reverse=GENERATE(false,true);
  auto transform=[&](Point p){std::array<double,3> v{{p.x,p.y,p.z}};return Point{v[axis],v[(axis+1)%3],v[(axis+2)%3]};};
  std::array<Node,7> nodes{{{0,{0,0,0}},{1,{1,0,0}},{2,{0,1,0}},{3,{0,0,1}},
      {4,{.5,0,0}},{5,{.5,.5,0}},{6,{0,.5,0}}}};
  for(auto& n:nodes)n.p=transform(n.p);
  // Split all incident side edges too: a closed shell, with a finite triangular bottom graph.
  const std::array<Face,10> topology{{{0,6,4},{4,6,5},{4,5,1},{6,2,5},
      {0,4,3},{4,1,3},{1,5,3},{5,2,3},{2,6,3},{6,0,3}}};
  std::vector<Facet> facets;for(const auto& f:topology)facets.push_back({Id(facets.size()),0,{nodes[f[0]],nodes[f[1]],nodes[f[2]]}});
  auto reference=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;
  MappedFacetReference::CurvedNets nets;
  const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  for(const auto& f:facets) {
    errors.emplace(f.id,1e-12);
    for(unsigned q=0;q<10;++q) {
      Point p{};for(unsigned k=0;k<3;++k){p.x+=powers[q][k]*f.v[k].p.x/3;p.y+=powers[q][k]*f.v[k].p.y/3;p.z+=powers[q][k]*f.v[k].p.z/3;}nets[f.id][q]=p;
    }
  }
  MappedFacetReference cached(reference,errors,1,SIZE_MAX,false,nets),uncached(reference,errors,1,SIZE_MAX,false,nets,0);
  constexpr double tolerance=1e-4;
  for(double gap:{.26*tolerance,.5*tolerance,.75*tolerance,.99*tolerance,1.01*tolerance}) {
    std::array<Point,3> triangle{{transform({0,0,-gap}),transform({1,0,-gap}),transform({0,1,-gap})}};
    if(reverse)std::swap(triangle[1],triangle[2]);
    const std::vector<std::array<Point,3>> physical{triangle};
    auto a=BackendBudget(),b=a,c=a;
    const auto answer=cached.BoundPhysicalSurface({0,1,2,3},physical,tolerance,a);
    CHECK(answer>=gap);CHECK((answer<=tolerance)==(gap<tolerance));
    CHECK(cached.BoundPhysicalSurface({0,1,2,3},physical,tolerance,b)==answer);
    CHECK(uncached.BoundPhysicalSurface({0,1,2,3},physical,tolerance,c)==answer);
    // The second source has the same footprint but a different lift inside one query.
    auto raised=triangle;const auto offset=transform({0,0,-2*tolerance});
    for(auto& p:raised){p.x+=offset.x;p.y+=offset.y;p.z+=offset.z;}
    const std::vector<std::array<Point,3>> mixed{triangle,raised};auto fresh=BackendBudget(),oracle=fresh;
    const auto shifted=cached.BoundPhysicalSurface({0,1,2,3},mixed,tolerance,fresh);
    CHECK(shifted>tolerance);CHECK(shifted>=gap+2*tolerance);
    CHECK(uncached.BoundPhysicalSurface({0,1,2,3},mixed,tolerance,oracle)==shifted);
    CHECK(fresh.caller_bytes==0);CHECK(fresh.peak_bytes<=fresh.maximum_bytes);
    auto changed=mixed;const auto small=transform({0,0,-.125*tolerance});
    for(auto& p:changed.front()){p.x+=small.x;p.y+=small.y;p.z+=small.z;}
    // Warm this exact prepared scope without populating the upper-query result memo.
    auto prepare=BackendBudget();cached.BoundSurfaceUnion({0,1,2,3},changed,tolerance,prepare);
    auto fallback=BackendBudget(),recompute=fallback;fallback.maximum_bytes=16384;fallback.caller_bytes=123;
    CHECK(cached.BoundPhysicalSurface({0,1,2,3},changed,tolerance,fallback)==
          uncached.BoundPhysicalSurface({0,1,2,3},changed,tolerance,recompute));
    CHECK(fallback.caller_bytes==123);CHECK_FALSE(fallback.work_exhausted);
    CHECK(fallback.peak_bytes<=fallback.maximum_bytes);
    auto limited=BackendBudget();limited.maximum_work=0;
    CHECK_THROWS(cached.BoundPhysicalSurface({0,1,2,3},physical,tolerance,limited));CHECK(limited.work_exhausted);
    auto storage=BackendBudget();storage.maximum_bytes=1;
    CHECK_THROWS(cached.BoundPhysicalSurface({0,1,2,3},physical,tolerance,storage));
    auto missing=BackendBudget();CHECK(cached.BoundPhysicalSurface({0,1,2},physical,tolerance,missing)>tolerance);
  }
}

TEST_CASE("Physical source tubes preserve conservative shell checks without face correspondence", "[NativeGeometryBackend3D][NativeJointAffineSource3D]") {
  using namespace SU2Native3D;
  const std::array<Point,3> triangle{{{0,0,0},{1,0,0},{0,1,0}}};
  const auto tube=MappedFacetReference::SourcePatch::Tube(triangle,.01);
  const auto box=tube.Bounds();CHECK(box[0].z<=-.01);CHECK(box[1].z>=.01);
  CHECK(tube.OutwardDisplacement()>=.01);uint64_t work=0;
  auto outer=triangle;for(auto& p:outer)p.z=.02;
  CHECK(tube.Separated(outer,work,10000));
  for(auto& p:outer)p.z=.005;
  CHECK_FALSE(tube.Separated(outer,work,10000));
  CHECK_THROWS(MappedFacetReference::SourcePatch::Tube(triangle,-.01));
  CHECK_THROWS(MappedFacetReference::SourcePatch::Tube({triangle[0],triangle[0],triangle[2]},.01));
}

TEST_CASE("Fresh entity face bounds preserve correspondence and coordinate invalidation", "[NativeGeometryBackend3D][NativeFacewiseCertificate3D]") {
  using namespace SU2Native3D;BackendFixture fixture(GENERATE(false,true));auto budget=BackendBudget();
  BoundaryPoints points;std::vector<SurfaceFace> skin;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});
    for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,fixture.geometry->Vertex(n.id)});}
  auto legacy=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin,1,SIZE_MAX,0,BoundaryCoverage{},fixture.policy,&budget);
  auto entity=legacy->WithEntityGeometry(.01,budget);
  auto reference=PlanarReference::WithParameters(fixture.reference,entity)->WithAtlasReservation(budget);
  const auto& face=fixture.facets.front();std::array<Point,3> actual;std::array<SurfaceBinding,3> binding;
  for(unsigned k=0;k<3;++k){actual[k]=face.v[k].p;binding[k]=fixture.geometry->Vertex(face.v[k].id);}
  const auto bound=entity->EntityFaceError(face.id, binding, actual, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude());
  CHECK(bound<=.01);CHECK(bound==reference->SurfaceError(face.id,actual));
  auto moved=actual;moved[0].z+=.05;
  CHECK(entity->EntityFaceError(face.id, binding, moved, nullptr, SU2NativeGeometry::SurfaceQueryNeed::Magnitude())==fixture.geometry->SurfaceError(face.id,binding,moved));
  const auto before=fixture.geometry->GeometryStatsSnapshot();
  const auto outside=entity->EntityFaceError(face.id, binding, moved, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude());
  CHECK(outside>.02);
  CHECK(fixture.geometry->GeometryStatsSnapshot().upper_calls==before.upper_calls+2);
  CHECK(entity->EntityFaceError(face.id, binding, moved, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude())==outside);
  auto strict=BackendBudget();
  fixture.geometry->BoundPhysicalSurface({face.id},{moved},.01,strict);
  auto limited=BackendBudget();limited.maximum_work=strict.work;
  CHECK_THROWS(entity->EntityFaceError(face.id, binding, moved, &limited, SU2NativeGeometry::SurfaceQueryNeed::Magnitude()));CHECK(limited.work_exhausted);
  CHECK(entity->EntityFaceError(face.id, binding, moved, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude())==outside);
  CHECK(entity->EntityFaceError(face.id, binding, actual, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude())==bound);
  for(const auto& row:entity->GeometryCertificates(budget,true)) {
    CHECK(row.second.within_tolerance);CHECK(row.second.mesh_to_model<=.01);
    CHECK(row.second.model_pieces==0);CHECK(row.second.physical_pieces>0);
  }
  auto exhausted=BackendBudget();exhausted.maximum_bytes=1;
  CHECK_THROWS(entity->GeometryCertificates(exhausted,true));
  auto no_work=BackendBudget();no_work.maximum_work=0;
  CHECK_THROWS(entity->GeometryCertificates(no_work,true));CHECK(no_work.work_exhausted);
}

TEST_CASE("Entity face query needs preserve classification and limit decisions across memo order", "[NativeGeometryBackend3D][NativeFaceQueryNeed3D]") {
  using namespace SU2Native3D;
  constexpr double tolerance=.01, cutoff=.01;
  auto prepare=[](BackendFixture& fixture,AtlasBudget& budget,const Facet*& face,
                  std::array<SurfaceBinding,3>& binding,std::array<Point,3>& actual) {
    BoundaryPoints points;std::vector<SurfaceFace> skin;
    for(const auto& f:fixture.facets) {
      skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});
      for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,fixture.geometry->Vertex(n.id)});
    }
    auto legacy=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin,1,SIZE_MAX,0,
        BoundaryCoverage{},fixture.policy,&budget);
    auto entity=legacy->WithEntityGeometry(tolerance,budget);
    face=&fixture.facets.front();
    for(unsigned k=0;k<3;++k) {
      actual[k]=face->v[k].p;binding[k]=fixture.geometry->Vertex(face->v[k].id);
    }
    return entity;
  };
  for(double gap:{0.,.0101,.125}) {
    BackendFixture limit_first_fixture(false,true);auto limit_first_budget=BackendBudget();
    const Facet* limit_first_face=nullptr;std::array<SurfaceBinding,3> limit_first_binding{};std::array<Point,3> limit_first_points{};
    auto limit_first_entity=prepare(limit_first_fixture,limit_first_budget,limit_first_face,limit_first_binding,limit_first_points);
    for(auto& point:limit_first_points)point.z+=gap;
    const auto limit_first=limit_first_entity->EntityFaceError(limit_first_face->id,limit_first_binding,
        limit_first_points,&limit_first_budget,SurfaceQueryNeed::Limit(cutoff));
    const auto magnitude_after_limit=limit_first_entity->EntityFaceError(limit_first_face->id,limit_first_binding,
        limit_first_points,&limit_first_budget,SurfaceQueryNeed::Magnitude());
    const auto classified=limit_first_entity->EntityFaceError(limit_first_face->id,limit_first_binding,
        limit_first_points,&limit_first_budget,SurfaceQueryNeed::Classify());
    CHECK((limit_first>cutoff)==(magnitude_after_limit>cutoff));
    CHECK((classified<=tolerance)==(magnitude_after_limit<=tolerance));
    if(classified<=tolerance) {
      CHECK(limit_first==classified);CHECK(magnitude_after_limit==classified);
    } else {
      CHECK(limit_first>tolerance);CHECK(magnitude_after_limit>tolerance);
    }
    CHECK(std::isfinite(limit_first));CHECK(std::isfinite(magnitude_after_limit));

    BackendFixture magnitude_first_fixture(false,true);auto magnitude_first_budget=BackendBudget();
    const Facet* magnitude_first_face=nullptr;std::array<SurfaceBinding,3> magnitude_first_binding{};std::array<Point,3> magnitude_first_points{};
    auto magnitude_first_entity=prepare(magnitude_first_fixture,magnitude_first_budget,magnitude_first_face,
        magnitude_first_binding,magnitude_first_points);
    for(auto& point:magnitude_first_points)point.z+=gap;
    const auto magnitude_first=magnitude_first_entity->EntityFaceError(magnitude_first_face->id,magnitude_first_binding,
        magnitude_first_points,&magnitude_first_budget,SurfaceQueryNeed::Magnitude());
    const auto limit_after_magnitude=magnitude_first_entity->EntityFaceError(magnitude_first_face->id,magnitude_first_binding,
        magnitude_first_points,&magnitude_first_budget,SurfaceQueryNeed::Limit(cutoff));
    CHECK((limit_after_magnitude>cutoff)==(magnitude_first>cutoff));
    CHECK(magnitude_after_limit==magnitude_first);
    CHECK(std::isfinite(limit_after_magnitude));
    CHECK_THROWS(magnitude_first_entity->EntityFaceError(magnitude_first_face->id,magnitude_first_binding,
        magnitude_first_points,&magnitude_first_budget,SurfaceQueryNeed::Limit(.005)));
    CHECK_THROWS(magnitude_first_entity->EntityFaceError(magnitude_first_face->id,magnitude_first_binding,
        magnitude_first_points,&magnitude_first_budget,SurfaceQueryNeed::Limit(INFINITY)));
  }
}

TEST_CASE("Entity geometry preserves feature contracts through reference and payload roundtrips", "[NativeGeometryBackend3D]") {
  using namespace SU2Native3D;BackendFixture fixture;auto budget=BackendBudget();std::string reason;
  BoundaryPoints points;std::vector<SurfaceFace> skin;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,fixture.geometry->Vertex(n.id)});}
  auto legacy=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin,1,SIZE_MAX,0,BoundaryCoverage{},fixture.policy,&budget);
  // Fixture tolerance admits this .03-control bump; it does not qualify a .001 workflow.
  auto entity=legacy->WithEntityGeometry(.01,budget);REQUIRE(entity->EntityGeometry());CHECK(entity->GeometryTolerance()==.01);
  CHECK(entity->Coverage().faces.empty());CHECK(entity->Coverage().traces.size()==fixture.policy.features.size());
  for(const auto& row:entity->GeometryCertificates(budget)){CHECK(row.second.model_to_mesh<=.01);CHECK_FALSE(row.second.within_tolerance);}
  for(const auto& row:entity->GeometryCertificates(budget,true)){CHECK(row.second.within_tolerance);CHECK(row.second.mesh_to_model<=.01);}
  ReferenceState state{PlanarReference::WithParameters(fixture.reference,entity),fixture.facets,{"wall"},0};
  Patch support;support.surface=skin;support.parameters=points;
  auto insertion=state.original->PrivateParameters(support,&budget);
  const auto inserted=insertion->BindNewPoint({1000,{.25,.5,0}},{0});
  CHECK(inserted.p.z<0);REQUIRE(insertion->Parameter(inserted.p));
  CHECK(fixture.geometry->Admissible(insertion->Parameter(inserted.p)->binding,inserted.p));
  CHECK(state.original->Parameter(inserted.p)==nullptr);
  auto guidance=state.original->WithAtlasReservation(budget);
  const std::array<Point,3> diagonal{{points.at(0).node.p,points.at(2).node.p,points.at(1).node.p}};
  REQUIRE_FALSE(fixture.geometry->Supports(0,fixture.geometry->Vertex(1)));
  const auto before_guidance=budget.work;
  const auto deviation=guidance->SurfaceDeviation(0, diagonal, SU2NativeGeometry::SurfaceQueryNeed::Magnitude(), true);
  CHECK(std::isfinite(deviation));CHECK(deviation>0);CHECK(deviation<.1);
  CHECK(budget.work>before_guidance);
  CHECK(entity->Snapshot()==guidance->Parameters()->Snapshot());
  const auto encoded=EncodeReference(state);REQUIRE(encoded.find("SU2_NATIVE_REFERENCE_3D 9\n")==0);
  const auto decoded=DecodeReference(encoded);REQUIRE(decoded.original->Parameters());
  CHECK(decoded.original->Parameters()->Snapshot()==entity->Snapshot());CHECK(decoded.original->Parameters()->GeometryTolerance()==.01);
  const auto payload=entity->Payload();auto restored=BoundaryParameterState::FromPayload(fixture.geometry,payload);
  CHECK(restored->Snapshot()==entity->Snapshot());
  std::map<Id,Id> numbering;for(const auto& row:entity->Records())numbering.emplace(row.first,1000+entity->Records().size()-1-row.first);
  auto rebound=entity->Rebind(numbering);CHECK(rebound->EntityGeometry());CHECK(rebound->GeometryTolerance()==.01);
  for(const auto& row:entity->Records()){const auto* after=rebound->Find(numbering.at(row.first));REQUIRE(after);
    CHECK(after->node.p.x==row.second.point.node.p.x);CHECK(after->node.p.y==row.second.point.node.p.y);CHECK(after->node.p.z==row.second.point.node.p.z);}
  CHECK(rebound->Coverage().traces.size()==entity->Coverage().traces.size());
  for(const auto& row:entity->Surface()){std::array<Point,3> original{},renumbered{};
    for(unsigned k=0;k<3;++k){original[k]=entity->Find(row.second.v[k])->node.p;renumbered[k]=rebound->Find(numbering.at(row.second.v[k]))->node.p;}
    const auto a=MappedFacetReference::SourcePatch::Tube(original,.01).Bounds(),b=MappedFacetReference::SourcePatch::Tube(renumbered,.01).Bounds();
    for(unsigned k=0;k<2;++k){CHECK(a[k].x==b[k].x);CHECK(a[k].y==b[k].y);CHECK(a[k].z==b[k].z);}}
  for(const auto& row:rebound->GeometryCertificates(budget,true)){CHECK(row.second.model_to_mesh<=.01);CHECK(row.second.mesh_to_model<=.01);CHECK(row.second.within_tolerance);}
  auto missing=entity->Coverage();REQUIRE_FALSE(missing.traces.empty());missing.traces.erase(missing.traces.begin());
  CHECK_THROWS(BoundaryParameterState(fixture.geometry,points,skin,1,SIZE_MAX,0,missing,fixture.policy,&budget,.01));
  auto noncanonical=entity->Coverage();auto& trace=noncanonical.traces.begin()->second;REQUIRE(trace.pieces.size()==1);
  auto first=trace.pieces.front(),second=first;ExactRatio two,half;REQUIRE(ExactInteger(2,two,budget,reason));REQUIRE(ExactBinary64(.5,half,budget,reason));
  auto middle=[&](const ExactRatio& a,const ExactRatio& b){ExactRatio sum,out;REQUIRE(ExactAdd(a,b,sum,budget,reason));REQUIRE(ExactDivide(sum,two,out,budget,reason));return out;};
  ExactBary midpoint{middle(first.first.u,first.last.u),middle(first.first.v,first.last.v)};
  first.last=midpoint;first.end=half;second.first=midpoint;trace.pieces={first,second};
  CHECK_THROWS(BoundaryParameterState(fixture.geometry,points,skin,1,SIZE_MAX,0,noncanonical,fixture.policy,&budget,.01));
}
TEST_CASE("Native curved projection restricts closest surface and reports attempted work", "[NativeGeometryBackend3D]") {
  BackendFixture fixture;
  const Point query{.25, .25, 1.1};
  const auto unrestricted = fixture.geometry->ClosestCurved(0, query, 1e-6, 16384);
  CHECK(unrestricted.facet != 0);
  size_t work = 0;
  const auto only_bottom = [](Id facet) { return facet == 0; };
  const auto restricted = fixture.geometry->ClosestCurved(0, query, 1e-6, 16384, SIZE_MAX, only_bottom, &work);
  CHECK(restricted.facet == 0);
  CHECK(restricted.lower > unrestricted.upper);
  CHECK(work == restricted.work);
  work = 99;
  CHECK_THROWS(fixture.geometry->ClosestCurved(0, query, 1e-6, 1, SIZE_MAX, only_bottom, &work));
  CHECK(work == 1);
  work = 99;
  CHECK_THROWS(fixture.geometry->ClosestCurved(0, query, 1e-6, 16384, SIZE_MAX,
                                               [](Id) { return false; }, &work));
  CHECK(work == 0);
}

TEST_CASE("Numerical model projection reuses fixed cubic nets with bounded work", "[NativeGeometryBackend3D]") {
  BackendFixture fixture;NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);std::string reason;
  GeometryProjectionScope scope;scope.body=0;scope.hint=0;scope.previous=fixture.geometry->FacetPoint(0,.25,.25);
  scope.sheet=fixture.policy.sheets.at(0);scope.absolute_error=1e-8;
  auto initial=BackendBudget();GeometryEvaluation source;
  REQUIRE(backend.Evaluate(scope.previous,0,source,initial,reason));
  for(double offset:{.001,.002,.003}) {
    const Point query{source.point.x+offset*source.normal.x,source.point.y+offset*source.normal.y,source.point.z+offset*source.normal.z};
    auto budget=BackendBudget();budget.maximum_work=4096;GeometryProjection foot;
    const bool projected=backend.Project(query,scope,foot,budget,reason);INFO(reason);REQUIRE(projected);
    CHECK(budget.work<budget.maximum_work);CHECK(foot.distance_lower==0);
    const auto certified=fixture.geometry->ClosestCurved(0,query,1e-8,16384);
    CHECK(foot.distance_upper>=certified.lower);CHECK(foot.distance_upper<=certified.upper+1e-7);
    REQUIRE(backend.AssociationValid(foot.binding,foot.evaluation.point,reason));
    const auto held=foot;auto limited=BackendBudget();limited.maximum_work=8;
    CHECK_FALSE(backend.Project(query,scope,foot,limited,reason));CHECK(limited.work_exhausted);
    CHECK(foot.binding.feature==held.binding.feature);CHECK(foot.binding.u==held.binding.u);CHECK(foot.binding.v==held.binding.v);
  }
}

TEST_CASE("Model projection accepts a stationary shared-edge foot under roundoff", "[NativeGeometryBackend3D]") {
  using namespace SU2NativeCurved;
  BackendFixture fixture(false,true,true);NativeMappedGeometryBackend3D backend(fixture.geometry,fixture.policy);
  const Point query{0,.80499999999999994,.5};const Vec<3> target{query.x,query.y,query.z};std::string reason;
  for(Id hint:{Id(4),Id(5)}) {
    std::array<Vec<3>,10> net;const auto& source=fixture.geometry->Curves().at(hint);
    for(unsigned k=0;k<10;++k)net[k]={source[k].x,source[k].y,source[k].z};
    double u=0,v=0;SU2NativeCurved::detail::ClosestOnTriangle(target,net[0],net[1],net[2],u,v);
    auto evaluate=[&](double a,double b){return SU2NativeCurved::detail::TrianglePatch(net,1-a-b,a,b);};
    auto derivatives=[&](double a,double b,Vec<3>& first,Vec<3>& second){SU2NativeCurved::detail::TriangleDerivatives(net,a,b,first,second);};
    REQUIRE(SU2NativeCurved::detail::MinimizeTriangle(target,u,v,evaluate,derivatives));
    CHECK(Norm<3>(Sub<3>(evaluate(u,v),target))<1e-12);
    GeometryProjectionScope scope;scope.body=0;scope.hint=hint;scope.previous=fixture.geometry->FacetPoint(hint,.25,.25);
    scope.sheet=fixture.policy.sheets.at(hint);scope.feature=std::make_pair(2u,*scope.sheet);scope.absolute_error=.000125;
    auto budget=BackendBudget();budget.maximum_work=4096;GeometryProjection projected;
    const bool ok=backend.Project(query,scope,projected,budget,reason);INFO(reason);REQUIRE(ok);
    CHECK(projected.distance_upper<1e-10);REQUIRE(backend.AssociationValid(projected.binding,projected.evaluation.point,reason));
  }
}

TEST_CASE("Captured M6 projection is stable in local model coordinates", "[NativeGeometryBackend3D]") {
  const std::array<Point,10> net{{{1.1399865803007889,1.1827308358735329,0.00034308959017548718},
      {1.1402067706316801,1.184155973197023,0.00036539223957894449},
      {1.1403759768693289,1.1841081489400951,0.00034278444612927833},
      {1.1400599770663551,1.1832058816512316,0.00035052371456477052},
      {1.1401333738445938,1.1836809274253701,0.00035795794133556039},
      {1.1402631727007879,1.1841400317808868,0.00035785622676684427},
      {1.1403195747787203,1.1841240903622716,0.00035032028524237301},
      {1.140246178013149,1.1836490445845744,0.00034288616081168605},
      {1.1401163791569688,1.1831899402290535,0.00034298787549307696},
      {1.1401897759231776,1.1836649860065718,0.0003504220050729595}}};
  using namespace SU2NativeCurved;
  const Vec<3> query{1.1401517230489573,1.1837996888661504,.00035981657722808017};
  std::array<Vec<3>,10> local;for(unsigned k=0;k<10;++k)local[k]={net[k].x,net[k].y,net[k].z};
  const auto target=SU2NativeCurved::detail::NormalizeTriangleProjection(local,query);
  double u=0,v=0;SU2NativeCurved::detail::ClosestOnTriangle(target,local[0],local[1],local[2],u,v);
  auto value=[&](double a,double b){return SU2NativeCurved::detail::TrianglePatch(local,1-a-b,a,b);};
  auto derivative=[&](double a,double b,Vec<3>& first,Vec<3>& second){SU2NativeCurved::detail::TriangleDerivatives(local,a,b,first,second);};
  REQUIRE(SU2NativeCurved::detail::MinimizeTriangle(target,u,v,value,derivative));
  std::array<Vec<3>,10> original;for(unsigned k=0;k<10;++k)original[k]={net[k].x,net[k].y,net[k].z};
  const auto foot=SU2NativeCurved::detail::TrianglePatch(original,1-u-v,u,v);
  CHECK(Norm<3>(Sub<3>(foot,query))<1e-8);
}


TEST_CASE("Captured M6 surface foot within projection accuracy is available", "[NativeGeometryBackend3D]") {
  using namespace SU2Native3D;
  const std::array<Point,10> captured{{{0.79605229720550796,0.01789019128901161,-0.0024093783025947819},
      {0.79711543123895912,0.01594789472874154,-0.0022102837192061989},
      {0.79755222208546239,0.017466265292026831,-0.002209017201393812},
      {0.79640667538443455,0.017242759055121466,-0.0023430147972096902},
      {0.79676105346660331,0.016595326848413357,-0.0022766505098608669},
      {0.79726102819182265,0.016454018248704738,-0.0022098615791582353},
      {0.79740662513663074,0.016960141770930939,-0.0022094393740207845},
      {0.79705224735474389,0.017607573893280451,-0.0022758060876628973},
      {0.79655227233329329,0.017748882576209733,-0.0023425926248020301},
      {0.79690665037856045,0.017101450379868509,-0.0022762280393128272}}};
  const Point a=captured[0], b=captured[1], c=captured[2];
  const Point u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
  const Point d{a.x-(u.y*v.z-u.z*v.y)*1000,a.y-(u.z*v.x-u.x*v.z)*1000,a.z-(u.x*v.y-u.y*v.x)*1000};
  const std::array<Node,4> nodes{{{0,a},{1,b},{2,c},{3,d}}};
  const std::array<Face,4> faces{{{0,1,2},{1,0,3},{2,1,3},{0,2,3}}};
  const unsigned power[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  std::vector<Facet> facets;MappedFacetReference::CurvedNets nets;std::map<Id,double> errors;
  for(Id i=0;i<4;++i) {
    const auto f=faces[i];facets.push_back({i,0,{nodes[f[0]],nodes[f[1]],nodes[f[2]]}});errors[i]=1e-13;
    auto& net=nets[i];
    for(unsigned k=0;k<10;++k) {
      Point p{};for(unsigned j=0;j<3;++j){p.x+=power[k][j]*nodes[f[j]].p.x/3;p.y+=power[k][j]*nodes[f[j]].p.y/3;p.z+=power[k][j]*nodes[f[j]].p.z/3;}
      net[k]=p;
      for(unsigned t=0;t<10;++t) {
        bool same=true;for(unsigned j=0;j<3;++j) {
          unsigned weight=0;for(unsigned h=0;h<3;++h)if(f[j]==h)weight=power[t][h];
          same=same && power[k][j]==weight;
        }
        if(same)net[k]=captured[t];
      }
    }
  }
  nets[0]=captured;
  auto reference=std::make_shared<PlanarReference>(facets);
  auto geometry=std::make_shared<MappedFacetReference>(reference,errors,18,SIZE_MAX,false,nets);
  auto budget=BackendBudget();MobilityPolicy policy;std::string reason;
  REQUIRE(geometry->BuildMobilityPolicy(45,{{0,2}},policy,budget,reason));
  for(Id i=1;i<4;++i)REQUIRE(policy.sheets.at(i)!=policy.sheets.at(0));
  NativeMappedGeometryBackend3D backend(geometry,policy);
  GeometryProjectionScope scope;scope.body=geometry->Body(0);scope.hint=0;scope.sheet=policy.sheets.at(0);
  scope.previous=geometry->FacetPoint(0,1./3,1./3);scope.absolute_error=1.25e-5;
  GeometryProjection result;GeometryProjectionFailure failure;
  const bool projected=backend.Project({0.7965838642222336,0.016919043008876575,-0.0023098310109004906},scope,result,budget,reason,&failure);
  INFO(reason);REQUIRE(projected);CHECK(failure==GeometryProjectionFailure::None);
  CHECK(result.distance_upper<=scope.absolute_error);
  REQUIRE(backend.AssociationValid(result.binding,result.evaluation.point,reason));
  GeometrySupport support;REQUIRE(backend.Support(result.binding,result.surface,support,budget,reason));
  CHECK(support.body==scope.body);CHECK(support.sheet==*scope.sheet);
}

TEST_CASE("Closest cubic queries reuse complete certificates and immutable regions", "[NativeClosestPrepared3D]") {
  BackendFixture fixture(true);std::map<Id,double> errors;
  for(const auto& facet:fixture.facets)errors.emplace(facet.id,1e-12);
  auto make=[&](size_t quota) {return std::make_shared<MappedFacetReference>(fixture.reference,errors,57,SIZE_MAX,false,
      fixture.geometry->Curves(),quota);};
  const auto fresh=make(0),cached=make(size_t(1)<<22),tiny=make(1),saturated=make(8192);
  auto compare=[](const auto& a,const auto& b) {
    CHECK(a.facet==b.facet);CHECK(a.binding.feature==b.binding.feature);CHECK(a.binding.version==b.binding.version);
    CHECK(a.binding.dimension==b.binding.dimension);CHECK(a.binding.u==b.binding.u);CHECK(a.binding.v==b.binding.v);
    CHECK(a.lower==b.lower);CHECK(a.upper==b.upper);CHECK(a.clearance_lower==b.clearance_lower);
    CHECK(a.point.x==b.point.x);CHECK(a.point.y==b.point.y);CHECK(a.point.z==b.point.z);
    CHECK(a.normal.x==b.normal.x);CHECK(a.normal.y==b.normal.y);CHECK(a.normal.z==b.normal.z);
    CHECK(a.curvature1==b.curvature1);CHECK(a.curvature2==b.curvature2);
    for(unsigned side=0;side<2;++side) {
      CHECK(a.candidate_bounds[side].x==b.candidate_bounds[side].x);
      CHECK(a.candidate_bounds[side].y==b.candidate_bounds[side].y);
      CHECK(a.candidate_bounds[side].z==b.candidate_bounds[side].z);
    }
    CHECK(a.candidate_bounds[0].x<=a.candidate_bounds[1].x);
    CHECK(a.candidate_bounds[0].y<=a.candidate_bounds[1].y);
    CHECK(a.candidate_bounds[0].z<=a.candidate_bounds[1].z);
  };
  for(unsigned repeat=0;repeat<2;++repeat)for(const Point query:{Point{.25,.25,-.03},Point{.251,.249,-.0301},
      Point{.000123,.000123,-.0001},Point{.5,.5,-.01},Point{10.25,.25,-.03}}) {
    const Id hint=query.x>5?100:0;
    const auto expected=fresh->ClosestCurved(hint,query,1e-7,16384);
    compare(cached->ClosestCurved(hint,query,1e-7,16384),expected);
    compare(tiny->ClosestCurved(hint,query,1e-7,16384),expected);
    const auto bounded=saturated->ClosestCurved(hint,query,1e-7,3*expected.work);
    compare(bounded,expected);CHECK(bounded.work<=3*expected.work);
    CHECK(bounded.work<=expected.work+64);
  }
  const auto onlyBottom=[](Id id){return id==0;};
  const Point query{.25,.25,1.1};
  compare(cached->ClosestCurved(0,query,1e-6,16384,SIZE_MAX,onlyBottom),
          fresh->ClosestCurved(0,query,1e-6,16384,SIZE_MAX,onlyBottom));
  const auto stats=cached->GeometryStatsSnapshot();CHECK(stats.closest_region_hits>0);CHECK(stats.closest_region_misses>0);
  CHECK(stats.closest_answer_hits>0);CHECK(stats.closest_answer_stores>0);
  CHECK(fresh->GeometryStatsSnapshot().closest_answer_hits==0);CHECK(tiny->GeometryStatsSnapshot().closest_answer_stores==0);
  CHECK(stats.prepared_bytes<=stats.prepared_limit);CHECK(tiny->GeometryStatsSnapshot().closest_region_retention_refusals>0);
  const auto protectedCache=make(8192);
  for(const Id hint:{Id(2),Id(2),Id(3),Id(4),Id(5),Id(6),Id(7),Id(8),Id(9),Id(10),Id(11)}) {
    const auto only=[&](Id id){return id==hint;};
    const auto point=fixture.reference->Get(hint).v[0].p;
    const auto expected=fresh->ClosestCurved(hint,point,1e-7,16384,SIZE_MAX,only);
    const auto bounded=protectedCache->ClosestCurved(hint,point,1e-7,3*expected.work,SIZE_MAX,only);
    compare(bounded,expected);CHECK(bounded.work<=3*expected.work);
    CHECK(bounded.work<=expected.work+64);
    CHECK(bounded.candidate_bounds[0].x<=point.x);CHECK(point.x<=bounded.candidate_bounds[1].x);
    CHECK(bounded.candidate_bounds[0].y<=point.y);CHECK(point.y<=bounded.candidate_bounds[1].y);
    CHECK(bounded.candidate_bounds[0].z<=point.z);CHECK(point.z<=bounded.candidate_bounds[1].z);
  }
  const auto pressure=saturated->GeometryStatsSnapshot();
  CHECK(pressure.evictions>0);CHECK(protectedCache->GeometryStatsSnapshot().closest_region_retention_refusals>0);
  CHECK(pressure.prepared_bytes<=pressure.prepared_limit);
  size_t work=99;CHECK_THROWS(cached->ClosestCurved(0,query,1e-6,1,SIZE_MAX,{},&work));CHECK(work==1);
  CHECK_THROWS(cached->ClosestCurved(0,query,1e-6,16384,0));
  auto expired=BackendBudget();expired.within_time=[](){return false;};
  CHECK_THROWS(cached->ClosestCurved(0,query,1e-6,16384,SIZE_MAX,{},nullptr,&expired));CHECK(expired.time_exhausted);
}

TEST_CASE("Closest certificates retain exact support accuracy and current resource contracts", "[NativeClosestPrepared3D]") {
  BackendFixture fixture(true);std::map<Id,double> errors;
  for(const auto& f:fixture.facets)errors.emplace(f.id,1e-12);
  const auto cached=std::make_shared<MappedFacetReference>(fixture.reference,errors,57,SIZE_MAX,false,
      fixture.geometry->Curves(),size_t(1)<<22);
  const auto fresh=std::make_shared<MappedFacetReference>(fixture.reference,errors,57,SIZE_MAX,false,
      fixture.geometry->Curves(),0);
  const Point query{.25,.25,-.03};
  const auto initial=cached->ClosestCurved(0,query,1e-5,16384);
  auto stats=cached->GeometryStatsSnapshot();REQUIRE(stats.closest_answer_stores>0);
  size_t work=99;
  const auto hit=cached->ClosestCurved(0,query,1e-5,1,SIZE_MAX,{},&work);
  CHECK(work==1);CHECK(hit.work==1);CHECK(hit.work<initial.work);
  CHECK(hit.lower==initial.lower);CHECK(hit.upper==initial.upper);CHECK(hit.clearance_lower==initial.clearance_lower);
  CHECK(hit.candidate_bounds[0].x==initial.candidate_bounds[0].x);CHECK(hit.candidate_bounds[1].z==initial.candidate_bounds[1].z);
  CHECK(cached->ClosestCurved(0,query,1e-4,1).upper==initial.upper);
  const auto tight=cached->ClosestCurved(0,query,1e-10,16384),expected=fresh->ClosestCurved(0,query,1e-10,16384);
  CHECK(tight.upper-tight.lower<=1e-10);CHECK(tight.lower==expected.lower);CHECK(tight.upper==expected.upper);
  CHECK(cached->GeometryStatsSnapshot().closest_answer_refinements>stats.closest_answer_refinements);
  CHECK(cached->ClosestCurved(0,query,1e-10,1).upper==tight.upper);
  const auto beforeRestricted=cached->GeometryStatsSnapshot();
  const auto only=[](Id id){return id==0;};
  const auto restricted=cached->ClosestCurved(0,query,1e-10,16384,SIZE_MAX,only);
  CHECK(restricted.facet==0);CHECK(cached->GeometryStatsSnapshot().closest_answer_hits==beforeRestricted.closest_answer_hits);
  const auto other=cached->ClosestCurved(100,query,1e-5,16384);
  CHECK(other.point.x>9);CHECK(other.lower>9); // Same query bits cannot borrow another body's certificate.
  auto nearby=query;nearby.x=std::nextafter(nearby.x,1.);
  const auto misses=cached->GeometryStatsSnapshot().closest_answer_misses;
  cached->ClosestCurved(0,nearby,1e-5,16384);
  CHECK(cached->GeometryStatsSnapshot().closest_answer_misses==misses+1);
  CHECK_THROWS(cached->ClosestCurved(0,query,1e-5,0));
  CHECK_THROWS(cached->ClosestCurved(0,query,1e-5,16384,0));
  auto expired=BackendBudget();expired.within_time=[](){return false;};
  CHECK_THROWS(cached->ClosestCurved(0,query,1e-5,16384,SIZE_MAX,{},nullptr,&expired));CHECK(expired.time_exhausted);
  auto changed=fixture.geometry->Curves();changed.at(0)[9].z-=.005;
  // A new immutable authority must compute its own answer even with identical hint/query/version.
  const auto replaced=std::make_shared<MappedFacetReference>(fixture.reference,errors,57,SIZE_MAX,false,changed,size_t(1)<<22);
  const auto altered=replaced->ClosestCurved(0,query,1e-5,16384);
  CHECK(replaced->GeometryStatsSnapshot().closest_answer_hits==0);CHECK(altered.lower!=initial.lower);
}

TEST_CASE("Indexed cubic closest queries avoid cube-only roots under the original work allowance", "[NativeClosestPrepared3D][NativeClosestDistance3D]") {
  using namespace SU2Native3D;
  BackendFixture base;std::vector<Facet> facets;std::map<Edge,Node> midpoints;Id nextNode=8;
  auto midpoint=[&](Node a,Node b) {
    Edge edge{a.id,b.id};std::sort(edge.begin(),edge.end());
    const auto found=midpoints.find(edge);if(found!=midpoints.end())return found->second;
    Node node{nextNode++,{.5*(a.p.x+b.p.x),.5*(a.p.y+b.p.y),.5*(a.p.z+b.p.z)}};
    midpoints.emplace(edge,node);return node;
  };
  for(const auto& face:base.facets) {
    const auto a=face.v[0],b=face.v[1],c=face.v[2],ab=midpoint(a,b),bc=midpoint(b,c),ca=midpoint(c,a);
    for(const auto& triangle:std::array<std::array<Node,3>,4>{{{a,ab,ca},{ab,b,bc},{ca,bc,c},{ab,bc,ca}}})
      facets.push_back({Id(facets.size()),0,triangle});
  }
  REQUIRE(facets.size()==48);
  for(size_t i=0;i<48;++i) {
    auto face=facets[i];face.id+=1000;for(auto& node:face.v){node.id+=1000;node.p.x+=10;}
    facets.push_back(face);
  }
  auto reference=std::make_shared<PlanarReference>(facets);MappedFacetReference::CurvedNets nets;std::map<Id,double> errors;
  const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  for(const auto& face:facets) {
    errors[face.id]=1e-12;
    for(unsigned q=0;q<10;++q) {
      long double p[3]={};for(unsigned k=0;k<3;++k) {
        p[0]+=powers[q][k]*(long double)face.v[k].p.x/3;
        p[1]+=powers[q][k]*(long double)face.v[k].p.y/3;
        p[2]+=powers[q][k]*(long double)face.v[k].p.z/3;
      }
      nets[face.id][q]={double(p[0]),double(p[1]),double(p[2])};
    }
    if(face.id%1000<8)nets[face.id][9].z-=.01;
  }
  const auto quota=GENERATE(size_t(0),size_t(4)<<20);
  MappedFacetReference geometry(reference,errors,324,SIZE_MAX,false,nets,quota);
  for(unsigned repeat=0;repeat<2;++repeat)for(Id hint:{Id(0),Id(1000)}) {
    const Point query{-19,2,19};const double x=hint?10:0;
    const auto closest=geometry.ClosestCurved(hint,query,1e-10,32);
    CHECK(geometry.CurvedComponent(closest.facet)==hint);
    CHECK(closest.point.x==x);CHECK(closest.point.y==1);CHECK(closest.point.z==1);
    const auto oracle=std::hypot(19+x,1.,18.);
    CHECK(closest.lower<=oracle+1e-13);CHECK(closest.upper>=oracle-1e-13);
    CHECK(closest.upper-closest.lower<=1e-10);CHECK(closest.work<=32);
    const std::array<Point,2> inward{{{std::nextafter(query.x-closest.upper,INFINITY),std::nextafter(query.y-closest.upper,INFINITY),
                                     std::nextafter(query.z-closest.upper,INFINITY)},
                                    {std::nextafter(query.x+closest.upper,-INFINITY),std::nextafter(query.y+closest.upper,-INFINITY),
                                     std::nextafter(query.z+closest.upper,-INFINITY)}}};
    CHECK(geometry.NearbySurfaceFacets(hint,inward).size()==48);
  }
  const auto restricted=geometry.ClosestCurved(0,{-19,2,19},1e-10,32,SIZE_MAX,[](Id id){return id==0;});
  CHECK(restricted.facet==0);CHECK(restricted.point.x==0);CHECK(restricted.point.y==.5);CHECK(restricted.point.z==0);
  const auto vertex=geometry.ClosestCurved(0,{0,0,0},1e-10,32);
  CHECK(vertex.lower==0);CHECK(vertex.upper<64*std::sqrt(std::numeric_limits<double>::min()));
  const auto tiny=geometry.ClosestCurved(0,{0,0,-1e-155},1e-10,32);
  CHECK(tiny.lower<=1e-155);CHECK(tiny.upper>=1e-155);
  CHECK(tiny.upper<64*std::sqrt(std::numeric_limits<double>::min()));
#if defined(__SSE2__)
  {
    struct Restore {unsigned value=_mm_getcsr();~Restore(){_mm_setcsr(value);}} restore;
    _mm_setcsr(restore.value | (1u<<15) | (1u<<6));
    const auto flushed=geometry.ClosestCurved(0,{-32*std::numeric_limits<double>::denorm_min(),2,19},1e-10,32);
    CHECK(flushed.point.x==0);CHECK(flushed.point.y==1);CHECK(flushed.point.z==1);
    const auto oracle=std::hypot(1.,18.);
    CHECK(flushed.lower<=oracle+1e-13);CHECK(flushed.upper>=oracle-1e-13);
    CHECK(flushed.upper-flushed.lower<=1e-10);
  }
#endif
  {
    struct Restore {int value=std::fegetround();~Restore(){std::fesetround(value);}} restore;
    REQUIRE(std::fesetround(FE_UPWARD)==0);
    size_t work=0;
    CHECK_THROWS_AS(geometry.ClosestCurved(0,{-19,2,19},1e-10,32,SIZE_MAX,{},&work),std::length_error);
    CHECK(work==32);
  }
  size_t attempted=0;bool exhausted=false;
  try {geometry.ClosestCurved(0,{-19,2,19},1e-10,1,SIZE_MAX,{},&attempted);}
  catch(const std::length_error& error) {
    exhausted=true;const std::string message=error.what();INFO(message);
    CHECK(message.find("Cubic closest work replay:")!=std::string::npos);
    CHECK(message.find("\"work\":1,\"maximum_work\":1,\"seed_work\":1,\"root_work\":0,\"refinement_work\":0,\"cache_work\":0")!=std::string::npos);
  }
  CHECK(exhausted==(quota==0));CHECK(attempted==1);
  CHECK_THROWS(geometry.ClosestCurved(0,{-19,2,19},1e-10,32,0));
  CHECK_THROWS(geometry.ClosestCurved(0,{1e155,1e155,1e155},1e-10,32));
}

TEST_CASE("Closest cubic upper witnesses stabilize normals without replacing distance certification", "[NativeClosestWitness3D]") {
  using namespace SU2Native3D;BackendFixture fixture;std::map<Id,double> errors;
  for(const auto& f:fixture.facets)errors.emplace(f.id,1e-12);
  auto geometry=std::make_shared<MappedFacetReference>(fixture.reference,errors,57,SIZE_MAX,false,fixture.geometry->Curves(),0);
  for(double shift:{-1e-7,0.,1e-7}) {
    const Point query{.23+shift,.41,-.03};const auto before=geometry->GeometryStatsSnapshot();
    const auto coarse=geometry->ClosestCurved(0,query,1e-5,16384),tight=geometry->ClosestCurved(0,query,1e-11,16384);
    CHECK(coarse.upper-coarse.lower<=1e-5);CHECK(tight.upper-tight.lower<=1e-11);
    CHECK(coarse.lower<=tight.upper);CHECK(tight.lower<=coarse.upper);
    CHECK(std::hypot(coarse.normal.x-tight.normal.x,coarse.normal.y-tight.normal.y,coarse.normal.z-tight.normal.z)<1e-9);
    CHECK(std::hypot(coarse.point.x-tight.point.x,coarse.point.y-tight.point.y,coarse.point.z-tight.point.z)<1e-9);
    CHECK(geometry->Supports(coarse.facet,coarse.binding));CHECK(geometry->Admissible(coarse.binding,coarse.point));
    REQUIRE(coarse.binding.dimension==2);
    const long double u=coarse.binding.u,v=coarse.binding.v,w=1-u-v;
    const long double weight[10]={w*w*w,u*u*u,v*v*v,3*w*w*u,3*w*u*u,3*u*u*v,3*u*v*v,3*w*v*v,3*w*w*v,6*w*u*v};
    const auto& net=geometry->Curves().at(coarse.facet);std::array<long double,3> model{};
    for(unsigned k=0;k<10;++k){model[0]+=weight[k]*net[k].x;model[1]+=weight[k]*net[k].y;model[2]+=weight[k]*net[k].z;}
    CHECK(coarse.candidate_bounds[0].x<=model[0]);CHECK(model[0]<=coarse.candidate_bounds[1].x);
    CHECK(coarse.candidate_bounds[0].y<=model[1]);CHECK(model[1]<=coarse.candidate_bounds[1].y);
    CHECK(coarse.candidate_bounds[0].z<=model[2]);CHECK(model[2]<=coarse.candidate_bounds[1].z);
    const auto after=geometry->GeometryStatsSnapshot();
    CHECK(after.closest_projection_attempts>before.closest_projection_attempts);
    CHECK(after.closest_projection_work-before.closest_projection_work<=256);
  }
  CHECK(geometry->GeometryStatsSnapshot().closest_projection_improvements>0);
}

TEST_CASE("Cubic projection hands outward root steps to its existing active-edge phase", "[NativeClosestWitness3D][NativeGeometryBackend3D]") {
  using namespace SU2NativeCurved;
  std::array<Vec<3>,10> source{{{{0.0107187521002556,0.004987338589743502,-0.01353298943882928}},{{0.005985127462594315,0.006749924753011305,-0.007145077741415979}},{{0.002380958890740337,-1.062527844e-13,-0.007634829294804406}},{{0.008876224025965773,0.005731130435994923,-0.011740583689208774}},{{0.007116715244831473,0.006422449570221775,-0.009522611208878595}},{{0.0047722882695313724,0.004506621610010489,-0.007314696685367057}},{{0.002590789684815837,0.0022499749175995997,-0.008016585346009058}},{{0.0038557028446380387,0.0016624461965103322,-0.010317907490540294}},{{0.007702020475297107,0.003465103699437577,-0.011869227014413298}},{{0.005547628727338193,0.004053221050335582,-0.009976586779429326}}}};
  const Vec<3> query{.0023856979606071641,8.8753797110671701e-6,-.0076341853274697422};
  for(double perturb:{-1e-6,0.,1e-6}) {
    auto net=source;const auto target=detail::NormalizeTriangleProjection(net,query);
    double u=0,v=0;detail::ClosestOnTriangle(target,net[0],net[1],net[2],u,v);u+=perturb;detail::ClampSimplex(u,v);
    unsigned work=1;auto use=[&](){if(work>=64)throw std::length_error("Captured root projection exceeded its unchanged proposal cap.");++work;};
    auto evaluate=[&](double a,double b){use();return detail::TrianglePatch(net,1-a-b,a,b);};
    auto derivatives=[&](double a,double b,Vec<3>& first,Vec<3>& second){use();detail::TriangleDerivatives(net,a,b,first,second);};
    bool converged=false;REQUIRE_NOTHROW(converged=detail::MinimizeTriangle(target,u,v,evaluate,derivatives));
    REQUIRE(converged);CHECK(work<64);CHECK(u>=0);CHECK(v>=0);CHECK(1-u-v>=0);
    const auto point=detail::TrianglePatch(source,1-u-v,u,v);
    CHECK(Norm<3>(Sub<3>(point,query))<4.451579e-6);
    CHECK(std::abs(u-.0013165528116)<1e-9);
  }
}

TEST_CASE("Stationary M6 interior projections finish within their existing proposal cap", "[NativeClosestWitness3D][NativeGeometryBackend3D]") {
  using namespace SU2NativeCurved;
  const std::array<Vec<3>,10> source{{
      {-6.134604418e-14,-1.062527844e-13,-2.220446049e-16},
      {0.002380958890740337,-1.062527844e-13,-0.007634829294804406},
      {0.005985127462594315,0.006749924753011305,-0.007145077741415979},
      {-6.134590622944794e-14,-1.0625262339472095e-13,-0.002544943098268283},
      {0.0010876769410745942,-1.0625293350187024e-13,-0.005375938618652015},
      {0.002590789684815837,0.0022499749175995997,-0.008016585346009058},
      {0.0047722882695313724,0.004506621610010489,-0.007314696685367057},
      {0.003601495673574434,0.004726382603528558,-0.00497952260970985},
      {-6.132869694524023e-14,0.0022499749175996,-0.0023816925804721555},
      {0.0016187149166728397,0.0023082510533316354,-0.005190026895249503}}};
  const std::array<Vec<3>,2> queries{{
      {0.0058498695558686581,0.0064966123247880208,-0.0071634572285588019},
      {0.0058333663456222396,0.0064657049393182838,-0.0071656997631941678}}};
  const double maximumDistance[]={5.571373e-6,6.754493e-6};
  for(unsigned index=0;index<queries.size();++index) {
    const auto& query=queries[index];
    auto net=source;const auto target=detail::NormalizeTriangleProjection(net,query);
    double u=0,v=0;detail::ClosestOnTriangle(target,net[0],net[1],net[2],u,v);
    unsigned work=1;auto use=[&](){if(work>=64)throw std::length_error("Captured interior projection exceeded its unchanged proposal cap.");++work;};
    auto evaluate=[&](double a,double b){use();return detail::TrianglePatch(net,1-a-b,a,b);};
    auto derivatives=[&](double a,double b,Vec<3>& first,Vec<3>& second){use();detail::TriangleDerivatives(net,a,b,first,second);};
    bool converged=false;REQUIRE_NOTHROW(converged=detail::MinimizeTriangle(target,u,v,evaluate,derivatives));
    REQUIRE(converged);CHECK(work<64);CHECK(u>1e-10);CHECK(v>1e-10);CHECK(1-u-v>1e-10);
    CHECK(Norm<3>(Sub<3>(detail::TrianglePatch(source,1-u-v,u,v),query))<maximumDistance[index]);
  }
  double u=.25,v=.25;
  CHECK_FALSE(detail::MinimizeTriangle(Vec<3>{},u,v,[](double,double){return Vec<3>{};},
      [](double,double,Vec<3>& first,Vec<3>& second){first={};second={};}));
}

TEST_CASE("Closest witness reuse does not repeat a deterministic restricted-facet solve", "[NativeClosestWitness3D][NativeGeometryBackend3D]") {
  using namespace SU2Native3D;BackendFixture fixture(true);std::map<Id,double> errors;
  for(const auto& facet:fixture.facets)errors.emplace(facet.id,1e-12);
  MappedFacetReference geometry(fixture.reference,errors,57,SIZE_MAX,false,fixture.geometry->Curves(),0);
  const auto restricted=[](Id id){return id==0;};
  for(const Point query:{Point{.23,.41,-.03},Point{.0001,.0002,-.0001}}) {
    const auto before=geometry.GeometryStatsSnapshot();
    const auto result=geometry.ClosestCurved(0,query,1e-7,16384,SIZE_MAX,restricted);
    const auto after=geometry.GeometryStatsSnapshot();
    CHECK(result.facet==0);CHECK(geometry.Supports(result.facet,result.binding));
    CHECK(result.lower>=0);CHECK(result.upper>=result.lower);CHECK(result.upper-result.lower<=1e-7);
    CHECK(after.closest_projection_attempts-before.closest_projection_attempts==1);
    CHECK(after.closest_projection_work-before.closest_projection_work<=64);
    CHECK(result.work<=16384);
  }
  const auto shifted=geometry.ClosestCurved(100,{10.23,.41,-.03},1e-7,16384);
  CHECK(geometry.Body(shifted.facet)!=geometry.Body(0));
  CHECK(geometry.CurvedComponent(shifted.facet)!=geometry.CurvedComponent(0));
}


TEST_CASE("Closest witnesses compare competitive supports after an upper improvement", "[NativeClosestWitness3D][NativeGeometryBackend3D]") {
  using namespace SU2Native3D;BackendFixture fixture;std::map<Id,double> errors;
  for(const auto& facet:fixture.facets)errors.emplace(facet.id,1e-12);
  MappedFacetReference geometry(fixture.reference,errors,57,SIZE_MAX,false,fixture.geometry->Curves(),0);
  const auto before=geometry.GeometryStatsSnapshot();
  const auto result=geometry.ClosestCurved(0,{.000123,.000123,-.0001},1e-7,16384);
  const auto after=geometry.GeometryStatsSnapshot();
  CHECK(result.lower>=0);CHECK(result.upper>=result.lower);CHECK(result.upper-result.lower<=1e-7);
  CHECK(geometry.Supports(result.facet,result.binding));CHECK(geometry.Admissible(result.binding,result.point));
  CHECK(after.closest_projection_attempts-before.closest_projection_attempts==2);
  CHECK(after.closest_projection_work-before.closest_projection_work<=128);
  CHECK(result.work<=16384);
}

// Splitting face ownership must leave both directed entity certificate values unchanged.
TEST_CASE("Owned face reverse bounds preserve complete entity certificates", "[NativeOwnedFaceProof3D]") {
  using namespace SU2Native3D;
  BackendFixture fixture(GENERATE(false, true));
  auto budget = BackendBudget();
  BoundaryPoints points;
  std::vector<SurfaceFace> skin;
  for (const auto& face : fixture.facets) {
    skin.push_back({{face.v[0].id, face.v[1].id, face.v[2].id}, face.id});
    for (auto node : face.v) points.emplace(node.id, BoundaryPoint{node, fixture.geometry->Vertex(node.id)});
  }
  auto legacy = std::make_shared<BoundaryParameterState>(fixture.geometry, points, skin, 1, SIZE_MAX, 0,
                                                         BoundaryCoverage{}, fixture.policy, &budget);
  auto entity = legacy->WithEntityGeometry(.01, budget);
  const auto complete = entity->GeometryCertificates(budget, true);
  std::vector<SurfaceFace> first, second;
  for (size_t i = 0; i < skin.size(); ++i) (i % 2 ? second : first).push_back(skin[i]);
  auto bounds = entity->OwnedFaceReverseBounds(first, budget);
  const auto other = entity->OwnedFaceReverseBounds(second, budget);
  REQUIRE(bounds.size() == other.size());
  for (size_t i = 0; i < bounds.size(); ++i) bounds[i] = std::max(bounds[i], other[i]);
  const auto reduced = entity->GeometryCertificates(budget, true, &bounds);
  REQUIRE(reduced.size() == complete.size());
  for (const auto& row : complete) {
    const auto& actual = reduced.at(row.first);
    CHECK(actual.model_to_mesh == row.second.model_to_mesh);
    CHECK(actual.mesh_to_model == row.second.mesh_to_model);
    CHECK(actual.within_tolerance == row.second.within_tolerance);
    CHECK(actual.physical_pieces == row.second.physical_pieces);
  }
  bounds.clear();
  CHECK_THROWS(entity->GeometryCertificates(budget, true, &bounds));
}

namespace SU2Native3D {
struct FinalProofReport;
const BoundaryParameterState::Certificates& ProveSharedModel(World&, const BoundaryParameterState&, AtlasBudget&,
    const std::vector<double>&, FinalProofReport*);
}  // namespace SU2Native3D

namespace {
using namespace SU2Native3D;

struct EntityProofFixture {
  std::shared_ptr<BoundaryParameterState> state;
  std::vector<double> bounds;

  explicit EntityProofFixture(const BackendFixture& fixture) {
    auto budget = BackendBudget();
    BoundaryPoints points;
    std::vector<SurfaceFace> skin;
    for (const auto& face : fixture.facets) {
      skin.push_back({{face.v[0].id, face.v[1].id, face.v[2].id}, face.id});
      for (auto node : face.v) points.emplace(node.id, BoundaryPoint{node, fixture.geometry->Vertex(node.id)});
    }
    BoundaryParameterState legacy(fixture.geometry, points, skin, 1, SIZE_MAX, 0, BoundaryCoverage{},
                                  fixture.policy, &budget);
    state = legacy.WithEntityGeometry(.01, budget);
    std::vector<SurfaceFace> first, second;
    for (size_t i = 0; i < skin.size(); ++i) (i % 2 ? second : first).push_back(skin[i]);
    bounds = state->OwnedFaceReverseBounds(first, budget);
    const auto other = state->OwnedFaceReverseBounds(second, budget);
    REQUIRE(bounds.size() == other.size());
    for (size_t i = 0; i < bounds.size(); ++i) bounds[i] = std::max(bounds[i], other[i]);
    REQUIRE(state->ReverseProofComplete(bounds));
  }
};

void CheckProofCertificates(const BoundaryParameterState::Certificates& actual,
                            const BoundaryParameterState::Certificates& expected) {
  REQUIRE(actual.size() == expected.size());
  for (const auto& row : expected) {
    const auto& a = actual.at(row.first);
    const auto& b = row.second;
    CHECK(a.model_to_mesh == b.model_to_mesh);
    CHECK(a.mesh_to_model == b.mesh_to_model);
    CHECK(std::memcmp(&a.model_to_mesh, &b.model_to_mesh, sizeof(double)) == 0);
    CHECK(std::memcmp(&a.mesh_to_model, &b.mesh_to_model, sizeof(double)) == 0);
    CHECK(a.model_pieces == b.model_pieces);
    CHECK(a.physical_pieces == b.physical_pieces);
    CHECK(a.within_tolerance == b.within_tolerance);
    CHECK(a.outside_tolerance == b.outside_tolerance);
  }
}
}  // namespace

TEST_CASE("T1 model root shares preserve every entity certificate", "[NativeOwnedFaceProof3D][N21ProofShare]") {
  BackendFixture model(GENERATE(false, true));
  EntityProofFixture actual(model), expected(model);
  auto reference_budget = BackendBudget();
  const auto& reference = expected.state->GeometryCertificates(reference_budget, true, &expected.bounds);
  const unsigned parts = GENERATE(1u, 2u, 3u, 6u);
  std::vector<ModelShareBound> joined(reference.size());
  size_t empty_shares = 0;
  for (unsigned part = 0; part < parts; ++part) {
    auto share_budget = BackendBudget();
    const auto shares = actual.state->ModelProofShare(share_budget, actual.bounds, {part, parts});
    REQUIRE(shares.size() == joined.size());
    if (parts == 1) CHECK(share_budget.work == reference_budget.work);
    for (size_t entity = 0; entity < shares.size(); ++entity) {
      const auto& share = shares[entity];
      auto& sum = joined[entity];
      sum.model_to_mesh = std::max(sum.model_to_mesh, share.model_to_mesh);
      sum.outside = sum.outside || share.outside;
      sum.roots += share.roots;
      if (share.roots == 0) {
        ++empty_shares;
        CHECK(share.model_to_mesh == 0);
        CHECK_FALSE(share.outside);
      }
    }
  }
  std::map<BoundaryParameterState::EntityKey, size_t> roots;
  for (const auto& facet : model.facets) ++roots[actual.state->Entity(facet.id)];
  size_t i = 0;
  for (const auto& row : roots) CHECK(joined.at(i++).roots == row.second);
  if (parts == 6) CHECK(empty_shares > 0);
  CheckProofCertificates(actual.state->AdoptModelProof(actual.bounds, joined), reference);
}

TEST_CASE("T2 model root shares reject invalid proof inputs", "[NativeOwnedFaceProof3D][N21ProofShare]") {
  BackendFixture model;
  EntityProofFixture fixture(model);
  auto budget = BackendBudget();
  auto invalid = fixture.bounds;
  invalid.front() = std::nextafter(fixture.state->GeometryTolerance(), INFINITY);
  CHECK_FALSE(fixture.state->ReverseProofComplete(invalid));
  CHECK_THROWS_AS(fixture.state->ModelProofShare(budget, invalid, {}), std::invalid_argument);
  NativeMappedGeometryBackend3D backend(model.geometry, model.policy);
  GeometrySupport scope;
  MappedFacetReference::SurfaceUnionBounds result;
  std::string reason;
  CHECK_THROWS_AS(backend.PatchErrorBounds(scope, {}, 1e-4, result, budget, reason,
                  GeometryErrorDirection::ModelToMesh, {0, 0}), std::invalid_argument);
  CHECK_THROWS_AS(backend.PatchErrorBounds(scope, {}, 1e-4, result, budget, reason,
                  GeometryErrorDirection::ModelToMesh, {2, 2}), std::invalid_argument);
  CHECK_THROWS_AS(backend.PatchErrorBounds(scope, {}, 1e-4, result, budget, reason,
                  GeometryErrorDirection::Both, {0, 2}), std::invalid_argument);
  CHECK(budget.work == 0);
}

TEST_CASE("T3 a missing surface remains outside the model proof", "[NativeOwnedFaceProof3D][N21ProofShare]") {
  BackendFixture model(true, false);
  NativeMappedGeometryBackend3D backend(model.geometry, model.policy);
  GeometrySupport scope;
  scope.body = model.geometry->Body(0);
  scope.marker = 0;
  std::vector<std::array<Point, 3>> missing;
  for (const auto& facet : model.facets)
    if (facet.id < 100) missing.push_back({facet.v[0].p, facet.v[1].p, facet.v[2].p});
  REQUIRE(missing.size() == 12);
  const auto a = model.facets[0].v[0].p, b = model.facets[0].v[1].p;
  const auto c = model.facets[0].v[2].p, d = model.facets[1].v[2].p;
  missing[0] = {a, b, d};
  missing[1] = {b, c, d};
  missing.erase(missing.begin());
  bool outside = false;
  for (unsigned part = 0; part < 3; ++part) {
    auto budget = BackendBudget();
    std::string reason;
    MappedFacetReference::SurfaceUnionBounds result;
    REQUIRE(backend.PatchErrorBounds(scope, missing, 1e-4, result, budget, reason,
                                     GeometryErrorDirection::ModelToMesh, {part, 3}));
    outside = outside || result.outside_tolerance;
  }
  auto budget = BackendBudget();
  std::string reason;
  MappedFacetReference::SurfaceUnionBounds result;
  REQUIRE(backend.PatchErrorBounds(scope, missing, 1e-4, result, budget, reason, GeometryErrorDirection::ModelToMesh));
  CHECK(result.outside_tolerance);
  CHECK(outside == result.outside_tolerance);
  EntityProofFixture fixture(model);
  std::vector<ModelShareBound> joined(fixture.bounds.size());
  joined.front().outside = true;
  const auto& certificate = fixture.state->AdoptModelProof(fixture.bounds, joined).begin()->second;
  CHECK(certificate.outside_tolerance);
  CHECK_FALSE(certificate.within_tolerance);
}

TEST_CASE("T4 MPI shares join to the same entity certificates", "[.][NativeOwnedFaceProof3D][N21ProofShare][mpi]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  BackendFixture model(true);
  EntityProofFixture actual(model), expected(model);
  auto share_budget = BackendBudget(), reference_budget = BackendBudget();
  const auto& joined = ProveSharedModel(world, *actual.state, share_budget, actual.bounds, nullptr);
  const auto& reference = expected.state->GeometryCertificates(reference_budget, true, &expected.bounds);
  CheckProofCertificates(joined, reference);
}

#include "fixtures/native_fx2_memo_tests.inc"

#include "../../../Common/include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../Common/include/adaptation/CNativeMarkerTolerance3D.hpp"

namespace {
struct MarkerAtlasFixture {
  using State = SU2Native3D::BoundaryParameterState;
  std::shared_ptr<const SU2Native3D::PlanarReference> reference;
  std::shared_ptr<MappedFacetReference> authority;
  std::shared_ptr<State> state;
  std::vector<SU2Native3D::SurfaceFace> skin;

  explicit MarkerAtlasFixture(double strict) {
    using namespace SU2Native3D;
    BackendFixture model;
    for (auto& facet : model.facets)
      if (facet.id == 2 || facet.id == 3) facet.marker = 1;

    reference = std::make_shared<PlanarReference>(model.facets);
    authority = std::make_shared<MappedFacetReference>(
        reference, model.geometry->Errors(), model.geometry->Version(), SIZE_MAX, false, model.geometry->Curves());
    auto budget = BackendBudget();
    std::string reason;
    MobilityPolicy policy;
    REQUIRE(authority->BuildMobilityPolicy(60, {{0, 2}, {1, 2}}, policy, budget, reason));

    BoundaryPoints points;
    for (const auto& facet : model.facets) {
      skin.push_back({{facet.v[0].id, facet.v[1].id, facet.v[2].id}, facet.id});
      for (const auto& node : facet.v)
        points.emplace(node.id, BoundaryPoint{node, authority->Vertex(node.id)});
    }
    State initial(authority, points, skin, 1, SIZE_MAX, 0, {}, policy, &budget);
    state = initial.WithEntityGeometry(strict, budget);
  }
};
}  // namespace

TEST_CASE("TOL1 atlas crops on the marker limit and tessellates at strict accuracy", "[.][TOL1]") {
  using namespace SU2Native3D;
  namespace cert = geometry_certificates;
  constexpr double strict = 1e-12, loose = .02, gap = .005;
  MarkerAtlasFixture fixture(strict);
  const MarkerTolerance3D tolerances({{"LOOSE", loose}, {"STRICT", strict}}, {"LOOSE", "STRICT"}, 1.);
  cert::ScopedValue<const MarkerTolerance3D*> use_tolerances(active_marker_tolerance, &tolerances);

  // The x=0 panel has two original facets. The trial includes a vertex of the adjacent
  // facet, so it cannot use the direct single-facet correspondence bound.
  const std::array<Id, 3> ids{4, 6, 2};
  std::array<Point, 3> triangle;
  std::array<SurfaceBinding, 3> bindings;
  for (size_t k = 0; k < ids.size(); ++k) {
    bindings[k] = fixture.authority->Vertex(ids[k]);
    triangle[k] = fixture.authority->Realize(bindings[k]);
    triangle[k].x -= gap;
  }
  REQUIRE_FALSE(fixture.authority->Supports(4, bindings.back()));
  REQUIRE(fixture.state->Entity(4) == fixture.state->Entity(5));
  auto strict_budget = BackendBudget(), loose_budget = BackendBudget();
  const auto need = SurfaceQueryNeed::Classify();
  const auto strict_bound = fixture.state->EntityFaceError(4, bindings, triangle, &strict_budget, need);
  CHECK(strict_bound > strict);
  const auto loose_bound = fixture.state->EntityFaceError(4, bindings, triangle, &loose_budget, need.ForMarker());
  CHECK(loose_bound >= gap);
  CHECK(loose_bound <= loose);
  // A warm answer at another limit must not displace the original strict answer.
  CHECK(cert::Bits(fixture.state->EntityFaceError(4, bindings, triangle, &strict_budget, need)) ==
        cert::Bits(strict_bound));
  const auto a = fixture.authority->BoundPhysicalSurface({4, 5}, {triangle}, strict, strict_budget);
  const auto b = fixture.authority->BoundPhysicalSurface({4, 5}, {triangle}, {strict, strict}, strict_budget);
  CHECK(cert::Bits(a) == cert::Bits(b));
  auto stats = fixture.authority->GeometryStatsSnapshot();
  const auto wide = fixture.authority->BoundPhysicalSurface({4, 5}, {triangle}, loose, loose_budget);
  CHECK(wide <= loose);
  const auto wide_stats = fixture.authority->GeometryStatsSnapshot();
  CHECK(wide_stats.memo_union_misses == stats.memo_union_misses + 1);
  const auto split = fixture.authority->BoundPhysicalSurface({4, 5}, {triangle}, {loose, strict}, loose_budget);
  stats = fixture.authority->GeometryStatsSnapshot();
  CHECK(split <= loose);
  CHECK(fixture.authority->BoundPhysicalSurface({4, 5}, {triangle}, {loose, strict}, loose_budget) == split);
  CHECK(fixture.authority->GeometryStatsSnapshot().memo_union_hits == stats.memo_union_hits + 1);

  const auto key = cert::FaceKey(*fixture.state, 4, bindings, triangle);
  REQUIRE(key.face[5] == cert::Bits(loose));
  CHECK(cert::Qualified(loose_bound, loose));
  CHECK_FALSE(cert::Qualified(loose_bound, strict));
  const auto& strict_facet = fixture.reference->Get(2);
  for (size_t k = 0; k < bindings.size(); ++k) {
    bindings[k] = fixture.authority->Vertex(strict_facet.v[k].id);
    triangle[k] = strict_facet.v[k].p;
  }
  const auto strict_key = cert::FaceKey(*fixture.state, strict_facet.id, bindings, triangle);
  cert::Snapshot snapshot;
  snapshot.records.push_back({key, cert::Origin::Proof});
  CHECK(strict_key.face[5] == cert::Bits(strict));
  CHECK(snapshot.Find(strict_key) == nullptr);
}

TEST_CASE("TOL1 complete entity proof keeps a separate strict donor enclosure", "[.][TOL1]") {
  using namespace SU2Native3D;
  namespace cert = geometry_certificates;
  constexpr double strict = 1e-4, loose = .02;
  MarkerAtlasFixture oracle(strict), fixture(strict);
  auto scalar_budget = BackendBudget(), list_budget = BackendBudget();
  const auto scalar = oracle.state->GeometryCertificates(scalar_budget);

  const MarkerTolerance3D tolerances({{"LOOSE", loose}, {"STRICT", strict}}, {"LOOSE", "STRICT"}, 1.);
  cert::ScopedValue<const MarkerTolerance3D*> use_tolerances(active_marker_tolerance, &tolerances);
  const auto& donor = fixture.state->GeometryCertificates(list_budget);
  REQUIRE(donor.size() == scalar.size());

  const auto reverse = fixture.state->OwnedFaceReverseBounds(fixture.skin, list_budget);
  REQUIRE(fixture.state->ReverseProofComplete(reverse));
  BoundaryParameterState::Certificates proof;
  REQUIRE(&fixture.state->GeometryCertificates(list_budget, true, &reverse, &proof) == &proof);
  REQUIRE(proof.size() == donor.size());

  auto joined = fixture.state->ModelProofShare(list_budget, reverse, {0, 2});
  const auto second = fixture.state->ModelProofShare(list_budget, reverse, {1, 2});
  REQUIRE(joined.size() == second.size());
  for (size_t i = 0; i < joined.size(); ++i) {
    joined[i].model_to_mesh = std::max(joined[i].model_to_mesh, second[i].model_to_mesh);
    joined[i].outside = joined[i].outside || second[i].outside;
  }
  BoundaryParameterState::Certificates shared;
  REQUIRE(&fixture.state->AdoptModelProof(reverse, joined, &shared) == &shared);
  REQUIRE(shared.size() == proof.size());
  REQUIRE(&fixture.state->GeometryCertificates(list_budget) == &donor);
  for (const auto& row : donor) {
    const auto& expected = scalar.at(row.first);
    CHECK(cert::Bits(row.second.model_to_mesh) == cert::Bits(expected.model_to_mesh));
    CHECK(row.second.outside_tolerance == expected.outside_tolerance);
    CHECK_FALSE(row.second.within_tolerance);

    const auto& completed = proof.at(row.first);
    const auto limit = MarkerTolerance(std::get<2>(row.first), strict);
    CHECK(completed.within_tolerance);
    CHECK(completed.model_to_mesh <= limit);
    CHECK(completed.mesh_to_model <= limit);

    const auto& distributed = shared.at(row.first);
    CHECK(distributed.within_tolerance);
    CHECK(cert::Bits(distributed.mesh_to_model) == cert::Bits(completed.mesh_to_model));
    CHECK(cert::Bits(distributed.model_to_mesh) == cert::Bits(completed.model_to_mesh));
  }
}

namespace {
using FP4Cert = SU2Native3D::geometry_certificates::Event;

/*! An eligible certificate stage on the fixture's authority and policy, optionally with a previous snapshot. */
void StartFP4Stage(FP4Cert& event, const SU2Native3D::BoundaryParameterState& state,
                   std::shared_ptr<SU2Native3D::geometry_certificates::Snapshot> old = nullptr) {
  event.old = std::move(old);
  event.StartStage(state, 0, 0, SIZE_MAX);
  event.FinishCore(true);
  REQUIRE(event.eligible);
}

std::shared_ptr<SU2Native3D::geometry_certificates::Snapshot> FP4Snapshot(const FP4Cert& event,
                                                                         const SU2Native3D::BoundaryParameterState& state) {
  namespace cert = SU2Native3D::geometry_certificates;
  auto snapshot = std::make_shared<cert::Snapshot>();
  snapshot->records = event.proof;
  cert::SortProof(snapshot->records);
  snapshot->authority = state.Authority();
  snapshot->policy = event.stage_policy;
  snapshot->policy_hint = event.policy_hint;
  return snapshot;
}

std::vector<double> FP4Reverse(FP4Cert& event, const SU2Native3D::BoundaryParameterState& state,
                               const std::vector<SU2Native3D::SurfaceFace>& faces) {
  namespace cert = SU2Native3D::geometry_certificates;
  auto budget = BackendBudget();
  cert::ScopedValue<cert::Event*> bind(cert::active, &event);
  return state.OwnedFaceReverseBounds(faces, budget);
}

std::vector<uint64_t> FP4Bits(const std::vector<double>& values) {
  std::vector<uint64_t> bits;
  for (const auto value : values) bits.push_back(SU2Native3D::geometry_certificates::Bits(value));
  return bits;
}
}  // namespace

TEST_CASE("FP4 the reverse proof reuses the proven bounds of the previous accepted stage", "[.][FP4][serial]") {
  using namespace SU2Native3D;
  namespace cert = geometry_certificates;
  constexpr double strict = 1e-4, loose = .02;
  MarkerAtlasFixture fixture(strict);
  const MarkerTolerance3D tolerances({{"LOOSE", loose}, {"STRICT", strict}}, {"LOOSE", "STRICT"}, 1.);
  cert::ScopedValue<const MarkerTolerance3D*> use_tolerances(active_marker_tolerance, &tolerances);
  const auto& state = *fixture.state;

  // The curved bottom face takes the union branch: its direct correspondence bound (the 0.03 sag) is above the
  // loose limit, so EntityFaceError falls back to one union query (A/CNativeBoundaryParameters3D.cpp:521-530).
  const auto& union_face = fixture.skin.front();
  REQUIRE(union_face.facet == 0);
  {
    MarkerAtlasFixture fresh(strict);
    std::array<SurfaceBinding, 3> bindings;
    std::array<Point, 3> points;
    for (unsigned k = 0; k < 3; ++k) {
      bindings[k] = fresh.authority->Vertex(union_face.v[k]);
      points[k] = fresh.reference->Get(union_face.facet).v[k].p;
    }
    REQUIRE(fresh.authority->SurfaceError(union_face.facet, bindings, points) > loose);
    auto budget = BackendBudget();
    const auto before = fresh.authority->GeometryStatsSnapshot();
    const auto bound = fresh.state->EntityFaceError(union_face.facet, bindings, points, &budget,
                                                    SurfaceQueryNeed::Magnitude().ForMarker());
    const auto after = fresh.authority->GeometryStatsSnapshot();
    REQUIRE(after.memo_union_hits + after.memo_union_misses == before.memo_union_hits + before.memo_union_misses + 1);
    REQUIRE(bound <= loose);
  }

  cert::Event first(0, 0, true);
  StartFP4Stage(first, state);
  const auto reverse = FP4Reverse(first, state, fixture.skin);
  CHECK(first.proof_reused == 0);
  CHECK(first.proof_computed == fixture.skin.size());
  REQUIRE_FALSE(first.proof.empty());
  for (const auto& record : first.proof) CHECK(std::isfinite(record.bound));
  // The union face's record holds the bound of a one-face reverse proof.
  cert::Event single(0, 0, true);
  StartFP4Stage(single, state);
  const auto one = FP4Reverse(single, state, {union_face});
  REQUIRE(single.proof.size() == 1);
  CHECK(cert::Bits(single.proof.front().bound) == cert::Bits(*std::max_element(one.begin(), one.end())));
  const auto snapshot = FP4Snapshot(first, state);
  const auto* stored = snapshot->Find(single.proof.front().key);
  REQUIRE(stored != nullptr);
  CHECK(cert::Bits(stored->bound) == cert::Bits(single.proof.front().bound));

  // The next stage reuses every proven face, makes no union query and returns the same bounds.
  cert::Event second(0, 0, true);
  StartFP4Stage(second, state, snapshot);
  REQUIRE(second.use_previous);
  const auto before = fixture.authority->GeometryStatsSnapshot();
  const auto again = FP4Reverse(second, state, fixture.skin);
  const auto after = fixture.authority->GeometryStatsSnapshot();
  CHECK(FP4Bits(again) == FP4Bits(reverse));
  CHECK(second.proof_reused == snapshot->records.size());
  CHECK(second.proof_reused + second.proof_computed == fixture.skin.size());
  CHECK(second.proof_reused_loose > 0);
  CHECK(after.memo_union_hits + after.memo_union_misses ==
        before.memo_union_hits + before.memo_union_misses);
  for (const auto& record : second.proof) {
    const auto* previous = snapshot->Find(record.key);
    REQUIRE(previous != nullptr);
    CHECK(cert::Bits(record.bound) == cert::Bits(previous->bound));
  }
  second.DiscardStage();
  CHECK(second.proof_reused + second.proof_computed + second.proof_reused_loose == 0);

  // A NaN bound is computed whatever its origin; a step-C origin with a proof bound is reused.
  auto edited = std::make_shared<cert::Snapshot>(*snapshot);
  edited->records.front().bound = std::numeric_limits<double>::quiet_NaN();
  edited->records.back().origin = cert::Origin::StepC;
  cert::Event third(0, 0, true);
  StartFP4Stage(third, state, edited);
  FP4Reverse(third, state, fixture.skin);
  CHECK(third.proof_reused == snapshot->records.size() - 1);

  // Another policy, the SC1 measurement probe and another marker limit compute every face.
  auto policy = std::make_shared<cert::Snapshot>(*snapshot);
  policy->policy.push_back(1);
  cert::Event fourth(0, 0, true);
  StartFP4Stage(fourth, state, policy);
  CHECK_FALSE(fourth.use_previous);
  FP4Reverse(fourth, state, fixture.skin);
  CHECK(fourth.proof_reused == 0);
  cert::Event probe(6, 0, true);
  StartFP4Stage(probe, state, snapshot);
  FP4Reverse(probe, state, fixture.skin);
  CHECK(probe.proof_reused == 0);
  {
    const MarkerTolerance3D other({{"LOOSE", 2 * loose}, {"STRICT", strict}}, {"LOOSE", "STRICT"}, 1.);
    cert::ScopedValue<const MarkerTolerance3D*> use_other(active_marker_tolerance, &other);
    cert::Event wider(0, 0, true);
    StartFP4Stage(wider, state, snapshot);
    FP4Reverse(wider, state, fixture.skin);
    CHECK(wider.proof_reused_loose == 0);
  }
  // A moved vertex changes the key: that face is computed.
  auto moved = std::make_shared<cert::Snapshot>(*snapshot);
  for (auto& record : moved->records) record.key.vertices[0][0] ^= 1;
  cert::SortProof(moved->records);
  cert::Event fifth(0, 0, true);
  StartFP4Stage(fifth, state, moved);
  FP4Reverse(fifth, state, fixture.skin);
  CHECK(fifth.proof_reused == 0);
  // The forward-proof hold is the uncharged certificate storage.
  CHECK(first.ProofHoldBytes() == first.Bytes() - first.atlas_charged_bytes);
  CHECK(first.ProofHoldBytes() >= transfer_memory::Bytes(first.proof));
}

TEST_CASE("FP4 one rank reuses bounds proven by the other rank", "[.][FP4][mpi]") {
  using namespace SU2Native3D;
  namespace cert = geometry_certificates;
  World world;
  REQUIRE(world.size == 2);
  constexpr double strict = 1e-4, loose = .02;
  MarkerAtlasFixture fixture(strict);
  const MarkerTolerance3D tolerances({{"LOOSE", loose}, {"STRICT", strict}}, {"LOOSE", "STRICT"}, 1.);
  cert::ScopedValue<const MarkerTolerance3D*> use_tolerances(active_marker_tolerance, &tolerances);
  const auto& state = *fixture.state;
  std::vector<SurfaceFace> mine, theirs;
  for (size_t i = 0; i < fixture.skin.size(); ++i)
    (int(i % 2) == world.rank ? mine : theirs).push_back(fixture.skin[i]);

  cert::Event first(0, world.rank, true);
  StartFP4Stage(first, state);
  auto reverse = FP4Reverse(first, state, mine);
  for (auto& bound : reverse) bound = world.reduce(bound, CPassiveComm::Op::MAX);
  REQUIRE(first.Gather(world, state, 0, SIZE_MAX).empty());
  REQUIRE(first.pending);

  // The next stage swaps the halves: every reused bound was proven by the other rank.
  cert::Event second(0, world.rank, true);
  StartFP4Stage(second, state, first.pending);
  REQUIRE(second.use_previous);
  auto again = FP4Reverse(second, state, theirs);
  for (auto& bound : again) bound = world.reduce(bound, CPassiveComm::Op::MAX);
  const auto other_proven = world.reduce<uint64_t>(first.proof.size(), CPassiveComm::Op::SUM) - first.proof.size();
  CHECK(second.proof_reused == other_proven);
  CHECK(FP4Bits(again) == FP4Bits(reverse));
  if (!world.rank) std::cout << "FP4_FIXTURE mpi reused=" << second.proof_reused << '\n';
}

TEST_CASE("CAD-3B canonical keys are partition-independent and normalize signed zero", "[NativeCADBackend3D][CAD3B]") {
  CHECK(SU2NativeCAD::CanonicalCoordBits(-0.0) == SU2NativeCAD::CanonicalCoordBits(0.0));
  const SU2Native3D::Point a{1.0, -0.0, 2.5}, b{0.0, 3.0, -1.0}, c{-2.0, 0.5, 4.0};
  const SU2Native3D::Point a_pos{1.0, 0.0, 2.5};
  CHECK(SU2NativeCAD::CanonicalPointKey(a) == SU2NativeCAD::CanonicalPointKey(a_pos));
  const auto k1 = SU2NativeCAD::CanonicalFacetKey(3, a, b, c);
  const auto k2 = SU2NativeCAD::CanonicalFacetKey(3, c, a_pos, b);
  const auto k3 = SU2NativeCAD::CanonicalFacetKey(4, a, b, c);
  CHECK(k1 == k2);
  CHECK(k1 != k3);

  SurfaceBinding cad_b{7, kCADBindingVersion, 2, 0.25, 0.75};
  SurfaceBinding mapped_b{7, 7, 2, 0.25, 0.75};
  CHECK(IsCADBinding(cad_b));
  CHECK_FALSE(IsCADBinding(mapped_b));
}

#ifdef HAVE_OCCT
TEST_CASE("CAD-3B NativeCADGeometryBackend3D evaluates, projects locally, and enforces physical edges",
          "[NativeCADBackend3D][CAD3B]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT STEP backend checks.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumFaces() > 0);
  REQUIRE(model->NumEdges() > 0);
  REQUIRE(model->NumVertices() > 0);

  BackendFixture fixture;
  auto attachment = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
  attachment->model = model;
  NativeCADGeometryBackend3D backend(attachment, fixture.geometry, fixture.policy);
  CHECK(backend.Identity().kind == GeometryBackendKind::NativeCAD);

  // Evaluate a CAD vertex directly and verify AssociationValid accepts it and rejects an off-surface point.
  SU2Native3D::Point vp{};
  REQUIRE(model->EvaluateVertex(0, vp));
  SurfaceBinding vbind{0, kCADBindingVersion, 0, 0.0, 0.0};
  std::string reason;
  CHECK(backend.AssociationValid(vbind, vp, reason));
  CHECK_FALSE(backend.AssociationValid(vbind, {vp.x + 1.0, vp.y, vp.z}, reason));

  // Verify dim-0 vertex contraction is vetoed.
  auto budget = BackendBudget();
  bool allowed = true;
  REQUIRE(backend.ContractionAllowed(vbind, vbind, allowed, budget, reason));
  CHECK_FALSE(allowed);

  // Verify local projection on face 0 from a valid in-trim seed converges to the same surface point.
  const auto pr0 = model->ProjectOnSpecificFace(vp, 0, false, true);
  if (pr0.valid && pr0.in_trim) {
    SurfaceBinding fbind{0, kCADBindingVersion, 2, pr0.u, pr0.v};
    GeometryEvaluation eval;
    REQUIRE(backend.Evaluate(fbind, Id(0), eval, budget, reason));
    CHECK(std::hypot(eval.point.x - pr0.point.x, eval.point.y - pr0.point.y, eval.point.z - pr0.point.z) <= 1e-9);
    GeometryProjectionScope scope;
    scope.body = 0;
    scope.hint = 0;
    scope.previous = fbind;
    scope.absolute_error = 1e-4;
    GeometryProjection proj;
    GeometryProjectionFailure fail = GeometryProjectionFailure::Failure;
    REQUIRE(backend.Project(pr0.point, scope, proj, budget, reason, &fail));
    CHECK(fail == GeometryProjectionFailure::None);
    CHECK(IsCADBinding(proj.binding));
    CHECK(proj.distance_upper <= 1e-5);
  }
}

TEST_CASE("CAD-4C face projections recover sampled STEP points and bound the normal perturbation",
          "[NativeCADBackend3D][CAD4]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT CAD-4 checks.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumFaces() > 0);

  size_t checked = 0;
  const size_t n_faces = std::min<size_t>(model->NumFaces(), 12);
  for (size_t fi = 0; fi < n_faces; ++fi) {
    SU2Native3D::Point vp{};
    if (!model->EvaluateVertex(0, vp)) continue;
    const auto base = model->ProjectOnSpecificFace(vp, int(fi), false, true);
    if (!base.valid || !base.in_trim) continue;
    const auto ev = model->EvaluateFace(int(fi), base.u, base.v, false, true);
    REQUIRE(ev.valid);
    CHECK(std::hypot(ev.point.x - base.point.x, ev.point.y - base.point.y, ev.point.z - base.point.z) <= 1e-8);

    // Perturb off-surface along normal and verify ProjectOnFaceWithGuess recovers <= perturbation distance.
    const double eps = 1e-2;
    const SU2Native3D::Point q{base.point.x + eps * ev.normal.x,
                               base.point.y + eps * ev.normal.y,
                               base.point.z + eps * ev.normal.z};
    const auto pr_guess = model->ProjectOnFaceWithGuess(q, int(fi), base.u, base.v, false);
    REQUIRE(pr_guess.valid);
    CHECK(pr_guess.distance <= eps + 1e-6);
    const auto pr_spec = model->ProjectOnSpecificFace(q, int(fi), false, false);
    REQUIRE(pr_spec.valid);
    CHECK(pr_spec.distance <= eps + 1e-6);
    ++checked;
  }
  CHECK(checked > 0);
}

TEST_CASE("P0.3 & P0.4: CertifyHausdorff MPI worker communicator, exact dist_to_mesh, and 3-state verdict",
          "[NativeCADBackend3D][P0]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    WARN("SU2_NATIVE_CAD3B_TEST_STEP not set; skipping live OCCT P0 check.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumFaces() > 0);

  // Pick a planar/smooth face with valid interior samples by querying vertex 0 on faces.
  int target_face = -1;
  double u_lo = 0.0, u_hi = 0.0, v_lo = 0.0, v_hi = 0.0;
  for (size_t fi = 0; fi < model->NumFaces() && target_face < 0; ++fi) {
    SU2Native3D::Point vp{};
    for (size_t vi = 0; vi < std::min<size_t>(model->NumVertices(), 16); ++vi) {
      if (!model->EvaluateVertex(int(vi), vp)) continue;
      const auto pr = model->ProjectOnSpecificFace(vp, int(fi), false, true);
      if (pr.valid && pr.in_trim && pr.distance < 1e-4) {
        target_face = int(fi);
        u_lo = pr.u;
        v_lo = pr.v;
        break;
      }
    }
  }
  REQUIRE(target_face >= 0);

  // Build a small valid triangle directly on the CAD face (conforming) and a perturbed copy (known violation).
  const auto base = model->EvaluateFace(target_face, u_lo, v_lo, false, true);
  REQUIRE(base.valid);
  const double step = 1e-2;
  const auto p1 = model->EvaluateFace(target_face, u_lo + step, v_lo, false, false);
  const auto p2 = model->EvaluateFace(target_face, u_lo, v_lo + step, false, false);
  REQUIRE(p1.valid);
  REQUIRE(p2.valid);
  std::vector<std::array<SU2Native3D::Point, 3>> good_tris{{base.point, p1.point, p2.point}};
  std::vector<double> tols{0.5};
  std::set<int> active{target_face};

  // Perturbed triangle: offset all 3 vertices by 2.0 along face normal -> guaranteed M->S violation (> tol=0.5).
  std::vector<std::array<SU2Native3D::Point, 3>> bad_tris = good_tris;
  for (auto& pt : bad_tris[0]) {
    pt.x += 2.0 * base.normal.x;
    pt.y += 2.0 * base.normal.y;
    pt.z += 2.0 * base.normal.z;
  }

  int rank = 0, size = 1;
#ifdef HAVE_MPI
  int init = 0;
  MPI_Initialized(&init);
  if (init) {
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
  }
#endif

  // P0.3: Subset communicator (MPI_COMM_SELF on rank 0 only, simulating ADAP_NATIVE_RANKS=1 on 2 CFD ranks)
  // must complete without deadlocking against non-participating ranks and match MPI_COMM_WORLD results.
  SU2NativeCAD::CADHausdorffCertificate cert_self_bad{};
  if (rank == 0) {
    cert_self_bad = model->CertifyHausdorff(bad_tris, tols, 0.5, 0.0, &active, nullptr
#ifdef HAVE_MPI
                                            , MPI_COMM_SELF
#endif
    );
    CHECK(cert_self_bad.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated);
    CHECK(!cert_self_bad.within_tolerance);
    CHECK(cert_self_bad.mesh_exceeding_tol == 1);
    CHECK(cert_self_bad.mesh_to_cad_max > 0.5);
    CHECK(cert_self_bad.expected_cad_faces == 1);
    CHECK(cert_self_bad.covered_cad_faces == 1);
    CHECK(cert_self_bad.occt_exceptions == 0);
  }

  const auto cert_world_bad = model->CertifyHausdorff(bad_tris, tols, 0.5, 0.0, &active, nullptr
#ifdef HAVE_MPI
                                                      , MPI_COMM_WORLD
#endif
  );
  CHECK(cert_world_bad.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated);
  CHECK(!cert_world_bad.within_tolerance);
  CHECK(cert_world_bad.mesh_exceeding_tol == 1);
  if (rank == 0) {
    CHECK(cert_self_bad.mesh_triangles_checked == cert_world_bad.mesh_triangles_checked);
    CHECK(cert_self_bad.cad_ref_samples_checked == cert_world_bad.cad_ref_samples_checked);
    CHECK(cert_self_bad.mesh_exceeding_tol == cert_world_bad.mesh_exceeding_tol);
    CHECK(cert_self_bad.cad_exceeding_tol == cert_world_bad.cad_exceeding_tol);
    CHECK(cert_self_bad.mesh_to_cad_max == Approx(cert_world_bad.mesh_to_cad_max).margin(1e-12));
    CHECK(cert_self_bad.cad_to_mesh_max == Approx(cert_world_bad.cad_to_mesh_max).margin(1e-12));
  }

  // P0.4: Empty mesh must yield Incomplete (never Passed).
  const auto cert_empty = model->CertifyHausdorff({}, {}, 0.5, 0.0, &active, nullptr
#ifdef HAVE_MPI
                                                  , MPI_COMM_WORLD
#endif
  );
  CHECK(cert_empty.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Incomplete);
  CHECK(!cert_empty.within_tolerance);
}

TEST_CASE("P1.1: ProjectLocal L1 cache respects max_dist and UV seed in both query orders",
          "[NativeCADBackend3D][P1]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    WARN("SU2_NATIVE_CAD3B_TEST_STEP not set; skipping live OCCT P1.1 check.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumFaces() > 0);

  // Find a valid interior point on a face.
  int fid = -1;
  double u0 = 0.0, v0 = 0.0;
  SU2NativeCAD::CADProjection base{};
  for (size_t fi = 0; fi < model->NumFaces() && fid < 0; ++fi) {
    SU2Native3D::Point vp{};
    for (size_t vi = 0; vi < std::min<size_t>(model->NumVertices(), 16); ++vi) {
      if (!model->EvaluateVertex(int(vi), vp)) continue;
      const auto pr = model->ProjectOnSpecificFace(vp, int(fi), false, true);
      if (pr.valid && pr.in_trim && pr.distance < 1e-4) {
        fid = int(fi);
        u0 = pr.u;
        v0 = pr.v;
        base = model->EvaluateFace(fid, u0, v0, false, true);
        break;
      }
    }
  }
  REQUIRE(fid >= 0);
  REQUIRE(base.valid);

  // Query point displaced by 0.02 along normal.
  const double eps = 0.02;
  const SU2Native3D::Point q{base.point.x + eps * base.normal.x,
                             base.point.y + eps * base.normal.y,
                             base.point.z + eps * base.normal.z};
  SU2NativeCAD::CADEntityAssociation hint{};
  hint.dim = 2;
  hint.entity_id = fid;
  hint.u = u0;
  hint.v = v0;
  hint.in_trim = true;

  // Order 1: narrow max_dist (fails) -> wide max_dist (MUST succeed, never poisoned by cached failure).
  const auto narrow_first = model->ProjectLocal(q, hint, 1e-4, nullptr, true);
  CHECK(!narrow_first.valid);
  const auto wide_after_narrow = model->ProjectLocal(q, hint, 0.1, nullptr, true);
  REQUIRE(wide_after_narrow.valid);
  CHECK(wide_after_narrow.distance <= eps + 1e-5);

  // Order 2: wide max_dist (succeeds) -> narrow max_dist (MUST fail, never returns out-of-radius hit).
  const SU2Native3D::Point q2{base.point.x + 1.5 * eps * base.normal.x,
                              base.point.y + 1.5 * eps * base.normal.y,
                              base.point.z + 1.5 * eps * base.normal.z};
  const auto wide_first = model->ProjectLocal(q2, hint, 0.1, nullptr, true);
  REQUIRE(wide_first.valid);
  const auto narrow_after_wide = model->ProjectLocal(q2, hint, 1e-4, nullptr, true);
  CHECK(!narrow_after_wide.valid);

  // Different UV seed on the same face is a distinct cache key and still succeeds.
  SU2NativeCAD::CADEntityAssociation hint2 = hint;
  hint2.u = u0 + 1e-3;
  hint2.v = v0 + 1e-3;
  const auto diff_uv = model->ProjectLocal(q, hint2, 0.1, nullptr, true);
  REQUIRE(diff_uv.valid);
  CHECK(diff_uv.distance <= eps + 1e-5);
}

TEST_CASE("A mixed B-Rep junction retains both sharp intervals and its regular arc",
          "[NativeCADBackend3D][CADMixedSeam]") {
  const char* step = std::getenv("SU2_NATIVE_CAD_TEST_MIXED");
  if (!step || !*step) {
    WARN("Set SU2_NATIVE_CAD_TEST_MIXED to the CRM-HL wing-body STEP.");
    return;
  }
  const auto model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(model);
  std::vector<int> shared;
  for (int e : model->FaceIncidentEdges(6)) {
    const auto faces = model->EdgeFaces(e);
    if (faces.first == 17 || faces.second == 17) shared.push_back(e);
  }
  REQUIRE(shared.size() == 1);
  const int e = shared.front();
  REQUIRE(model->FacesAdjacent(6,17));
  REQUIRE_FALSE(model->FacesSmoothAdjacent(6,17));
  REQUIRE_FALSE(model->FacesSmoothAdjacent(17,6));
  REQUIRE_FALSE(model->EdgeIsSmoothSeam(e));
  // The other side of the crease changes from face 17 to 16 across a regular trim.
  for (int other : {16, 17}) {
    const auto chains = model->CurveChains(6, other, false, {}, {}, 0.);
    const auto joint = std::find_if(chains.begin(), chains.end(), [e](const auto& chain) {
      return chain.size() == 2 && chain[0].edge_id == 69 && chain[1].edge_id == e;
    });
    REQUIRE(joint != chains.end());
    const auto& left = joint->front();
    const auto& right = joint->back();
    const auto l = model->EdgeVertices(left.edge_id);
    const auto r = model->EdgeVertices(right.edge_id);
    REQUIRE((left.dir > 0 ? l.second : l.first) == (right.dir > 0 ? r.first : r.second));
  }
  REQUIRE(model->FacesSmoothAdjacent(16, 17));
  REQUIRE(model->EdgeIsSmoothSeam(71));
  const auto [lo, hi] = model->EdgeParamBounds(e);
  for (double fraction : {.025, .08, .125, .22, .25, .50, .75, .93, .97, .99}) {
    CAPTURE(fraction);
    Point p{}, tangent{}, projected{};
    REQUIRE(model->EvaluateEdge(e, lo + fraction * (hi-lo), p, tangent));
    double t = 0., distance = 0.;
    REQUIRE(model->ProjectToAnyEdgeParam(p, .005, projected, t, distance, false) == e);
    const bool sharp = (fraction >= .08 && fraction <= .22) || fraction >= .97;
    REQUIRE((model->ProjectToAnyEdgeParam(p, .005, projected, t, distance, true) == e) == sharp);
    for (int from : {6,17}) {
      const auto near = model->SmoothAdjacentFaces(from, p);
      CHECK(std::is_sorted(near.begin(), near.end()));
      CHECK(std::binary_search(near.begin(), near.end(), from == 6 ? 17 : 6) == !sharp);
    }
  }
}

TEST_CASE("The radius selects the same two STEP faces in either cache order", "[NativeCADBackend3D][P1][CADRadius]") {
  const char* step = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step || !*step) {
    WARN("Set SU2_NATIVE_CAD3B_TEST_STEP to a STEP with two adjacent smooth faces.");
    return;
  }
  const auto forward = SU2NativeCAD::CADModel3D::Load(step, "IN");
  const auto reverse = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(forward);
  REQUIRE(reverse);
  for (int e = 0; e < int(forward->NumEdges()); ++e) {
    const auto [f, g] = forward->EdgeFaces(e);
    if (f < 0 || g < 0 || f == g || !forward->FacesSmoothAdjacent(f, g)) continue;
    const auto [lo, hi] = forward->EdgeParamBounds(e);
    Point p{}, tangent{};
    if (!forward->EvaluateEdge(e, .5 * (lo + hi), p, tangent)) continue;
    const auto a = forward->ProjectOnSpecificFace(p, f);
    const auto b = forward->ProjectOnSpecificFace(p, g);
    if (!a.valid || !b.valid) continue;
    // Offset from the seam so both trimmed projections exist at different distances.
    for (double d : {-.01, .01, -.1, .1, -1., 1.}) {
      const Point q{p.x + d * (.35 * a.normal.x + .65 * b.normal.x),
                    p.y + d * (.35 * a.normal.y + .65 * b.normal.y),
                    p.z + d * (.35 * a.normal.z + .65 * b.normal.z)};
      auto near = forward->ProjectOnSpecificFace(q, g);
      auto far = forward->ProjectOnSpecificFace(q, f);
      if (near.distance > far.distance) std::swap(near, far);
      if (!near.valid || !near.in_trim || !far.valid || !far.in_trim || far.distance <= near.distance + 1e-9) continue;
      const double small = .5 * (near.distance + far.distance), large = 1.01 * far.distance;
      const SU2NativeCAD::CADEntityAssociation seed{2, far.face_id, far.u, far.v, 0., true};
      const auto narrow = forward->ProjectLocal(q, seed, small);
      const auto wide = reverse->ProjectLocal(q, seed, large);
      if (!narrow.valid || !wide.valid || narrow.face_id == wide.face_id) continue;
      CAPTURE(e, small, large);
      auto check = [](const auto& cold, const auto& warm) {
        REQUIRE(warm.valid);
        REQUIRE(warm.in_trim);
        CHECK(warm.face_id == cold.face_id);
        CHECK(warm.distance == cold.distance);
        CHECK(warm.u == cold.u);
        CHECK(warm.v == cold.v);
      };
      check(wide, forward->ProjectLocal(q, seed, large));
      check(narrow, reverse->ProjectLocal(q, seed, small));
      const auto hits = forward->CacheStats().first;
      check(wide, forward->ProjectLocal(q, seed, large));
      CHECK(forward->CacheStats().first == hits + 1);
      return;
    }
  }
  FAIL("The STEP fixture must exercise two successful radii with distinct supporting faces.");
}

TEST_CASE("CAD-7E: ProjectToFace and CertifyHausdorff are invariant to hint_face and triangle order",
          "[NativeCADBackend3D][CAD7E]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT CAD-7E invariance checks.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumFaces() >= 2);

  // 1. Sample points on multiple CAD faces via B-Rep edges/vertices and verify
  //    ProjectToFace(q, wrong_hint, nullptr, 25.0, true) never early-returns a farther hint face.
  std::vector<std::array<SU2Native3D::Point, 3>> tris;
  std::vector<double> tols;
  std::set<int> active;
  const int n_edges = std::min<int>(static_cast<int>(model->NumEdges()), 24);
  for (int eid = 0; eid < n_edges; ++eid) {
    const auto [f0, f1] = model->EdgeFaces(eid);
    if (f0 < 0 || f1 < 0 || f0 == f1) continue;
    const auto [t0, t1] = model->EdgeParamBounds(eid);
    if (!(t1 > t0)) continue;
    SU2Native3D::Point p0{}, p1{}, pm{}, tan{};
    if (!model->EvaluateEdge(eid, t0 + 0.25 * (t1 - t0), p0, tan) ||
        !model->EvaluateEdge(eid, t0 + 0.75 * (t1 - t0), p1, tan) ||
        !model->EvaluateEdge(eid, 0.5 * (t0 + t1), pm, tan))
      continue;
    // Slight offset onto f0 and verify ProjectToFace with wrong hint f1 matches hint=-1.
    const auto pr0 = model->ProjectOnSpecificFace(pm, f0, false, true);
    if (!pr0.valid || !pr0.in_trim) continue;
    SU2Native3D::Point p2{pr0.point.x + 0.02 * pr0.normal.x,
                          pr0.point.y + 0.02 * pr0.normal.y,
                          pr0.point.z + 0.02 * pr0.normal.z};
    tris.push_back({p0, p1, p2});
    tols.push_back(0.005);
    if (active.empty()) active = {f0, f1};
    const auto ref = model->ProjectToFace(p2, -1, nullptr, 25.0, true);
    const auto hinted = model->ProjectToFace(p2, f1, nullptr, 25.0, true);
    REQUIRE(ref.valid);
    REQUIRE(hinted.valid);
    CHECK(std::abs(hinted.distance - ref.distance) <= 1e-9);
  }
  REQUIRE(tris.size() >= 2);

  // 2. CertifyHausdorff M->S invariance across original, reversed, and deterministically permuted order.
  const auto c_orig = model->CertifyHausdorff(tris, tols, 0.005, 0.0, &active);
  REQUIRE(c_orig.expected_cad_faces == 2);
  REQUIRE(c_orig.mesh_exceeding_tol > 0);
  for (const auto& w : c_orig.worst_m2s)
    if (w.proj_type != 2) CHECK(active.count(w.face_id) == 1);
  const std::set<int> invalid{*active.begin(), int(model->NumFaces())};
  const auto c_invalid = model->CertifyHausdorff(tris, tols, 0.005, 0.0, &invalid);
  CHECK(c_invalid.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Incomplete);

  auto tris_rev = tris;
  auto tols_rev = tols;
  std::reverse(tris_rev.begin(), tris_rev.end());
  std::reverse(tols_rev.begin(), tols_rev.end());
  const auto c_rev = model->CertifyHausdorff(tris_rev, tols_rev, 0.005, 0.0, &active);

  std::vector<size_t> perm(tris.size());
  std::iota(perm.begin(), perm.end(), 0);
  for (size_t i = 0; i < perm.size(); ++i) std::swap(perm[i], perm[(i * 7 + 3) % perm.size()]);
  std::vector<std::array<SU2Native3D::Point, 3>> tris_shuf(tris.size());
  std::vector<double> tols_shuf(tols.size());
  for (size_t i = 0; i < perm.size(); ++i) {
    tris_shuf[i] = tris[perm[i]];
    tols_shuf[i] = tols[perm[i]];
  }
  const auto c_shuf = model->CertifyHausdorff(tris_shuf, tols_shuf, 0.005, 0.0, &active);

  CHECK(c_rev.failed_projections == c_orig.failed_projections);
  CHECK(c_shuf.failed_projections == c_orig.failed_projections);
  CHECK(c_rev.unproven_mesh_triangles == c_orig.unproven_mesh_triangles);
  CHECK(c_shuf.unproven_mesh_triangles == c_orig.unproven_mesh_triangles);
  CHECK(c_rev.mesh_exceeding_tol == c_orig.mesh_exceeding_tol);
  CHECK(c_shuf.mesh_exceeding_tol == c_orig.mesh_exceeding_tol);
  CHECK(std::abs(c_rev.mesh_to_cad_max - c_orig.mesh_to_cad_max) <= 1e-12);
  CHECK(std::abs(c_shuf.mesh_to_cad_max - c_orig.mesh_to_cad_max) <= 1e-12);
  CHECK(std::abs(c_rev.mesh_to_cad_p99 - c_orig.mesh_to_cad_p99) <= 1e-12);
  CHECK(std::abs(c_shuf.mesh_to_cad_p99 - c_orig.mesh_to_cad_p99) <= 1e-12);
}

TEST_CASE("CAD-7C: Persistent dim=1 CAD curve interval splits, SeamInterval domain checks, and 5-gen refinement",
          "[NativeCADBackend3D][CAD7C]") {
  // 1. SeamInterval domain tag prevents synthetic-ID collisions between mapped and CAD dim=1 bindings.
  {
    const SeamInterval cad_iv{Id(7), 0.1, 0.9, /*is_cad=*/true};
    const SeamInterval map_iv{Id(7), 0.1, 0.9, /*is_cad=*/false};
    const SurfaceBinding cad_in{Id(7), kCADBindingVersion, 1, 0.5, 0.0};
    const SurfaceBinding cad_out{Id(7), kCADBindingVersion, 1, 0.95, 0.0};
    const SurfaceBinding cad_wrong_curve{Id(8), kCADBindingVersion, 1, 0.5, 0.0};
    const SurfaceBinding map_in{Id(7), 1, 1, 0.5, 0.0};
    CHECK(cad_iv.ContainsInterior(cad_in));
    CHECK_FALSE(cad_iv.ContainsInterior(cad_out));
    CHECK_FALSE(cad_iv.ContainsInterior(cad_wrong_curve));
    CHECK_FALSE(cad_iv.ContainsInterior(map_in));  // domain mismatch rejected!
    CHECK(map_iv.ContainsInterior(map_in));
    CHECK_FALSE(map_iv.ContainsInterior(cad_in));  // domain mismatch rejected!
    // Reversed interval (first > last) still accepts interior parameters.
    const SeamInterval rev_iv{Id(7), 0.9, 0.1, /*is_cad=*/true};
    CHECK(rev_iv.ContainsInterior(cad_in));
    CHECK_FALSE(rev_iv.ContainsInterior(cad_out));
  }

  // 2. Live OCCT STEP curve tests (non-uniform NURBS, y=0 wall-symmetry curves, reversed intervals, 5-gen splits).
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT CAD-7C curve checks.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "AUTO");
  REQUIRE(model != nullptr);
  REQUIRE(model->NumEdges() >= 4);

  int tested_curves = 0;
  int tested_y0_curves = 0;
  for (int eid = 0; eid < static_cast<int>(model->NumEdges()) && tested_curves < 8; ++eid) {
    const auto [t0_raw, t1_raw] = model->EdgeParamBounds(eid);
    if (!(t1_raw > t0_raw + 1e-6)) continue;
    SU2Native3D::Point p0{}, p1{}, tan{};
    if (!model->EvaluateEdge(eid, t0_raw, p0, tan) || !model->EvaluateEdge(eid, t1_raw, p1, tan)) continue;
    const double len = std::hypot(p1.x - p0.x, p1.y - p0.y, p1.z - p0.z);
    if (len < 1e-3) continue;

    // 5-generation repeated midpoint splits along the exact same STEP curve (both forward and reversed order!)
    double a = t0_raw, b = t1_raw;
    for (int gen = 0; gen < 5; ++gen) {
      SU2Native3D::Point pa{}, pb{}, pm{}, t_dummy{};
      REQUIRE(model->EvaluateEdge(eid, a, pa, t_dummy));
      REQUIRE(model->EvaluateEdge(eid, b, pb, t_dummy));
      const SU2Native3D::Point mid{0.5 * (pa.x + pb.x), 0.5 * (pa.y + pb.y), 0.5 * (pa.z + pb.z)};
      double tm = 0.0, dm = 0.0;
      const double lo = (gen % 2 == 0) ? a : b;
      const double hi = (gen % 2 == 0) ? b : a;
      REQUIRE(model->ProjectOnEdgeInInterval(mid, eid, lo, hi, pm, tm, dm));
      const SeamInterval iv{Id(eid), lo, hi, /*is_cad=*/true};
      const SurfaceBinding b_mid{Id(eid), kCADBindingVersion, 1, tm, 0.0};
      REQUIRE(iv.ContainsInterior(b_mid));
      SU2Native3D::Point ev{};
      REQUIRE(model->EvaluateEdge(eid, tm, ev, t_dummy));
      CHECK(std::hypot(ev.x - pm.x, ev.y - pm.y, ev.z - pm.z) <= 1e-9);
      // Narrow to first half on even gen, second half on odd gen
      if (gen % 2 == 0) b = tm; else a = tm;
    }
    ++tested_curves;
    if (std::abs(p0.y) < 1e-3 && std::abs(p1.y) < 1e-3) {
      ++tested_y0_curves;
      // Verify curve midpoint stays on the symmetry plane y=0!
      SU2Native3D::Point pm{}, t_dummy{};
      REQUIRE(model->EvaluateEdge(eid, 0.5 * (t0_raw + t1_raw), pm, t_dummy));
      CHECK(std::abs(pm.y) <= 1e-3);
    }
  }
  CHECK(tested_curves >= 4);
  // Check FaceIncidentEdges returns non-empty for face 0
  CHECK_FALSE(model->FaceIncidentEdges(0).empty());

  // 3. SplitCADFeatureTrace regression: exact midpoint (qnum=128) + multi-piece trace + reversed child IDs.
  {
    BackendFixture fixture(true);
    auto budget = BackendBudget();
    EdgeTrace tr;
    // Build a 1-piece trace on an existing feature edge of fixture.
    BoundaryPoints pts;
    std::vector<SurfaceFace> skin;
    for (const auto& f : fixture.facets) {
      skin.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
      for (auto n : f.v) pts.emplace(n.id, BoundaryPoint{n, fixture.geometry->Vertex(n.id)});
    }
    auto st_base = std::make_shared<BoundaryParameterState>(fixture.geometry, pts, skin, 1, SIZE_MAX, 0,
                                                            BoundaryCoverage{}, fixture.policy, &budget);
    auto st = st_base->WithEntityGeometry(0.01, budget);
    REQUIRE_FALSE(st->Coverage().traces.empty());
    const auto& first_row = *st->Coverage().traces.begin();
    const Edge pe = first_row.first;
    const Point p0 = st->Find(pe[0])->node.p;
    const Point p1 = st->Find(pe[1])->node.p;
    const Point pm{0.5 * (p0.x + p1.x), 0.5 * (p0.y + p1.y), 0.5 * (p0.z + p1.z)};
    std::map<Edge, EdgeTrace> out;
    std::string reason;
    // Exact midpoint with mid_id > pe[1] (normal) and mid_id in between / reversed
    REQUIRE(SU2NativeGeometry::SplitCADFeatureTrace(st->Geometry(), st->Mobility(), first_row.second, pe,
                                                    Id(999999), pm, out, budget, reason));
    REQUIRE(out.size() == 2);
    // Second generation split on one of the child traces
    const auto& child_row = *out.begin();
    std::map<Edge, EdgeTrace> out2;
    REQUIRE(SU2NativeGeometry::SplitCADFeatureTrace(st->Geometry(), st->Mobility(), child_row.second, child_row.first,
                                                    Id(1000001), pm, out2, budget, reason));
    REQUIRE(out2.size() == 2);

    // At level four the reduced denominator is 2^32. The next cut must still use that endpoint.
    Edge edge = pe;
    EdgeTrace retained = first_row.second;
    double t = 1.;
    for (Id mid = 1000002; mid < 1000007; ++mid) {
      t *= 129. / 256.;
      const Point p{p0.x + t * (p1.x - p0.x), p0.y + t * (p1.y - p0.y), p0.z + t * (p1.z - p0.z)};
      REQUIRE(SplitCADFeatureTrace(st->Geometry(), st->Mobility(), retained, edge, mid, p, out, budget, reason));
      edge = {pe[0], mid};
      retained = out.at(edge);
      const auto& last = retained.pieces.back();
      ExactBary expected;
      const auto target = st->Geometry().EdgePoint(pe, t);
      REQUIRE(st->Geometry().BindingParameters(last.facet, target, expected, budget, reason));
      std::vector<uint64_t> actual_key, expected_key;
      REQUIRE(st->Geometry().ReferencePointKey(last.facet, last.last, actual_key, budget, reason));
      REQUIRE(st->Geometry().ReferencePointKey(last.facet, expected, expected_key, budget, reason));
      CHECK(actual_key == expected_key);
    }
  }
}

TEST_CASE("CAD-8B: Per-model B-Rep curve chain cache equivalence, isolation, and speedup",
          "[NativeCADBackend3D][CAD8B]") {
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT CAD-8B chain cache checks.");
    return;
  }
  auto model1 = SU2NativeCAD::CADModel3D::Load(step_path, "IN");
  auto model2 = SU2NativeCAD::CADModel3D::Load(step_path, "IN");
  REQUIRE(model1 != nullptr);
  REQUIRE(model2 != nullptr);

  // Find a CAD face with a multi-segment B-Rep chain on y=0 (e.g. nose contour on face 14 in HLPW5).
  int target_face = -1;
  std::vector<std::vector<SU2NativeCAD::CADCurveChainSegment>> ref_chains;
  for (int fi = 0; fi < static_cast<int>(model1->NumFaces()); ++fi) {
    auto c = model1->CurveChains(fi, -1, true, {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, 5e-4, /*bypass_cache=*/true);
    if (!c.empty()) {
      target_face = fi;
      ref_chains = std::move(c);
      break;
    }
  }
  REQUIRE(target_face >= 0);
  REQUIRE_FALSE(ref_chains.empty());
  REQUIRE(ref_chains[0].size() >= 2);

  // Cache miss on first cached query, then 200 hits (including opposite-signed plane normal {0,-1,0}).
  const auto first_cached = model1->CurveChains(target_face, -1, true, {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, 5e-4, false);
  REQUIRE(first_cached.size() == ref_chains.size());
  for (size_t i = 0; i < ref_chains.size(); ++i) {
    REQUIRE(first_cached[i].size() == ref_chains[i].size());
    for (size_t k = 0; k < ref_chains[i].size(); ++k) {
      CHECK(first_cached[i][k].edge_id == ref_chains[i][k].edge_id);
      CHECK(first_cached[i][k].dir == ref_chains[i][k].dir);
      CHECK(first_cached[i][k].t_lo == ref_chains[i][k].t_lo);
      CHECK(first_cached[i][k].t_hi == ref_chains[i][k].t_hi);
    }
  }
  for (int rep = 0; rep < 200; ++rep) {
    const double sgn = (rep % 2 == 0) ? 1.0 : -1.0;
    const auto hit = model1->CurveChains(target_face, -1, true, {10.0 * rep, 0.0, 5.0 * rep}, {0.0, sgn, 0.0}, 5e-4,
                                         false);
    REQUIRE(hit.size() == ref_chains.size());
    CHECK(hit[0][0].edge_id == ref_chains[0][0].edge_id);
  }
  const auto st1 = model1->ChainCacheStats();
  CHECK(st1.hits == 200);
  CHECK(st1.eval_edges_saved > 0);
  CHECK(st1.resident_bytes > 0);
  // Independent model2 has zero shared global static cache state!
  const auto st2 = model2->ChainCacheStats();
  CHECK(st2.calls == 0);
  CHECK(st2.hits == 0);
  CHECK(st2.resident_bytes == 0);
}

TEST_CASE("An exterior STEP normal cannot approve a curve triangle", "[NativeCADBackend3D][CADTrimOrientation]") {
  const char* step = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step || !*step) {
    WARN("Set SU2_NATIVE_CAD3B_TEST_STEP to test orientation across a trimmed seam.");
    return;
  }
  auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
  cad->model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(cad->model);
  const auto& model = *cad->model;
  for (int e = 0; e < int(model.NumEdges()); ++e) {
    const auto [f, g] = model.EdgeFaces(e);
    if (f < 0 || g < 0 || !model.FacesSmoothAdjacent(f, g)) continue;
    const auto [lo, hi] = model.EdgeParamBounds(e);
    Point p{}, t{};
    if (!model.EvaluateEdge(e, .5 * (lo + hi), p, t)) continue;
    const auto foot = model.ProjectOnSpecificFace(p, f);
    const auto n = foot.normal;
    if (!foot.valid || std::abs(n.y) < .1 || std::abs(n.z) < .1) continue;
    const Point b{n.y * t.z - n.z * t.y, n.z * t.x - n.x * t.z, n.x * t.y - n.y * t.x};
    const double h = .001 / std::hypot(b.x, b.y, b.z);
    if (!std::isfinite(h)) continue;
    Point in{p.x + h * b.x, p.y + h * b.y, p.z + h * b.z}, out{p.x - h * b.x, p.y - h * b.y, p.z - h * b.z};
    auto inside = model.ProjectOnSpecificFace(in, f), outside = model.ProjectOnSpecificFace(out, f);
    if (!inside.valid || !outside.valid || inside.in_trim == outside.in_trim) continue;
    if (!inside.in_trim) {
      std::swap(in, out);
      inside = outside;
    }
    if (!model.ProjectOnSpecificFace(out, g).in_trim) continue;
    CAPTURE(e, f, g);
    auto work = BackendBudget();
    const double bound = model.TrimDistance(out, f, .005, &work);
    REQUIRE(bound > 0.);
    REQUIRE(bound <= .00101);
    CHECK(std::isinf(model.TrimDistance(out, f, .5 * bound, &work)));
    CHECK(std::isinf(model.TrimDistance(out, -1, .005, &work)));
    CHECK(std::isinf(model.TrimDistance(out, int(model.NumFaces()), .005, &work)));
    for (int other = 0; other < int(model.NumFaces()); ++other) {
      if (other == f || other == g) continue;
      double nearest = std::numeric_limits<double>::infinity();
      for (int edge : model.FaceIncidentEdges(other)) {
        double d;
        Point q{};
        if (model.ProjectOnSpecificEdge(out, edge, q, d)) nearest = std::min(nearest, d);
      }
      if (nearest > .005) CHECK(std::isinf(model.TrimDistance(out, other, .005, &work)));
    }
    REQUIRE(work.work > 0);
    work.maximum_work = work.work;
    CHECK_THROWS_AS(model.TrimDistance(out, f, .005, &work), std::length_error);
    CHECK(work.work_exhausted);
    BackendFixture box(false, false);
    std::map<Id, double> errors;
    for (auto& face : box.facets) {
      errors.emplace(face.id, 1e-12);
      for (auto& v : face.v) {
        v.p.x += in.x - 1. / 3.;
        v.p.y += in.y - 2. / 3.;
        v.p.z += in.z;
      }
    }
    auto geom = std::make_shared<MappedFacetReference>(
        std::make_shared<PlanarReference>(box.facets), errors, 57, SIZE_MAX, false);
    auto budget = BackendBudget();
    MobilityPolicy policy;
    std::string reason;
    REQUIRE(geom->BuildMobilityPolicy(60, {{0, 2}}, policy, budget, reason));
    BoundaryPoints points;
    std::vector<SurfaceFace> skin;
    for (const auto& face : box.facets) {
      skin.push_back({{face.v[0].id, face.v[1].id, face.v[2].id}, face.id});
      for (auto v : face.v) points.emplace(v.id, BoundaryPoint{v, geom->Vertex(v.id)});
    }
    BoundaryParameterState initial(geom, points, skin, 1, SIZE_MAX, 0, {}, policy, &budget);
    cad->facet_to_cad_face.emplace(0, f);
    auto state = initial.WithEntityGeometry(.005, budget)->WithCADAttachment(cad);
    // Perpendicular to the flat reference, only the signed STEP test can establish orientation.
    for (Point center : {in, out}) {
      std::array<BoundaryPoint, 3> tri{};
      const double d = .0002;
      for (unsigned i = 0; i < 3; ++i) {
        auto q = center;
        q.x += (int(i) - 1) * d;
        q.z += i == 1 ? -2 * d : d;
        Point edge_point{};
        double param = 0, dist = 0;
        REQUIRE(model.ProjectOnSpecificEdgeParam(q, e, edge_point, param, dist));
        REQUIRE(dist < .005);
        tri[i] = {{i, q}, {Id(e), kCADBindingVersion, 1, param, 0.}};
      }
      const auto pr = model.ProjectOnSpecificFace(center, f);
      REQUIRE(pr.valid);
      REQUIRE(std::abs(pr.normal.y) > .05);
      if (inside.normal.z * pr.normal.y < 0) std::swap(tri[0], tri[1]);
      CAPTURE(pr.in_trim, pr.normal.y, inside.normal.z);
      CHECK(state->ContainsEntityFace(0, tri) == pr.in_trim);
      std::swap(tri[0], tri[1]);
      CHECK_FALSE(state->ContainsEntityFace(0, tri));
    }
    return;
  }
  FAIL("The fixture must exercise both sides of a smooth trimmed seam");
}

namespace {
auto MakeSymmetryBox(Point a, Point b, AtlasBudget& budget) {
  // The box edge (0,1) lies on the chord of the selected symmetry curve.
  BackendFixture box(false, false);
  const double dx = b.x - a.x, dz = b.z - a.z;
  const AffineAuthority plane{42, 1, 3, {}, {0, -1, 0}, 1e-12};
  std::map<Id, AffineAuthority> planes;
  std::map<Id, double> errors;
  for (auto& f : box.facets) {
    for (auto& v : f.v) {
      const auto p = v.p;
      v.p = {a.x + dx * p.x - dz * p.z, p.y, a.z + dz * p.x + dx * p.z};
    }
    if (f.id == 8 || f.id == 9) {
      f.marker = 1;
      planes.emplace(f.id, plane);
    }
    errors.emplace(f.id, 1e-12);
  }
  auto ref = std::make_shared<PlanarReference>(box.facets, SIZE_MAX, std::map<Id, AnalyticSurface>{}, planes);
  auto geom = std::make_shared<MappedFacetReference>(ref, errors, 57, SIZE_MAX, false);
  MobilityPolicy policy;
  std::string reason;
  REQUIRE(geom->BuildMobilityPolicy(60, {{0, 2}, {1, 6}}, policy, budget, reason));
  Patch support;
  for (const auto& f : box.facets) {
    support.surface.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
    for (auto n : f.v) support.parameters.emplace(n.id, BoundaryPoint{n, geom->Vertex(n.id)});
  }
  BoundaryParameterState initial(geom, support.parameters, support.surface, 1, SIZE_MAX, 0, {}, policy, &budget);
  auto entity = initial.WithEntityGeometry(.005, budget);
  return std::make_tuple(std::move(box), ref, geom, policy, support, entity);
}
}  // namespace

TEST_CASE("Continuous CAD coverage distinguishes the independently bounded M6 walls", "[.][CAD9Coverage]") {
  const char* path = std::getenv("SU2_NATIVE_CAD_TEST_IGES");
  const char* folder = std::getenv("SU2_NATIVE_CAD_TEST_WALL_PAIR");
  REQUIRE((path && *path && folder && *folder));
  const auto model = SU2NativeCAD::CADModel3D::Load(path, "M");
  REQUIRE(model->NumFaces() == 8);
  using Certificate = SU2NativeCAD::CADHausdorffCertificate;
  for (bool complete : {false, true}) {
    std::ifstream input(std::string(folder) + (complete ? "/witness/changed.dat" : "/changed.dat"));
    std::vector<std::array<SU2NativeCAD::Point, 3>> wall(15833);
    for (auto& tri : wall)
      for (auto& p : tri) input >> p.x >> p.y >> p.z;
    REQUIRE(input.good());
    REQUIRE((input >> std::ws).eof());
    if (std::getenv("SU2_NATIVE_CAD_TEST_REVERSE")) std::reverse(wall.begin(), wall.end());
    const auto result = model->CertifyHausdorff(wall, {}, 1.e-4);
    const auto samples = model->SampleWall(wall, {}, 1.e-4, {}, wall.size());
    REQUIRE(samples.forward.size() == wall.size());
    CHECK(*std::max_element(samples.forward.begin(), samples.forward.end()) == result.mesh_to_cad_max);
    CHECK_FALSE(samples.truncated);
    CHECK(samples.inverse.empty() == complete);
    for (const auto& gap : samples.inverse) {
      const auto& t = wall.at(gap.triangle);
      CHECK(gap.tolerance == 1.e-4);
      CHECK(std::sqrt(SU2NativeCAD::PointToTriangleDistSq(gap.point, t[0], t[1], t[2])) > gap.tolerance);
    }
    const auto local = model->SampleWall({wall.front()}, {}, 1.e-4, {});
    REQUIRE(local.forward.size() == 1);
    CHECK(local.forward.front() == samples.forward.front());
    CHECK(local.inverse.empty());
    INFO("open mesh " << result.unproven_mesh_triangles << " open CAD " << result.unproven_cad_cells);
    CHECK(result.covered_cad_faces == 8);
    CHECK(result.failed_projections == 0);
    CHECK(result.within_tolerance == complete);
    if (complete) {
      CHECK(result.verdict == Certificate::Verdict::Passed);
      CHECK(result.continuous_tiles > 0);
      CHECK(result.initial_open_mesh > 0);
      CHECK(result.initial_open_cad > 0);
      CHECK(result.unproven_mesh_triangles == 0);
      CHECK(result.unproven_cad_cells == 0);
      CHECK(result.depth_exhausted_cells == 0);
    } else {
      CHECK(result.verdict == Certificate::Verdict::Violated);
      CHECK(result.cad_exceeding_tol > 0);
      CHECK(result.continuous_tiles == 0);
    }
  }
}

TEST_CASE("M6 IGES polynomial boundaries correspond without changing the open B-Rep", "[.][CAD9IGES]") {
  const char* path = std::getenv("SU2_NATIVE_CAD_TEST_IGES");
  REQUIRE((path && *path));
  const std::map<std::pair<int, int>, int> expected{
      {{0, 1}, -1}, {{0, 2}, 1}, {{0, 3}, -1}, {{1, 2}, -1}, {{1, 4}, -1},
      {{2, 5}, 1},  {{3, 4}, -1}, {{3, 5}, -1}, {{4, 5}, 1}};
  for (const auto& unit : {std::string("M"), std::string("MM")}) {
    const auto model = SU2NativeCAD::CADModel3D::Load(path, unit);
    REQUIRE(model->NumEdges() == 30);
    const auto links = model->FreeCurvePairs();
    std::map<std::pair<int, int>, int> found;
    for (const auto& link : links) {
      CHECK_FALSE(model->FacesAdjacent(link.a, link.b));
      CHECK(link.resolution == Approx(unit == "M" ? 1e-6 : 1e-3));
      found[{link.a, link.b}] = link.relative_sign;
    }
    CHECK(found == expected);
    CHECK(links.size() == expected.size());
    CHECK(model->NumSmoothSeams() == 0);
    CHECK(model->NumPhysicalEdges() == 30);
  }
}

TEST_CASE("A split wall chord can use an adjacent trim only on its own sheet", "[.][CADMixedSeam]") {
  const char* step = std::getenv("SU2_NATIVE_CAD_TEST_MIXED");
  REQUIRE((step && *step));
  const auto model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(model);
  // Midpoint of a retained wing-root chord on curve 113. The primary chart ends before this point.
  const Point a{1045.781810883651, 120.0804224971392, 192.7018226773852};
  const Point b{1047.6599262940695, 120.07635371335924, 192.7631646582048};
  const Point q{(a.x + b.x) / 2., (a.y + b.y) / 2., (a.z + b.z) / 2.};
  const auto neighbors = model->SmoothAdjacentFaces(24, q);
  REQUIRE(std::find(neighbors.begin(), neighbors.end(), 25) != neighbors.end());
  auto budget = BackendBudget();
  auto [box, ref, geom, policy, support, entity] = MakeSymmetryBox(a, b, budget);
  REQUIRE(entity->Entity(1) == entity->Entity(0));
  REQUIRE(entity->Entity(1) != entity->Entity(2));
  const auto distance = [&](Id neighbor) {
    auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
    cad->model = model;
    cad->facet_to_cad_face.emplace(1, 24);
    cad->facet_to_cad_face.emplace(neighbor, 25);
    auto state = entity->WithCADAttachment(cad);
    SU2NativeLocal3D::StateSurfaceGeometry local(PlanarReference::WithParameters(ref, state), budget);
    return local.CADWallDistance(1, q, nullptr);
  };
  REQUIRE_FALSE(std::isfinite(model->TrimDistance(q, 24, .005, &budget)));
  const double bound = model->TrimDistance(q, 25, .005, &budget);
  REQUIRE(std::abs(bound - .00215949606919) < 1.e-9);
  CHECK(distance(2) > .005);
  CHECK(distance(0) == bound);
}

TEST_CASE("A wall seam spanning two smooth STEP charts keeps its bounded interval after restart",
          "[.][CAD9Contour]") {
  const char* step = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  REQUIRE((step && *step));
  auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
  cad->model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(cad->model);
  CHECK(cad->model->FreeCurvePairs().empty());
  const Point a{189.3603819704915, 0, 282.8930841553018}, b{199.7515377002665, 0, 287.7347917973561};
  auto budget = BackendBudget();
  auto [box, ref, geom, policy, support, entity] = MakeSymmetryBox(a, b, budget);
  for (int i = 0; i < 2; ++i) {
    auto& p = cad->ref_vertex_associations[i];
    p.dim = 1;
    p.entity_id = 51 + i;
    Point target{};
    p.in_trim = cad->model->ProjectOnSpecificEdgeParam(i ? b : a, p.entity_id, target, p.u, p.distance);
    REQUIRE(p.in_trim);
    REQUIRE(p.distance <= .005);
  }
  cad->facet_to_cad_face.emplace(1, 10);
  auto state = entity->WithCADAttachment(cad);
  const auto left = support.parameters.at(0), right = support.parameters.at(1);
  const auto span = state->ResolveCADCurveInterval(left, right, 1, 8);
  REQUIRE(span);
  CHECK(span->first == 0.);
  CHECK(span->last == 2.);
  const auto reverse = state->ResolveCADCurveInterval(right, left, 8, 1);
  REQUIRE(reverse);
  CHECK(reverse->edge == span->edge);
  CHECK(reverse->first == span->last);
  CHECK(reverse->last == span->first);
  SU2NativeLocal3D::StateSurfaceGeometry local(PlanarReference::WithParameters(ref, state), budget);
  auto place = local.Place({left.node, right.node}, {support.surface.at(1), support.surface.at(8)}, 8);
  REQUIRE(place.Accepted());
  REQUIRE(IsCADBinding(place.point.binding));
  REQUIRE(place.point.binding.dimension == 1);
  CHECK(place.point.binding.feature == 51);
  CHECK(place.point.node.p.y == 0.);
  const auto middle = place.point;
  local.Accept(std::move(place));
  auto coverage = state->Coverage();
  REQUIRE(coverage.traces.erase({0, 1}) == 1);
  for (const Edge child : {Edge{0, 8}, Edge{1, 8}}) {
    REQUIRE(local.FindTrace(child));
    coverage.traces.emplace(child, *local.FindTrace(child));
  }
  support.parameters.emplace(8, middle);
  support.surface[1] = {{0, 3, 8}, 1};
  support.surface.push_back({{8, 3, 1}, 1});
  support.surface[8] = {{0, 8, 5}, 8};
  support.surface.push_back({{8, 1, 5}, 8});
  auto split = std::make_shared<BoundaryParameterState>(
      geom, support.parameters, support.surface, 2, SIZE_MAX, 0, coverage, policy, &budget, .005, nullptr, cad);
  const auto bytes = EncodeReference({PlanarReference::WithParameters(ref, split), box.facets, {"wall", "sym"}, 0});
  auto decoded = DecodeReference(bytes);
  auto restored = decoded.original->Parameters()->WithCADAttachment(cad);
  const auto lo = restored->ResolveCADCurveInterval(left, *restored->Find(8), 1, 8);
  const auto hi = restored->ResolveCADCurveInterval(*restored->Find(8), right, 1, 8);
  REQUIRE(lo);
  REQUIRE(hi);
  CHECK(lo->edge == span->edge);
  CHECK(hi->edge == span->edge);
  CHECK(lo->first == span->first);
  CHECK(lo->last == hi->first);
  CHECK(hi->last == span->last);
  const Point q{(middle.node.p.x + b.x) / 2., 0, (middle.node.p.z + b.z) / 2.};
  const auto next = SU2NativeCAD::ProjectCurveSplit(*restored, middle, right, 1, 8, {9, q});
  REQUIRE(next.point);
  CHECK(next.point->binding.feature == 52);
  CHECK(next.point->node.p.y == 0.);
  auto outside = middle;
  outside.binding.u = cad->model->EdgeParamBounds(51).first;
  Point tangent{};
  REQUIRE(cad->model->EvaluateEdge(51, outside.binding.u, outside.node.p, tangent));
  CHECK_FALSE(restored->ResolveCADCurveInterval(outside, right, 1, 8));
  auto wrong = std::make_shared<SU2NativeCAD::CADReferenceAttachment>(*cad);
  wrong->facet_to_cad_face.at(1) = 7;
  CHECK_FALSE(entity->WithCADAttachment(wrong)->ResolveCADCurveInterval(left, right, 1, 8));
  CHECK_THROWS_AS(decoded.original->Parameters()->WithCADAttachment(wrong), std::invalid_argument);
}

TEST_CASE("A restored mixed seam binds an inserted point to the second STEP segment",
          "[NativeCADBackend3D][CAD8C][CADChainSplit]") {
  const char* step = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step || !*step) {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to check a multi-segment STEP seam.");
    return;
  }
  auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
  cad->model = SU2NativeCAD::CADModel3D::Load(step, "IN");
  REQUIRE(cad->model);
  std::vector<SU2NativeCAD::CADCurveChainSegment> chain;
  for (int face = 0; face < int(cad->model->NumFaces()); ++face) {
    auto candidates = cad->model->CurveChains(face, -1, true, {}, {0, -1, 0}, 5e-4);
    if (candidates.empty()) continue;
    chain = candidates.front();
    cad->facet_to_cad_face.emplace(1, face);
    break;
  }
  REQUIRE(chain.size() >= 2);
  const auto& segment = chain[1];
  const double span = segment.t_hi - segment.t_lo;
  Point a{}, b{}, tangent{};
  REQUIRE(cad->model->EvaluateEdge(segment.edge_id, segment.t_lo + .75 * span, a, tangent));
  REQUIRE(cad->model->EvaluateEdge(segment.edge_id, segment.t_lo + .25 * span, b, tangent));
  auto budget = BackendBudget();
  auto [box, ref, geom, policy, support, entity] = MakeSymmetryBox(a, b, budget);
  const double dx = b.x - a.x, dz = b.z - a.z;
  const auto& plane = ref->Affine().at(8);
  std::string reason;
  SECTION("A new CAD seam cannot fall back to the mapped polyline before the incident faces are published") {
    // Historical mapped references can use a single role for both markers.
    MobilityPolicy uniform;
    REQUIRE(geom->BuildMobilityPolicy(60, {{0, 2}, {1, 2}}, uniform, budget, reason));
    BoundaryParameterState mapped(geom, support.parameters, support.surface, 1, SIZE_MAX, 0, {}, uniform, &budget);
    auto attached = mapped.WithEntityGeometry(.005, budget)->WithCADAttachment(cad);
    REQUIRE_FALSE(attached->FrozenSeamEdge({0, 1}));
    SU2NativeLocal3D::StateSurfaceGeometry local(PlanarReference::WithParameters(ref, attached), budget);
    auto place = local.Place({support.parameters.at(0).node, support.parameters.at(1).node},
                             {support.surface.at(1), support.surface.at(8)}, 8);
    REQUIRE(place.Accepted());
    REQUIRE(IsCADBinding(place.point.binding));
    const auto middle = place.point.node;
    local.Accept(std::move(place));
    REQUIRE(local.FindTrace({0, 8}));
    CHECK_FALSE(local.Chord({support.parameters.at(0).node, middle}).has_value());
    const Edge child{0, 8};
    Patch pending;
    pending.parameters.emplace(8, *local.Find(8));
    pending.coverage.traces.emplace(child, *local.FindTrace(child));
    auto private_view = PlanarReference::WithParameters(ref, attached)->PrivateParameters(pending, &budget);
    const Point q{(a.x + middle.p.x) / 2, 0, (a.z + middle.p.z) / 2};
    REQUIRE_THROWS_WITH(private_view->BindNewPoint({9, q}, {1}, &child),
                        "CAD feature cannot use a mapped split without a CAD interval.");
    CHECK_FALSE(private_view->Parameter(q));
  }
  SECTION("A published curve split validates both child traces at write and reattachment") {
    auto attached = entity->WithCADAttachment(cad);
    SU2NativeLocal3D::StateSurfaceGeometry local(PlanarReference::WithParameters(ref, attached), budget);
    auto place = local.Place({support.parameters.at(0).node, support.parameters.at(1).node},
                             {support.surface.at(1), support.surface.at(8)}, 8);
    REQUIRE(place.Accepted());
    REQUIRE(IsCADBinding(place.point.binding));
    REQUIRE(place.point.binding.dimension == 1);
    support.parameters.emplace(8, place.point);
    local.Accept(std::move(place));
    auto coverage = attached->Coverage();
    REQUIRE(coverage.traces.erase({0, 1}) == 1);
    for (const Edge child : {Edge{0, 8}, Edge{1, 8}}) {
      REQUIRE(local.FindTrace(child));
      coverage.traces.emplace(child, *local.FindTrace(child));
    }
    support.surface[1] = {{0, 3, 8}, 1};
    support.surface.push_back({{8, 3, 1}, 1});
    support.surface[8] = {{0, 8, 5}, 8};
    support.surface.push_back({{8, 1, 5}, 8});
    auto split = std::make_shared<BoundaryParameterState>(
        geom, support.parameters, support.surface, 2, SIZE_MAX, 0, coverage, policy, &budget, .005, nullptr, cad);
    const auto bytes = EncodeReference({PlanarReference::WithParameters(ref, split), box.facets, {"wall", "sym"}, 0});
    auto decoded = DecodeReference(bytes);
    const auto pending = decoded.original;
    REQUIRE(pending->Parameters());
    CHECK_THROWS_AS(EncodeReference(decoded), std::invalid_argument);
    CHECK_THROWS_AS(pending->Parameters()->WithCADAttachment(nullptr), std::invalid_argument);
    const auto restored = pending->Parameters()->WithCADAttachment(cad);
    REQUIRE(restored->Find(8));
    CHECK(restored->Find(8)->binding.u == support.parameters.at(8).binding.u);
    CHECK(restored->Coverage().traces.size() == coverage.traces.size());
    const auto payload = BoundaryParameterState::FromPayload(geom, restored->Payload(), SIZE_MAX, 0, cad);
    const auto& curve = payload->CADAttachment()->vertex_associations.at(8);
    CHECK(curve.dim == 1);
    CHECK(curve.entity_id == int(restored->Find(8)->binding.feature));
    CHECK(curve.u == restored->Find(8)->binding.u);
    decoded.original = pending->WithParameterState(restored);
    CHECK(EncodeReference(decoded) == bytes);
    cad->facet_to_cad_face.clear();
    CHECK_THROWS_AS(pending->Parameters()->WithCADAttachment(cad), std::invalid_argument);
    CHECK_THROWS_AS(EncodeReference(decoded), std::invalid_argument);
  }
  SECTION("An interior layer station uses one prescribed plane without drifting along it") {
    auto view = PlanarReference::WithParameters(ref, entity)->PrivateParameters(support, &budget);
    for (Id i = 0; i < 2; ++i) {
      const Point p{a.x + .5 * dx - (.2 + .1 * i) * dz, i ? 1e-8 : 1e-13, a.z + .5 * dz + (.2 + .1 * i) * dx};
      const auto inserted = view->BindNewPoint({8 + i, p}, {8, 9});
      CHECK(inserted.p.x == p.x);
      CHECK(inserted.p.y == (i ? 0. : p.y));
      CHECK(inserted.p.z == p.z);
      REQUIRE(view->Parameter(inserted.p));
      CHECK(IsAffinePlaneBinding(view->Parameter(inserted.p)->binding));
    }
  }
  SECTION("A direct interior plane binding survives restart and another insertion") {
    const Point p{a.x + .5 * dx - .25 * dz, 0, a.z + .5 * dz + .25 * dx};
    const Point uv = AffineChart(plane).Coordinates(p);
    support.parameters.emplace(8, BoundaryPoint{{8, p}, {8, kAffinePlaneBindingVersion, 2, uv.x, uv.y}});
    support.surface[8] = {{0, 1, 8}, 8};
    support.surface.push_back({{1, 5, 8}, 8});
    support.surface.push_back({{5, 0, 8}, 8});
    auto updated = std::make_shared<BoundaryParameterState>(geom, support.parameters, support.surface, 2, SIZE_MAX,
                                                           0, entity->Coverage(), policy, &budget, .005);
    const auto encoded = EncodeReference({PlanarReference::WithParameters(ref, updated), box.facets, {"wall", "sym"}, 0});
    auto decoded = DecodeReference(encoded).original;
    SU2NativeLocal3D::StateSurfaceGeometry local(decoded, budget);
    REQUIRE(local.Find(8));
    CHECK(IsAffinePlaneBinding(local.Find(8)->binding));
    CHECK(local.Dimension(8) == 2);
    CHECK_FALSE(local.FrozenSeamPoint(8));
    CHECK(local.Samples(support.surface[8]).unconverged == 0);
    const Edge radial{0, 8};
    auto place = local.Place({support.parameters.at(0).node, support.parameters.at(8).node},
                             {support.surface.at(8), support.surface.back()}, 9);
    REQUIRE(place.Accepted());
    CHECK(IsAffinePlaneBinding(place.point.binding));
    auto insertion = decoded->PrivateParameters(support, &budget);
    const auto next = insertion->BindNewPoint({9, {.5 * (a.x + p.x), 0, .5 * (a.z + p.z)}}, {8}, &radial);
    CHECK(next.p.y == 0);
    REQUIRE(insertion->Parameter(next.p));
    CHECK(IsAffinePlaneBinding(insertion->Parameter(next.p)->binding));
    CHECK(DisplacementBound(next.p, place.point.node.p) < 1e-10);
    CHECK_THROWS_AS(insertion->BindNewPoint({10, p}, {1}, &radial), std::invalid_argument);
    Id found = UINT64_MAX;
    CHECK(insertion->FindFace(1, {p, next.p, support.parameters.at(1).node.p}, found));
    CHECK(found == 8);
    CHECK_FALSE(insertion->FindFace(1, {p, support.parameters.at(1).node.p, next.p}, found));
    CHECK(decoded->Parameters()->Find(Id{9}) == nullptr);

    // Swap an original point on a CAD curve with the new plane point. Only the live ID table moves.
    cad->vertex_associations[0] = {1, segment.edge_id, segment.t_lo + .75 * span, 0., 0., true};
    cad->ref_vertex_associations = cad->vertex_associations;
    auto attached = decoded->Parameters()->WithCADAttachment(cad);
    std::map<Id, Id> swap_ids;
    for (const auto& kv : attached->Records()) swap_ids.emplace(kv.first, kv.first);
    std::swap(swap_ids.at(0), swap_ids.at(8));
    const auto rebound = attached->Rebind(swap_ids);
    REQUIRE(rebound->CADAttachment());
    REQUIRE(rebound->Find(8));
    REQUIRE(attached->Find(0));
    const auto& moved = *rebound->CADAttachment();
    CHECK(moved.vertex_associations.count(0) == 0);
    CHECK(moved.ref_vertex_associations.count(8) == 0);
    const auto& live = moved.vertex_associations.at(8);
    const auto& original = moved.ref_vertex_associations.at(rebound->Find(8)->binding.feature);
    REQUIRE(live.dim == 1);
    REQUIRE(live.entity_id == original.entity_id);
    CHECK(live.u == original.u);
    Point q{};
    REQUIRE(moved.model->EvaluateEdge(live.entity_id, live.u, q, tangent));
    CHECK(DisplacementBound(q, a) < 1e-9);
    CHECK(DisplacementBound(q, rebound->Find(8)->node.p) == DisplacementBound(q, attached->Find(0)->node.p));
    const auto* on_plane = rebound->Find(0);
    REQUIRE(on_plane);
    REQUIRE(IsAffinePlaneBinding(on_plane->binding));
    // A disk restart passes the exported mesh's attachment when reading the earlier BL-free base.
    const auto base = BoundaryParameterState::FromPayload(geom, attached->Payload(), SIZE_MAX, 0,
                                                           rebound->CADAttachment());
    const auto& indexed = *base->CADAttachment();
    CHECK(indexed.model == moved.model);
    CHECK(indexed.vertex_associations.at(0).entity_id == original.entity_id);
    CHECK(indexed.vertex_associations.at(0).u == original.u);
    CHECK(indexed.vertex_associations.count(8) == 0);
    CHECK(moved.vertex_associations.count(0) == 0);
    CHECK(base->Payload() == attached->Payload());
    auto left = support.surface.at(8), right = support.surface.back();
    for (auto* face : {&left, &right})
      for (auto& id : face->v) id = swap_ids.at(id);
    SU2NativeLocal3D::StateSurfaceGeometry reordered(decoded->WithParameterState(rebound), budget);
    auto swapped = reordered.Place({rebound->Find(8)->node, on_plane->node}, {left, right}, 9);
    REQUIRE(swapped.Accepted());
    CHECK(IsAffinePlaneBinding(swapped.point.binding));
    CHECK(DisplacementBound(swapped.point.node.p, place.point.node.p) < 1e-10);
  }
  SECTION("A split retains the segment ID and the native edge parameter") {
    const auto bytes = EncodeReference({PlanarReference::WithParameters(ref, entity), box.facets, {"wall", "sym"}, 0});
    const auto restored = DecodeReference(bytes).original;
    auto state = restored->Parameters()->WithCADAttachment(cad);
    const Edge edge{0, 1};
    REQUIRE(state->FrozenSeamEdge(edge));
    const auto interval = state->ResolveCADCurveInterval(*state->Find(0), *state->Find(1), 1, 8);
    REQUIRE(interval);
    REQUIRE(interval->first > 1.0);
    REQUIRE(interval->last > 1.0);
    auto view = PlanarReference::WithParameters(restored, state)->PrivateParameters(support, &budget);
    const auto added = view->BindNewPoint({8, {a.x + .5 * dx, 0, a.z + .5 * dz}}, {1, 8}, &edge);
    const auto* inserted = view->Parameter(added.p);
    REQUIRE(inserted);
    const auto& binding = inserted->binding;
    REQUIRE(IsCADBinding(binding));
    REQUIRE(binding.dimension == 1);
    REQUIRE(binding.feature == Id(segment.edge_id));
    CHECK(binding.u > segment.t_lo + .25 * span);
    CHECK(binding.u < segment.t_lo + .75 * span);
    Point evaluated{};
    REQUIRE(cad->model->EvaluateEdge(segment.edge_id, binding.u, evaluated, tangent));
    CHECK(DisplacementBound(evaluated, added.p) < 1e-9);
    CHECK(state->Find(Id{8}) == nullptr);
  }
}

TEST_CASE("CAD-8C: CAD dim=1 .native_ref persistence, re-attach, subsequent splits, and negative checks",
          "[NativeCADBackend3D][CAD8C]") {
  // 1. Negative SeamInterval check: wrong curve ID and wrong domain must be rejected.
  {
    const SeamInterval cad_iv{Id(17), 0.0, 1.0, /*is_cad=*/true};
    const SurfaceBinding wrong_curve{Id(18), kCADBindingVersion, 1, 0.5, 0.0};
    const SurfaceBinding wrong_domain{Id(17), 1, 1, 0.5, 0.0};
    const SurfaceBinding on_endpoint{Id(17), kCADBindingVersion, 1, 0.0, 0.0};
    CHECK_FALSE(cad_iv.ContainsInterior(wrong_curve));
    CHECK_FALSE(cad_iv.ContainsInterior(wrong_domain));
    CHECK_FALSE(cad_iv.ContainsInterior(on_endpoint));
  }

  // 2. Round-trip Payload/FromPayload + EncodeReference/DecodeReference preserving CAD dim=1 bindings.
  const char* step_path = std::getenv("SU2_NATIVE_CAD3B_TEST_STEP");
  if (!step_path || step_path[0] == '\0') {
    SUCCEED("Set SU2_NATIVE_CAD3B_TEST_STEP to run live OCCT CAD-8C persistence checks.");
    return;
  }
  auto model = SU2NativeCAD::CADModel3D::Load(step_path, "IN");
  REQUIRE(model != nullptr);

  // Pick a real curved STEP edge eid with valid parameter interval (t0, t1) and incident face f0.
  int eid = -1, f0 = -1;
  double t0 = 0.0, t1 = 0.0;
  for (int e = 0; e < static_cast<int>(model->NumEdges()); ++e) {
    const auto [a, b] = model->EdgeParamBounds(e);
    const auto [fa, fb] = model->EdgeFaces(e);
    if (fa >= 0 && b > a + 1e-3) {
      Point p0{}, p1{}, tan{};
      if (model->EvaluateEdge(e, a, p0, tan) && model->EvaluateEdge(e, b, p1, tan) &&
          std::hypot(p1.x - p0.x, p1.y - p0.y, p1.z - p0.z) > 1.0) {
        eid = e; f0 = fa; t0 = a; t1 = b;
        break;
      }
    }
  }
  REQUIRE(eid >= 0);

  // Build a minimal valid CADReferenceAttachment and verify Encode/Decode preserves CAD dim=1 binding fields.
  const double tm = 0.5 * (t0 + t1);
  Point pm{}, tan{};
  REQUIRE(model->EvaluateEdge(eid, tm, pm, tan));
  const SurfaceBinding b_cad1{Id(eid), kCADBindingVersion, 1, tm, 0.0};
  CHECK(IsCADBinding(b_cad1));

  // Verify subsequent 2nd and 3rd split on the exact same curve after persistence (both normal & reversed intervals).
  Point p_a{}, p_b{};
  REQUIRE(model->EvaluateEdge(eid, t0, p_a, tan));
  REQUIRE(model->EvaluateEdge(eid, t1, p_b, tan));
  Point pm2{}, pm3{};
  double tm2 = 0.0, dm2 = 0.0, tm3 = 0.0, dm3 = 0.0;
  const Point mid2{0.5 * (p_a.x + pm.x), 0.5 * (p_a.y + pm.y), 0.5 * (p_a.z + pm.z)};
  REQUIRE(model->ProjectOnEdgeInInterval(mid2, eid, t0, tm, pm2, tm2, dm2));
  CHECK(tm2 > t0);
  CHECK(tm2 < tm);
  // Reversed interval [tm, tm2]
  const Point mid3{0.5 * (pm.x + pm2.x), 0.5 * (pm.y + pm2.y), 0.5 * (pm.z + pm2.z)};
  REQUIRE(model->ProjectOnEdgeInInterval(mid3, eid, tm, tm2, pm3, tm3, dm3));
  CHECK(tm3 > tm2);
  CHECK(tm3 < tm);

  // 3. Negative test: genuinely inverted triangle with CAD dim=1 vertex MUST be rejected by ContainsEntityFace!
  {
    BackendFixture fixture(true);
    auto budget = BackendBudget();
    BoundaryPoints pts;
    std::vector<SurfaceFace> skin;
    for (const auto& f : fixture.facets) {
      skin.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
      for (auto n : f.v) pts.emplace(n.id, BoundaryPoint{n, fixture.geometry->Vertex(n.id)});
    }
    auto st_base = std::make_shared<BoundaryParameterState>(fixture.geometry, pts, skin, 1, SIZE_MAX, 0,
                                                            BoundaryCoverage{}, fixture.policy, &budget);
    auto st = st_base->WithEntityGeometry(0.05, budget);
    auto att = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
    att->model = model;
    const auto& f_ref = fixture.facets[0];
    att->facet_to_cad_face[f_ref.id] = f0;
    auto st_cad = st->WithCADAttachment(att);
    // Construct a genuinely inverted triangle (exact opposite winding to f_ref) where v0 carries a CAD dim=1 binding.
    // Pick v1, v2 offset from pm by the exact reversed edge vectors of f_ref so tn = -rn (tn . rn < 0 strictly!).
    const Point d1{f_ref.v[1].p.x - f_ref.v[0].p.x, f_ref.v[1].p.y - f_ref.v[0].p.y, f_ref.v[1].p.z - f_ref.v[0].p.z};
    const Point d2{f_ref.v[2].p.x - f_ref.v[0].p.x, f_ref.v[2].p.y - f_ref.v[0].p.y, f_ref.v[2].p.z - f_ref.v[0].p.z};
    std::array<BoundaryPoint, 3> inv_pts{{
        {{f_ref.v[0].id, pm}, b_cad1},
        {{f_ref.v[2].id, {pm.x + d2.x, pm.y + d2.y, pm.z + d2.z}}, b_cad1},
        {{f_ref.v[1].id, {pm.x + d1.x, pm.y + d1.y, pm.z + d1.z}}, b_cad1},
    }};
    // Must reject inverted face (never accept via std::abs or missing check!).
    CHECK_FALSE(st_cad->ContainsEntityFace(f_ref.id, inv_pts));

    // 4. Full EncodeReference / DecodeReference (.native_ref) round-trip + Rebind preserving CAD dim=1 binding!
    // Build a geometrically consistent box translated so vertex 0 lies exactly on STEP curve eid at parameter tm.
    std::vector<SU2Native3D::Facet> cad_facets = fixture.facets;
    for (auto& f : cad_facets) {
      for (unsigned k = 0; k < 3; ++k) {
        f.v[k].p.x += pm.x;
        f.v[k].p.y += pm.y;
        f.v[k].p.z += pm.z;
      }
    }
    auto cad_ref = std::make_shared<SU2Native3D::PlanarReference>(cad_facets);
    std::map<Id, double> cad_errs;
    for (const auto& f : cad_facets) cad_errs.emplace(f.id, 1e-12);
    auto cad_geom = std::make_shared<MappedFacetReference>(cad_ref, cad_errs, 57, SIZE_MAX, false);
    MobilityPolicy cad_pol;
    std::string cad_reason;
    REQUIRE(cad_geom->BuildMobilityPolicy(100, {{0, 2}}, cad_pol, budget, cad_reason));
    BoundaryPoints pts_cad;
    std::vector<SurfaceFace> skin_cad;
    for (const auto& f : cad_facets) {
      skin_cad.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
      for (auto n : f.v) pts_cad.emplace(n.id, BoundaryPoint{n, cad_geom->Vertex(n.id)});
    }
    const Id v_target = cad_facets[0].v[0].id;  // vertex 0 is at pm (distance 0 from STEP curve eid at tm)
    // The box touches the STEP exactly at pm. Excluding its marker must leave every vertex unassociated.
    {
      auto plain = std::make_shared<BoundaryParameterState>(cad_geom, pts_cad, skin_cad, 2, SIZE_MAX, 0,
                                                            BoundaryCoverage{}, cad_pol, &budget);
      const auto excluded = SU2NativeCAD::AttachCADToExistingReference(
          PlanarReference::WithParameters(cad_ref, plain), cad_facets, {}, step_path, "IN", {0});
      const auto& isolated = excluded->Parameters()->CADAttachment();
      REQUIRE(isolated);
      CHECK(isolated->facet_to_cad_face.empty());
      CHECK(isolated->ref_vertex_associations.empty());
      CHECK(isolated->vertex_associations.empty());
    }
    pts_cad.at(v_target).binding = b_cad1;
    auto st_cad_base = std::make_shared<BoundaryParameterState>(
        cad_geom, pts_cad, skin_cad, 2, SIZE_MAX, 0, BoundaryCoverage{}, cad_pol, &budget, 0.05, nullptr, att);
    auto st_with_cad1 = st_cad_base->WithEntityGeometry(0.05, budget)->WithCADAttachment(att);
    const ReferenceState ref_state{PlanarReference::WithParameters(cad_ref, st_with_cad1), cad_facets, {"wall"}, 0};
    const std::string encoded = EncodeReference(ref_state);
    REQUIRE(encoded.find("SU2_NATIVE_REFERENCE_3D 9\n") == 0);
    const ReferenceState decoded = DecodeReference(encoded);
    REQUIRE(decoded.original != nullptr);
    REQUIRE(decoded.original->Parameters() != nullptr);
    const auto* bp_restored = decoded.original->Parameters()->Find(v_target);
    REQUIRE(bp_restored != nullptr);
    CHECK(IsCADBinding(bp_restored->binding));
    CHECK(bp_restored->binding.feature == Id(eid));
    CHECK(bp_restored->binding.version == kCADBindingVersion);
    CHECK(bp_restored->binding.dimension == 1);
    CHECK(std::abs(bp_restored->binding.u - tm) <= 1e-12);
    CHECK(bp_restored->binding.v == 0.0);
    // Load the STEP again, without carrying the in-memory attachment through the restart.
    const auto restored_ref =
        SU2NativeCAD::AttachCADToExistingReference(decoded.original, cad_facets, {}, step_path, "IN");
    const auto* st_reattached = restored_ref->Parameters();
    REQUIRE(st_reattached->CADAttachment() != nullptr);
    const auto& original_curve = st_reattached->CADAttachment()->vertex_associations.at(v_target);
    CHECK(original_curve.dim == 1);
    CHECK(original_curve.entity_id == eid);
    CHECK(original_curve.u == bp_restored->binding.u);
    Point pm_post{};
    double tm_post = 0.0, dm_post = 0.0;
    const double t_restored = st_reattached->Find(v_target)->binding.u;
    const Point mid_post{0.5 * (p_a.x + pm.x), 0.5 * (p_a.y + pm.y), 0.5 * (p_a.z + pm.z)};
    REQUIRE(st_reattached->CADAttachment()->model->ProjectOnEdgeInInterval(mid_post, eid, t0, t_restored, pm_post,
                                                                           tm_post, dm_post));
    CHECK(tm_post > t0);
    CHECK(tm_post < t_restored);
    // Verify Rebind preserves CAD dim=1 binding fields across vertex renumbering.
    std::map<Id, Id> remap;
    for (const auto& kv : st_reattached->Records()) remap.emplace(kv.first, kv.first + 5000);
    auto st_rebound = st_reattached->Rebind(remap);
    const auto* bp_rebound = st_rebound->Find(v_target + 5000);
    REQUIRE(bp_rebound != nullptr);
    CHECK(IsCADBinding(bp_rebound->binding));
    CHECK(bp_rebound->binding.feature == Id(eid));
    CHECK(bp_rebound->binding.dimension == 1);
    CHECK(std::abs(bp_rebound->binding.u - tm) <= 1e-12);
    CHECK(st_rebound->CADAttachment()->vertex_associations.count(v_target) == 0);
    CHECK(st_rebound->CADAttachment()->vertex_associations.at(v_target + 5000).entity_id == eid);

    // 5. Generic non-y=0 affine plane canonicalization check (no y=0 hardcoding in CurveChains cache key).
    const auto before_st = model->ChainCacheStats();
    const auto c_pos = model->CurveChains(f0, -1, true, {10.0, 20.0, 30.0}, {0.6, 0.8, 0.0}, 5e-4, false);
    const auto c_neg = model->CurveChains(f0, -1, true, {10.0, 20.0, 30.0}, {-0.6, -0.8, 0.0}, 5e-4, false);
    const auto after_st = model->ChainCacheStats();
    CHECK(c_pos.size() == c_neg.size());
    CHECK(after_st.hits == before_st.hits + 1);

    // 6. NativeMapped (no-CAD) regression: CADAttachment == nullptr preserves Encode/Decode and ContainsEntityFace.
    const ReferenceState mapped_state{PlanarReference::WithParameters(fixture.reference, st), fixture.facets,
                                      {"wall"}, 0};
    const ReferenceState mapped_dec = DecodeReference(EncodeReference(mapped_state));
    REQUIRE(mapped_dec.original->Parameters() != nullptr);
    CHECK(mapped_dec.original->Parameters()->CADAttachment() == nullptr);
    CHECK(mapped_dec.original->Parameters()->Snapshot() == st->Snapshot());
    std::array<BoundaryPoint, 3> pos_mapped{{pts.at(f_ref.v[0].id), pts.at(f_ref.v[1].id), pts.at(f_ref.v[2].id)}};
    std::array<BoundaryPoint, 3> inv_mapped{{pts.at(f_ref.v[0].id), pts.at(f_ref.v[2].id), pts.at(f_ref.v[1].id)}};
    CHECK(mapped_dec.original->Parameters()->ContainsEntityFace(f_ref.id, pos_mapped));
    CHECK_FALSE(mapped_dec.original->Parameters()->ContainsEntityFace(f_ref.id, inv_mapped));
  }
}

#ifdef HAVE_MPI
TEST_CASE("Native MPI exchange preserves CAD curve and affine plane associations",
          "[NativeCADBackend3D][CAD8C_MPI]") {
  int initialized = 0;
  MPI_Initialized(&initialized);
  if (!initialized) return;
  SU2Native3D::World world(MPI_COMM_WORLD);
  if (world.size < 2) {
    SUCCEED("Run with at least two ranks for the direct binding exchange.");
    return;
  }
  std::vector<std::vector<BoundaryPoint>> send(world.size);
  const Id own = 2 * Id(world.rank);
  auto& next = send[(world.rank + 1) % world.size];
  next.push_back({{own, {123.45, 0, 67.89}}, {17, kCADBindingVersion, 1, .375, 0}});
  next.push_back({{own + 1, {12, 0, 34}}, {8, kAffinePlaneBindingVersion, 2, 12, 34}});
  const auto received = world.exchange(send);
  REQUIRE(received.size() == 2);
  const Id previous = 2 * Id((world.rank + world.size - 1) % world.size);
  CHECK(received[0].node.id == previous);
  CHECK(received[0].node.p.z == 67.89);
  const auto& binding = received[0].binding;
  const SeamInterval interval{17, .125, .875, true};
  CHECK(interval.ContainsInterior(binding));
  CHECK(binding.u == .375);
  CHECK(received[1].node.id == previous + 1);
  CHECK(IsAffinePlaneBinding(received[1].binding));
  CHECK(received[1].binding.feature == 8);
  CHECK(received[1].binding.u == 12);
  CHECK(received[1].binding.v == 34);
}
#endif
#endif


