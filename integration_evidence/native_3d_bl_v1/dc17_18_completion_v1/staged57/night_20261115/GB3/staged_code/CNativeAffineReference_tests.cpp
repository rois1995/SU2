/*!
 * \file CNativeAffineReference_tests.cpp
 * \brief Rotated finite affine geometry, disconnected components and body-footprint barriers.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "catch.hpp"
#include "../../../Common/src/adaptation/CNativeAdjacent_internal.hpp"
#include "../../../Common/src/adaptation/CNativePredicates3D_internal.hpp"
#include "../../../Common/include/adaptation/CNativeWallGeometryLaw3D.hpp"
#include "../../../Common/include/adaptation/CNativeBoundary3D.hpp"
#include "../../../Common/include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../../Common/include/adaptation/CNativeImport3D.hpp"
#include "../../../Common/include/adaptation/CNativeOptimize3D.hpp"
#include "../../../Common/include/adaptation/CNativeGeometryBackend3D.hpp"
#include "../../../Common/include/adaptation/CNativePointConstruction3D.hpp"
#include <fstream>
#include <iomanip>
#include <iterator>
#include <chrono>
#include <cstdlib>
#include <sstream>
#include <set>
#include <map>
#include <vector>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <optional>
#include "../../../Common/src/adaptation/CNativePlanarPatch_internal.hpp"
#include "../../../Common/src/adaptation/CNativePlaneLift_internal.hpp"
#include "../../../Common/include/adaptation/CNativeGeometryValidation2D.hpp"
#include <cstring>
#include <random>
#include <type_traits>
using namespace SU2NativeGeometry;
namespace {
AffineAuthority Authority(unsigned dimension) {
  return {17,3,dimension,{2.1,-.7,dimension==2?0.:.8},dimension==2?Point{.37,.82,0}:Point{.37,-.61,.82},1e-13};
}
std::vector<AffineAuthority> Definitions() {
  auto a=Authority(2),b=a,c=Authority(3),d=c,e=c;
  b.identity=18;b.normal={-.92,.37,0};
  c.identity=19;d.identity=20;d.normal={-1.3,.27,.45};
  e.identity=21;e.normal={.12,-1.1,.4};return {a,b,c,d,e};
}
std::vector<SU2Native3D::Facet> MultipleFootprints(const AffineChart& chart) {
  std::map<std::pair<int,int>,SU2Native3D::Node> nodes;
  auto point=[&](int i,int j){const auto key=std::make_pair(i,j);return nodes.emplace(key,SU2Native3D::Node{Id(100*j+i),chart.Lift({double(i),double(j),0})}).first->second;};
  std::vector<SU2Native3D::Facet> faces;
  auto tile=[&](int i,int j){auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
    faces.push_back({Id(faces.size()),7,{a,b,c}});faces.push_back({Id(faces.size()),7,{a,c,d}});};
  for(int i=0;i<6;++i)for(int j=0;j<4;++j)if(!((j==1&&(i==1||i==4)) || (j==3&&i==2)))tile(i,j);
  tile(8,0);return faces;
}
}
TEST_CASE("Affine geometry charts bound rotated binary64 lifting without exact coplanarity", "[NativeAffineGeometry]") {
  std::ofstream samples("affine_lift_samples.json");samples<<std::setprecision(17)<<"[";bool first=true;
  for(const auto definition:Definitions()) {
    const auto dimension=definition.dimension;const AffineChart chart(definition);
    CHECK(chart.Authority().identity==definition.identity);CHECK(chart.Authority().version==3);
    for(unsigned i=0;i<64;++i) {
      const Point parameter{double(i)/17-.9,dimension==3?double((31*i)%67)/19-.8:0.,0};
      const auto p=chart.Lift(parameter);const auto q=chart.Coordinates(p);
      CHECK(q.x==parameter.x);CHECK(q.y==parameter.y);CHECK(q.z==0);
      const auto error=chart.ErrorBound(p);CHECK(error<=definition.maximum_error);
      const auto projected=chart.Project(p);CHECK(chart.ErrorBound(projected)<=definition.maximum_error);
      CHECK(projected.x==p.x);CHECK(projected.y==p.y);CHECK(projected.z==p.z);
      if(!first)samples<<',';first=false;
      samples<<"{\"dimension\":"<<dimension<<",\"normal\":["<<definition.normal.x<<','<<definition.normal.y<<','<<definition.normal.z
        <<"],\"origin\":["<<definition.origin.x<<','<<definition.origin.y<<','<<definition.origin.z
        <<"],\"point\":["<<p.x<<','<<p.y<<','<<p.z<<"],\"bound\":"<<error<<"}";
    }
    auto invalid=definition;invalid.maximum_error=0;CHECK_THROWS(AffineChart{invalid});
    invalid=definition;invalid.normal={};CHECK_THROWS(AffineChart{invalid});
    invalid=definition;invalid.version=0;CHECK_THROWS(AffineChart{invalid});
    CHECK_THROWS(chart.Lift({0,0,1}));
  }
  samples<<"]\n";REQUIRE(bool(samples));
  auto unrepresentable=Authority(3);unrepresentable.maximum_error=std::numeric_limits<double>::denorm_min();
  CHECK_THROWS(AffineChart(unrepresentable).Lift({.123,.456,0}));
}
TEST_CASE("Finite symmetry lines preserve separated body footprints in arbitrary charts", "[NativeAffineGeometry]") {
  const auto definition=Definitions().at(GENERATE(0u,1u));const AffineChart chart(definition);
  auto node=[&](Id id,double x){return SU2Native3D::Node{id,chart.Lift({x,0,0})};};
  const auto a=node(10,0),b=node(11,.5),c=node(12,1),d=node(13,2),e=node(14,3),f=node(15,4),g=node(16,5);
  const std::vector<LineEdge> edges{{20,a,b},{21,b,c},{22,d,e},{23,f,g}};
  const FiniteLineReference line(definition,edges);CHECK(line.Components()==3);CHECK(line.ResidentBytes()>sizeof(line));
  auto p=[&](double x){return chart.Lift({x,0,0});};
  for(double x:{0.,.5,1.,2.,3.,4.,5.})CHECK(line.Contains(p(x)));
  for(double x:{-.1,1.5,3.5,5.1})CHECK_FALSE(line.Contains(p(x)));
  CHECK(line.ContainsSegment(p(.1),p(.9)));CHECK(line.ContainsSegment(p(.9),p(.1)));
  CHECK_FALSE(line.ContainsSegment(p(.5),p(2.5)));CHECK_FALSE(line.ContainsSegment(p(2.5),p(4.5)));
  CHECK(line.FeaturesIntersecting(p(.5),p(4.5))==std::vector<Id>{12,13,14,15});
  CHECK_THROWS(line.Project(p(1.5)));
  auto offset=p(.2);offset.x+=.01*definition.normal.x;offset.y+=.01*definition.normal.y;
  CHECK(line.Contains(line.Project(offset)));
  auto reversed=edges;std::reverse(reversed.begin(),reversed.end());const FiniteLineReference reordered(definition,reversed);
  CHECK(reordered.FeaturesIntersecting(p(.5),p(4.5))==line.FeaturesIntersecting(p(.5),p(4.5)));
  auto overlap=edges;overlap.push_back({24,node(17,.75),node(18,1.25)});CHECK_THROWS(FiniteLineReference(definition,overlap));
  auto conflict=edges;conflict[1].a.p=chart.Lift({.6,0,0});CHECK_THROWS(FiniteLineReference(definition,conflict));
  auto branch=edges;branch.push_back({24,b,node(19,.75)});CHECK_THROWS(FiniteLineReference(definition,branch));
  CHECK_THROWS(FiniteLineReference(definition,edges,1));CHECK(line.ContainsSegment(p(.1),p(.9)));
}
TEST_CASE("Finite rotated planes retain multiple holes concavity and disconnected regions", "[NativeAffineGeometry]") {
  const auto definition=Definitions().at(GENERATE(2u,3u,4u));const AffineChart chart(definition);const auto facets=MultipleFootprints(chart);
  const FinitePlaneReference plane(definition,facets);CHECK(plane.Components()==2);CHECK(plane.ResidentBytes()>sizeof(plane));
  auto p=[&](double x,double y){return chart.Lift({x,y,0});};
  for(auto xy:std::vector<std::array<double,2>>{{.5,.5},{3.5,1.5},{8.5,.5},{1,1},{4,2}})CHECK(plane.Contains(p(xy[0],xy[1])));
  for(auto xy:std::vector<std::array<double,2>>{{1.5,1.5},{4.5,1.5},{2.5,3.5},{7,.5}})CHECK_FALSE(plane.Contains(p(xy[0],xy[1])));
  CHECK(plane.ContainsSegment(p(0,0),p(6,0)));CHECK(plane.ContainsSegment(p(1,1),p(2,1)));
  CHECK(plane.ContainsSegment(p(0,2),p(2,0))); // Tangency at the first body's corner is allowed.
  CHECK_FALSE(plane.ContainsSegment(p(0,1.5),p(6,1.5)));
  CHECK_FALSE(plane.ContainsSegment(p(1,1),p(2,2))); // Endpoints are on the hole, chord is inside it.
  CHECK_FALSE(plane.ContainsSegment(p(1,1.5),p(2,1.5))); // Both endpoints lie strictly inside hole edges.
  CHECK_FALSE(plane.ContainsSegment(p(1.5,1),p(1.5,2)));
  CHECK(plane.ContainsSegment(p(.5,1.5),p(1,1.5)));
  CHECK(plane.ContainsSegment(p(1,1.5),p(.5,1.5)));
  CHECK_FALSE(plane.ContainsSegment(p(1,4),p(4,4)));CHECK_FALSE(plane.ContainsSegment(p(5,.5),p(8.5,.5)));
  CHECK(plane.ContainsFace({p(0,0),p(6,0),p(3,.5)}));
  CHECK_FALSE(plane.ContainsFace({p(1,1),p(2,1),p(2,2)}));
  CHECK_FALSE(plane.ContainsFace({p(0,0),p(6,0),p(3,3)}));
  // This hole is below the exact centroid: its border must still exclude the face interior.
  CHECK_FALSE(plane.ContainsFace({p(.1,3.9),p(1,.1),p(1.9,3.9)}));
  CHECK(plane.ContainsFace({p(.1,2.1),p(1.9,2.1),p(1,3.9)}));
  CHECK_FALSE(plane.ContainsFace({p(5,.5),p(8.5,.5),p(8.5,.75)}));
  CHECK(plane.FeaturesIntersecting(p(.5,1.5),p(5.5,1.5)).size()==4);
  CHECK_THROWS(plane.Project(p(1.5,1.5)));CHECK_THROWS(FinitePlaneReference(definition,facets,1));
  auto reversed=facets;std::reverse(reversed.begin(),reversed.end());
  const FinitePlaneReference reordered(definition,reversed);CHECK(reordered.Components()==2);
  CHECK_FALSE(reordered.ContainsSegment(p(1,1),p(2,2)));CHECK(reordered.ContainsSegment(p(0,2),p(2,0)));
  auto relabeled=facets;for(size_t i=0;i<relabeled.size();++i)relabeled[i].marker=i%5;
  const FinitePlaneReference labels(definition,relabeled);CHECK(labels.Components()==2);
  CHECK(labels.Contains(p(.5,.5)));CHECK_FALSE(labels.Contains(p(1.5,1.5)));
  CHECK(labels.ContainsSegment(p(0,2),p(2,0)));CHECK_FALSE(labels.ContainsFace({p(0,0),p(6,0),p(3,3)}));
  auto inverted=facets;for(auto& facet:inverted)std::swap(facet.v[1],facet.v[2]);
  const FinitePlaneReference opposite(definition,inverted);CHECK(opposite.Components()==2);
  CHECK_FALSE(opposite.Contains(p(1.5,1.5)));CHECK(opposite.ContainsSegment(p(0,2),p(2,0)));
  CHECK(opposite.ContainsSegment(p(0,0),p(6,0)));
  auto bad=facets;bad.push_back(facets.front());CHECK_THROWS(FinitePlaneReference(definition,bad));
  bad=facets;std::swap(bad[0].v[1],bad[0].v[2]);CHECK_THROWS(FinitePlaneReference(definition,bad));
  bad=facets;bad[0].v[0].p.z+=1e-5;CHECK_THROWS(FinitePlaneReference(definition,bad));
  bad=facets;bad[0].v[2].p.z=std::nextafter(bad[0].v[2].p.z,INFINITY);
  CHECK_THROWS(FinitePlaneReference(definition,bad)); // Even within the plane error, a shared ID has one coordinate.
  CHECK(plane.Contains(p(.5,.5)));
}

TEST_CASE("Declared geometry cannot alias the original physical-source tag", "[NativeAffineGeometry]") {
  SU2Native3D::Facet f{UINT64_MAX,0,{{{0,{1,0,0}},{1,{0,1,0}},{2,{0,0,1}}}}};
  SU2Native3D::AnalyticSurface sphere;
  CHECK_THROWS(SU2Native3D::PlanarReference({f},SIZE_MAX,{{UINT64_MAX,sphere}}));
  const auto definition=Authority(3);const AffineChart chart(definition);
  f.v={{{0,chart.Lift({0,0,0})},{1,chart.Lift({1,0,0})},{2,chart.Lift({0,1,0})}}};
  CHECK_THROWS(SU2Native3D::PlanarReference({f},SIZE_MAX,{},{{UINT64_MAX,definition}}));
}

TEST_CASE("Simultaneous affine adoption preserves every mapping contract and remains idempotent", "[NativeAffineGeometry]") {
  for(unsigned dimension:{2u,3u}) {
    auto a=Authority(dimension),b=a;b.identity++;b.normal={-.61,.37,dimension==3?.23:0};
    const Point original{2.100003,-.700002,dimension==3?.800001:0};
    const auto projected=ProjectIntersection(original,{a,b});
    CHECK(AffineChart(a).ErrorBound(projected)<=a.maximum_error);
    CHECK(AffineChart(b).ErrorBound(projected)<=b.maximum_error);
    const auto again=ProjectIntersection(projected,{a,b});
    CHECK(again.x==projected.x);CHECK(again.y==projected.y);CHECK(again.z==projected.z);
    CHECK(DisplacementBound(projected,projected)==0);
    const long double l1=std::abs((long double)original.x-projected.x)+std::abs((long double)original.y-projected.y)+std::abs((long double)original.z-projected.z);
    CHECK(DisplacementBound(original,projected)>=l1);
    auto conflict=a;conflict.identity+=3;conflict.origin.x+=1;
    CHECK_THROWS(ProjectIntersection(original,{a,conflict}));
    conflict=a;conflict.identity+=3;conflict.normal.y+=1e-15;
    CHECK_THROWS(ProjectIntersection(original,{a,conflict}));
  }
  auto a=Authority(3),b=a,c=a;b.identity++;c.identity+=2;
  b.normal={0,1,0};c.normal={0,0,1};
  const auto projected=ProjectIntersection({3,2,1},{a,b,c});
  for(const auto& g:{a,b,c})CHECK(AffineChart(g).ErrorBound(projected)<=g.maximum_error);
  CHECK_THROWS(DisplacementBound({INFINITY,0,0},{0,0,0}));
  auto zero=Authority(3);zero.maximum_error=0;CHECK_THROWS(ProjectIntersection({0,0,0},{zero}));
}

TEST_CASE("Source columns are bounded proposals and finite-face clearance is conservatively admitted", "[NativeAffineSourceGeometry]") {
  const std::array<Point,3> x{{{0,0,0},{0,0,1},{0,1,0}}},y{{{0,0,0},{1,0,0},{0,0,1}}};
  uint64_t work=0;const auto column=SourceColumn({0,0,0},{x,y},1e-6,work,100);
  CHECK(column.x<0);CHECK(column.y<0);CHECK(column.z==0);CHECK(work>0);CHECK(work<=100);
  auto outer=x;for(auto& p:outer)p.x=-8e-6;
  CHECK(SourceFacesSeparated(x,outer,4e-6));CHECK_FALSE(SourceFacesSeparated(x,outer,1e-5));
  CHECK_FALSE(SourceFacesSeparated(x,x,1e-8));
  auto rotated=x;for(auto& p:rotated){const auto q=p;p={q.x+.37*q.y-.61*q.z,q.y+.23*q.z,q.z};}
  auto shifted=rotated;for(auto& p:shifted)p.x-=1e-3;
  CHECK(SourceFacesSeparated(rotated,shifted,1e-5));
  uint64_t exhausted=0;CHECK_THROWS(SourceColumn({0,0,0},{x,y},1e-6,exhausted,0));
  auto opposite=x;std::swap(opposite[1],opposite[2]);work=0;
  CHECK_THROWS(SourceColumn({0,0,0},{x,opposite},1e-6,work,100));
  CHECK_THROWS(SourceFacesSeparated(x,outer,0));
}

namespace {
std::shared_ptr<const SU2Native3D::PlanarReference> MappedTetrahedron() {
  using namespace SU2Native3D;
  const std::array<Node,4> n{{{1,{1,.37,-8.80388993699896e-19}},{9,{1,1.37,0}},{21,{0,.5,1}},{40,{2,.5,1}}}};
  REQUIRE(Orientation(n[0].p,n[1].p,n[2].p,n[3].p)>0);
  const std::vector<Facet> facets{{100,7,{n[1],n[2],n[3]}},{101,7,{n[0],n[3],n[2]}},
                                  {102,7,{n[0],n[1],n[3]}},{103,7,{n[0],n[2],n[1]}}};
  return std::make_shared<PlanarReference>(facets);
}
}
TEST_CASE("Unrounded mapped parameters preserve exact feature incidences", "[NativeParametricGeometry]") {
  using namespace SU2Native3D;
  const Point b{1,0,0},c{0,1,0};
  for(double t:{.1,.3}) {
    const ParametricPoint p{b,c,b,t,0};
    CHECK(ParametricOrientation({b},{c},p,2)==0);
    CHECK(Orientation(b,c,{1-t,t,0},{0,0,1})!=0);
    const auto bounds=ParametricPointBounds(p);CHECK(bounds[0].x<=1-t);CHECK(bounds[1].x>=1-t);
    CHECK(bounds[0].y==t);CHECK(bounds[1].y==t);
  }
  const ParametricPoint a{{1e16,1e16,1e16},{1e16+8,1e16+16,1e16+24},{},.3,0};
  auto bmodel=a;bmodel.u=std::nextafter(a.u,INFINITY);
  const auto x=ParametricPointBounds(a),y=ParametricPointBounds(bmodel);
  CHECK(x[0].x==y[0].x);CHECK(x[0].y==y[0].y);CHECK(x[0].z==y[0].z);
  CHECK_THROWS(ParametricOrientation(a,a,a,3));
  auto bad=a;bad.u=INFINITY;CHECK_THROWS(ParametricPointBounds(bad));
  const ParametricPoint overflow{{0,0,0},{1e308,0,0},{},1e308,0};CHECK_THROWS(ParametricPointBounds(overflow));
}
TEST_CASE("Mapped finite facets preserve shared parameters complete coverage and error contracts", "[NativeMappedFacetGeometry]") {
  using namespace SU2Native3D;
  const auto original=MappedTetrahedron();std::map<Id,double> errors;for(const auto& f:original->Facets())errors.emplace(f.first,1e-13);
  CHECK_THROWS(MappedFacetReference(original,errors,7,0));
  MappedFacetReference mapped(original,errors,7);
  const auto interior=mapped.FacetPoint(100,.2,.3);CHECK(mapped.ErrorBound(interior,mapped.Realize(interior))<=1e-13);
  std::vector<SurfaceFace> surface;std::map<Id,SurfaceBinding> bindings;std::map<Id,Point> realized;
  for(const auto& row:original->Facets())for(auto n:row.second.v){bindings.emplace(n.id,mapped.Vertex(n.id));realized.emplace(n.id,n.p);}
  const Id inserted=55;bindings.emplace(inserted,mapped.EdgePoint({1,9},.3));realized.emplace(inserted,mapped.Realize(bindings.at(inserted)));
  CHECK(mapped.ErrorBound(bindings.at(inserted),realized.at(inserted))>0);
  CHECK(mapped.ErrorBound(bindings.at(inserted),realized.at(inserted))<=1e-13);
  for(const auto& row:original->Facets()) {
    const auto& f=row.second;bool split=false;
    for(unsigned k=0;k<3;++k)if((f.v[k].id==1&&f.v[(k+1)%3].id==9)||(f.v[k].id==9&&f.v[(k+1)%3].id==1)) {
      surface.push_back({{f.v[k].id,inserted,f.v[(k+2)%3].id},f.id});
      surface.push_back({{inserted,f.v[(k+1)%3].id,f.v[(k+2)%3].id},f.id});split=true;break;
    }
    if(!split)surface.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});
  }
  MappedSurfaceAudit report;std::string reason;
  INFO(reason);REQUIRE(mapped.ValidateSurface(surface,bindings,realized,report,reason,6));
  CHECK(report.nodes==5);CHECK(report.faces==6);CHECK(report.feature_segments==14);
  const auto saved=report;
  CHECK_FALSE(mapped.ValidateSurface(surface,bindings,realized,report,reason,5));CHECK(report.faces==saved.faces);
  CHECK_FALSE(mapped.ValidateSurface(surface,bindings,realized,report,reason,6,0));CHECK(report.faces==saved.faces);
  auto shifted=realized;shifted.at(inserted).x+=1e-6;
  CHECK_FALSE(mapped.ValidateSurface(surface,bindings,shifted,report,reason,6));CHECK(report.faces==saved.faces);
  auto missing=surface;missing.pop_back();CHECK_FALSE(mapped.ValidateSurface(missing,bindings,realized,report,reason,6));
  auto reversed=surface;std::swap(reversed.front().v[0],reversed.front().v[1]);CHECK_FALSE(mapped.ValidateSurface(reversed,bindings,realized,report,reason,6));
  auto bad=bindings;bad.at(inserted).version++;CHECK_FALSE(mapped.ValidateSurface(surface,bad,realized,report,reason,6));
  CHECK_THROWS(mapped.EdgePoint({9,1},.3));CHECK_THROWS(mapped.EdgePoint({1,9},-.1));
  CHECK_THROWS(mapped.FacetPoint(100,1,std::numeric_limits<double>::denorm_min()));
  CHECK_THROWS(mapped.FacetPoint(100,.5,.5));
  auto strict=errors;strict.erase(102);MappedFacetReference mixed(original,strict,7);
  CHECK(mixed.MaximumError(bindings.at(inserted))==0);CHECK_THROWS(mixed.Realize(bindings.at(inserted)));
  std::map<Id,SurfaceBinding> renamed;std::map<Id,Point> points;
  for(const auto& row:bindings){renamed.emplace(row.first+500,row.second);points.emplace(row.first+500,realized.at(row.first));}
  for(auto& f:surface)for(auto& id:f.v)id+=500;
  REQUIRE(mapped.ValidateSurface(surface,renamed,points,report,reason,6));CHECK(report.maximum_mapping_error==saved.maximum_mapping_error);
}

TEST_CASE("Mapped edge edits publish mesh and forward geometry atomically and survive reference persistence", "[NativeMappedPublication3D]") {
  using namespace SU2Native3D;World world;const unsigned mode=GENERATE(0u,1u,2u);const bool components=mode==1,atlas=mode==2;
  const auto original=MappedTetrahedron();std::vector<Facet> facets;
  for(auto row:original->Facets()){row.second.marker=0;facets.push_back(row.second);}
  auto definition=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;
  for(const auto& f:facets)errors.emplace(f.id,1e-13);
  auto authority=std::make_shared<MappedFacetReference>(definition,errors,7,SIZE_MAX,components);
  Patch old;BoundaryPoints points;std::map<Id,Node> nodes;
  for(const auto& f:facets){old.surface.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});
    for(auto n:f.v){nodes.emplace(n.id,n);points.emplace(n.id,BoundaryPoint{n,authority->Vertex(n.id)});}}
  old.cells.push_back({0,{nodes.at(1),nodes.at(9),nodes.at(21),nodes.at(40)}});
  // Each independent API transaction owns its reservation; keep every attempted-work receipt.
  const AtlasBudget transaction_limits{1000000,size_t(1)<<27,4096};AtlasBudget setup_budget=transaction_limits;
  AtlasBudget split_budget=transaction_limits,veto_budget=transaction_limits,storage_budget=transaction_limits;
  AtlasBudget stale_budget=transaction_limits,publication_budget=transaction_limits,bad_trace_budget=transaction_limits;
  BoundaryCoverage descriptors;std::string why;
  if(atlas)for(const auto& face:old.surface) {
    std::array<SurfaceBinding,3> bindings;for(unsigned k=0;k<3;++k)bindings[k]=points.at(face.v[k]).binding;
    FaceCoverage cover;REQUIRE(authority->ResolveSingleChart(face.facet,bindings,cover,setup_budget,why));descriptors.faces.emplace(face.v,cover);
    std::array<EdgeTrace,3> traces;REQUIRE(authority->CoverageTraces(cover,traces,setup_budget,why));
    for(unsigned k=0;k<3;++k)if(face.v[k]<face.v[(k+1)%3])descriptors.traces.emplace(Edge{face.v[k],face.v[(k+1)%3]},traces[k]);
  }
  auto parameters=std::make_shared<BoundaryParameterState>(authority,points,old.surface,11,SIZE_MAX,0,descriptors,MobilityPolicy{},atlas?&setup_budget:nullptr);
  auto reference=PlanarReference::WithParameters(definition,parameters);reference->ExportParameters(old,atlas?&setup_budget:nullptr);
  if(atlas)reference=std::shared_ptr<const PlanarReference>(reference->PrivateParameters(old,&split_budget));
  const auto initial=parameters->Snapshot();
  auto restored=BoundaryParameterState::FromPayload(authority,parameters->Payload());
  CHECK(restored->Snapshot()==initial);CHECK(&restored->Geometry()==authority.get());
  auto corrupt=parameters->Payload();corrupt[0]^=1;CHECK_THROWS(BoundaryParameterState::FromPayload(authority,corrupt));
  corrupt=parameters->Payload();corrupt.pop_back();CHECK_THROWS(BoundaryParameterState::FromPayload(authority,corrupt));
  CHECK_THROWS(BoundaryParameterState::FromPayload(authority,parameters->Payload(),1));
  const auto proposed=authority->Realize(authority->EdgePoint({1,9},.3));Patch fresh;std::string reason;
  const bool built=SplitEdge(old,{1,9},{55,proposed},100,*reference,fresh,reason);
  INFO(mode);INFO(reason);REQUIRE(built);
  REQUIRE(fresh.parameters.size()==5);CHECK(fresh.cells.size()==2);CHECK(fresh.surface.size()==6);
  CHECK(parameters->Snapshot()==initial);
  const auto setup_work=setup_budget.work,split_work=split_budget.work;
  if(atlas){CHECK(setup_work>0);CHECK(split_work>0);CHECK(setup_work<=setup_budget.maximum_work);CHECK(split_work<=split_budget.maximum_work);}
  auto rows=[&](const Patch& patch) {
    std::vector<OwnedCell> result;
    for(const auto& c:patch.cells) {
      OwnedCell row;row.cell=c;
      const std::array<Face,4> face{{{c.v[1].id,c.v[2].id,c.v[3].id},{c.v[0].id,c.v[3].id,c.v[2].id},
          {c.v[0].id,c.v[1].id,c.v[3].id},{c.v[0].id,c.v[2].id,c.v[1].id}}};
      for(unsigned k=0;k<4;++k)for(auto f:patch.surface){auto a=face[k],b=f.v;std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
        if(a==b)row.physical[k]={true,f.facet};}
      result.push_back(row);
    }return result;
  };
  Owned owned;for(auto row:rows(old))if(row.cell.id%world.size==unsigned(world.rank))owned.emplace(row.cell.id,row);
  Directory directory(world,true,parameters.get());REQUIRE(directory.Build(owned,reason));
  const auto directory_before=directory.Snapshot();std::vector<Dependency> removed;std::vector<OwnedCell> added;
  if(!world.rank)removed.push_back({0,0,0});
  for(auto row:rows(fresh))if(row.cell.id%world.size==unsigned(world.rank))added.push_back(row);
  const auto edits=world.rank?std::vector<BoundaryParameterEdit>{}:BoundaryParameterState::Changes(old,fresh,parameters->Revision());
  CHECK_FALSE(directory.Publish(owned,removed,added,world.rank!=0,reason,SIZE_MAX,0,edits,fresh.coverage,atlas?&veto_budget:nullptr));
  CHECK(parameters->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,world.rank?SIZE_MAX:1,0,edits,fresh.coverage,atlas?&storage_budget:nullptr));
  CHECK(parameters->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  auto stale=edits;for(auto& e:stale)++e.revision;
  CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,stale,fresh.coverage,atlas?&stale_budget:nullptr));
  CHECK(parameters->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  const auto veto_work=veto_budget.work,storage_work=storage_budget.work,stale_work=stale_budget.work;
  const bool published=directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,edits,fresh.coverage,atlas?&publication_budget:nullptr);
  INFO("atlas work: setup="<<setup_work<<", split="<<split_work<<", veto="<<veto_work<<", storage="<<storage_work<<", stale="<<stale_work<<", publication="<<publication_budget.work);
  INFO(reason);REQUIRE(published);
  CHECK(setup_budget.work==setup_work);CHECK(split_budget.work==split_work);
  CHECK(veto_budget.work==veto_work);CHECK(storage_budget.work==storage_work);CHECK(stale_budget.work==stale_work);
  CHECK(veto_work<=veto_budget.maximum_work);CHECK(storage_work<=storage_budget.maximum_work);CHECK(stale_work<=stale_budget.maximum_work);
  if(atlas){CHECK(publication_budget.work>0);CHECK(publication_budget.work<=publication_budget.maximum_work);}
  CHECK(parameters->Revision()==12);CHECK(parameters->Records().size()==5);CHECK(parameters->Surface().size()==6);
  CHECK(CPassiveComm::Allreduce(uint64_t(owned.size()),CPassiveComm::Op::SUM,world.comm)==2);
  ReferenceState state;state.original=reference;state.facets=facets;state.marker_names={"body"};
  const auto encoded=EncodeReference(state);CHECK(encoded.find(atlas?"SU2_NATIVE_REFERENCE_3D 8\n":components?"SU2_NATIVE_REFERENCE_3D 6\n":"SU2_NATIVE_REFERENCE_3D 5\n")==0);
  CHECK(EncodeReference(DecodeReference(encoded))==encoded);
  CHECK_THROWS(DecodeReference(encoded+"trailing"));CHECK_THROWS(DecodeReference(encoded,1));
  std::map<Id,Id> numbering;for(auto row:parameters->Records())numbering.emplace(row.first,row.first+1000);
  auto rebound=parameters->Rebind(numbering);CHECK(rebound->Revision()==13);CHECK(&rebound->Geometry()==authority.get());
  const auto& bound=rebound->Records().at(1055).point.binding;const auto& expected=parameters->Records().at(55).point.binding;
  CHECK(bound.feature==expected.feature);CHECK(bound.u==expected.u);CHECK(bound.v==expected.v);CHECK(bound.version==expected.version);
  numbering.erase(numbering.begin());CHECK_THROWS(parameters->Rebind(numbering));
  if(atlas) {
    CHECK_FALSE(parameters->Coverage().faces.empty());CHECK_FALSE(parameters->Coverage().traces.empty());
    std::map<Id,Id> reversed,back;for(const auto& row:parameters->Records()){reversed.emplace(row.first,10000-row.first);back.emplace(10000-row.first,row.first);}
    auto reverse=parameters->Rebind(reversed);auto restored=reverse->Rebind(back);
    CHECK(EncodeBoundaryAtlas(restored->Coverage(),restored->Mobility())==EncodeBoundaryAtlas(parameters->Coverage(),parameters->Mobility()));
    // An existing edge cannot acquire another active-edge parameterization even when its knots remain unchanged.
    auto bad=fresh.coverage;REQUIRE_FALSE(bad.traces.empty());auto& trace=bad.traces.begin()->second;REQUIRE_FALSE(trace.pieces.empty());
    trace.pieces.back().end=ExactRatio{};const auto snapshot=parameters->Snapshot();
    CHECK_FALSE(parameters->Prepare({}, {},why,SIZE_MAX,0,bad,&bad_trace_budget).valid);CHECK(parameters->Snapshot()==snapshot);
    CHECK(bad_trace_budget.work>0);CHECK(bad_trace_budget.work<=bad_trace_budget.maximum_work);
    CHECK(publication_budget.work>0);CHECK(publication_budget.work<=publication_budget.maximum_work);
    CHECK_THROWS_AS(BoundaryParameterState(authority,points,old.surface,11,SIZE_MAX,0,descriptors),std::invalid_argument);
  }
  CHECK(parameters->Revision()==12);
}

TEST_CASE("Mapped realized face orientation is independent of projection axis and scale", "[NativeMappedRealized3D]") {
  using namespace SU2Native3D;
  for(double scale:{1e-300,1.,1e300}) {
    const std::array<Point,3> original{{{0,0,0},{scale,2*scale,-scale},{-scale,scale,3*scale}}};
    KernelStats stats;CHECK(SurfaceOrientationSign(original,original,&stats)>0);
    auto reversed=original;std::swap(reversed[1],reversed[2]);CHECK(SurfaceOrientationSign(original,reversed,&stats)<0);
    auto zero=original;zero[2]=zero[1];CHECK(SurfaceOrientationSign(original,zero,&stats)==0);
    CHECK(stats.exact_orientations>0);
  }
  const std::array<Node,4> nodes{{{0,{0,0,0}},{1,{1,0,0}},{2,{0,1,0}},{3,{0,0,1}}}};
  const std::vector<Facet> facets{{10,0,{nodes[1],nodes[2],nodes[3]}},{11,0,{nodes[0],nodes[3],nodes[2]}},
      {12,0,{nodes[0],nodes[1],nodes[3]}},{13,0,{nodes[0],nodes[2],nodes[1]}}};
  auto original=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;
  for(auto f:facets)errors.emplace(f.id,1e-13);
  auto authority=std::make_shared<MappedFacetReference>(original,errors,7);
  const double delta=std::ldexp(1.,-45);
  const std::array<SurfaceBinding,3> bindings{{authority->FacetPoint(13,.3,.3),authority->FacetPoint(13,.3+delta,.3),authority->FacetPoint(13,.3,.3+delta)}};
  std::array<Point,3> points;for(unsigned i=0;i<3;++i)points[i]=authority->Realize(bindings[i]);
  REQUIRE(authority->ContainsFace(13,bindings,points));
  auto folded=points;folded[1].y=.3-delta;
  CHECK(authority->Admissible(bindings[1],folded[1]));CHECK_FALSE(authority->ContainsFace(13,bindings,folded));
  auto flat=points;flat[1]=flat[0];CHECK(authority->Admissible(bindings[1],flat[1]));CHECK_FALSE(authority->ContainsFace(13,bindings,flat));
  BoundaryPoints records;std::vector<SurfaceFace> skin;
  for(auto f:facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});
    for(auto n:f.v)records.emplace(n.id,BoundaryPoint{n,authority->Vertex(n.id)});}
  auto state=std::make_shared<BoundaryParameterState>(authority,records,skin);
  auto reference=PlanarReference::WithParameters(original,state);const auto saved=state->Snapshot();
  Patch invalid;auto bad=records.begin()->second;bad.node.id=991;bad.node.p.x=std::numeric_limits<double>::quiet_NaN();
  invalid.parameters.emplace(991,bad);CHECK_THROWS(reference->PrivateParameters(invalid));CHECK(state->Snapshot()==saved);
  bad=records.begin()->second;bad.node.id=991;++bad.binding.version;invalid.parameters[991]=bad;
  CHECK_THROWS(reference->PrivateParameters(invalid));CHECK(state->Snapshot()==saved);
  // A child proposal owns a face-interior point absent from accepted metadata.
  Patch child;child.parameters=records;const auto binding=authority->FacetPoint(13,.25,.25);
  const Node inserted{55,authority->Realize(binding)};child.parameters.emplace(55,BoundaryPoint{inserted,binding});
  for(auto f:skin)if(f.facet!=13)child.surface.push_back(f);
  for(auto face:std::array<Face,3>{{{0,2,55},{2,1,55},{1,0,55}}}) {
    child.surface.push_back({face,13});std::array<Node,4> v{nodes[3],Node{},Node{},Node{}};
    for(unsigned i=0;i<3;++i)v[i+1]=face[i]==55?inserted:nodes[face[i]];
    if(Orientation(v[0].p,v[1].p,v[2].p,v[3].p)<0)std::swap(v[0],v[1]);
    child.cells.push_back({Id(child.cells.size()+100),v});
  }
  const auto moved=ConstrainMovePoint(child,55,{55,{.275,.26,0}},{},*reference);
  CHECK(moved.p.x!=inserted.p.x);CHECK(moved.p.y!=inserted.p.y);CHECK(moved.p.z==0);CHECK(state->Snapshot()==saved);
}

namespace {
std::vector<SU2Native3D::Facet> ComponentCube(bool rotated) {
  using namespace SU2Native3D;std::array<Node,8> nodes;
  for(unsigned i=0;i<8;++i){const double x=i&1,y=(i>>1)&1,z=(i>>2)&1;
    nodes[i]={i,rotated?Point{7.125+x+.25*y+.125*z,-2.25+.375*x+y+.25*z,3.875+.125*x+.5*y+z}:Point{x,y,z}};}
  const std::array<Face,12> faces{{{0,2,3},{0,3,1},{4,5,7},{4,7,6},{0,4,6},{0,6,2},
      {1,3,7},{1,7,5},{0,1,5},{0,5,4},{2,6,7},{2,7,3}}};
  std::vector<Facet> result;for(auto face:faces)result.push_back({Id(result.size()),0,{nodes[face[0]],nodes[face[1]],nodes[face[2]]}});return result;
}
std::shared_ptr<SU2Native3D::BoundaryParameterState> ComponentState(
    const std::shared_ptr<const MappedFacetReference>& geometry,const std::vector<SU2Native3D::Facet>& facets) {
  using namespace SU2Native3D;BoundaryPoints points;std::vector<SurfaceFace> skin;
  for(auto f:facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,geometry->Vertex(n.id)});}
  return std::make_shared<BoundaryParameterState>(geometry,points,skin);
}
}
TEST_CASE("Mapped components release certified diagonals and persist without changing v5", "[NativeMappedComponent3D]") {
  using namespace SU2Native3D;const bool rotated=GENERATE(false,true);const auto facets=ComponentCube(rotated);
  auto base=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;for(auto f:facets)errors.emplace(f.id,1e-12);
  auto grouped=std::make_shared<MappedFacetReference>(base,errors,7,SIZE_MAX,true);
  auto legacy=std::make_shared<MappedFacetReference>(base,errors,7);
  CHECK(grouped->Canonical(0)==grouped->Canonical(1));CHECK(legacy->Canonical(0)!=legacy->Canonical(1));
  CHECK(grouped->ComponentFacets(0).size()==2);CHECK(grouped->ComponentBorder(0).size()==4);
  CHECK_FALSE(grouped->PhysicalSupport(grouped->EdgePoint({0,3},.5)));CHECK(grouped->PhysicalSupport(grouped->EdgePoint({0,1},.5)));
  CHECK(grouped->PhysicalSupport(grouped->Vertex(0)));
  auto state=ComponentState(grouped,facets);auto reference=PlanarReference::WithParameters(base,state);
  const auto snapshot=state->Snapshot();std::map<Id,Node> nodes;for(auto f:facets)for(auto n:f.v)nodes.emplace(n.id,n);
  const std::array<SurfaceBinding,3> b{grouped->Vertex(0),grouped->Vertex(2),grouped->Vertex(1)};
  const std::array<Point,3> p{nodes.at(0).p,nodes.at(2).p,nodes.at(1).p};
  CHECK(grouped->ContainsFace(0,b,p));CHECK_FALSE(legacy->ContainsFace(0,b,p));
  std::vector<BoundaryFaceChange> changes{{{0,2,3},0,false},{{0,3,1},0,false},{{0,2,1},0,true},{{1,2,3},0,true}};
  std::string reason;const auto publication=state->Prepare({},changes,reason);INFO(reason);CHECK(publication.valid);
  CHECK(state->Snapshot()==snapshot);CHECK_FALSE(state->Prepare({},changes,reason,1).valid);CHECK(state->Snapshot()==snapshot);
  auto damaged=changes;damaged.back().nodes={0,1,3};CHECK_FALSE(state->Prepare({},damaged,reason).valid);CHECK(state->Snapshot()==snapshot);
  ReferenceState retained;retained.original=reference;retained.facets=facets;retained.marker_names={"body"};
  const auto encoded=EncodeReference(retained);CHECK(encoded.find("SU2_NATIVE_REFERENCE_3D 6\n")==0);
  CHECK(EncodeReference(DecodeReference(encoded))==encoded);CHECK_THROWS(DecodeReference(encoded+"trailing"));CHECK_THROWS(DecodeReference(encoded,1));
  auto old=retained;old.original=PlanarReference::WithParameters(base,ComponentState(legacy,facets));
  const auto v5=EncodeReference(old);CHECK(v5.find("SU2_NATIVE_REFERENCE_3D 5\n")==0);CHECK(EncodeReference(DecodeReference(v5))==v5);
  CHECK_THROWS(BoundaryParameterState::FromPayload(legacy,state->Payload()));
  auto roundtrip=BoundaryParameterState::FromPayload(grouped,state->Payload());CHECK(roundtrip->Snapshot()==snapshot);
  std::map<Id,Id> numbering;for(auto row:state->Records())numbering.emplace(row.first,row.first+500);
  auto rebound=state->Rebind(numbering);CHECK(rebound->Geometry().ReferenceComponents());CHECK(rebound->Records().size()==state->Records().size());
}

TEST_CASE("Mapped component movement crosses an original planar seam without moving physical corners", "[NativeMappedComponent3D]") {
  using namespace SU2Native3D;const auto facets=ComponentCube(false);auto base=std::make_shared<PlanarReference>(facets);
  std::map<Id,double> errors;for(auto f:facets)errors.emplace(f.id,1e-13);
  auto g=std::make_shared<MappedFacetReference>(base,errors,7,SIZE_MAX,true);auto state=ComponentState(g,facets);
  std::map<Id,Node> nodes;for(auto f:facets)for(auto n:f.v)nodes.emplace(n.id,n);
  const Node middle{55,g->Realize(g->EdgePoint({0,3},.5))};nodes.emplace(55,middle);
  Patch child;const std::array<std::array<Id,4>,8> cells{{{0,1,55,7},{55,1,3,7},{0,55,2,7},{55,3,2,7},
      {0,2,6,7},{0,6,4,7},{0,4,5,7},{0,5,1,7}}};
  for(auto ids:cells){Cell c;c.id=child.cells.size();for(unsigned k=0;k<4;++k)c.v[k]=nodes.at(ids[k]);if(Orientation(c.v[0].p,c.v[1].p,c.v[2].p,c.v[3].p)<0)std::swap(c.v[0],c.v[1]);child.cells.push_back(c);}
  for(auto f:facets)if(f.id>1)child.surface.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},g->Canonical(f.id)});
  for(auto face:std::array<Face,4>{{{0,2,55},{55,2,3},{0,55,1},{55,3,1}}})child.surface.push_back({face,g->Canonical(0)});
  BoundaryPoints points;for(auto row:state->Records())points.emplace(row.first,row.second.point);points.emplace(55,BoundaryPoint{middle,g->EdgePoint({0,3},.5)});
  state=std::make_shared<BoundaryParameterState>(g,points,child.surface);auto reference=PlanarReference::WithParameters(base,state);
  // The corner query needs the complete ball of node 0: every incident physical face constrains it.
  auto ball=child;reference->ExportParameters(ball);
  child.cells.resize(4);child.surface.erase(child.surface.begin(),child.surface.end()-4);reference->ExportParameters(child);
  const auto before=state->Snapshot();const auto proposal=ConstrainMovePoint(child,55,{56,{.55,.45,0}},{},*reference);
  CHECK(proposal.p.x!=proposal.p.y);Patch fresh;std::string reason;INFO(reason);
  REQUIRE(MoveVertex(child,55,proposal,100,*reference,fresh,reason));CHECK(fresh.parameters.at(56).binding.dimension==2);
  CHECK(state->Snapshot()==before);CHECK(reference->Parameters()==state.get());
  const auto corner=ConstrainMovePoint(ball,0,{57,{.1,.1,.1}},{},*reference);CHECK(corner.p.x==0);CHECK(corner.p.y==0);CHECK(corner.p.z==0);
}

TEST_CASE("Mapped finite components retain two holes a notch and a disconnected body footprint", "[NativeMappedComponent3D]") {
  using namespace SU2Native3D;const auto definition=Definitions().at(GENERATE(2u,3u,4u));const AffineChart chart(definition);auto planar=MultipleFootprints(chart);
  const auto& first=planar.front();const auto a=first.v[0].p,b=first.v[1].p,c=first.v[2].p;
  const Point u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};Point normal{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
  const auto length=std::hypot(normal.x,normal.y,normal.z);normal={normal.x/length,normal.y/length,normal.z/length};
  auto upper=[&](Node n){n.id+=10000;n.p={n.p.x+normal.x,n.p.y+normal.y,n.p.z+normal.z};return n;};
  std::map<Edge,std::vector<Edge>> edges;std::vector<Facet> facets;std::map<Id,AffineAuthority> planes;
  auto top=definition;top.identity+=100;top.origin={top.origin.x+normal.x,top.origin.y+normal.y,top.origin.z+normal.z};
  for(auto f:planar) {
    auto low=f;std::swap(low.v[1],low.v[2]);low.id=facets.size();low.marker=0;planes.emplace(low.id,definition);facets.push_back(low);
    f.id=facets.size();f.marker=1;for(auto& n:f.v)n=upper(n);planes.emplace(f.id,top);facets.push_back(f);
  }
  std::map<Id,Node> nodes;for(auto f:planar)for(auto n:f.v)nodes.emplace(n.id,n);
  for(auto f:planar)for(unsigned k=0;k<3;++k){Edge e{f.v[k].id,f.v[(k+1)%3].id},key=e;std::sort(key.begin(),key.end());edges[key].push_back(e);}
  for(auto row:edges)if(row.second.size()==1){const auto e=row.second.front();const auto p=nodes.at(e[0]),q=nodes.at(e[1]),pt=upper(p),qt=upper(q);
    facets.push_back({Id(facets.size()),2,{p,q,qt}});facets.push_back({Id(facets.size()),2,{p,qt,pt}});}
  auto base=std::make_shared<PlanarReference>(facets,SIZE_MAX,std::map<Id,AnalyticSurface>{},planes);std::map<Id,double> errors;
  for(auto f:facets)errors.emplace(f.id,1e-10);auto g=std::make_shared<MappedFacetReference>(base,errors,7,SIZE_MAX,true);
  auto state=ComponentState(g,facets);const Id root=g->Canonical(0);
  CHECK_THROWS_AS(MappedFacetReference(base,errors,7,4096*facets.size(),true),std::length_error);
  CHECK_FALSE(g->PhysicalSupport(g->Vertex(103)));CHECK(g->PhysicalSupport(g->Vertex(101)));
  CHECK(g->ContainsSegment(root,g->Vertex(200),g->Vertex(2)));CHECK_FALSE(g->ContainsSegment(root,g->Vertex(101),g->Vertex(202)));
  CHECK(g->ContainsSegment(root,g->Vertex(100),g->Vertex(106)));
  CHECK_FALSE(g->ContainsSegment(root,g->Vertex(100),g->Vertex(206)));CHECK_FALSE(g->ContainsSegment(root,g->Vertex(5),g->Vertex(8)));
  auto face=[&](std::array<Id,3> ids){std::array<SurfaceBinding,3> bind;std::array<Point,3> p;
    for(unsigned k=0;k<3;++k){bind[k]=g->Vertex(ids[k]);p[k]=nodes.at(ids[k]).p;}return g->ContainsFace(root,bind,p);};
  CHECK(face({0,103,6}));CHECK_FALSE(face({101,202,102}));CHECK_FALSE(face({0,303,6}));CHECK_FALSE(face({5,108,8}));
  // Exercise the prepared-forest path on actual finite holes and a separate closed body.
  MappedFacetReference::CurvedNets linear;const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  for(const auto& f:facets)for(unsigned q=0;q<10;++q) {
    long double x=0,y=0,z=0;for(unsigned k=0;k<3;++k){x+=powers[q][k]*(long double)f.v[k].p.x;y+=powers[q][k]*(long double)f.v[k].p.y;z+=powers[q][k]*(long double)f.v[k].p.z;}
    linear[f.id][q]={double(x/3),double(y/3),double(z/3)};
  }
  MappedFacetReference forest(base,errors,7,SIZE_MAX,false,linear),oracle(base,errors,7,SIZE_MAX,false,linear,0);
  std::vector<Id> bottom,first_body;for(const auto& f:facets)if(f.marker==0){bottom.push_back(f.id);if(forest.Body(f.id)==forest.Body(0))first_body.push_back(f.id);}
  auto probe=[&](double x,double y,const std::vector<Id>& support,bool accepted) {
    const std::vector<std::array<Point,3>> physical{{{chart.Lift({x,y,0}),chart.Lift({x+.1,y,0}),chart.Lift({x,y+.1,0})}}};
    AtlasBudget a{size_t(1)<<24,size_t(1)<<28,4096},b=a,c=a;
    const auto answer=forest.BoundPhysicalSurface(support,physical,1e-4,a);
    CHECK((answer<=1e-4)==accepted);CHECK(forest.BoundPhysicalSurface(support,physical,1e-4,b)==answer);
    CHECK(oracle.BoundPhysicalSurface(support,physical,1e-4,c)==answer);
    // Warm a covered region before testing holes and another body's footprint in the SAME query.
    const std::array<Point,3> warm{chart.Lift({.2,.2,0}),chart.Lift({.3,.2,0}),chart.Lift({.2,.3,0})};
    const std::vector<std::array<Point,3>> joined{warm,physical.front()};auto d=a,e=a;d.work=e.work=0;
    const auto combined=forest.BoundPhysicalSurface(support,joined,1e-4,d);
    CHECK((combined<=1e-4)==accepted);
    CHECK(oracle.BoundPhysicalSurface(support,joined,1e-4,e)==combined);
    CHECK(d.caller_bytes==a.caller_bytes);CHECK(d.peak_bytes<=d.maximum_bytes);
    auto denied=a;denied.maximum_bytes=1;denied.work=0;
    CHECK_THROWS(forest.BoundSurfaceUnion(support,physical,1e-4,denied));
  };
  probe(.2,.2,bottom,true);probe(2.8,.2,bottom,true);probe(1.2,1.2,bottom,false);
  probe(4.2,1.2,bottom,false);probe(2.2,3.2,bottom,false);probe(6.5,.2,bottom,false);
  probe(8.2,.2,bottom,true);probe(8.2,.2,first_body,false);
  const auto forest_stats=forest.GeometryStatsSnapshot();CHECK(forest_stats.selected_pieces<forest_stats.support_pieces);
  const auto saved=state->Snapshot();ReferenceState reference;reference.original=PlanarReference::WithParameters(base,state);reference.facets=facets;reference.marker_names={"bottom","top","side"};
  const auto text=EncodeReference(reference);CHECK(EncodeReference(DecodeReference(text))==text);CHECK(state->Snapshot()==saved);
  const auto recovered=DecodeReference(text);CHECK(recovered.original->Mapped());CHECK(recovered.original->Parameters()->Geometry().ReferenceComponents());
}

TEST_CASE("Exact ideal finite-component queries resolve tangencies without rounded intersections", "[NativeMappedComponent3D]") {
  using namespace SU2Native3D;
  for(double scale:{1e-300,1.,1e300}) {
    const std::array<ParametricPoint,3> t{{{{0,0,0}},{{scale,0,0}},{{0,scale,0}}}};
    auto p=[&](double x,double y){return ParametricPoint{{x*scale,y*scale,0}};};
    KernelStats stats;
    CHECK(ParametricSegmentEntersTriangle(p(-1,.25),p(1,.25),t,2,&stats));
    CHECK(ParametricSegmentEntersTriangle(p(.25,.25),p(.25,.25),t,2,&stats));
    CHECK_FALSE(ParametricSegmentEntersTriangle(p(-1,0),p(1,0),t,2,&stats));
    CHECK_FALSE(ParametricSegmentEntersTriangle(p(-1,1),p(1,1),t,2,&stats));
    CHECK_FALSE(ParametricSegmentEntersTriangle(p(1,0),p(0,1),t,2,&stats));
    CHECK_FALSE(ParametricSegmentEntersTriangle(p(-1,2),p(2,2),t,2,&stats));
    CHECK(ParametricOnProjectedSegment(p(0,0),p(1,1),p(.5,.5),2,&stats));
    CHECK_FALSE(ParametricOnProjectedSegment(p(0,0),p(1,1),p(2,2),2,&stats));
    CHECK(ParametricCentroidSide(p(0,0),p(1,0),t,2,&stats)>0);
    const std::array<Point,3> face{{{0,0,0},{scale,0,0},{0,scale,0}}};
    CHECK(SurfaceNormalSign({0,0,scale},face,&stats)>0);
    CHECK(SurfaceNormalSign({0,0,-scale},face,&stats)<0);
    CHECK(SurfaceNormalSign({scale,0,0},face,&stats)==0);
    CHECK(ParametricPlaneSide(p(.25,.25),{0,0,0},{0,0,scale})==0);
    CHECK(ParametricPlaneSide(p(.25,.25),{0,0,scale},{0,0,scale})<0);
    CHECK(stats.exact_orientations>0);
  }
  const ParametricPoint a{{0,0,0}},b{{1,0,0}};
  const std::array<ParametricPoint,3> cancelled{{{{0,1,0}},{{0,-1,0}},{{0,0,0}}}};
  CHECK(ParametricCentroidSide(a,b,cancelled,2)==0);
  auto reversed=cancelled;reversed[2].origin.y=std::numeric_limits<double>::denorm_min();
  CHECK(ParametricCentroidSide(a,b,reversed,2)>0);
  CHECK_THROWS(ParametricCentroidSide(a,b,cancelled,3));
}

TEST_CASE("DC-17 fitted symmetry plane lets original vertices slide on a tilted noisy plane", "[NativeMappedComponent3D]") {
  // A tilted plane (any orientation) whose imported vertices deviate by ~1e-15 from exact coplanarity: the exact
  // coplanar merge keeps every facet its own root, so the promoted reference pins the original interior vertex; the
  // fitted affine plane authority (FitPlanarMarkers) gives it one root and it slides in the plane. Pyramid volume:
  // 3x3 plane grid (ids 0..8, centre 4, marker 0 = symmetry) coned to an apex (id 9, side marker 1).
  using namespace SU2Native3D;
  const double rotation=GENERATE(0.,.7,2.1);
  const Point raw{.37+rotation,1.,-.61+.5*rotation};const double nl=std::hypot(raw.x,raw.y,raw.z);
  const Point n{raw.x/nl,raw.y/nl,raw.z/nl};
  auto cross=[](Point a,Point b){return Point{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
  auto unit=[](Point a){const double l=std::hypot(a.x,a.y,a.z);return Point{a.x/l,a.y/l,a.z/l};};
  const Point t1=unit(cross(n,std::abs(n.x)<.9?Point{1,0,0}:Point{0,1,0})),t2=cross(n,t1);
  const Point o{1.25,-.5,2.};
  auto at=[&](double u,double v,double w){return Point{o.x+u*t1.x+v*t2.x+w*n.x,o.y+u*t1.y+v*t2.y+w*n.y,o.z+u*t1.z+v*t2.z+w*n.z};};
  std::array<Node,10> nodes;
  for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){const Id id=3*i+j;nodes[id]={id,at(double(i)-1,double(j)-1,1e-15*(double((5*id)%3)-1))};}
  nodes[9]={9,at(0,0,1)};
  const Point inside=at(0,0,.3);
  auto outward=[&](Facet f){const Point a=f.v[0].p,b=f.v[1].p,c=f.v[2].p;
    const Point m=cross(Point{b.x-a.x,b.y-a.y,b.z-a.z},Point{c.x-a.x,c.y-a.y,c.z-a.z});
    const Point g{(a.x+b.x+c.x)/3-inside.x,(a.y+b.y+c.y)/3-inside.y,(a.z+b.z+c.z)/3-inside.z};
    if(m.x*g.x+m.y*g.y+m.z*g.z<0)std::swap(f.v[1],f.v[2]);return f;};
  std::vector<Facet> facets;std::vector<std::array<Id,3>> plane;
  for(unsigned i=0;i<2;++i)for(unsigned j=0;j<2;++j){const Id a=3*i+j,b=3*(i+1)+j,c=3*(i+1)+j+1,d=3*i+j+1;
    for(auto t:{std::array<Id,3>{a,b,c},std::array<Id,3>{a,c,d}}){plane.push_back(t);facets.push_back(outward({Id(facets.size()),0,{nodes[t[0]],nodes[t[1]],nodes[t[2]]}}));}}
  const std::array<Id,8> ring{0,1,2,5,8,7,6,3};
  for(unsigned k=0;k<8;++k)facets.push_back(outward({Id(facets.size()),1,{nodes[ring[k]],nodes[ring[(k+1)%8]],nodes[9]}}));
  auto base=std::make_shared<PlanarReference>(facets);
  CHECK(base->Canonical(0)!=base->Canonical(1));  // the noisy plane is not merged exactly
  size_t fitted=0;const auto planes=FitPlanarMarkers(base,facets,{0},1e-13,fitted);
  REQUIRE(fitted==1);CHECK(planes->Affine().size()==8);CHECK(planes->Canonical(0)==planes->Canonical(7));
  size_t none=0;CHECK(FitPlanarMarkers(base,facets,{1},1e-13,none)==base);CHECK(none==0);  // the folded sides are not planar
  {// code review 1: a residual above the contract keeps the exact faceted authority (no fit, no throw); the
   // production contract equals the promotion's declared error (1e-13 x scale)
   auto rough=facets;for(auto& f:rough)for(auto& v:f.v)if(v.id==4){v.p.x+=3e-12*n.x;v.p.y+=3e-12*n.y;v.p.z+=3e-12*n.z;}
   auto roughBase=std::make_shared<PlanarReference>(rough);size_t k=0;CHECK(FitPlanarMarkers(roughBase,rough,{0},1e-13,k)==roughBase);CHECK(k==0);
   size_t k2=0;const auto fit13=FitPlanarMarkers(base,facets,{0},1e-13,k2);CHECK(k2==1);double d=0;CHECK_NOTHROW(PromoteFacetedReference(fit13,facets,1e-13,d));}
  auto star=[&](const std::shared_ptr<const PlanarReference>& reference){Patch p;
    for(size_t f=0;f<plane.size();++f){const auto& t=plane[f];if(t[0]!=4&&t[1]!=4&&t[2]!=4)continue;
      Cell c{Id(p.cells.size()),{nodes[9],nodes[t[0]],nodes[t[1]],nodes[t[2]]}};
      if(Orientation(c.v[0].p,c.v[1].p,c.v[2].p,c.v[3].p)<0)std::swap(c.v[2],c.v[3]);p.cells.push_back(c);
      p.surface.push_back({{facets[f].v[0].id,facets[f].v[1].id,facets[f].v[2].id},Id(f)});}
    reference->ExportParameters(p);return p;};
  const Point target=at(.12,-.07,0);
  double declared=0;
  {const auto pinned=PromoteFacetedReference(base,facets,1e-13,declared);auto child=star(pinned);Patch fresh;std::string reason;
   const auto proposal=ConstrainMovePoint(child,4,{100,target},{},*pinned);
   CHECK_FALSE(MoveVertex(child,4,proposal,1000,*pinned,fresh,reason));}
  const auto reference=PromoteFacetedReference(planes,facets,1e-13,declared);auto child=star(reference);
  const auto proposal=ConstrainMovePoint(child,4,{100,target},{},*reference);
  Patch fresh;std::string reason;
  REQUIRE(MoveVertex(child,4,proposal,1000,*reference,fresh,reason));INFO(reason);
  Point moved{};for(const auto& c:fresh.cells)for(const auto& v:c.v)if(v.id==100)moved=v.p;
  CHECK(std::hypot(moved.x-nodes[4].p.x,moved.y-nodes[4].p.y,moved.z-nodes[4].p.z)>.05);
  CHECK(std::abs((moved.x-o.x)*n.x+(moved.y-o.y)*n.y+(moved.z-o.z)*n.z)<=1e-12);
  CHECK(fresh.parameters.at(100).binding.dimension==2);
}

TEST_CASE("Curved mapped controls persist physical geometry separately from exact parameter topology", "[NativeCurvedMapped3D]") {
  using namespace SU2Native3D;
  const auto tetrahedron=MappedTetrahedron();
  std::vector<Facet> facets;for(auto row:tetrahedron->Facets()){row.second.marker=0;facets.push_back(row.second);}
  const auto original=std::make_shared<PlanarReference>(facets);
  MappedFacetReference::CurvedNets controls;std::map<Id,double> errors;
  const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  for(const auto& f:facets) {
    auto& net=controls[f.id];errors[f.id]=1e-12;
    for(unsigned k=0;k<3;++k)net[k]=f.v[k].p;
    for(unsigned q=3;q<10;++q) {
      long double sum[3]={};
      for(unsigned k=0;k<3;++k){sum[0]+=powers[q][k]*(long double)f.v[k].p.x;sum[1]+=powers[q][k]*(long double)f.v[k].p.y;sum[2]+=powers[q][k]*(long double)f.v[k].p.z;}
      net[q]={double(sum[0]/3),double(sum[1]/3),double(sum[2]/3)};
    }
    const auto a=f.v[0].p,b=f.v[1].p,c=f.v[2].p;
    net[9].x+=.02*((b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y));
    net[9].y+=.02*((b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z));
    net[9].z+=.02*((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x));
  }
  CHECK_THROWS(MappedFacetReference(original,errors,9,1,false,controls));
  CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,true,controls));
  auto geometry=std::make_shared<MappedFacetReference>(original,errors,9,SIZE_MAX,false,controls);
  auto points=ComponentState(geometry,facets);
  ReferenceState state{PlanarReference::WithParameters(original,points),facets,{"wall"},.1};
  const auto encoded=EncodeReference(state);REQUIRE(encoded.find("SU2_NATIVE_REFERENCE_3D 7\n")==0);
  const auto restored=DecodeReference(encoded);CHECK(EncodeReference(restored)==encoded);
  CHECK_THROWS(DecodeReference(encoded,1024));
  const auto& recovered=restored.original->Parameters()->Geometry();
  REQUIRE(recovered.Curves().size()==controls.size());
  CHECK_THROWS(geometry->ClosestCurved(facets[0].id,{0,0,0},0,4096));
  CHECK_THROWS(geometry->ClosestCurved(facets[0].id,{0,0,0},1e-6,0));
  CHECK_THROWS(geometry->ClosestCurved(facets[0].id,{0,0,0},1e-6,4096,1));
  CHECK_THROWS(geometry->ClosestCurved(facets[0].id,{NAN,0,0},1e-6,4096));
  CHECK_THROWS(geometry->ClosestCurved(facets[0].id,{0,0,0},1e-6,1));
  for(const auto& f:facets) {
    const auto known=geometry->Realize(geometry->FacetPoint(f.id,.25,.25));
    const auto on=geometry->ClosestCurved(f.id,known,1e-8,4096);
    CHECK(on.upper<=1e-8);CHECK(on.lower<=geometry->MaximumError(on.binding));
    CHECK(geometry->Admissible(on.binding,on.point));
    const Point query{known.x+.01*on.normal.x,known.y+.01*on.normal.y,known.z+.01*on.normal.z};
    const auto near=geometry->ClosestCurved(f.id,query,1e-6,4096);
    INFO("curved work "<<near.work);CHECK(near.upper-near.lower<=1e-6);
    CHECK(near.lower<=.01+1e-12);CHECK(near.upper>=.01-1e-12);
    const auto replay=recovered.ClosestCurved(f.id,query,1e-6,4096);
    CHECK(replay.lower==near.lower);CHECK(replay.upper==near.upper);CHECK(replay.facet==near.facet);
    std::array<SurfaceBinding,3> corners;std::array<Point,3> actual;
    for(unsigned k=0;k<3;++k){corners[k]=geometry->Vertex(f.v[k].id);actual[k]=f.v[k].p;}
    REQUIRE(geometry->ContainsFace(f.id,corners,actual));
    const auto full=geometry->SurfaceError(f.id,corners,actual);
    REQUIRE(full>1e-3);CHECK(geometry->EnvelopeError(f.id)>=full);
    auto movedFace=actual;movedFace[0].x+=2*full;
    CHECK(geometry->SurfaceError(f.id,corners,movedFace)>full);
    auto stale=corners;++stale[0].version;
    CHECK_THROWS(geometry->SurfaceError(f.id,stale,actual));
    auto nonfinite=actual;nonfinite[0].x=NAN;
    CHECK_THROWS(geometry->SurfaceError(f.id,corners,nonfinite));
    CHECK(geometry->SurfaceError(f.id,corners,actual)==full);
    CHECK(state.original->SurfaceError(f.id,actual)==Approx(full));
    const auto& net=controls.at(f.id);
    for(unsigned i=1;i<8;++i)for(unsigned j=1;i+j<9;++j) {
      const double u=i/10.,v=j/10.,w=1-u-v;const auto binding=geometry->FacetPoint(f.id,u,v);
      const auto p=geometry->Realize(binding),q=recovered.Realize(binding);
      CHECK(p.x==q.x);CHECK(p.y==q.y);CHECK(p.z==q.z);CHECK(geometry->Admissible(binding,p));
      const long double c[10]={std::pow((long double)w,3),std::pow((long double)u,3),std::pow((long double)v,3),
          3*w*w*(long double)u,3*w*u*(long double)u,3*u*u*(long double)v,3*u*v*(long double)v,
          3*w*v*(long double)v,3*w*w*(long double)v,6*w*u*(long double)v};
      long double x=0,y=0,z=0;for(unsigned k=0;k<10;++k){x+=c[k]*net[k].x;y+=c[k]*net[k].y;z+=c[k]*net[k].z;}
      CHECK(std::sqrt((x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)+(z-p.z)*(z-p.z))<=geometry->ErrorBound(binding,p)+2e-15);
    }
    const std::array<SurfaceBinding,3> child{{geometry->FacetPoint(f.id,.2,.2),geometry->FacetPoint(f.id,.3,.2),geometry->FacetPoint(f.id,.2,.3)}};
    std::array<Point,3> childPoints;for(unsigned k=0;k<3;++k)childPoints[k]=geometry->Realize(child[k]);
    CHECK(geometry->ContainsFace(f.id,child,childPoints));
    CHECK(geometry->SurfaceError(f.id,child,childPoints)<full/8);
    childPoints[0].x+=.001;CHECK_FALSE(geometry->ContainsFace(f.id,child,childPoints));
  }
  auto disconnected=facets;
  for(auto f:facets){f.id+=1000;for(auto& n:f.v){n.id+=1000;n.p.x+=10;}disconnected.push_back(f);}
  MappedFacetReference mixed(std::make_shared<PlanarReference>(disconnected),errors,9,SIZE_MAX,false,controls);
  const auto strictPoint=disconnected.back().v[0];const auto strictBinding=mixed.Vertex(strictPoint.id);
  CHECK(mixed.ErrorBound(strictBinding,strictPoint.p)==0);CHECK(mixed.Admissible(strictBinding,strictPoint.p));
  CHECK(mixed.Realize(strictBinding).x==strictPoint.p.x);
  CHECK_THROWS(mixed.ClosestCurved(disconnected.back().id,strictPoint.p,1e-6,4096));
  auto twoControls=controls;auto twoErrors=errors;
  for(const auto& row:controls){auto net=row.second;for(auto& p:net)p.x+=10;twoControls[row.first+1000]=net;twoErrors[row.first+1000]=1e-12;}
  MappedFacetReference two(std::make_shared<PlanarReference>(disconnected),twoErrors,9,SIZE_MAX,false,twoControls);
  const auto first=two.Realize(two.FacetPoint(facets[0].id,.25,.25));
  const Point other{first.x+10,first.y,first.z};
  const auto restricted=two.ClosestCurved(facets[0].id,other,1e-5,8192);
  CHECK(restricted.facet<1000);CHECK(restricted.lower>8);
  const auto second=two.ClosestCurved(facets[0].id+1000,other,1e-8,4096);
  CHECK(second.facet>=1000);CHECK(second.upper<1e-8);
  auto separated=facets;for(auto& f:separated)f.marker=int(f.id);
  MappedFacetReference byMarker(std::make_shared<PlanarReference>(separated),errors,9,SIZE_MAX,false,controls);
  const auto markerPoint=byMarker.Realize(byMarker.FacetPoint(separated[1].id,.25,.25));
  const auto sameMarker=byMarker.ClosestCurved(separated[0].id,markerPoint,1e-6,4096);
  CHECK(sameMarker.facet==separated[0].id);CHECK(sameMarker.lower>0);
  Patch patch;Cell cell;std::map<Id,Node> vertices;
  for(const auto& f:facets){for(auto n:f.v)vertices.emplace(n.id,n);patch.surface.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});}
  size_t next=0;for(auto v:vertices)cell.v[next++]=v.second;
  if(Orientation(cell.v[0].p,cell.v[1].p,cell.v[2].p,cell.v[3].p)<0)std::swap(cell.v[0],cell.v[1]);
  patch.cells.push_back(cell);state.original->ExportParameters(patch);FirstHeightReport report;std::string reason;
  CHECK_FALSE(CheckFirstHeight(patch,{{0,.1}},*state.original,report,reason));
  CHECK(report.reference_clearance_failures>0); // Each opposite tetrahedron corner lies on another wall face.
  auto changedControls=controls;changedControls.begin()->second[9].x+=.001;
  auto changedGeometry=std::make_shared<MappedFacetReference>(original,errors,9,SIZE_MAX,false,changedControls);
  auto changedPoints=ComponentState(changedGeometry,facets);
  CHECK(points->SnapshotBytes()==changedPoints->SnapshotBytes());
  CHECK(points->Snapshot()!=changedPoints->Snapshot());
  World world;Owned owned;
  if(!world.rank) {
    OwnedCell row;row.cell=cell;
    const std::array<Face,4> cellFaces{{{cell.v[1].id,cell.v[2].id,cell.v[3].id},{cell.v[0].id,cell.v[3].id,cell.v[2].id},
        {cell.v[0].id,cell.v[1].id,cell.v[3].id},{cell.v[0].id,cell.v[2].id,cell.v[1].id}}};
    for(unsigned k=0;k<4;++k)for(const auto& f:facets) {
      auto a=cellFaces[k];Face b{f.v[0].id,f.v[1].id,f.v[2].id};std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
      if(a==b)row.physical[k]={true,f.id};
    }
    owned.emplace(cell.id,row);
  }
  Directory agreed(world,true,points.get());REQUIRE(agreed.Build(owned,reason));
  auto rankPoints=world.rank?changedPoints:points;const auto saved=rankPoints->Snapshot();
  Directory inconsistent(world,true,rankPoints.get());
  CHECK(inconsistent.Build(owned,reason)==(world.size==1));
  if(world.size>1)CHECK(reason.find("authority/records differ")!=std::string::npos);
  CHECK(rankPoints->Snapshot()==saved);
  auto bad=controls;bad.begin()->second[0].x+=.001;CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,false,bad));
  bad=controls;bad.begin()->second[3].x+=.001;CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,false,bad));
  bad=controls;bad.begin()->second[9].x=INFINITY;CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,false,bad));
  bad=controls;bad.begin()->second[9].x+=100;CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,false,bad));
  bad=controls;bad.erase(bad.begin());CHECK_THROWS(MappedFacetReference(original,errors,9,SIZE_MAX,false,bad));
}

TEST_CASE("Curved first-height clearance and principal curvature use the persisted polynomial", "[NativeCurvedMapped3D]") {
  using namespace SU2Native3D;
  const auto quota=GENERATE(size_t(0),size_t(1)<<22);
  const std::array<Node,4> n{{{0,{0,0,0}},{1,{3,0,0}},{2,{0,3,0}},{3,{0,0,-3}}}};
  const std::vector<Facet> facets{{0,0,{n[2],n[1],n[3]}},{1,0,{n[0],n[3],n[1]}},
      {2,0,{n[0],n[2],n[3]}},{3,0,{n[0],n[1],n[2]}}};
  const auto base=std::make_shared<PlanarReference>(facets);
  MappedFacetReference::CurvedNets nets;std::map<Id,double> errors;
  const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
  for(const auto& f:facets) {
    errors[f.id]=1e-12;
    for(unsigned q=0;q<10;++q) {
      long double p[3]={};for(unsigned k=0;k<3;++k){p[0]+=powers[q][k]*(long double)f.v[k].p.x;
        p[1]+=powers[q][k]*(long double)f.v[k].p.y;p[2]+=powers[q][k]*(long double)f.v[k].p.z;}
      nets[f.id][q]={double(p[0]/3),double(p[1]/3),double(p[2]/3)};
    }
  }
  {
    auto tilted=facets;auto tiltedNets=nets;
    auto rotate=[](Point p){return Point{.6*p.x+.8*p.z,p.y,-.8*p.x+.6*p.z};};
    for(auto& f:tilted)for(auto& node:f.v)node.p=rotate(node.p);
    for(auto& row:tiltedNets)for(auto& point:row.second)point=rotate(point);
    const auto tiltedBase=std::make_shared<PlanarReference>(tilted);
    const MappedFacetReference plane(tiltedBase,errors,1,SIZE_MAX,false,tiltedNets);
    auto query=plane.Realize(plane.FacetPoint(3,.25,.25));query.x-=.8e-6;query.z-=.6e-6;
    const auto clearance=plane.ClosestCurved(3,query,1e-10,16384);
    CHECK(clearance.clearance_lower>0);CHECK(clearance.clearance_lower<=clearance.upper);
    CHECK(clearance.upper==Approx(1e-6).margin(1e-12));
    const std::array<SurfaceBinding,3> binding{{plane.Vertex(0),plane.Vertex(1),plane.Vertex(2)}};
    std::array<Point,3> source;for(unsigned k=0;k<3;++k)source[k]=tilted[3].v[k].p;
    const auto patch=plane.PrepareSourcePatch(3,binding,source);
    CHECK(patch.OutwardDisplacement()<1e-10);
    for(auto& p:source){p.x+=.8e-3;p.z+=.6e-3;}uint64_t work=0;
    CHECK(patch.Separated(source,work,1024));
  }
  nets[3][9].z=.1;
  auto geometry=std::make_shared<MappedFacetReference>(base,errors,1,SIZE_MAX,false,nets,quota);
  const std::array<SurfaceBinding,3> sourceBinding{{geometry->Vertex(0),geometry->Vertex(1),geometry->Vertex(2)}};
  const std::array<Point,3> sourceFace{{n[0].p,n[1].p,n[2].p}};
  const auto sourcePatch=geometry->PrepareSourcePatch(3,sourceBinding,sourceFace);
  CHECK(sourcePatch.OutwardDisplacement()>=.1);CHECK(sourcePatch.OutwardDisplacement()<.100000001);
  const auto bounds=sourcePatch.Bounds();CHECK(bounds[0].z<0);CHECK(bounds[1].z>.1);
  uint64_t sourceWork=0;
  // The exact graph peaks at .6/27, but coverage must certify the complete child-chord hull.
  CHECK_FALSE(sourcePatch.Separated({{{0,0,.03},{3,0,.03},{0,3,.03}}},sourceWork,1024));
  CHECK(sourcePatch.Separated({{{0,0,.2},{3,0,.2},{0,3,.2}}},sourceWork,1024));
  // Both triangles' edges are horizontal; their axes miss this curved-hull side separation.
  CHECK(sourcePatch.Separated({{{2,2,.02},{3,1.5,.02},{1.5,3,.02}}},sourceWork,1024));
  sourceWork=0;
  CHECK_THROWS_AS(sourcePatch.Separated({{{0,0,.01},{3,0,.01},{0,3,.01}}},sourceWork,0),std::length_error);
  CHECK_THROWS(geometry->PrepareSourcePatch(3,sourceBinding,{{{0,0,.01},n[1].p,n[2].p}}));
  const std::array<SurfaceBinding,3> childBinding{{geometry->Vertex(0),geometry->EdgePoint({0,1},.5),geometry->FacetPoint(3,.25,.25)}};
  std::array<Point,3> childFace;for(unsigned k=0;k<3;++k)childFace[k]=geometry->Realize(childBinding[k]);
  const auto childPatch=geometry->PrepareSourcePatch(3,childBinding,childFace);sourceWork=0;
  CHECK(childPatch.Separated({{{0,0,.2},{3,0,.2},{0,3,.2}}},sourceWork,1024));
  const auto point=geometry->Realize(geometry->FacetPoint(3,1./3,1./3));
  const auto differential=geometry->ClosestCurved(3,point,1e-10,16384);
  CHECK(differential.upper<1e-10);CHECK(differential.normal.z==Approx(1).margin(1e-10));
  // z=.6*u*v*(1-u-v), x=3*u, y=3*v has Hessian eigenvalues -1/45 and -1/15 at its center.
  CHECK(differential.curvature1==Approx(-1./45).margin(1e-8));
  CHECK(differential.curvature2==Approx(-1./15).margin(1e-8));
  auto dot=[](Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;};
  CHECK(dot(differential.direction1,differential.direction1)==Approx(1).margin(1e-12));
  CHECK(dot(differential.direction2,differential.direction2)==Approx(1).margin(1e-12));
  CHECK(dot(differential.direction1,differential.direction2)==Approx(0).margin(1e-12));
  const auto fluid=geometry->ClosestCurved(3,{point.x,point.y,point.z-.01},1e-8,16384);
  CHECK(fluid.clearance_lower>0);CHECK(fluid.clearance_lower<=.01+1e-12);
  const auto outside=geometry->ClosestCurved(3,{point.x,point.y,point.z+.01},1e-8,16384);
  CHECK(outside.clearance_lower<0);
  nets[3][9].z=-.1;geometry=std::make_shared<MappedFacetReference>(base,errors,2,SIZE_MAX,false,nets,quota);
  const auto fluidward=geometry->PrepareSourcePatch(3,{{geometry->Vertex(0),geometry->Vertex(1),geometry->Vertex(2)}},sourceFace);
  CHECK(fluidward.OutwardDisplacement()<1e-10);sourceWork=0;
  CHECK(fluidward.Separated({{{0,0,.001},{3,0,.001},{0,3,.001}}},sourceWork,1024));
  auto parameters=ComponentState(geometry,facets);const auto reference=PlanarReference::WithParameters(base,parameters);
  CHECK(reference->SearchWorkspaceBytes()>=geometry->CurvedQueryWorkspaceBytes(MappedFacetReference::ClearanceWork));
  for(double h:{.001,.1,.3})for(bool physical:{false,true}) {
    // At x=y=1 the persisted graph is z=-.6/27; planar altitude alone misses the requested distance.
    const double apex=-h-(physical?.6/27:0);
    Patch patch;patch.cells.push_back({0,{n[0],n[2],n[1],{100,{1,1,apex}}}});
    patch.surface.push_back({{0,1,2},3});reference->ExportParameters(patch);
    FirstHeightReport report;std::string reason;
    const bool accepted=CheckFirstHeight(patch,{{0,h}},*reference,report,reason);INFO(reason);
    // Both true distance and facet altitude must pass: this fixed face is not ready for the smaller heights.
    CHECK(accepted==(h==.3));CHECK(report.height_failures==(h==.3?0:1));CHECK(report.footprint_failures==0);
    const bool fluid=physical||h>=.1;
    CHECK(report.reference_clearance_failures==(fluid?0:1));
    CHECK((report.minimum_reference_clearance_ratio>0)==fluid);
    if(physical)CHECK(report.maximum_relative_error==Approx((.6/27)/h).margin(1e-3));
  }
}

namespace {
AtlasBudget GeometryAtlasBudget(){return {size_t(1)<<24,size_t(1)<<28,4096};}
ExactRatio GeometryRatio(double x,AtlasBudget& budget) {
  ExactRatio out;std::string reason;REQUIRE(ExactBinary64(x,out,budget,reason));return out;
}
struct CurvedAtlasFixture {
  std::vector<SU2Native3D::Facet> facets;
  std::shared_ptr<const SU2Native3D::PlanarReference> definition;
  std::shared_ptr<MappedFacetReference> geometry;
  explicit CurvedAtlasFixture(double height=0,double bulge=.03,size_t cache_bytes=SIZE_MAX) {
    using namespace SU2Native3D;auto cube=ComponentCube(false);const Node middle{8,{.5,.5,height}};
    facets={{0,0,{cube[0].v[0],cube[0].v[1],middle}},
            {1,0,{cube[0].v[1],cube[0].v[2],middle}},
            {2,0,{cube[0].v[2],cube[1].v[2],middle}},
            {3,0,{cube[1].v[2],cube[0].v[0],middle}}};
    for(size_t i=2;i<cube.size();++i){auto f=cube[i];f.id+=2;facets.push_back(f);}
    MappedFacetReference::CurvedNets controls;std::map<Id,double> errors;
    const unsigned powers[10][3]={{3,0,0},{0,3,0},{0,0,3},{2,1,0},{1,2,0},{0,2,1},{0,1,2},{1,0,2},{2,0,1},{1,1,1}};
    for(const auto& f:facets) {
      errors.emplace(f.id,1e-12);auto& net=controls[f.id];
      for(unsigned q=0;q<10;++q){long double x=0,y=0,z=0;for(unsigned k=0;k<3;++k){x+=powers[q][k]*(long double)f.v[k].p.x;y+=powers[q][k]*(long double)f.v[k].p.y;z+=powers[q][k]*(long double)f.v[k].p.z;}net[q]={double(x/3),double(y/3),double(z/3)};}
      if(f.id<4)net[9].z-=bulge;
    }
    definition = std::make_shared<PlanarReference>(facets);
    geometry = std::make_shared<MappedFacetReference>(definition, errors, 29, SIZE_MAX, false, controls, cache_bytes);
  }
  FaceCoverage Cover(Id facet,AtlasBudget& budget)const {
    std::array<SurfaceBinding,3> binding;for(unsigned k=0;k<3;++k)binding[k]=geometry->Vertex(facets.at(facet).v[k].id);
    FaceCoverage cover;std::string reason;REQUIRE(geometry->ResolveSingleChart(facet,binding,cover,budget,reason));return cover;
  }
};
}
TEST_CASE("Scoped numeric guidance reuses only unchanged entity face contracts", "[NativeGuidanceReuse3D][NativeCurvedAtlas3D]") {
  using namespace SU2Native3D;
  CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();
  BoundaryPoints points;std::vector<SurfaceFace> skin;std::map<int,int> roles;Patch patch;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});roles.emplace(f.marker,2);
    for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,g.Vertex(n.id)});
    patch.cells.push_back({1000+f.id,{Node{100000,{.5,.5,.5}},f.v[0],f.v[1],f.v[2]}});}
  patch.surface=skin;patch.parameters=points;
  auto state=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin);
  state=state->WithMobilityPolicy(60,roles,budget);state=state->WithEntityGeometry(.1,budget);
  const std::shared_ptr<const PlanarReference> definition(fixture.geometry,&g.Reference());
  auto reference=PlanarReference::WithParameters(definition,state);auto scoped=reference->WithAtlasReservation(budget);
  SECTION("prepared complete star matches fresh trial contexts") {
    Patch star;star.parameters=points;
    for(auto cell:patch.cells)if(std::any_of(cell.v.begin(),cell.v.end(),[](Node n){return n.id==8;})) {
      if(Orientation(cell.v[0].p,cell.v[1].p,cell.v[2].p,cell.v[3].p)<0)std::swap(cell.v[2],cell.v[3]);
      star.cells.push_back(cell);star.surface.push_back(skin.at(cell.id-1000));
    }
    const auto original=star;const auto retained=budget.caller_bytes;
    auto prepared=PrepareVertexMove(star,*scoped);REQUIRE(prepared);
    budget.caller_bytes+=prepared->ResidentBytes();
    size_t accepted_moves=0;
    for(Point target:std::vector<Point>{{.4,.4,0},{.55,.45,0},{.5,.5,0},{-1,-1,0}}) {
      Patch cold,warm;std::string a,b;
      const bool accepted=MoveVertex(original,8,{200000,target},300000,*scoped,cold,a);
      accepted_moves+=accepted;INFO(a);
      CHECK(MoveVertex(*prepared,8,{200000,target},300000,warm,b)==accepted);
      CHECK(a==b);REQUIRE(cold.cells.size()==warm.cells.size());
      for(size_t k=0;k<cold.cells.size();++k)for(unsigned j=0;j<4;++j) {
        const auto x=cold.cells[k].v[j],y=warm.cells[k].v[j];
        CHECK(x.id==y.id);CHECK(x.p.x==y.p.x);CHECK(x.p.y==y.p.y);CHECK(x.p.z==y.p.z);
      }
      REQUIRE(cold.surface.size()==warm.surface.size());
      for(size_t k=0;k<cold.surface.size();++k){CHECK(cold.surface[k].v==warm.surface[k].v);CHECK(cold.surface[k].facet==warm.surface[k].facet);}
    }
    REQUIRE(accepted_moves>0);
    budget.caller_bytes=retained;
    const auto ceiling=budget.maximum_bytes;budget.maximum_bytes=budget.caller_bytes;
    CHECK_FALSE(PrepareVertexMove(star,*scoped));budget.maximum_bytes=ceiling;
  }
  SECTION("mapped boundary optimizer retains admitted face guidance") {
    Owned mesh;
    for(auto cell:patch.cells){for(auto& n:cell.v)if(n.id==100000)n.p={.8,.7,.8};if(Orientation(cell.v[0].p,cell.v[1].p,cell.v[2].p,cell.v[3].p)<0)std::swap(cell.v[2],cell.v[3]);
      OwnedCell row;row.cell=cell;row.version=1;row.physical[0]={true,cell.id-1000};mesh.emplace(cell.id,row);}
    const Tensor tensor{1.5,0,0,.0015,0,.0015};
    struct Restore {ShapeAdmission value=GetShapeAdmission();~Restore(){SetShapeAdmission(value);}} restore;
    SetShapeAdmission(ShapeAdmission::ValidityOnly);
    for(const auto& row:mesh)if(std::any_of(row.second.cell.v.begin(),row.second.cell.v.end(),[](Node n){return n.id==8;})) {
      const auto& v=row.second.cell.v;
      REQUIRE(Measure({v[0].p,v[1].p,v[2].p,v[3].p},tensor).mean_ratio<MinimumMeanRatio);
      for(unsigned i=0;i<4;++i)for(unsigned j=i+1;j<4;++j)REQUIRE(MetricNorm(v[i].p,v[j].p,tensor)<MaximumMetricEdge);
    }
    RegionMetric target([&](Point){return tensor;},[&](Point a,Point b){return MetricNorm(a,b,tensor);});
    OptimizeOptions options;options.geometry=scoped.get();options.surface_tolerance=.1;
    options.swaps=options.collapses=options.insertions=options.boundary=false;options.maximum_work=4096;options.maximum_sweeps=4;
    for(const auto& row:mesh)for(auto n:row.second.cell.v)if(n.id!=8)options.frozen_vertices.insert(n.id);
    const auto retained=budget.caller_bytes;Id node=200000,cell=300000;OptimizeReport report;
    OptimizeMetricMesh(mesh,target,node,cell,options,report);
    CHECK(report.boundary_stars_searched>0);CHECK(report.boundary_guidance_calls>0);
    CHECK(report.boundary_move_contexts>0);CHECK(report.boundary_prepared_trials>=report.boundary_move_contexts);
    CHECK(report.boundary_guidance_reused_faces<=report.boundary_guidance_faces);CHECK(budget.caller_bytes==retained);
    CHECK(budget.peak_bytes<=budget.maximum_bytes);
  }
  SECTION("unchanged contracts and invalidation") {
  GeometryGuidanceMemo memo;const auto caller=budget.caller_bytes;
  REQUIRE(memo.Prepare(patch,*scoped,0));budget.caller_bytes=caller+memo.ResidentBytes();
  const auto cold=GeometryGuidanceExcess(patch,*scoped,0);
  const auto recorded=GeometryGuidanceExcess(patch,*scoped,0,INFINITY,&memo);
  REQUIRE(recorded.complete);CHECK(recorded.excess==cold.excess);CHECK(recorded.reused_faces==0);
  const auto before=g.GeometryStatsSnapshot();const auto warm=GeometryGuidanceExcess(patch,*scoped,0,INFINITY,&memo);
  const auto after=g.GeometryStatsSnapshot();CHECK(warm.excess==cold.excess);CHECK(warm.complete);
  CHECK(warm.reused_faces==skin.size());CHECK(warm.evaluated_faces==skin.size());
  CHECK(after.direct_calls==before.direct_calls);CHECK(after.upper_calls==before.upper_calls);
  for(long double limit:{0.L,cold.excess/2,cold.excess}) {
    const auto full=GeometryGuidanceExcess(patch,*scoped,0,limit);
    const auto reused=GeometryGuidanceExcess(patch,*scoped,0,limit,&memo);
    CHECK(reused.excess==full.excess);CHECK(reused.complete==full.complete);
    CHECK(reused.evaluated_faces==full.evaluated_faces);CHECK(reused.reused_faces==reused.evaluated_faces);
  }
  auto changed=patch;const Id moved=fixture.facets.front().v[2].id;
  auto position=points.at(moved).node.p;position.x=std::nextafter(position.x,INFINITY);
  changed.parameters.at(moved).node.p=position;
  for(auto& cell:changed.cells)for(auto& node:cell.v)if(node.id==moved)node.p=position;
  const auto moved_cold=GeometryGuidanceExcess(changed,*scoped,0);
  const auto moved_warm=GeometryGuidanceExcess(changed,*scoped,0,INFINITY,&memo);
  size_t unchanged=0;for(const auto& face:skin)unchanged+=std::find(face.v.begin(),face.v.end(),moved)==face.v.end();
  CHECK(moved_warm.excess==moved_cold.excess);CHECK(moved_warm.reused_faces==unchanged);
  auto rotated=patch;std::rotate(rotated.surface[0].v.begin(),rotated.surface[0].v.begin()+1,rotated.surface[0].v.end());
  CHECK(GeometryGuidanceExcess(rotated,*scoped,0,INFINITY,&memo).excess==GeometryGuidanceExcess(rotated,*scoped,0).excess);
  CHECK(GeometryGuidanceExcess(rotated,*scoped,0,INFINITY,&memo).reused_faces==skin.size()-1);
  auto invalid=patch;invalid.parameters.begin()->second.binding.version++;
  CHECK_THROWS(GeometryGuidanceExcess(invalid,*scoped,0,INFINITY,&memo));
  CHECK_THROWS(GeometryGuidanceExcess(invalid,*scoped,0));
  const auto different_tolerance=GeometryGuidanceExcess(patch,*scoped,.01,INFINITY,&memo);
  CHECK(different_tolerance.reused_faces==0);
  CHECK(different_tolerance.excess==GeometryGuidanceExcess(patch,*scoped,.01).excess);
  auto other=reference->WithParameterState(std::make_shared<BoundaryParameterState>(*state));
  auto other_scope=other->WithAtlasReservation(budget);
  const auto other_result=GeometryGuidanceExcess(patch,*other_scope,0,INFINITY,&memo);
  CHECK(other_result.reused_faces==0);CHECK(other_result.excess==cold.excess);
  GeometryGuidanceMemo refused;const auto ceiling=budget.maximum_bytes;
  budget.maximum_bytes=budget.caller_bytes+refused.ResidentBytes();
  CHECK_FALSE(refused.Prepare(patch,*scoped,0));CHECK_FALSE(budget.work_exhausted);
  budget.maximum_bytes=ceiling;
  CHECK(GeometryGuidanceExcess(patch,*scoped,0,INFINITY,&refused).excess==cold.excess);
  CHECK(GeometryGuidanceExcess(patch,*scoped,0,INFINITY,&refused).reused_faces==0);
  CHECK_THROWS(refused.Prepare(patch,*scoped,NAN));
  budget.caller_bytes=caller;
  }
}
TEST_CASE("Geometry work prediction distinguishes cross-chart surface incidence", "[NativeGeometryWorkEstimate3D]") {
  // This positive observed-work check needs a retained fine leaf, including its reusable distance index.
  using namespace SU2Native3D;CurvedAtlasFixture fixture(0,.03,size_t(1)<<24);auto& geometry=*fixture.geometry;
  auto state=ComponentState(fixture.geometry,fixture.facets);auto budget=GeometryAtlasBudget();
  state=state->WithMobilityPolicy(35,{{0,2}},budget);
  auto entity=state->WithEntityGeometry(.1,budget);
  auto reference=PlanarReference::WithParameters(
      std::shared_ptr<const PlanarReference>(fixture.geometry,&geometry.Reference()),entity);
  REQUIRE(entity->EntityGeometry());const auto& face=fixture.facets[0];
  OwnedCell direct;direct.cell={73,{Node{999,{.25,.25,1}},face.v[0],face.v[1],face.v[2]}};direct.physical[0]={true,face.id};
  auto cross=direct;cross.physical[0].facet=fixture.facets[1].id;
  std::array<Tensor,4> targets{};const auto before=geometry.GeometryStatsSnapshot();
  const auto d=EstimateGeometryWork(direct,targets,*reference,.1);
  const auto x=EstimateGeometryWork(cross,targets,*reference,.1);
  const auto again=EstimateGeometryWork(cross,targets,*reference,.1);
  CHECK(d.faces==1);CHECK(x.faces==1);CHECK(x.cross_chart_faces==1);CHECK(x.work>d.work);
  CHECK(again.work==x.work);CHECK(again.operations==x.operations);
  CHECK(direct.cell.id==73);CHECK(direct.physical[0].facet==face.id);CHECK(cross.physical[0].facet==fixture.facets[1].id);
  for(unsigned k=0;k<4;++k){CHECK(direct.cell.v[k].id==cross.cell.v[k].id);CHECK(direct.cell.v[k].p.x==cross.cell.v[k].p.x);
    CHECK(direct.cell.v[k].p.y==cross.cell.v[k].p.y);CHECK(direct.cell.v[k].p.z==cross.cell.v[k].p.z);}
  const auto after=geometry.GeometryStatsSnapshot();CHECK(after.direct_calls==before.direct_calls);CHECK(after.upper_calls==before.upper_calls);
  CHECK(after.full_calls==before.full_calls);CHECK(after.upper_work==before.upper_work);CHECK(after.full_work==before.full_work);
  CHECK(after.facet_misses==before.facet_misses);CHECK(after.scope_misses==before.scope_misses);
  World world;bool prepared=true;
  if(!world.rank)try {auto preparation=GeometryAtlasBudget();
    geometry.BoundPhysicalSurface({face.id},{{{face.v[0].p,face.v[1].p,face.v[2].p}}},1e-3,preparation);
  }catch(const std::exception&){prepared=false;}
  REQUIRE_FALSE(world.maximum(!prepared));
  REQUIRE(CPassiveComm::Allreduce(uint64_t(geometry.StructuralEstimate(face.id).prepared_pieces),CPassiveComm::Op::MAX,world.comm)>0);
  CHECK(EstimateGeometryWork(direct,targets,*reference,.1).work==d.work);
  direct.sensor_present=true;direct.sensor.fill(Tensor{});
  if(Orientation(direct.cell.v[0].p,direct.cell.v[1].p,direct.cell.v[2].p,direct.cell.v[3].p)<0)
    std::swap(direct.cell.v[2],direct.cell.v[3]);
  double common_work=0;
  for(int owner:std::array<int,2>{{0,world.size-1}}) {
    Owned local;if(world.rank==owner)local.emplace(direct.cell.id,direct);
    DonorImport source(world);BridgeStats stats;std::string reason;std::vector<uint32_t> metric,geometric;
    REQUIRE(WorkingWeights(world,local,source,metric,reason,stats,{},SIZE_MAX,0,true,reference.get(),.1,&geometric));
    const auto work=CPassiveComm::Allreduce(stats.geometry_work,CPassiveComm::Op::SUM,world.comm);
    if(!common_work)common_work=work;else CHECK(work==common_work);
    CHECK(work>d.work);for(auto weight:geometric)CHECK(weight==MaximumPartitionWeight);
  }
}
TEST_CASE("Model union chord witnesses retain cubic bulges and missing finite coverage", "[NativeSurfaceChord3D]") {
  const double bulge=GENERATE(0.,1e-6,.03);CurvedAtlasFixture fixture(0,bulge);
  std::vector<std::array<Point,3>> physical;
  for(unsigned i=0;i<4;++i){const auto& f=fixture.facets[i];physical.push_back({f.v[0].p,f.v[1].p,f.v[2].p});}
  auto budget=GeometryAtlasBudget();
  const auto result=fixture.geometry->BoundModelSurface({0,1,2,3},physical,1e-4,budget);
  CHECK((result.model_to_mesh<=1e-4)==(bulge<1e-4));
  CHECK_FALSE(result.within_tolerance);
  if(bulge<1e-4) {
    auto both_budget=GeometryAtlasBudget();const auto both=fixture.geometry->BoundSurfaceUnion({0,1,2,3},physical,1e-4,both_budget);
    CHECK(both.within_tolerance);CHECK(both.model_to_mesh<=1e-4);CHECK(both.mesh_to_model<=1e-4);
    physical.erase(physical.begin());auto hole_budget=GeometryAtlasBudget();
    const auto hole=fixture.geometry->BoundModelSurface({0,1,2,3},physical,1e-4,hole_budget);
    CHECK(hole.model_to_mesh>1e-4);CHECK(hole.outside_tolerance);
  }
}
TEST_CASE("Optional graph witnesses retain strict coverage across projected boundary pinches", "[NativePinchedWitness3D]") {
  CurvedAtlasFixture fixture(0,0);std::vector<std::array<Point,3>> physical;constexpr unsigned n=32;
  auto point=[](unsigned i,unsigned j){return Point{double(i)/n,double(j)/n,0};};
  for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j) {
    if((i==n-2&&j==n-2)||(i==n-1&&j==n-1))continue;
    physical.push_back({point(i,j),point(i,j+1),point(i+1,j+1)});
    physical.push_back({point(i,j),point(i+1,j+1),point(i+1,j)});
  }
  auto budget=GeometryAtlasBudget();budget.maximum_work=100000;
  const auto left=fixture.geometry->BoundModelSurface({0},physical,1e-4,budget);
  CHECK(left.model_to_mesh<=1e-4);CHECK_FALSE(left.outside_tolerance);
  auto hole_budget=GeometryAtlasBudget();
  const auto hole=fixture.geometry->BoundModelSurface({0,1,2,3},physical,1e-4,hole_budget);
  CHECK(hole.outside_tolerance);CHECK(hole.model_to_mesh>1e-4);
  auto storage=GeometryAtlasBudget();storage.maximum_bytes=1;
  CHECK_THROWS(fixture.geometry->BoundModelSurface({0},physical,1e-4,storage));CHECK(storage.caller_bytes==0);
}

TEST_CASE("Prepared curved facet leaves certify complete support without hiding holes", "[NativePreparedSource3D]") {
  CurvedAtlasFixture cached(0,.03,size_t(1)<<24),recomputed(0,.03,0);
  auto& g=*cached.geometry;std::vector<std::array<Point,3>> physical;constexpr unsigned n=32;
  for(unsigned facet=0;facet<4;++facet) {
    const auto& f=cached.facets[facet];
    auto point=[&](unsigned i,unsigned j) {
      if(!i&&!j)return f.v[0].p;if(i==n)return f.v[1].p;if(j==n)return f.v[2].p;
      SU2Native3D::Edge edge;double t=0;
      if(!i){edge={f.v[0].id,f.v[2].id};t=double(j)/n;}
      else if(!j){edge={f.v[0].id,f.v[1].id};t=double(i)/n;}
      else if(i+j==n){edge={f.v[1].id,f.v[2].id};t=double(j)/n;}
      else return g.Realize(g.FacetPoint(facet,double(i)/n,double(j)/n));
      if(edge[0]>edge[1]){std::swap(edge[0],edge[1]);t=1-t;}
      return g.Realize(g.EdgePoint(edge,t));
    };
    for(unsigned i=0;i<n;++i)for(unsigned j=0;i+j<n;++j) {
      physical.push_back({point(i,j),point(i+1,j),point(i,j+1)});
      if(i+j+1<n)physical.push_back({point(i+1,j),point(i+1,j+1),point(i,j+1)});
    }
  }
  auto first_budget=GeometryAtlasBudget();const auto first=g.BoundSurfaceUnion({0,1,2,3},physical,1e-4,first_budget);
  REQUIRE(first.within_tolerance);CHECK(first.model_to_mesh<=1e-4);CHECK(first.mesh_to_model<=1e-4);
  CHECK(first_budget.peak_bytes<=first_budget.maximum_bytes);CHECK(first_budget.caller_bytes==0);
  auto repeat_budget=GeometryAtlasBudget();const auto repeat=g.BoundSurfaceUnion({0,1,2,3},physical,1e-4,repeat_budget);
  CHECK(repeat.within_tolerance);CHECK(repeat.model_to_mesh==first.model_to_mesh);CHECK(repeat.mesh_to_model==first.mesh_to_model);
  auto storage=GeometryAtlasBudget();storage.maximum_bytes=1;
  CHECK_THROWS(recomputed.geometry->BoundSurfaceUnion({0,1,2,3},physical,1e-4,storage));CHECK(storage.caller_bytes==0);
  auto fresh_budget=GeometryAtlasBudget();const auto fresh=recomputed.geometry->BoundSurfaceUnion({0,1,2,3},physical,1e-4,fresh_budget);
  CHECK(fresh.within_tolerance);CHECK(fresh.model_to_mesh==first.model_to_mesh);CHECK(fresh.mesh_to_model==first.mesh_to_model);
  auto denied=GeometryAtlasBudget();denied.maximum_work=0;
  CHECK_THROWS(g.BoundSurfaceUnion({0,1,2,3},physical,1e-4,denied));CHECK(denied.work_exhausted);
  physical.erase(physical.begin(),physical.begin()+n*n);auto hole_budget=GeometryAtlasBudget();
  const auto hole=g.BoundSurfaceUnion({0,1,2,3},physical,1e-4,hole_budget);
  CHECK_FALSE(hole.within_tolerance);CHECK(hole.outside_tolerance);CHECK(hole.model_to_mesh>1e-4);
}

TEST_CASE("Geometry workload snapshots and cheap facet estimates", "[NativeSurfaceMemo3D][NativeGeometryStats3D]") {
  using namespace SU2Native3D;CurvedAtlasFixture fixture;auto& g=*fixture.geometry;
  const auto curved=g.StructuralEstimate(0);CHECK(curved.curved);CHECK(curved.chord_size>0);CHECK(curved.control_deviation>0);CHECK(curved.prepared_pieces==0);
  std::map<Id,double> errors;for(const auto& f:fixture.facets)errors[f.id]=1e-12;
  auto reference=std::make_shared<PlanarReference>(fixture.facets);
  MappedFacetReference flat(reference,errors,29);const auto f=flat.StructuralEstimate(0);
  CHECK_FALSE(f.curved);CHECK(f.chord_size>0);CHECK(f.control_deviation==0);CHECK(f.prepared_pieces==0);
  const auto& face=fixture.facets[0];std::vector<std::array<Point,3>> physical{{{face.v[0].p,face.v[1].p,face.v[2].p}}};
  auto budget=GeometryAtlasBudget();const auto bound=g.BoundPhysicalSurface({0},physical,.1,budget);CHECK(std::isfinite(bound));
  auto after=g.GeometryStatsSnapshot();CHECK(after.upper_calls==1);CHECK(after.scope_misses>=1);CHECK(after.facet_misses>=1);CHECK(after.scope_builds>=1);
  CHECK(after.scope_attempts>=after.scope_builds);CHECK(g.StructuralEstimate(0).prepared_pieces>0);
  physical[0][0].x=std::nextafter(physical[0][0].x,INFINITY);auto next=GeometryAtlasBudget();g.BoundPhysicalSurface({0},physical,.1,next);
  CHECK(g.GeometryStatsSnapshot().scope_hits>=1);
  auto denied=GeometryAtlasBudget();denied.maximum_work=0;CHECK_THROWS(g.BoundSurfaceUnion({0},physical,.1,denied));
  CHECK(g.GeometryStatsSnapshot().union_exceptions>=1);
  const auto resident_before_reset = g.ResidentBytes();
  auto snapshot = g.GeometryStatsSnapshot(true);
  CHECK(snapshot.upper_calls >= 2);
  auto reset = g.GeometryStatsSnapshot();
  CHECK(reset.upper_calls == 0);
  CHECK(reset.scope_builds == 0);
  // Reset releases event-only diagnostic keys while preserving both prepared pools.
  const auto released_event_bytes = resident_before_reset - g.ResidentBytes();
  CHECK(reset.prepared_bytes + released_event_bytes == snapshot.prepared_bytes);
  CHECK(reset.facet_bytes == snapshot.facet_bytes);
  CHECK(reset.scope_bytes == snapshot.scope_bytes);
  CHECK(reset.facet_entries == snapshot.facet_entries);
  CHECK(reset.scope_entries == snapshot.scope_entries);
  CHECK(reset.prepared_limit == snapshot.prepared_limit);
  MappedFacetReference uncached(reference,errors,29,SIZE_MAX,false,g.Curves(),0);
  auto uncached_budget=GeometryAtlasBudget();uncached.BoundPhysicalSurface({0},physical,.1,uncached_budget);
  CHECK(uncached.GeometryStatsSnapshot().retention_refusals>=1);
}

TEST_CASE("Geometry need counters reset per event without clearing caches", "[NativeGeometryStats3D]") {
  CurvedAtlasFixture fixture;
  auto& geometry = *fixture.geometry;
  const auto& face = fixture.facets.front();
  std::vector<std::array<Point, 3>> physical{{{face.v[0].p, face.v[1].p, face.v[2].p}}};

  auto first_budget = GeometryAtlasBudget();
  geometry.BoundPhysicalSurface({face.id}, physical, .1, first_budget);
  const auto first = geometry.GeometryStatsSnapshot();
  REQUIRE(first.distinct_facets == 1);
  REQUIRE(first.distinct_scope_keys > 0);
  CHECK(first.upper_calls > 0);

  auto repeat_budget = GeometryAtlasBudget();
  geometry.BoundPhysicalSurface({face.id}, physical, .1, repeat_budget);
  const auto repeated = geometry.GeometryStatsSnapshot();
  CHECK(repeated.distinct_facets == first.distinct_facets);
  CHECK(repeated.distinct_scope_keys == first.distinct_scope_keys);

  geometry.ResetGeometryNeedStats();
  const auto reset = geometry.GeometryStatsSnapshot();
  CHECK(reset.distinct_facets == 0);
  CHECK(reset.distinct_scope_keys == 0);
  CHECK(reset.prepared_facet_builds == 0);
  CHECK(reset.upper_calls == repeated.upper_calls);
  CHECK(reset.scope_builds == repeated.scope_builds);
  CHECK(reset.facet_bytes == repeated.facet_bytes);
  CHECK(reset.scope_bytes == repeated.scope_bytes);
  CHECK(reset.facet_entries == repeated.facet_entries);

  // Change one bit so the old face memo cannot hide the new event's geometry query.
  physical[0][0].x = std::nextafter(physical[0][0].x, INFINITY);
  auto next_event_budget = GeometryAtlasBudget();
  geometry.BoundPhysicalSurface({face.id}, physical, .1, next_event_budget);
  const auto next_event = geometry.GeometryStatsSnapshot();
  CHECK(next_event.distinct_facets == 1);
  CHECK(next_event.distinct_scope_keys > 0);
}

TEST_CASE("Single triangle permutations reuse canonical certified queries", "[NativeSurfaceMemo3D]") {
  using namespace SU2Native3D;CurvedAtlasFixture fixture;auto& g=*fixture.geometry;
  const auto& f=fixture.facets.front();std::array<unsigned,3> order{0,1,2};double expected=-1;
  std::vector<std::array<Point,3>> physical(1);
  do {
    for(unsigned k=0;k<3;++k)physical.front()[k]=f.v[order[k]].p;
    auto budget=GeometryAtlasBudget();budget.caller_bytes=12345;
    const auto value=g.BoundPhysicalSurface({0,1},physical,.01,budget);
    REQUIRE(std::isfinite(value));CHECK(budget.caller_bytes==12345);CHECK(budget.peak_bytes<=budget.maximum_bytes);
    if(expected<0)expected=value;else CHECK(value==expected);
    CurvedAtlasFixture recomputed(0,.03,0);auto oracle=GeometryAtlasBudget();
    CHECK(recomputed.geometry->BoundPhysicalSurface({0,1},physical,.01,oracle)==expected);
  } while(std::next_permutation(order.begin(),order.end()));
  auto stats=g.GeometryStatsSnapshot();CHECK(stats.memo_union_misses==1);CHECK(stats.memo_union_hits==5);
  auto query=[&](std::vector<Id> support,double tolerance) {
    auto budget=GeometryAtlasBudget();const auto answer=g.BoundPhysicalSurface(support,physical,tolerance,budget);
    CHECK(std::isfinite(answer));CHECK(budget.caller_bytes==0);
  };
  query({0},.01);
  auto unsorted=GeometryAtlasBudget();CHECK_THROWS(g.BoundPhysicalSurface({1,0},physical,.01,unsorted));
  CHECK(unsorted.caller_bytes==0);query({0,1},std::nextafter(.01,INFINITY));
  CHECK(g.GeometryStatsSnapshot().memo_union_misses==4);
  physical.front()[1].x=std::nextafter(physical.front()[1].x,INFINITY);query({0,1},.01);
  CHECK(g.GeometryStatsSnapshot().memo_union_misses==5);
  for(unsigned k=0;k<3;++k)physical.front()[k]=f.v[k].p;
  CurvedAtlasFixture other(.5);auto separate=GeometryAtlasBudget();
  CHECK(other.geometry->BoundPhysicalSurface({0,1},physical,.01,separate)>expected);
  CHECK(other.geometry->GeometryStatsSnapshot().memo_union_misses==1);
  auto denied=GeometryAtlasBudget();denied.maximum_work=0;
  CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,denied));CHECK(denied.work_exhausted);CHECK(denied.caller_bytes==0);
  denied.maximum_work=SIZE_MAX;CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,denied));
  auto storage=GeometryAtlasBudget();storage.maximum_bytes=1;
  CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,storage));CHECK(storage.caller_bytes==0);
  storage=GeometryAtlasBudget();storage.maximum_bytes=512;
  CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,storage));CHECK(storage.caller_bytes==0);
}

TEST_CASE("Curved surface caches stay within split quota and rebuild exact answers after clock eviction", "[NativeSurfaceCache3D]") {
  using namespace SU2Native3D;
  CurvedAtlasFixture fixture;
  std::map<Id,double> errors;for(const auto& face:fixture.facets)errors.emplace(face.id,1e-12);
  auto definition=std::make_shared<PlanarReference>(fixture.facets);
  // Keep every curved chart in the connected component and constrain the two pools to
  // the smallest representable per-facet quota.
  const auto& curves=fixture.geometry->Curves();
  const size_t quota=curves.size()*(size_t(1)<<16);
  MappedFacetReference bounded(definition,errors,29,SIZE_MAX,false,curves,quota);
  MappedFacetReference uncached(definition,errors,29,SIZE_MAX,false,curves,0);
  std::vector<Id> support;std::vector<std::array<Point,3>> physical;
  for(const auto& face:fixture.facets){support.push_back(face.id);physical.push_back({face.v[0].p,face.v[1].p,face.v[2].p});}
  auto query=[&](const MappedFacetReference& geometry,double tolerance,auto& budget) {
    return geometry.BoundSurfaceUnion(support,physical,tolerance,budget);
  };
  auto first_budget=GeometryAtlasBudget();const auto first=query(bounded,.1,first_budget);
  auto hit_budget=GeometryAtlasBudget();const auto hit=query(bounded,.1,hit_budget);
  CHECK(hit.mesh_to_model==first.mesh_to_model);CHECK(hit.model_to_mesh==first.model_to_mesh);
  auto initial=bounded.GeometryStatsSnapshot();
  REQUIRE(initial.prepared_limit==quota);
  CHECK(initial.facet_bytes<=initial.prepared_limit/2);
  CHECK(initial.scope_bytes<=initial.prepared_limit-initial.prepared_limit/2);
  CHECK(initial.scope_hits>=1);

  for(auto& point:physical.front())point.z+=.001;
  auto changed_budget=GeometryAtlasBudget();const auto changed=query(bounded,.1,changed_budget);
  CHECK((changed.mesh_to_model!=first.mesh_to_model || changed.model_to_mesh!=first.model_to_mesh));
  CHECK(bounded.GeometryStatsSnapshot().scope_hits>initial.scope_hits);
  for(size_t i=0;i<fixture.facets.size();++i)physical[i]={fixture.facets[i].v[0].p,fixture.facets[i].v[1].p,fixture.facets[i].v[2].p};

  // Distinct exact tolerances create distinct scopes. Refresh the useful scope periodically
  // while cold entries turn over, then compare the rebuilt answer with a no-cache oracle.
  for(unsigned i=0;i<32;++i) {
    auto budget=GeometryAtlasBudget();query(bounded,.085+double(i)*1e-5,budget);
    if(i%4==3) {auto useful=GeometryAtlasBudget();const auto again=query(bounded,.1,useful);
      CHECK(again.mesh_to_model==first.mesh_to_model);CHECK(again.model_to_mesh==first.model_to_mesh);}
  }
  const auto after=bounded.GeometryStatsSnapshot();
  CHECK(after.prepared_bytes<=after.prepared_limit);
  CHECK(after.facet_bytes<=after.prepared_limit/2);
  CHECK(after.scope_bytes<=after.prepared_limit-after.prepared_limit/2);
  CHECK(after.scope_misses>initial.scope_misses);CHECK(after.evictions>0);
  auto rebuilt_budget=GeometryAtlasBudget();const auto rebuilt=query(bounded,.1,rebuilt_budget);
  auto oracle_budget=GeometryAtlasBudget();const auto oracle=query(uncached,.1,oracle_budget);
  CHECK(rebuilt.mesh_to_model==oracle.mesh_to_model);CHECK(rebuilt.model_to_mesh==oracle.model_to_mesh);

  auto exhausted=GeometryAtlasBudget();exhausted.maximum_work=1;
  CHECK_THROWS(query(bounded,.1,exhausted));CHECK(exhausted.work_exhausted);
  const auto spent=exhausted.work;CHECK_THROWS(query(bounded,.1,exhausted));
  CHECK(exhausted.work_exhausted);CHECK(exhausted.work==spent);
}

TEST_CASE("Curved coverage retains exact non-dyadic pieces and complete cubic error", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();std::string reason;
  const auto whole=fixture.Cover(0,budget);FaceCoverage refined;
  ExactRatio third;REQUIRE(ExactDivide(GeometryRatio(1,budget),GeometryRatio(3,budget),third,budget,reason));
  const ExactBary center{third,third};const auto& original=whole.pieces.front();
  for(unsigned k=0;k<3;++k){CoveragePiece p;p.facet=0;p.reference=p.active={original.reference[k],original.reference[(k+1)%3],center};refined.pieces.push_back(p);}
  std::array<SurfaceBinding,3> binding;std::array<Point,3> realized;
  for(unsigned k=0;k<3;++k){const auto n=fixture.facets[0].v[k];binding[k]=g.Vertex(n.id);realized[k]=n.p;}
  std::array<EdgeTrace,3> traces;REQUIRE(g.CoverageTraces(refined,traces,budget,reason));
  INFO(reason);REQUIRE(g.ValidateCoverage(0,binding,realized,refined,traces,budget,reason));
  REQUIRE(g.ValidateCoverageReplacement({whole},{refined},budget,reason));
  const double error=g.SurfaceError(refined,realized,budget);CHECK(error>1e-3);CHECK(error<g.SurfaceError(whole,realized,budget));
  const auto exact_surface=g.Realize(g.FacetPoint(0,1./3,1./3));CHECK(std::abs(exact_surface.z)<=error);
  const auto envelope=g.PrepareSourcePatch(refined,realized,budget);CHECK(envelope.Bounds()[0].z<=exact_surface.z);
  CHECK(envelope.OutwardDisplacement()>=std::abs(exact_surface.z));CHECK(envelope.OutwardDisplacement()<.03);
  CHECK(MappedFacetReference::SourcePreparationBytes(refined)>=envelope.ResidentBytes());
  auto corrupt=refined;std::swap(corrupt.pieces[0].active[0],corrupt.pieces[0].active[1]);
  CHECK_FALSE(g.ValidateCoverage(0,binding,realized,corrupt,traces,budget,reason));
  auto limited=GeometryAtlasBudget();limited.maximum_bytes=1;CHECK_THROWS(g.PrepareSourcePatch(refined,realized,limited));
}
TEST_CASE("Shared curved edge paths compare exact parameterizations across subdivisions", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();std::string reason;
  std::array<EdgeTrace,3> traces;REQUIRE(g.CoverageTraces(fixture.Cover(0,budget),traces,budget,reason));
  const auto& old=traces[0].pieces.front();auto first=old,last=old;ExactRatio du,dv,half=GeometryRatio(.5,budget);
  REQUIRE(ExactAdd(old.first.u,old.last.u,du,budget,reason));REQUIRE(ExactMultiply(du,half,du,budget,reason));
  REQUIRE(ExactAdd(old.first.v,old.last.v,dv,budget,reason));REQUIRE(ExactMultiply(dv,half,dv,budget,reason));
  first.last=last.first={du,dv};first.end=half;EdgeTrace divided;divided.pieces={first,last};
  REQUIRE(g.EqualTraces(traces[0],divided,budget,reason));
  bool equal=false;REQUIRE(g.CompareTraces(traces[0],divided,equal,budget,reason));CHECK(equal);CHECK(reason.empty());
  divided.pieces[0].end=GeometryRatio(.25,budget);equal=true;
  REQUIRE(g.CompareTraces(traces[0],divided,equal,budget,reason));CHECK_FALSE(equal);CHECK(reason.empty());
  CHECK_FALSE(g.EqualTraces(traces[0],divided,budget,reason));CHECK(reason=="Curved edge reference paths or active parameters differ.");
  auto malformed=divided;malformed.pieces.back().end=ExactRatio{};equal=true;
  CHECK_FALSE(g.CompareTraces(traces[0],malformed,equal,budget,reason));CHECK(equal);CHECK_FALSE(reason.empty());
  auto exhausted=GeometryAtlasBudget();exhausted.maximum_work=0;equal=true;
  CHECK_FALSE(g.CompareTraces(traces[0],traces[0],equal,exhausted,reason));CHECK(equal);CHECK_FALSE(reason.empty());
}
TEST_CASE("Coverage replacement cancels interior refinement and retains exact boundary multiplicity", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto construction=GeometryAtlasBudget();std::string reason;
  const auto whole=fixture.Cover(0,construction);auto refined=whole;const auto third=GeometryRatio(3,construction);
  auto center=[&](const std::array<ExactBary,3>& triangle) {
    ExactBary out;ExactRatio sum;
    REQUIRE(ExactAdd(triangle[0].u,triangle[1].u,sum,construction,reason));REQUIRE(ExactAdd(sum,triangle[2].u,sum,construction,reason));
    REQUIRE(ExactDivide(sum,third,out.u,construction,reason));
    REQUIRE(ExactAdd(triangle[0].v,triangle[1].v,sum,construction,reason));REQUIRE(ExactAdd(sum,triangle[2].v,sum,construction,reason));
    REQUIRE(ExactDivide(sum,third,out.v,construction,reason));return out;
  };
  for(unsigned level=0;level<4;++level) {
    FaceCoverage next;
    for(const auto& p:refined.pieces){const auto middle=center(p.reference);for(unsigned k=0;k<3;++k){CoveragePiece child;child.facet=p.facet;child.reference=child.active={p.reference[k],p.reference[(k+1)%3],middle};next.pieces.push_back(std::move(child));}}
    refined=std::move(next);
  }
  auto check=GeometryAtlasBudget();check.maximum_work=size_t(1)<<22;
  INFO(reason);REQUIRE(g.ValidateCoverageReplacement({whole},{refined},check,reason));
  auto inside=[&](const ExactBary& p) {int u,v,sum;ExactRatio total;
    REQUIRE(ExactCompare(p.u,GeometryRatio(0,construction),u,construction,reason));REQUIRE(ExactCompare(p.v,GeometryRatio(0,construction),v,construction,reason));
    REQUIRE(ExactAdd(p.u,p.v,total,construction,reason));REQUIRE(ExactCompare(total,GeometryRatio(1,construction),sum,construction,reason));return u>0&&v>0&&sum<0;};
  const auto interior=std::find_if(refined.pieces.begin(),refined.pieces.end(),[&](const auto& p){return inside(p.reference[0])&&inside(p.reference[1])&&inside(p.reference[2]);});
  REQUIRE(interior!=refined.pieces.end());auto hole=refined;hole.pieces.erase(hole.pieces.begin()+std::distance(refined.pieces.begin(),interior));
  auto hole_budget=GeometryAtlasBudget();CHECK_FALSE(g.ValidateCoverageReplacement({whole},{hole},hole_budget,reason));CHECK(reason.find("changes exact original-chart coverage")!=std::string::npos);
  auto duplicated=refined;duplicated.pieces.insert(duplicated.pieces.end(),refined.pieces.begin(),refined.pieces.end());
  auto duplicate_budget=GeometryAtlasBudget();CHECK_FALSE(g.ValidateCoverageReplacement({whole},{duplicated},duplicate_budget,reason));CHECK(reason.find("changes exact original-chart coverage")!=std::string::npos);
  const auto& r=whole.pieces.front().reference;const ExactBary middle{GeometryRatio(.5,construction),GeometryRatio(0,construction)};
  FaceCoverage boundary_split;for(const auto triangle:{std::array<ExactBary,3>{r[0],middle,r[2]},std::array<ExactBary,3>{middle,r[1],r[2]}}){CoveragePiece p;p.facet=0;p.reference=p.active=triangle;boundary_split.pieces.push_back(std::move(p));}
  auto split_budget=GeometryAtlasBudget();REQUIRE(g.ValidateCoverageReplacement({whole},{boundary_split},split_budget,reason));
  boundary_split.pieces[0].reference[1].v=boundary_split.pieces[1].reference[0].v=GeometryRatio(.125,construction);
  auto mismatch_budget=GeometryAtlasBudget();CHECK_FALSE(g.ValidateCoverageReplacement({whole},{boundary_split},mismatch_budget,reason));CHECK(reason.find("changes exact original-chart coverage")!=std::string::npos);
}
TEST_CASE("Reference region boundaries retain holes components and mandatory trace points", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();std::string reason;
  auto point=[&](double u,double v){return ExactBary{GeometryRatio(u,budget),GeometryRatio(v,budget)};};
  auto piece=[&](const ExactBary& a,const ExactBary& b,const ExactBary& c){CoveragePiece p;p.facet=0;p.reference=p.active={a,b,c};return p;};
  const auto a=point(0,0),b=point(1,0),c=point(0,1),middle=point(.5,0);
  const std::vector<CoveragePiece> divided{piece(a,middle,c),piece(middle,b,c)};
  std::vector<RegionSegment> boundary;REQUIRE(g.RegionBoundary(divided,{},boundary,budget,reason));CHECK(boundary.size()==3);
  std::vector<uint64_t> middle_key;REQUIRE(g.ReferencePointKey(0,middle,middle_key,budget,reason));
  REQUIRE(g.RegionBoundary(divided,{middle_key},boundary,budget,reason));CHECK(boundary.size()==4);
  const auto seam=point(0,.5);std::vector<uint64_t> seam_key;REQUIRE(g.ReferencePointKey(0,seam,seam_key,budget,reason));
  ExactBary other;REQUIRE(g.ReferenceParameters(3,seam_key,other,budget,reason));std::vector<uint64_t> roundtrip;
  REQUIRE(g.ReferencePointKey(3,other,roundtrip,budget,reason));CHECK(roundtrip==seam_key);
  CHECK_FALSE(g.ReferenceParameters(1,middle_key,other,budget,reason));CHECK(reason.empty());
  const std::array<ExactBary,3> outer{a,b,c},inner{point(.125,.125),point(.625,.125),point(.125,.625)};
  std::vector<CoveragePiece> annulus;
  for(unsigned k=0;k<3;++k){const auto next=(k+1)%3;annulus.push_back(piece(outer[k],outer[next],inner[next]));annulus.push_back(piece(outer[k],inner[next],inner[k]));}
  REQUIRE(g.RegionBoundary(annulus,{},boundary,budget,reason));CHECK(boundary.size()==6);
  auto loop_signs=[&](const std::vector<RegionSegment>& segments) {
    std::map<std::vector<uint64_t>,std::pair<std::vector<uint64_t>,const RegionSegment*>> next;
    for(const auto& e:segments){std::vector<uint64_t> first,last;REQUIRE(g.ReferencePointKey(e.facet,e.first,first,budget,reason));REQUIRE(g.ReferencePointKey(e.facet,e.last,last,budget,reason));REQUIRE(next.emplace(first,std::make_pair(last,&e)).second);}
    std::vector<int> signs;std::set<std::vector<uint64_t>> visited;
    for(const auto& row:next)if(!visited.count(row.first)) {
      auto at=row.first;auto area=GeometryRatio(0,budget);
      do {REQUIRE(visited.insert(at).second);const auto& entry=next.at(at);const auto& e=*entry.second;ExactRatio left,right,cross;
        REQUIRE(ExactMultiply(e.first.u,e.last.v,left,budget,reason));REQUIRE(ExactMultiply(e.first.v,e.last.u,right,budget,reason));
        REQUIRE(ExactSubtract(left,right,cross,budget,reason));REQUIRE(ExactAdd(area,cross,area,budget,reason));at=entry.first;
      }while(at!=row.first);
      int sign;REQUIRE(ExactCompare(area,GeometryRatio(0,budget),sign,budget,reason));signs.push_back(sign);
    }
    std::sort(signs.begin(),signs.end());return signs;
  };
  CHECK(loop_signs(boundary)==std::vector<int>{-1,1});
  const std::vector<CoveragePiece> separated{piece(a,point(.25,0),point(0,.25)),piece(b,point(.75,.25),point(.75,0))};
  REQUIRE(g.RegionBoundary(separated,{},boundary,budget,reason));CHECK(loop_signs(boundary)==std::vector<int>{1,1});
  const auto saved=boundary.size();const auto whole=fixture.Cover(0,budget).pieces.front();
  CHECK_FALSE(g.RegionBoundary({whole,whole},{},boundary,budget,reason));CHECK(reason.find("nonunit")!=std::string::npos);CHECK(boundary.size()==saved);
}
TEST_CASE("Cubic disk embedding certifies its real surface and protects C0 topology", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();std::string reason;
  std::vector<CoveragePiece> disk;for(Id f=0;f<4;++f)disk.push_back(fixture.Cover(f,budget).pieces.front());
  INFO(reason);REQUIRE(g.CertifyEmbedding(disk,{.1,.1,-1},budget,reason));
  auto reversed=GeometryAtlasBudget();CHECK_FALSE(g.CertifyEmbedding(disk,{0,0,1},reversed,reason));
  auto notched=disk;notched.erase(notched.begin()+1);auto notch_budget=GeometryAtlasBudget();
  REQUIRE(g.CertifyEmbedding(notched,{0,0,-1},notch_budget,reason));
  const std::vector<CoveragePiece> disconnected{disk[0],disk[2]};auto refusal=GeometryAtlasBudget();
  CHECK_FALSE(g.CertifyEmbedding(disconnected,{0,0,-1},refusal,reason));
  using namespace SU2Native3D;std::array<Node,10> n;
  const std::array<Point,4> ring{{{1,0,0},{0,1,0},{-1,0,0},{0,-1,0}}};
  for(unsigned k=0;k<8;++k)n[k]={k,ring[k%4]};n[8]={8,{0,0,0}};n[9]={9,{0,0,1}};
  std::vector<Facet> faces;std::map<Id,double> errors;
  for(unsigned k=0;k<8;++k){faces.push_back({Id(faces.size()),0,{n[8],n[(k+1)%8],n[k]}});faces.push_back({Id(faces.size()),0,{n[9],n[k],n[(k+1)%8]}});}
  for(const auto& f:faces)errors.emplace(f.id,1e-12);MappedFacetReference branched(std::make_shared<PlanarReference>(faces),errors,31);
  std::vector<CoveragePiece> twice;auto fan_budget=GeometryAtlasBudget();
  for(unsigned k=0;k<8;++k){const auto& f=faces[2*k];FaceCoverage c;const std::array<SurfaceBinding,3> b{{branched.Vertex(f.v[0].id),branched.Vertex(f.v[1].id),branched.Vertex(f.v[2].id)}};
    REQUIRE(branched.ResolveSingleChart(f.id,b,c,fan_budget,reason));twice.push_back(c.pieces.front());}
  CHECK_FALSE(branched.CertifyEmbedding(twice,{0,0,-1},fan_budget,reason));CHECK(reason.find("local degree")!=std::string::npos);
}
TEST_CASE("Geometry mobility releases cubic seams and retains concave features and carriers", "[NativeCurvedAtlas3D]") {
  const CurvedAtlasFixture fixture;auto budget=GeometryAtlasBudget();std::string reason;MobilityPolicy policy;
  REQUIRE(fixture.geometry->BuildMobilityPolicy(60,{{0,2}},policy,budget,reason));CHECK(policy.identity!=0);
  CHECK(fixture.geometry->MobilityDimension(fixture.geometry->Vertex(8),policy)==2);
  CHECK(fixture.geometry->MobilityDimension(fixture.geometry->EdgePoint({0,8},.5),policy)==2);
  CHECK(fixture.geometry->MobilityDimension(fixture.geometry->Vertex(0),policy)==0);
  const CurvedAtlasFixture concave(.9,0);auto concave_budget=GeometryAtlasBudget();MobilityPolicy concave_policy;
  REQUIRE(concave.geometry->BuildMobilityPolicy(60,{{0,2}},concave_policy,concave_budget,reason));
  CHECK(concave_policy.features.count({0,8})==1);CHECK(concave.geometry->MobilityDimension(concave.geometry->Vertex(8),concave_policy)==0);
  const CurvedAtlasFixture flat(0,0);auto facets=flat.facets;facets[0].marker=1;auto errors=flat.geometry->Errors();
  const std::map<Id,AffineAuthority> planes{{0,{77,1,3,{0,0,0},{0,0,-1},1e-12}}};
  MappedFacetReference carrier(std::make_shared<SU2Native3D::PlanarReference>(facets,SIZE_MAX,std::map<Id,SU2Native3D::AnalyticSurface>{},planes),errors,29,SIZE_MAX,false,flat.geometry->Curves());
  auto carrier_budget=GeometryAtlasBudget();MobilityPolicy protected_policy;
  REQUIRE(carrier.BuildMobilityPolicy(60,{{0,2},{1,0}},protected_policy,carrier_budget,reason));
  CHECK(protected_policy.features.count({0,8})==1);CHECK(carrier.MobilityDimension(carrier.EdgePoint({0,8},.5),protected_policy)==1);
  CHECK(std::abs(carrier.Realize(carrier.EdgePoint({0,8},.37)).z)<=1e-12);
  CHECK(protected_policy.identity!=policy.identity);CHECK(protected_policy.roles.at(1)==0);
}

TEST_CASE("Coordinated retained-face covers reparameterize one shared trace atomically", "[NativeMappedPublication3D][NativeAtlasCoordinatedPublication3D]") {
  using namespace SU2Native3D;World world;const auto original=MappedTetrahedron();std::vector<Facet> facets;
  for(auto row:original->Facets()){row.second.marker=0;facets.push_back(row.second);}
  auto definition=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;
  for(const auto& f:facets)errors.emplace(f.id,1e-13);
  auto geometry=std::make_shared<MappedFacetReference>(definition,errors,7);BoundaryPoints points;std::vector<SurfaceFace> surface;
  std::map<Id,Node> nodes;
  for(const auto& facet:facets){surface.push_back({{facet.v[0].id,facet.v[1].id,facet.v[2].id},facet.id});
    for(auto n:facet.v){nodes.emplace(n.id,n);points.emplace(n.id,BoundaryPoint{n,geometry->Vertex(n.id)});}}
  auto state=std::make_shared<BoundaryParameterState>(geometry,points,surface);auto construction=GeometryAtlasBudget();std::string reason;
  const Edge shared{1,9};BoundaryCoverage delta,compact;const ExactBary center{GeometryRatio(.25,construction),GeometryRatio(.25,construction)};
  auto mix=[&](const ExactBary& a,const ExactBary& b,double t){ExactBary result;
    const auto left=GeometryRatio(1-t,construction),right=GeometryRatio(t,construction);
    auto coordinate=[&](const ExactRatio& x,const ExactRatio& y){ExactRatio first,last,out;
      REQUIRE(ExactMultiply(x,left,first,construction,reason));REQUIRE(ExactMultiply(y,right,last,construction,reason));
      REQUIRE(ExactAdd(first,last,out,construction,reason));return out;};
    result.u=coordinate(a.u,b.u);result.v=coordinate(a.v,b.v);return result;
  };
  Face changed_face{};FaceCoverage unchanged_cover;
  for(const auto& face:surface)if(std::find(face.v.begin(),face.v.end(),shared[0])!=face.v.end()&&std::find(face.v.begin(),face.v.end(),shared[1])!=face.v.end()) {
    std::array<SurfaceBinding,3> bindings;for(unsigned k=0;k<3;++k)bindings[k]=points.at(face.v[k]).binding;
    FaceCoverage identity;REQUIRE(geometry->ResolveSingleChart(face.facet,bindings,identity,construction,reason));REQUIRE(identity.pieces.size()==1);compact.faces.emplace(face.v,identity);
    const auto& original_piece=identity.pieces.front();FaceCoverage cover;
    for(unsigned k=0;k<3;++k) {
      const unsigned next=(k+1)%3;Edge edge{face.v[k],face.v[next]},key=edge;std::sort(key.begin(),key.end());
      auto append=[&](ExactBary r0,ExactBary r1,ExactBary a0,ExactBary a1){
        CoveragePiece piece;piece.facet=face.facet;piece.reference={center,r0,r1};piece.active={center,a0,a1};cover.pieces.push_back(std::move(piece));};
      if(key==shared) {
        const auto reference_middle=mix(original_piece.reference[k],original_piece.reference[next],.5);
        const auto active_middle=mix(original_piece.active[k],original_piece.active[next],edge[0]<edge[1]?.25:.75);
        append(original_piece.reference[k],reference_middle,original_piece.active[k],active_middle);
        append(reference_middle,original_piece.reference[next],active_middle,original_piece.active[next]);
      } else append(original_piece.reference[k],original_piece.reference[next],original_piece.active[k],original_piece.active[next]);
    }
    std::array<EdgeTrace,3> traces;REQUIRE(geometry->CoverageTraces(cover,traces,construction,reason));
    for(unsigned k=0;k<3;++k)if(face.v[k]==shared[0]&&face.v[(k+1)%3]==shared[1])delta.traces.emplace(shared,traces[k]);
    auto key=face.v;std::rotate(key.begin(),std::min_element(key.begin(),key.end()),key.end());REQUIRE(key==face.v);
    delta.faces.emplace(key,cover);changed_face=key;unchanged_cover=identity;
  }
  REQUIRE(delta.faces.size()==2);REQUIRE(delta.traces.count(shared));
  auto facade=PlanarReference::WithParameters(definition,state);Patch sparse;sparse.surface=surface;
  CHECK_FALSE(facade->HasExplicitCoverage(sparse));
  auto supplied=sparse;supplied.coverage=delta;CHECK(facade->HasExplicitCoverage(supplied));
  auto overlay_work=GeometryAtlasBudget();auto overlay=facade->PrivateParameters(supplied,&overlay_work);
  CHECK(overlay->HasExplicitCoverage(sparse));CHECK_FALSE(facade->HasExplicitCoverage(sparse));
  EdgeTrace inherited;auto trace_work=GeometryAtlasBudget();REQUIRE(state->ResolveTrace(shared,*state->IncidentFace(shared),inherited,trace_work,reason));
  CHECK_FALSE(geometry->EqualTraces(inherited,delta.traces.at(shared),trace_work,reason));
  const auto trace_snapshot=state->Snapshot();BoundaryCoverage trace_only;trace_only.traces.emplace(shared,inherited);
  auto same_work=GeometryAtlasBudget();const auto same=state->Prepare({}, {},reason,SIZE_MAX,0,trace_only,&same_work);INFO(reason);CHECK(same.valid);
  CHECK(state->Snapshot()==trace_snapshot);trace_only.traces.at(shared)=delta.traces.at(shared);
  auto changed_work=GeometryAtlasBudget();const auto changed=state->Prepare({}, {},reason,SIZE_MAX,0,trace_only,&changed_work);INFO(reason);CHECK_FALSE(changed.valid);
  CHECK(state->Snapshot()==trace_snapshot);
  Owned owned;OwnedCell row;row.cell={0,{nodes.at(1),nodes.at(9),nodes.at(21),nodes.at(40)}};
  for(unsigned k=0;k<4;++k)row.physical[k]={true,100+k};if(!world.rank)owned.emplace(0,row);
  Directory directory(world,true,state.get());REQUIRE(directory.Build(owned,reason));const auto initial=state->Snapshot(),directory_before=directory.Snapshot();
  auto owner_work=GeometryAtlasBudget();
  CHECK_FALSE(directory.Publish(owned,{}, {},true,reason,SIZE_MAX,0,{},delta,&owner_work));
  CHECK(reason.find("every owning volume cell")!=std::string::npos);
  CHECK(state->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  std::vector<Dependency> removed;std::vector<OwnedCell> added;if(!world.rank){removed.push_back({0,0,0});row.version=1;added.push_back(row);}
  auto partial=delta;partial.faces.erase(changed_face);auto partial_work=GeometryAtlasBudget();
  CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,{},partial,&partial_work));
  CHECK(reason.find("every accepted incident face")!=std::string::npos);CHECK(state->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  auto inconsistent=delta;inconsistent.faces.at(changed_face)=unchanged_cover;auto inconsistent_work=GeometryAtlasBudget();
  CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,{},inconsistent,&inconsistent_work));
  CHECK(state->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  auto memory_work=GeometryAtlasBudget();CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,world.rank?SIZE_MAX:1,0,{},delta,&memory_work));
  CHECK(state->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);
  auto no_work=GeometryAtlasBudget();no_work.maximum_work=0;
  CHECK_FALSE(directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,{},delta,&no_work));
  CHECK(state->Snapshot()==initial);CHECK(directory.Snapshot()==directory_before);CHECK(no_work.work==0);
  auto publication=GeometryAtlasBudget();const bool accepted=directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,{},delta,&publication);INFO(reason);REQUIRE(accepted);
  CHECK(state->Revision()==2);CHECK(state->Surface().size()==surface.size());CHECK(state->Records().size()==points.size());
  CHECK(facade->HasExplicitCoverage(sparse));
  for(const auto& point:state->Records()){CHECK(point.second.faces==3);CHECK(point.second.point.binding.feature==points.at(point.first).binding.feature);
    CHECK(point.second.point.node.p.x==points.at(point.first).node.p.x);CHECK(point.second.point.node.p.y==points.at(point.first).node.p.y);CHECK(point.second.point.node.p.z==points.at(point.first).node.p.z);}
  CHECK(state->Coverage().faces.size()==2);CHECK(state->Snapshot()!=initial);CHECK(publication.work>0);CHECK(publication.work<=publication.maximum_work);
  if(!world.rank){REQUIRE(owned.size()==1);CHECK(owned.at(0).version==1);}else CHECK(owned.empty());
  auto final_work=GeometryAtlasBudget();EdgeTrace published;REQUIRE(state->ResolveTrace(shared,*state->IncidentFace(shared),published,final_work,reason));
  CHECK(geometry->EqualTraces(published,delta.traces.at(shared),final_work,reason));
  // A later coordinated refresh discards inherited subdivision history without changing CFD identities.
  const auto expanded_bytes=state->PayloadBytes();compact.traces.emplace(shared,inherited);
  if(!world.rank){removed.front().version=1;added.front().version=2;}
  auto refresh_work=GeometryAtlasBudget();const bool refreshed=directory.Publish(owned,removed,added,true,reason,SIZE_MAX,0,{},compact,&refresh_work);INFO(reason);REQUIRE(refreshed);
  CHECK(state->Revision()==3);CHECK(state->PayloadBytes()<expanded_bytes);CHECK(state->Coverage().traces.at(shared).pieces.size()==1);
  for(const auto& face:compact.faces){REQUIRE(state->Coverage().faces.count(face.first));CHECK(state->Coverage().faces.at(face.first).pieces.size()==1);}
  for(const auto& point:state->Records())CHECK(point.second.faces==3);
  if(!world.rank)CHECK(owned.at(0).version==2);else CHECK(owned.empty());
}

TEST_CASE("A nonseparating protected crease cannot be buried inside one active face", "[NativeCurvedAtlas3D][NativeAtlasFeatureCoverage3D]") {
  using namespace SU2Native3D;const auto original=MappedTetrahedron();std::vector<Facet> facets;std::map<Id,Node> nodes;
  for(auto row:original->Facets()){row.second.marker=0;facets.push_back(row.second);for(auto n:row.second.v)nodes.emplace(n.id,n);}
  auto definition=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;for(const auto& f:facets)errors.emplace(f.id,1e-13);
  auto geometry=std::make_shared<MappedFacetReference>(definition,errors,7);BoundaryPoints points;std::vector<SurfaceFace> surface;
  for(const auto& f:facets){surface.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,geometry->Vertex(n.id)});}
  auto legacy=std::make_shared<BoundaryParameterState>(geometry,points,surface);auto policy_work=GeometryAtlasBudget();
  auto state=legacy->WithMobilityPolicy(125,{{0,2}},policy_work);const auto& policy=state->Mobility();
  REQUIRE(policy.features.count(Edge{21,40}));REQUIRE(policy.features.size()==1);
  // The crease does not disconnect the global facet graph: the other two tetrahedron faces reconnect both sides.
  REQUIRE(policy.sheets.at(100)==policy.sheets.at(101));
  auto reference=PlanarReference::WithParameters(definition,state);auto construction=GeometryAtlasBudget();std::string reason;
  const auto zero=GeometryRatio(0,construction),one=GeometryRatio(1,construction),half=GeometryRatio(.5,construction);
  const std::map<Id,ExactBary> active{{1,{zero,zero}},{9,{one,zero}},{21,{zero,one}},{40,{half,zero}}};
  FaceCoverage buried;
  for(Id id:{Id(100),Id(101)}) {
    const auto& facet=definition->Get(id);std::array<SurfaceBinding,3> binding;
    for(unsigned k=0;k<3;++k)binding[k]=geometry->Vertex(facet.v[k].id);
    FaceCoverage identity;REQUIRE(geometry->ResolveSingleChart(id,binding,identity,construction,reason));REQUIRE(identity.pieces.size()==1);
    auto piece=identity.pieces.front();for(unsigned k=0;k<3;++k)piece.active[k]=active.at(facet.v[k].id);buried.pieces.push_back(std::move(piece));
  }
  const Face face{1,9,21};std::array<SurfaceBinding,3> binding;std::array<Point,3> realized;
  for(unsigned k=0;k<3;++k){binding[k]=geometry->Vertex(face[k]);realized[k]=nodes.at(face[k]).p;}
  std::array<EdgeTrace,3> oriented;REQUIRE(geometry->CoverageTraces(buried,oriented,construction,reason));
  // Tiling, forward endpoints, shared paths and projected chart positivity alone do not protect a nonseparating crease.
  const bool geometric=geometry->ValidateCoverage(100,binding,realized,buried,oriented,construction,reason);INFO(reason);REQUIRE(geometric);
  Patch candidate;candidate.surface.push_back({face,100});candidate.coverage.faces.emplace(face,buried);
  for(unsigned k=0;k<3;++k){candidate.parameters.emplace(face[k],points.at(face[k]));Edge edge{face[k],face[(k+1)%3]};auto trace=oriented[k];
    if(edge[0]>edge[1]){std::swap(edge[0],edge[1]);REQUIRE(trace.pieces.size()==1);std::swap(trace.pieces.front().first,trace.pieces.front().last);}
    candidate.coverage.traces.emplace(edge,std::move(trace));}
  const auto saved=state->Snapshot();auto query_work=GeometryAtlasBudget();auto query=reference->PrivateParameters(candidate,&query_work);
  CHECK_FALSE(query->ContainsFace(100,realized));
  CHECK_THROWS_WITH(query->SurfaceError(100,realized),"Mapped surface leaves its parameter authority.");
  CHECK(state->Snapshot()==saved);
  auto conforming_work=GeometryAtlasBudget();auto conforming=reference->WithAtlasReservation(conforming_work);const auto& accepted=definition->Get(100);
  const std::array<Point,3> triangle{accepted.v[0].p,accepted.v[1].p,accepted.v[2].p};
  CHECK(conforming->ContainsFace(100,triangle));CHECK(std::isfinite(conforming->SurfaceError(100,triangle)));
  CHECK(state->Snapshot()==saved);
}

TEST_CASE("Single-chart curved certificates agree with a subdivided map and retain refusals", "[NativeCurvedAtlas3D][NativeSingleChartCertificate3D]") {
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto setup=GeometryAtlasBudget();std::string reason;
  const auto one=GeometryRatio(1,setup),zero=GeometryRatio(0,setup);ExactRatio third;
  REQUIRE(ExactDivide(one,GeometryRatio(3,setup),third,setup,reason));
  const auto& facet=fixture.facets[0];
  const std::array<std::array<SurfaceBinding,3>,3> cases{{
    {{g.Vertex(facet.v[0].id),g.Vertex(facet.v[1].id),g.Vertex(facet.v[2].id)}},
    {{g.FacetPoint(0,.125,.125),g.FacetPoint(0,.75,.125),g.FacetPoint(0,.125,.75)}},
    {{g.FacetPoint(0,.1,.25),g.FacetPoint(0,.6,.25),g.FacetPoint(0,.35,.25000001)}}
  }};
  for(size_t sample=0;sample<cases.size();++sample) {
    const auto& binding=cases[sample];std::array<Point,3> actual;
    for(unsigned k=0;k<3;++k)actual[k]=g.Realize(binding[k]);
    FaceCoverage single;REQUIRE(g.ResolveSingleChart(0,binding,single,setup,reason));
    const auto& source=single.pieces.front();ExactBary center{zero,zero};
    for(const auto& p:source.reference){ExactRatio value;
      REQUIRE(ExactAdd(center.u,p.u,value,setup,reason));center.u=std::move(value);
      REQUIRE(ExactAdd(center.v,p.v,value,setup,reason));center.v=std::move(value);}
    REQUIRE(ExactMultiply(center.u,third,center.u,setup,reason));REQUIRE(ExactMultiply(center.v,third,center.v,setup,reason));
    FaceCoverage split;for(unsigned k=0;k<3;++k){CoveragePiece p;p.facet=0;
      p.reference={source.reference[k],source.reference[(k+1)%3],center};
      p.active={source.active[k],source.active[(k+1)%3],ExactBary{third,third}};split.pieces.push_back(std::move(p));}
    std::array<EdgeTrace,3> traces,divided;REQUIRE(g.CoverageTraces(single,traces,setup,reason));REQUIRE(g.CoverageTraces(split,divided,setup,reason));
    for(unsigned k=0;k<3;++k)REQUIRE(g.EqualTraces(traces[k],divided[k],setup,reason));
    auto fast=GeometryAtlasBudget(),generic=GeometryAtlasBudget();
    const bool single_ok=g.ValidateCoverage(0,binding,actual,single,traces,fast,reason);
    if(sample==2)CHECK(reason.find("projected Jacobian")!=std::string::npos);
    const bool split_ok=g.ValidateCoverage(0,binding,actual,split,divided,generic,reason);
    INFO(sample);INFO(reason);CHECK(single_ok==split_ok);CHECK(single_ok==(sample<2));
    if(sample==2)continue;
    auto moved=actual;moved[0].z+=.001;auto denied=GeometryAtlasBudget();
    CHECK_FALSE(g.ValidateCoverage(0,binding,moved,single,traces,denied,reason));
    auto malformed=traces;malformed[0].pieces.front().end=GeometryRatio(.5,setup);auto interval=GeometryAtlasBudget();
    CHECK_FALSE(g.ValidateCoverage(0,binding,actual,single,malformed,interval,reason));
    auto missing=single;missing.pieces.front().active[1].u=GeometryRatio(.5,setup);auto hole=GeometryAtlasBudget();
    CHECK_FALSE(g.ValidateCoverage(0,binding,actual,missing,traces,hole,reason));
    // Equal endpoint keys cannot excuse a bent multi-piece route through the facet interior.
    auto bent=traces;auto first=bent[0].pieces.front(),last=first;
    first.last=last.first=center;first.end=GeometryRatio(.5,setup);bent[0].pieces={first,last};auto path=GeometryAtlasBudget();
    CHECK_FALSE(g.ValidateCoverage(0,binding,actual,single,bent,path,reason));
  }
}

TEST_CASE("Curved geometry error probes use projected associations without publishing mesh IDs", "[NativeCurvedAtlas3D][NativeSingleChartCertificate3D]") {
  using namespace SU2Native3D;
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;std::string reason;auto budget=GeometryAtlasBudget();
  BoundaryPoints points;std::vector<SurfaceFace> skin;std::map<int,int> roles;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});roles.emplace(f.marker,2);
    for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,g.Vertex(n.id)});}
  auto accepted=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin);
  accepted=accepted->WithMobilityPolicy(60,roles,budget);
  const std::shared_ptr<const PlanarReference> definition(fixture.geometry,&g.Reference());
  auto reference=PlanarReference::WithParameters(definition,accepted);
  const auto snapshot=accepted->Snapshot();auto probe=reference->PrivateParameters(Patch{},&budget);REQUIRE(probe);const auto& face=fixture.facets[0];
  const Point flat{.5*face.v[0].p.x+.25*face.v[1].p.x+.25*face.v[2].p.x,
                   .5*face.v[0].p.y+.25*face.v[1].p.y+.25*face.v[2].p.y,
                   .5*face.v[0].p.z+.25*face.v[1].p.z+.25*face.v[2].p.z};
  const auto projected=probe->Project(0,flat);const auto binding=g.FacetPoint(0,.25,.25);
  REQUIRE(g.Admissible(binding,projected));CHECK(projected.z!=flat.z);
  const std::array<SurfaceBinding,3> bindings{{g.Vertex(face.v[0].id),g.Vertex(face.v[1].id),binding}};
  const std::array<Point,3> actual{{face.v[0].p,face.v[1].p,projected}};FaceCoverage cover;
  REQUIRE(g.ResolveSingleChart(0,bindings,cover,budget,reason));const double expected=g.SurfaceError(cover,actual,budget);
  CHECK(probe->SurfaceError(0,actual)==Approx(expected).margin(1e-12));CHECK(std::isfinite(expected));
  CHECK(probe->SurfaceErrorForValidatedFace(0,actual)==probe->SurfaceError(0,actual));
  for(unsigned k=0;k<3;++k) {
    const unsigned j=(k+1)%3,other=(k+2)%3;const auto a=face.v[k],b=face.v[j],c=face.v[other];
    Edge edge{a.id,b.id};std::sort(edge.begin(),edge.end());const auto midpoint=g.EdgePoint(edge,.5);
    const Point input{(a.p.x+b.p.x)/2,(a.p.y+b.p.y)/2,(a.p.z+b.p.z)/2};
    const auto point=probe->Project(0,input);INFO(k);CHECK(g.Admissible(midpoint,point));
    CHECK(g.MobilityDimension(midpoint,accepted->Mobility())==(accepted->Mobility().features.count(edge)?1:2));
    for(unsigned side=0;side<2;++side) {
      const std::array<SurfaceBinding,3> child=side==0?std::array<SurfaceBinding,3>{{g.Vertex(a.id),midpoint,g.Vertex(c.id)}}:
          std::array<SurfaceBinding,3>{{midpoint,g.Vertex(b.id),g.Vertex(c.id)}};
      const std::array<Point,3> triangle=side==0?std::array<Point,3>{{a.p,point,c.p}}:std::array<Point,3>{{point,b.p,c.p}};
      FaceCoverage explicit_cover;const bool resolved=g.ResolveSingleChart(0,child,explicit_cover,budget,reason);INFO(reason);REQUIRE(resolved);
      const auto explicit_error=g.SurfaceError(explicit_cover,triangle,budget);CHECK(probe->SurfaceError(0,triangle)==Approx(explicit_error).margin(1e-12));
      CHECK(probe->SurfaceErrorForValidatedFace(0,triangle)==probe->SurfaceError(0,triangle));
    }
  }
  CHECK(accepted->Snapshot()==snapshot);CHECK(accepted->Records().size()==points.size());
}

TEST_CASE("Physical first-height proposals keep mapped projection private and retain geometry refusals", "[NativePhysicalFirstHeightProposals3D][NativeCurvedAtlas3D]") {
  using namespace SU2Native3D;
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();
  BoundaryPoints points;std::vector<SurfaceFace> skin;std::map<int,int> roles;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});roles.emplace(f.marker,2);
    for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,g.Vertex(n.id)});}
  auto accepted=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin);
  accepted=accepted->WithMobilityPolicy(60,roles,budget);
  const std::shared_ptr<const PlanarReference> definition(fixture.geometry,&g.Reference());
  auto reference=PlanarReference::WithParameters(definition,accepted);auto scoped=reference->WithAtlasReservation(budget);
  const auto snapshot=accepted->Snapshot();const auto revision=accepted->Revision(),overlay=scoped->ParameterOverlayBytes();
  const auto& face=fixture.facets[0];const std::array<Point,3> triangle{face.v[0].p,face.v[1].p,face.v[2].p};
  const double h0=.001;const auto proposals=PhysicalFirstHeightProposals(face.id,triangle,h0,*scoped);
  const auto repeated=PhysicalFirstHeightProposals(face.id,triangle,h0,*scoped);
  auto probe=scoped->PrivateParameters(Patch{},&budget);REQUIRE(probe);
  const std::array<std::array<long double,3>,7> feet{{{1.L/3,1.L/3,1.L/3},{.6L,.2L,.2L},{.2L,.6L,.2L},{.2L,.2L,.6L},
      {.45L,.45L,.1L},{.45L,.1L,.45L},{.1L,.45L,.45L}}};
  for(size_t i=0;i<feet.size();++i) {
    Point flat{};for(unsigned k=0;k<3;++k){flat.x+=double(feet[i][k]*triangle[k].x);flat.y+=double(feet[i][k]*triangle[k].y);flat.z+=double(feet[i][k]*triangle[k].z);}
    const auto foot=probe->Project(face.id,flat);const auto* binding=probe->Parameter(foot);REQUIRE(binding);
    const auto physical=g.EvaluateSurface(face.id,binding->binding);const auto p=proposals[i];
    const double dx=p.x-foot.x,dy=p.y-foot.y,dz=p.z-foot.z;
    CHECK(std::hypot(dx,dy,dz)==Approx(h0).margin(1e-12));
    CHECK(std::abs(dx*physical.normal.x+dy*physical.normal.y+dz*physical.normal.z)==Approx(h0).margin(1e-12));
    CHECK(p.z>foot.z);
    CHECK(p.x==repeated[i].x);CHECK(p.y==repeated[i].y);CHECK(p.z==repeated[i].z);
  }
  auto cyclic=triangle;std::rotate(cyclic.begin(),cyclic.begin()+1,cyclic.end());
  const auto rotated=PhysicalFirstHeightProposals(face.id,cyclic,h0,*scoped);
  for(const auto p:proposals)CHECK(std::any_of(rotated.begin(),rotated.end(),[&](Point q){return std::hypot(p.x-q.x,p.y-q.y,p.z-q.z)<1e-12;}));
  CHECK(accepted->Snapshot()==snapshot);CHECK(accepted->Revision()==revision);CHECK(scoped->ParameterOverlayBytes()==overlay);
  auto exhausted=GeometryAtlasBudget();exhausted.maximum_work=0;
  auto exhausted_scope=reference->WithAtlasReservation(exhausted);
  CHECK_THROWS(PhysicalFirstHeightProposals(face.id,triangle,h0,*exhausted_scope));
  auto expired=GeometryAtlasBudget();expired.within_time=[](){return false;};
  auto expired_scope=reference->WithAtlasReservation(expired);
  CHECK_THROWS(PhysicalFirstHeightProposals(face.id,triangle,h0,*expired_scope));
  Patch stale;stale.parameters=points;stale.parameters.at(face.v[0].id).binding.version++;
  CHECK_THROWS(PhysicalFirstHeightProposals(face.id,triangle,h0,*scoped->PrivateParameters(stale,&budget)));
  CHECK(accepted->Snapshot()==snapshot);CHECK(accepted->Revision()==revision);CHECK(budget.peak_bytes<=budget.maximum_bytes);
}

TEST_CASE("Accepted face certificates require complete unchanged contracts", "[NativeCurvedAtlas3D][NativeAcceptedFaceCertificate3D]") {
  using namespace SU2Native3D;
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;auto budget=GeometryAtlasBudget();std::string reason;
  BoundaryPoints points;std::vector<SurfaceFace> skin;std::map<int,int> roles;
  for(const auto& f:fixture.facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});roles.emplace(f.marker,2);
    for(auto n:f.v)points.emplace(n.id,BoundaryPoint{n,g.Vertex(n.id)});}
  auto state=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin);
  state=state->WithMobilityPolicy(60,roles,budget);
  const std::shared_ptr<const PlanarReference> definition(fixture.geometry,&g.Reference());
  auto reference=PlanarReference::WithParameters(definition,state);const auto saved=state->Snapshot();
  auto face=skin.front();std::array<BoundaryPoint,3> nodes;
  for(unsigned k=0;k<3;++k)nodes[k]=points.at(face.v[k]);BoundaryCoverage empty;
  REQUIRE(reference->HasAcceptedFaceCertificate(face,nodes,empty));
  auto rotated=face;std::rotate(rotated.v.begin(),rotated.v.begin()+1,rotated.v.end());
  auto rotated_nodes=nodes;std::rotate(rotated_nodes.begin(),rotated_nodes.begin()+1,rotated_nodes.end());
  CHECK(reference->HasAcceptedFaceCertificate(rotated,rotated_nodes,empty));
  auto reversed=face;std::swap(reversed.v[1],reversed.v[2]);auto reversed_nodes=nodes;std::swap(reversed_nodes[1],reversed_nodes[2]);
  CHECK_FALSE(reference->HasAcceptedFaceCertificate(reversed,reversed_nodes,empty));
  auto anchor=face;anchor.facet=fixture.facets[1].id;CHECK_FALSE(reference->HasAcceptedFaceCertificate(anchor,nodes,empty));
  auto changed=nodes;changed[0].node.p.x=std::nextafter(changed[0].node.p.x,INFINITY);
  CHECK_FALSE(reference->HasAcceptedFaceCertificate(face,changed,empty));
  changed=nodes;changed[0].binding.version++;CHECK_FALSE(reference->HasAcceptedFaceCertificate(face,changed,empty));
  BoundaryCoverage supplied;supplied.faces.emplace(face.v,fixture.Cover(face.facet,budget));
  CHECK_FALSE(reference->HasAcceptedFaceCertificate(face,nodes,supplied));
  supplied.faces.clear();std::array<EdgeTrace,3> traces;REQUIRE(g.CoverageTraces(fixture.Cover(face.facet,budget),traces,budget,reason));
  Edge edge{face.v[0],face.v[1]};std::sort(edge.begin(),edge.end());supplied.traces.emplace(edge,traces[0]);
  CHECK_FALSE(reference->HasAcceptedFaceCertificate(face,nodes,supplied));
  Patch unrelated;const auto association=g.FacetPoint(fixture.facets.back().id,.2,.2);
  unrelated.parameters.emplace(999,BoundaryPoint{{999,g.Realize(association)},association});
  auto overlay=reference->PrivateParameters(unrelated,&budget);REQUIRE(overlay);
  CHECK(overlay->HasAcceptedFaceCertificate(face,nodes,empty));CHECK(state->Snapshot()==saved);
  auto no_work=GeometryAtlasBudget();no_work.maximum_work=0;auto certified=reference->PrivateParameters(unrelated,&no_work);
  const std::array<Point,3> actual{{nodes[0].node.p,nodes[1].node.p,nodes[2].node.p}};
  CHECK(certified->ContainsFace(face.facet,actual));CHECK(no_work.work==0);
  BoundaryCoverage explicit_data;auto canonical_face=face.v;std::rotate(canonical_face.begin(),std::min_element(canonical_face.begin(),canonical_face.end()),canonical_face.end());
  REQUIRE(canonical_face==face.v);explicit_data.faces.emplace(canonical_face,fixture.Cover(face.facet,budget));
  auto edge_trace=traces[0];if(face.v[0]>face.v[1]){REQUIRE(edge_trace.pieces.size()==1);std::swap(edge_trace.pieces.front().first,edge_trace.pieces.front().last);}
  explicit_data.traces.emplace(edge,edge_trace);
  auto explicit_state=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin,1,SIZE_MAX,0,explicit_data,state->Mobility(),&budget);
  auto explicit_reference=PlanarReference::WithParameters(definition,explicit_state);Patch copied;copied.coverage=explicit_data;
  auto error_budget=GeometryAtlasBudget();auto error_view=explicit_reference->PrivateParameters(Patch{},&error_budget);
  CHECK(error_view->SurfaceErrorForValidatedFace(face.facet,actual)==error_view->SurfaceError(face.facet,actual));
  auto copy_budget=GeometryAtlasBudget();copy_budget.maximum_work=0;auto copied_view=explicit_reference->PrivateParameters(copied,&copy_budget);
  CHECK(copied_view->HasAcceptedFaceCertificate(face,nodes,empty));CHECK(copied_view->ContainsFace(face.facet,actual));CHECK(copy_budget.work==0);
  copied.coverage.traces.at(edge).pieces.back().end=ExactRatio{};auto changed_budget=GeometryAtlasBudget();
  auto changed_view=explicit_reference->PrivateParameters(copied,&changed_budget);
  CHECK_FALSE(changed_view->HasAcceptedFaceCertificate(face,nodes,empty));CHECK_FALSE(changed_view->ContainsFace(face.facet,actual));
  auto entity_state=state->WithEntityGeometry(1e-3,budget);
  auto entity_reference=reference->WithParameterState(entity_state);
  REQUIRE(entity_state->EntityGeometry());
  CHECK(entity_reference->HasAcceptedFaceCertificate(face,nodes,empty));
  CHECK(entity_reference->ContainsFace(face.facet,actual));
  CHECK(entity_reference->HasAcceptedFaceCertificate(rotated,rotated_nodes,empty));
  CHECK_FALSE(entity_reference->HasAcceptedFaceCertificate(reversed,reversed_nodes,empty));
  CHECK_FALSE(entity_reference->HasAcceptedFaceCertificate(anchor,nodes,empty));
  CHECK_FALSE(entity_reference->HasAcceptedFaceCertificate(face,changed,empty));
  auto changed_point=nodes;changed_point[0].node.p.x=std::nextafter(changed_point[0].node.p.x,INFINITY);
  CHECK_FALSE(entity_reference->HasAcceptedFaceCertificate(face,changed_point,empty));
  BoundaryCoverage override_data;override_data.faces.emplace(face.v,fixture.Cover(face.facet,budget));
  CHECK_FALSE(entity_reference->HasAcceptedFaceCertificate(face,nodes,override_data));
  Patch entity_override;entity_override.coverage=override_data;
  auto entity_view=entity_reference->PrivateParameters(entity_override,&budget);
  CHECK_FALSE(entity_view->HasAcceptedFaceCertificate(face,nodes,empty));
  // A current maximum-valued mesh ID is not an unpublished projected association.
  std::map<Id,Id> numbering;for(const auto& row:state->Records())numbering.emplace(row.first,row.first);
  numbering.at(face.v[0])=UINT64_MAX;auto rebound=state->Rebind(numbering);
  auto renamed=face;renamed.v[0]=UINT64_MAX;const Edge max_edge{std::min(renamed.v[0],renamed.v[1]),std::max(renamed.v[0],renamed.v[1])};
  auto renamed_reference=reference->WithParameterState(rebound);auto max_work=GeometryAtlasBudget();EdgeTrace malformed;
  REQUIRE(rebound->ResolveTrace(max_edge,renamed,malformed,max_work,reason));REQUIRE_FALSE(malformed.pieces.empty());
  malformed.pieces.back().end=ExactRatio{};Patch overridden;overridden.coverage.traces.emplace(max_edge,malformed);
  auto checked=renamed_reference->PrivateParameters(overridden,&max_work);const auto rebound_snapshot=rebound->Snapshot();
  CHECK_FALSE(checked->ContainsFace(face.facet,actual));CHECK_THROWS(checked->SurfaceError(face.facet,actual));
  CHECK(rebound->Snapshot()==rebound_snapshot);
}

TEST_CASE("Curved mobility activation certifies legacy subfaces before certificate reuse", "[NativeCurvedAtlas3D][NativeAcceptedFaceCertificate3D]") {
  using namespace SU2Native3D;
  const CurvedAtlasFixture fixture;const auto& g=*fixture.geometry;const auto& f=fixture.facets[0];
  BoundaryPoints points;std::vector<SurfaceFace> skin;std::map<int,int> roles;
  for(const auto& face:fixture.facets){roles.emplace(face.marker,2);if(face.id!=f.id)skin.push_back({{face.v[0].id,face.v[1].id,face.v[2].id},face.id});
    for(auto n:face.v)points.emplace(n.id,BoundaryPoint{n,g.Vertex(n.id)});}
  const std::array<SurfaceBinding,3> inserted{{g.FacetPoint(f.id,.1,.25),g.FacetPoint(f.id,.6,.25),g.FacetPoint(f.id,.35,.25000001)}};
  for(unsigned k=0;k<3;++k)points.emplace(100+k,BoundaryPoint{{100+k,g.Realize(inserted[k])},inserted[k]});
  const Id a=f.v[0].id,b=f.v[1].id,c=f.v[2].id;
  for(Face face:std::array<Face,7>{{{a,b,100},{c,a,100},{b,c,101},{100,b,101},{c,100,102},{100,101,102},{101,c,102}}})skin.push_back({face,f.id});
  auto legacy=std::make_shared<BoundaryParameterState>(fixture.geometry,points,skin);
  const auto saved=legacy->Snapshot();auto budget=GeometryAtlasBudget();
  CHECK_THROWS_WITH(legacy->WithMobilityPolicy(60,roles,budget),Catch::Matchers::Contains("projected Jacobian"));
  CHECK(legacy->Snapshot()==saved);
}

TEST_CASE("Representative saved M6 geometry queries preserve exact inputs and expose repeated work",
          "[.][NativeM6GeometryQueries3D]") {
  using namespace SU2Native3D;
  World world;REQUIRE(world.size==1);
  const auto* reference_path=std::getenv("SU2_NATIVE_TRANSACTION_REFERENCE");REQUIRE(reference_path);
  const auto* tolerance_text=std::getenv("SU2_NATIVE_TRANSACTION_HAUSD");REQUIRE(tolerance_text);
  const double tolerance=std::stod(tolerance_text);REQUIRE(std::isfinite(tolerance));REQUIRE(tolerance>0);
  constexpr size_t memory_limit=size_t(8)<<30,query_limit=12;
  auto read=[](const std::string& path) {
    std::ifstream input(path,std::ios::binary|std::ios::ate);REQUIRE(bool(input));
    const auto length=input.tellg();REQUIRE(length>0);REQUIRE(size_t(length)<(size_t(128)<<20));
    std::vector<char> bytes(static_cast<size_t>(length));input.seekg(0);input.read(bytes.data(),bytes.size());REQUIRE(bool(input));return bytes;
  };
  const auto reference_bytes=read(reference_path);
  const auto reference=DecodeReference({reference_bytes.begin(),reference_bytes.end()});
  REQUIRE(reference.original);REQUIRE(reference.original->Parameters());
  const auto authority=reference.original->Parameters()->Authority();REQUIRE(authority);
  struct Query {SurfaceFace face;std::array<BoundaryPoint,3> points;std::vector<Id> facets;};
  std::vector<Query> queries;
  double discovery_seconds=0,trial_generation_seconds=0;
  size_t inspected=0,cross_patch=0,projected_trials=0;
  // Use the same rounded host-share allowance as166; this is not a process-memory cap.
  uint64_t quota=MappedFacetReference::SurfaceQueryStorageBytes(authority->Curves().size(),559070549);
  const auto* replay=std::getenv("SU2_NATIVE_GEOMETRY_QUERY_INPUT");
  bool current_capture=false;
  std::shared_ptr<const PlanarReference> current_context;
  auto discover_support=[&](Query& q,const BoundaryParameterState& parameters) {
    const auto start=std::chrono::steady_clock::now();
    auto lo=q.points[0].node.p,hi=lo;const auto model=authority->Realize(q.points[0].binding);double radius=0;
    for(const auto& point:q.points) {const auto p=point.node.p;
      lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
      hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
      radius=std::max(radius,std::hypot(p.x-model.x,p.y-model.y,p.z-model.z));
    }
    radius=std::nextafter(radius+tolerance,INFINITY);
    lo={std::nextafter(lo.x-radius,-INFINITY),std::nextafter(lo.y-radius,-INFINITY),std::nextafter(lo.z-radius,-INFINITY)};
    hi={std::nextafter(hi.x+radius,INFINITY),std::nextafter(hi.y+radius,INFINITY),std::nextafter(hi.z+radius,INFINITY)};
    q.facets=authority->NearbySurfaceFacets(q.face.facet,{lo,hi});const auto entity=parameters.Entity(q.face.facet);
    q.facets.erase(std::remove_if(q.facets.begin(),q.facets.end(),[&](Id facet){return parameters.Entity(facet)!=entity;}),q.facets.end());
    discovery_seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    REQUIRE_FALSE(q.facets.empty());
  };
  if(replay) {
    const auto bytes=read(replay);RecordStream input(bytes);uint64_t magic=0,version=0,count=0,geometry_version=0;double saved_tolerance=0;
    input(magic,version,geometry_version,count,saved_tolerance,quota);
    REQUIRE(magic==0x4d36515545525931ULL);REQUIRE((version==1||version==2));REQUIRE(geometry_version==authority->Version());
    current_capture=version==2;
    REQUIRE(count>0);REQUIRE(count<=query_limit);REQUIRE(saved_tolerance==tolerance);
    for(uint64_t i=0;i<count;++i) {
      Query q;uint64_t facets=0;input(q.face,q.points,facets);
      REQUIRE((current_capture?facets==0:facets>0));REQUIRE(facets<=authority->Reference().Facets().size());
      q.facets.resize(facets);for(auto& facet:q.facets)input(facet);
      REQUIRE(std::is_sorted(q.facets.begin(),q.facets.end()));REQUIRE(std::adjacent_find(q.facets.begin(),q.facets.end())==q.facets.end());
      for(unsigned k=0;k<3;++k)REQUIRE(q.points[k].node.id==q.face.v[k]);
      queries.push_back(std::move(q));
    }
    REQUIRE(input.End());
  } else {
    const auto* parameter_path=std::getenv("SU2_NATIVE_STAGE_PARAMETERS");REQUIRE(parameter_path);
    const auto parameters=BoundaryParameterState::FromPayload(authority,read(parameter_path),memory_limit,reference.original->ResidentBytes());
    REQUIRE(parameters->Mobility().identity);
    auto retain_query=[&](Query q) {
      ++inspected;bool direct=true;
      for(const auto& point:q.points)direct=direct&&authority->Supports(q.face.facet,point.binding);
      if(direct || !parameters->ContainsEntityFace(q.face.facet,q.points))return;
      ++cross_patch;
      discover_support(q,*parameters);
      // Retain distinct overlapping scopes, with two physical faces per scope for repeated-trial work.
      if(std::count_if(queries.begin(),queries.end(),[&](const Query& old){return old.facets==q.facets;})>=2)return;
      queries.push_back(std::move(q));
      std::stable_sort(queries.begin(),queries.end(),[](const Query& a,const Query& b){
        return a.facets.size()!=b.facets.size()?a.facets.size()>b.facets.size():a.face.v<b.face.v;
      });
      if(queries.size()>query_limit)queries.pop_back();
    };
    const auto start=std::chrono::steady_clock::now();
    // The old capture has chart-local faces. Use real projected boundary-star trials
    // to exercise today's cross-chart query path without rerunning an M6 adaptation.
    std::vector<std::pair<long double,Id>> seeds;
    for(const auto& row:parameters->Records()) {
      const auto* point=parameters->Find(row.first);REQUIRE(point);
      if(authority->MobilityDimension(point->binding,parameters->Mobility())!=2)continue;
      const auto fan=parameters->FacesOnVertex(row.first);long double radius=0;bool curved=false;
      for(auto it=fan.first;it!=fan.second;++it) {
        const auto& face=parameters->Surface().at(it->second);
        const auto shape=authority->StructuralEstimate(face.facet);
        curved=curved||shape.control_deviation>64*std::numeric_limits<double>::epsilon()*shape.chord_size;
        for(Id id:face.v){const auto* other=parameters->Find(id);REQUIRE(other);
          radius=std::max(radius,static_cast<long double>(std::hypot(other->node.p.x-point->node.p.x,
              other->node.p.y-point->node.p.y,other->node.p.z-point->node.p.z)));}
      }
      if(!curved)continue;
      seeds.emplace_back(radius,row.first);std::sort(seeds.rbegin(),seeds.rend());if(seeds.size()>32)seeds.pop_back();
    }
    REQUIRE_FALSE(seeds.empty());
    std::map<Id,std::vector<Cell>> stars;for(const auto& seed:seeds)stars.emplace(seed.second,std::vector<Cell>{});
    const std::string parameter_file=parameter_path,root=parameter_file.substr(0,parameter_file.find_last_of('/'));
    // Version1 capture records precede the current wire tag/nodal-sensor attributes.
    RecordStream layout;Cell legacy_cell;uint64_t legacy_version=0;std::array<FacetBinding,4> legacy_physical;
    layout(legacy_cell,legacy_version,legacy_physical);REQUIRE(layout.Size()==208);
    for(unsigned rank=0;rank<6;++rank) {
      const auto bytes=read(root+"/stage_quality_entry_rank"+std::to_string(rank)+"_owned.bin");RecordStream input(bytes);uint64_t rows=0;input(rows);REQUIRE(rows<=1000000);
      REQUIRE(bytes.size()==8+208*rows);
      for(uint64_t i=0;i<rows;++i){Cell cell;uint64_t version;std::array<FacetBinding,4> physical;input(cell,version,physical);
        for(const auto& node:cell.v){const auto found=stars.find(node.id);if(found!=stars.end())found->second.push_back(cell);}}
      REQUIRE(input.End());
    }
    NativeMappedGeometryBackend3D backend(authority,parameters->Mobility());
    for(const auto& seed:seeds) {
      const Id id=seed.second;const auto* point=parameters->Find(id);REQUIRE(point);REQUIRE_FALSE(stars.at(id).empty());
      const auto fan=parameters->FacesOnVertex(id);std::set<Id> neighbors;std::vector<SurfaceFace> faces;
      for(auto it=fan.first;it!=fan.second;++it){const auto& face=parameters->Surface().at(it->second);faces.push_back(face);neighbors.insert(face.v.begin(),face.v.end());}
      neighbors.erase(id);REQUIRE_FALSE(neighbors.empty());
      long double x=0,y=0,z=0;for(Id neighbor:neighbors){const auto p=parameters->Find(neighbor)->node.p;x+=p.x;y+=p.y;z+=p.z;}
      const Point center{double(x/neighbors.size()),double(y/neighbors.size()),double(z/neighbors.size())};
      for(double step:{1.,.5,.25}) {
        ++projected_trials;AtlasBudget budget;budget.maximum_work=200000000;budget.maximum_bytes=memory_limit;
        budget.maximum_integer_bits=size_t(1)<<26;budget.caller_bytes=reference.original->ResidentBytes()+parameters->ResidentBytes();
        GeometrySupport support;std::string reason;REQUIRE(backend.Support(point->binding,faces.front().facet,support,budget,reason));
        GeometryProjectionScope scope;scope.body=support.body;scope.hint=faces.front().facet;scope.previous=point->binding;
        scope.sheet=support.sheet;scope.feature=std::make_pair(2u,support.sheet);scope.absolute_error=tolerance/8;
        const auto p=point->node.p;const Point target{p.x+step*(center.x-p.x),p.y+step*(center.y-p.y),p.z+step*(center.z-p.z)};
        GeometryProjection projection;GeometryProjectionFailure failure;
        if(!backend.Project(target,scope,projection,budget,reason,&failure)){REQUIRE(failure==GeometryProjectionFailure::Unavailable);continue;}
        const auto fresh=projection.evaluation.point;bool positive=true;
        for(const auto& cell:stars.at(id)){std::array<Point,4> q;for(unsigned k=0;k<4;++k)q[k]=cell.v[k].id==id?fresh:cell.v[k].p;
          positive=positive&&Orientation(q[0],q[1],q[2],q[3])>0;}
        if(!positive)continue;
        for(const auto& face:faces){Query q;q.face=face;
          for(unsigned k=0;k<3;++k){q.points[k]=*parameters->Find(face.v[k]);
            if(face.v[k]==id){q.points[k].node.p=fresh;q.points[k].binding=projection.binding;}}
          retain_query(std::move(q));}
      }
    }
    trial_generation_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()-discovery_seconds;
  }
  REQUIRE_FALSE(queries.empty());
  if(current_capture) {
    AtlasBudget setup;setup.maximum_bytes=memory_limit;setup.maximum_integer_bits=size_t(1)<<20;
    const auto* initial=reference.original->Parameters();
    setup.maximum_work=transfer_memory::Mul(transfer_memory::Add(reference.facets.size(),initial->Surface().size()),MappedFacetReference::ClearanceWork);
    setup.caller_bytes=reference.original->ResidentBytes();
    const std::map<int,int> roles{{0,2},{1,0},{2,2}};
    auto mobile=initial->Mobility().identity?std::shared_ptr<BoundaryParameterState>{}:
        initial->WithMobilityPolicy(60,roles,setup,memory_limit,setup.caller_bytes);
    const auto* active=mobile?mobile.get():initial;
    REQUIRE(active->Mobility().angle==60);REQUIRE(active->Mobility().roles==roles);
    auto entity=active->WithEntityGeometry(tolerance,setup,memory_limit,setup.caller_bytes);
    current_context=reference.original->WithParameterState(entity);
    for(auto& q:queries) {
      ++inspected;REQUIRE(entity->ContainsEntityFace(q.face.facet,q.points));
      bool direct=true;
      for(const auto& point:q.points){REQUIRE(authority->Admissible(point.binding,point.node.p));
        direct=direct&&authority->Supports(q.face.facet,point.binding);}
      if(direct)q.facets={q.face.facet};
      else {++cross_patch;discover_support(q,*entity);}
    }
  }
  std::vector<char> payload;RecordStream encoded(payload);uint64_t magic=0x4d36515545525931ULL,version=1;
  uint64_t geometry_version=authority->Version(),count=queries.size();double saved_tolerance=tolerance;
  encoded(magic,version,geometry_version,count,saved_tolerance,quota);
  for(auto& q:queries){uint64_t facets=q.facets.size();encoded(q.face,q.points,facets);for(auto& facet:q.facets)encoded(facet);}
  std::ofstream binary("m6_surface_queries.bin",std::ios::binary);binary.write(payload.data(),payload.size());binary.close();REQUIRE(bool(binary));
  if(replay&&!current_capture)CHECK(payload==read(replay));
  const auto definition=std::make_shared<PlanarReference>(authority->Reference());
  MappedFacetReference cached(definition,authority->Errors(),authority->Version(),memory_limit,false,authority->Curves(),quota);
  MappedFacetReference uncached(definition,authority->Errors(),authority->Version(),memory_limit,false,authority->Curves(),0);
  const auto caller=reference.original->ResidentBytes()+cached.ResidentBytes()+uncached.ResidentBytes()+payload.capacity()+
      (current_context?current_context->ResidentBytes():0);
  auto budget=[&](){AtlasBudget b;b.maximum_work=200000000;b.maximum_bytes=memory_limit;b.maximum_integer_bits=size_t(1)<<26;b.caller_bytes=caller;return b;};
  std::ofstream witnesses("m6_surface_witnesses.jsonl");REQUIRE(bool(witnesses));witnesses<<std::setprecision(17);
  double witness_model_error=0;for(const auto& error:authority->Errors())witness_model_error=std::max(witness_model_error,error.second);
  std::ofstream out("m6_surface_queries.json");out<<std::setprecision(17)
      <<"{\"scope\":"<<std::quoted(current_capture?
          "Actual captured current M6 faces; fresh entity context, not historical trial replay or publication":
          "Representative saved M6 geometry inputs, not exact166state or mesh acceptance")<<",\"geometry_version\":"<<geometry_version
      <<",\"tolerance\":"<<tolerance<<",\"initial_resolution\":"<<tolerance<<",\"include_model\":false,\"include_mesh\":true"
      <<",\"prepared_quota\":"<<quota<<",\"faces_inspected\":"<<inspected<<",\"cross_patch_faces\":"<<cross_patch
      <<",\"projected_star_trials\":"<<projected_trials
      <<",\"support_discovery_seconds\":"<<discovery_seconds<<",\"trial_generation_seconds\":"<<trial_generation_seconds<<",\"queries\":[";
  for(size_t i=0;i<queries.size();++i) {
    const auto& q=queries[i];std::vector<std::array<Point,3>> physical{{{q.points[0].node.p,q.points[1].node.p,q.points[2].node.p}}};
    const auto before=cached.GeometryStatsSnapshot();auto cold=budget();const auto start=std::chrono::steady_clock::now();
    const double answer=cached.BoundPhysicalSurface(q.facets,physical,tolerance,cold);
    const auto first=cached.GeometryStatsSnapshot();const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    auto repeated=budget();const auto repeated_answer=cached.BoundPhysicalSurface(q.facets,physical,tolerance,repeated);
    auto recomputed=budget();const auto oracle=uncached.BoundPhysicalSurface(q.facets,physical,tolerance,recomputed);
    REQUIRE(std::isfinite(answer));CHECK(answer==repeated_answer);CHECK(answer==oracle);
    size_t witness_samples=0,witness_unknown=0,witness_work=0;double witness_lower=0;
    if(answer>tolerance)for(unsigned u=0;u<=4;++u)for(unsigned v=0;v<=4-u;++v) {
      // A certified distance at an enclosed exact face point can prove outside, never acceptance.
      const auto box=ParametricPointBounds({physical[0][0],physical[0][1],physical[0][2],u/4.,v/4.});
      const auto roundoff=DisplacementBound(box[0],box[1]);size_t attempted=0;
      try {
        const auto closest=authority->ClosestCurved(q.face.facet,box[0],tolerance/64,16384,memory_limit,{},&attempted);
        REQUIRE(std::isfinite(closest.lower));REQUIRE(std::isfinite(closest.upper));REQUIRE(closest.lower>=0);REQUIRE(closest.lower<=closest.upper);
        const auto nominal_lower=std::nextafter(closest.lower-roundoff,-INFINITY);
        const auto lower=std::max(0.,std::nextafter(nominal_lower-witness_model_error,-INFINITY));
        witness_lower=std::max(witness_lower,lower);++witness_samples;
        witnesses<<"{\"query\":"<<i<<",\"u\":"<<u/4.<<",\"v\":"<<v/4.
            <<",\"point\":["<<box[0].x<<','<<box[0].y<<','<<box[0].z<<"],\"source_roundoff\":"<<roundoff
            <<",\"model_error_allowance\":"<<witness_model_error
            <<",\"distance_lower\":"<<closest.lower<<",\"distance_upper\":"<<closest.upper
            <<",\"face_point_distance_lower\":"<<lower<<",\"outside_proved\":"<<(lower>tolerance?"true":"false")
            <<",\"closest_facet\":"<<closest.facet<<",\"work\":"<<attempted<<"}\n";
      } catch(const std::exception& error) {
        ++witness_unknown;
        witnesses<<"{\"query\":"<<i<<",\"u\":"<<u/4.<<",\"v\":"<<v/4.
            <<",\"unknown\":true,\"reason\":"<<std::quoted(error.what())<<",\"work\":"<<attempted<<"}\n";
      }
      witness_work+=attempted;witnesses.flush();REQUIRE(bool(witnesses));
    }
    double production=0;size_t production_work=0;
    if(current_context) {
      auto fresh=budget();Patch overlay;overlay.surface.push_back(q.face);
      for(const auto& point:q.points)overlay.parameters.emplace(point.node.id,point);
      auto context=current_context->PrivateParameters(overlay,&fresh);REQUIRE(context);
      production=context->SurfaceDeviation(q.face.facet, physical.front(), SU2NativeGeometry::SurfaceQueryNeed::Magnitude(), true);
      production_work=fresh.work;const auto again=context->SurfaceDeviation(q.face.facet, physical.front(), SU2NativeGeometry::SurfaceQueryNeed::Magnitude(), true);
      CHECK(production==again);REQUIRE(std::isfinite(production));
      bool direct=true;double plane=0;
      for(const auto& point:q.points){direct=direct&&authority->Supports(q.face.facet,point.binding);
        const auto affine=reference.original->Affine().find(q.face.facet);
        if(affine!=reference.original->Affine().end())plane=std::max(plane,AffineChart(affine->second).ErrorBound(point.node.p));}
      if(!direct) {
        double expected=answer;
        if(expected>tolerance) {
          auto extra=budget();expected=std::min(expected,cached.BoundPhysicalSurface(q.facets,physical,tolerance,extra,
              MappedFacetReference::SurfaceBoundPurpose::ErrorMagnitude));
        }
        CHECK(production==std::max(plane,expected));
      }
    }
    if(i)out<<',';
    out<<"{\"id\":"<<i<<",\"anchor\":"<<q.face.facet<<",\"facets\":"<<q.facets.size()<<",\"bound\":"<<answer
       <<",\"current_checkpoint_input\":"<<(current_capture?"true":"false")<<",\"production_guidance_upper\":"<<production
       <<",\"production_guidance_work\":"<<production_work
       <<",\"outside_witness_lower\":"<<witness_lower<<",\"outside_witness_proved\":"<<(witness_lower>tolerance?"true":"false")
       <<",\"witness_samples\":"<<witness_samples<<",\"witness_unknown\":"<<witness_unknown<<",\"witness_work\":"<<witness_work
       <<",\"within_tolerance\":"<<(answer<=tolerance?"true":"false")<<",\"seconds\":"<<seconds
       <<",\"work\":"<<cold.work<<",\"repeat_work\":"<<repeated.work<<",\"recomputed_work\":"<<recomputed.work
       <<",\"scope_build_work\":"<<first.scope_build_work-before.scope_build_work
       <<",\"scope_build_seconds\":"<<first.scope_build_seconds-before.scope_build_seconds
       <<",\"facet_build_work\":"<<first.facet_build_work-before.facet_build_work
       <<",\"facet_build_seconds\":"<<first.facet_build_seconds-before.facet_build_seconds
       <<",\"piece_selection_work\":"<<first.piece_selection_work-before.piece_selection_work
       <<",\"piece_selection_seconds\":"<<first.piece_selection_seconds-before.piece_selection_seconds
       <<",\"traversal_work\":"<<first.traversal_work-before.traversal_work
       <<",\"traversal_seconds\":"<<first.traversal_seconds-before.traversal_seconds
       <<",\"selected_pieces\":"<<first.selected_pieces-before.selected_pieces
       <<",\"support_pieces\":"<<first.support_pieces-before.support_pieces
       <<",\"scope_hits\":"<<first.scope_hits-before.scope_hits<<",\"facet_hits\":"<<first.facet_hits-before.facet_hits
       <<",\"peak_query_bytes\":"<<cold.peak_bytes<<"}";
    out.flush();REQUIRE(bool(out));
  }
  out<<"]}\n";out.close();REQUIRE(bool(out));
}

TEST_CASE("Interrupted surface certification preserves cache and releases query storage", "[NativeSurfaceMemo3D][NativeDeadline3D]") {
  using namespace SU2Native3D;CurvedAtlasFixture fixture;auto& g=*fixture.geometry;
  const auto& f=fixture.facets.front();
  const std::vector<std::array<Point,3>> physical{{{f.v[0].p,f.v[1].p,f.v[2].p}}};
  auto budget=GeometryAtlasBudget();budget.caller_bytes=123;
  unsigned polls=0;budget.within_time=[&]{return ++polls<8;};
  CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,budget));
  CHECK(budget.time_exhausted);CHECK_FALSE(budget.work_exhausted);CHECK(budget.caller_bytes==123);
  CHECK(budget.geometry_failure.empty());
  auto fresh=GeometryAtlasBudget();const auto answer=g.BoundPhysicalSurface({0,1},physical,.01,fresh);
  CurvedAtlasFixture oracle(0,.03,0);auto recomputed=GeometryAtlasBudget();
  CHECK(answer==oracle.geometry->BoundPhysicalSurface({0,1},physical,.01,recomputed));
  auto expired=GeometryAtlasBudget();expired.within_time=[] {return false;};
  CHECK_THROWS(g.BoundPhysicalSurface({0,1},physical,.01,expired));CHECK(expired.time_exhausted);
  auto warm=GeometryAtlasBudget();CHECK(g.BoundPhysicalSurface({0,1},physical,.01,warm)==answer);
  CHECK(g.GeometryStatsSnapshot().memo_union_hits>0);
}

enum class SavedGeometryProbe {SourceThenBoth, Both, Source, Reverse};
static void SavedFinalEntityCertification(SavedGeometryProbe mode) {
  const bool measure_source=mode!=SavedGeometryProbe::Both;
  const bool reverse_only=mode==SavedGeometryProbe::Reverse;
  using namespace SU2Native3D;
  World world;REQUIRE(world.size==1);
  const auto* archive=std::getenv("SU2_NATIVE_TRANSACTION_REFERENCE");REQUIRE(archive);
  const auto* query=std::getenv("SU2_NATIVE_GEOMETRY_QUERY_INPUT");REQUIRE(query);
  std::ifstream source(archive,std::ios::binary);REQUIRE(bool(source));
  const std::string bytes((std::istreambuf_iterator<char>(source)),{});
  const auto decoded=DecodeReference(bytes);REQUIRE(decoded.original);REQUIRE(decoded.original->Parameters());
  const auto geometry=decoded.original->Parameters()->Authority();REQUIRE(geometry);
  std::ifstream input(query);REQUIRE(bool(input));size_t facets=0,faces=0,work=0;double tolerance=0;
  REQUIRE(bool(input>>facets>>faces>>tolerance>>work));
  REQUIRE(facets>0);REQUIRE(facets<=geometry->Reference().Facets().size());
  REQUIRE(faces>0);REQUIRE(faces<=100000);REQUIRE(tolerance>0);REQUIRE(work<=20000000);
  std::vector<Id> support(facets);for(auto& id:support)REQUIRE(bool(input>>id));
  std::vector<std::array<Point,3>> physical(faces);
  for(auto& face:physical)for(auto& p:face)REQUIRE(bool(input>>p.x>>p.y>>p.z));
  input>>std::ws;REQUIRE(input.eof());
  AtlasBudget budget;budget.maximum_bytes=size_t(8)<<30;budget.maximum_work=work;
  budget.maximum_integer_bits=size_t(1)<<20;budget.caller_bytes=decoded.original->ResidentBytes();
  geometry->GeometryStatsSnapshot(true);
  bool complete=false;double bound=INFINITY;std::string reason;
  const auto started=std::chrono::steady_clock::now();
  if(measure_source) {
    try {bound=reverse_only ? geometry->BoundPhysicalSurface(support,physical,tolerance,budget) :
        geometry->BoundModelSurface(support,physical,tolerance,budget).model_to_mesh;complete=true;}
    catch(const std::length_error& e){reason=e.what();REQUIRE(budget.work_exhausted);}
  }
  const auto source_work=budget.work;const auto source_stats=geometry->GeometryStatsSnapshot();
  std::ofstream source_log("native_final_geometry_source_result.json");REQUIRE(bool(source_log));
  source_log<<std::setprecision(17)<<std::boolalpha<<"{\"queried\":"<<measure_source<<",\"complete\":"<<complete<<",\"within_tolerance\":"<<(bound<=tolerance)
     <<",\"work\":"<<source_work<<",\"seconds\":"<<std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()
     <<",\"traversal_work\":"<<source_stats.traversal_work<<",\"traversal_seconds\":"<<source_stats.traversal_seconds
     <<",\"model_bound\":"<<(std::isfinite(bound)?bound:-1)<<",\"work_exhausted\":"<<budget.work_exhausted<<"}\n";
  source_log.close();REQUIRE(bool(source_log));
  if(mode==SavedGeometryProbe::Source || reverse_only) {
    INFO(reason);CHECK((complete||budget.work_exhausted));return;
  }
  // Each query has its own unchanged cap; preserve the completed source stage before the full query.
  AtlasBudget full_budget;full_budget.maximum_bytes=size_t(8)<<30;full_budget.maximum_work=work;
  full_budget.maximum_integer_bits=size_t(1)<<20;full_budget.caller_bytes=decoded.original->ResidentBytes();
  bool both_complete=false,both_within=false;double reverse_bound=INFINITY,both_model_bound=INFINITY;
  try {const auto both=geometry->BoundSurfaceUnion(support,physical,tolerance,full_budget);
    both_complete=true;both_within=both.within_tolerance;reverse_bound=both.mesh_to_model;both_model_bound=both.model_to_mesh;}
  catch(const std::length_error& e){reason=e.what();REQUIRE(full_budget.work_exhausted);}
  const auto stats=geometry->GeometryStatsSnapshot();
  std::ofstream log("native_final_geometry_result.json");REQUIRE(bool(log));
  log<<std::setprecision(17)<<std::boolalpha<<"{\"source_queried\":"<<measure_source<<",\"complete\":"<<complete<<",\"within_tolerance\":"<<(bound<=tolerance)
     <<",\"support_facets\":"<<facets<<",\"physical_faces\":"<<faces<<",\"work\":"<<source_work+full_budget.work
     <<",\"full_work\":"<<full_budget.work<<",\"query_work_cap\":"<<work
     <<",\"source_work\":"<<source_work<<",\"both_complete\":"<<both_complete<<",\"both_within_tolerance\":"<<both_within
     <<",\"reverse_bound\":"<<(std::isfinite(reverse_bound)?reverse_bound:-1)
     <<",\"both_model_bound\":"<<(std::isfinite(both_model_bound)?both_model_bound:-1)
     <<",\"seconds\":"<<std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()
     <<",\"traversal_work\":"<<stats.traversal_work<<",\"traversal_seconds\":"<<stats.traversal_seconds
     <<",\"model_bound\":"<<(std::isfinite(bound)?bound:-1)<<",\"work_exhausted\":"<<budget.work_exhausted
     <<",\"full_work_exhausted\":"<<full_budget.work_exhausted<<"}\n";
  REQUIRE(bool(log));INFO(reason);if(measure_source)CHECK((complete||budget.work_exhausted));
  CHECK((both_complete||full_budget.work_exhausted));
}
TEST_CASE("Saved complete M6 entity certification separates source traversal from preparation",
          "[.][NativeM6FinalGeometry3D]") {SavedFinalEntityCertification(SavedGeometryProbe::SourceThenBoth);}
TEST_CASE("Saved complete M6 full query diagnoses both directions without repeating the source probe",
          "[.][NativeM6FullGeometry3D]") {SavedFinalEntityCertification(SavedGeometryProbe::Both);}

TEST_CASE("Saved complete M6 source-only query bounds current reference against current physical faces",
          "[.][NativeM6SourceGeometry3D]") {SavedFinalEntityCertification(SavedGeometryProbe::Source);}
TEST_CASE("Saved complete M6 reverse-only query bounds current physical faces against reference",
          "[.][NativeM6ReverseGeometry3D]") {SavedFinalEntityCertification(SavedGeometryProbe::Reverse);}

static void SavedM6EntityFaces(bool publish_reference) {
  using namespace SU2Native3D;World world;REQUIRE(world.size==1);
  constexpr size_t memory_limit=size_t(8)<<30,work_limit=20000000;
  auto read=[](const char* path){REQUIRE(path);std::ifstream input(path,std::ios::binary|std::ios::ate);REQUIRE(bool(input));
    const auto length=input.tellg();REQUIRE(length>0);REQUIRE(size_t(length)<(size_t(128)<<20));
    std::vector<char> bytes(static_cast<size_t>(length));input.seekg(0);input.read(bytes.data(),bytes.size());REQUIRE(bool(input));return bytes;};
  const auto reference_bytes=read(std::getenv("SU2_NATIVE_TRANSACTION_REFERENCE"));
  const auto reference=DecodeReference({reference_bytes.begin(),reference_bytes.end()});
  REQUIRE(reference.original);const auto* initial=reference.original->Parameters();REQUIRE(initial);
  const auto original=initial->Authority();REQUIRE(original);
  const auto bytes=read(std::getenv("SU2_NATIVE_GEOMETRY_QUERY_INPUT"));RecordStream input(bytes);
  uint64_t magic=0,version=0,geometry_version=0,count=0,quota=0;double tolerance=0;
  input(magic,version,geometry_version,count,tolerance,quota);
  REQUIRE(magic==0x4d36515545525931ULL);REQUIRE(version==2);REQUIRE(geometry_version==original->Version());
  REQUIRE(count>0);REQUIRE(count<=100000);REQUIRE(bytes.size()==48+256*count);REQUIRE(tolerance==1e-4);
  struct Query {SurfaceFace face;std::array<BoundaryPoint,3> points;};std::vector<Query> queries(count);std::vector<Face> keys;
  for(auto& q:queries){uint64_t support=0;input(q.face,q.points,support);REQUIRE(support==0);
    for(unsigned k=0;k<3;++k)REQUIRE(q.face.v[k]==q.points[k].node.id);
    auto key=q.face.v;std::sort(key.begin(),key.end());keys.push_back(key);}
  REQUIRE(input.End());std::sort(keys.begin(),keys.end());REQUIRE(std::adjacent_find(keys.begin(),keys.end())==keys.end());
  const auto definition=std::make_shared<PlanarReference>(original->Reference());
  const auto geometry=std::make_shared<MappedFacetReference>(definition,original->Errors(),original->Version(),memory_limit,false,original->Curves(),quota);
  const auto payload=initial->Payload();
  auto restored=BoundaryParameterState::FromPayload(geometry,payload,memory_limit,reference.original->ResidentBytes());
  AtlasBudget setup;setup.maximum_bytes=memory_limit;setup.maximum_integer_bits=size_t(1)<<20;
  setup.maximum_work=transfer_memory::Mul(transfer_memory::Add(reference.facets.size(),restored->Surface().size()),MappedFacetReference::ClearanceWork);
  setup.caller_bytes=reference.original->ResidentBytes()+geometry->ResidentBytes()+restored->ResidentBytes()+payload.capacity()+bytes.capacity();
  const std::map<int,int> roles{{0,2},{1,0},{2,2}};
  if(!restored->Mobility().identity)restored=restored->WithMobilityPolicy(60,roles,setup,memory_limit,setup.caller_bytes);
  REQUIRE(restored->Mobility().angle==60);REQUIRE(restored->Mobility().roles==roles);
  auto entity=restored->WithEntityGeometry(tolerance,setup,memory_limit,setup.caller_bytes);
  if(publish_reference) {
    // Exercise the complete saved authority/policy; current-query faces are not substituted for accepted atlas traces.
    auto archive=reference;archive.original=PlanarReference::WithParameters(definition,entity);
    const auto caller=transfer_memory::Add(reference.original->ResidentBytes(),restored->ResidentBytes(),
        reference_bytes.capacity(),payload.capacity(),bytes.capacity(),queries.capacity()*sizeof(Query),keys.capacity()*sizeof(Face));
    const auto encoded=EncodeReference(archive,memory_limit,caller);REQUIRE(encoded.size()<(size_t(128)<<20));
    bool default_refused=false;std::string default_reason;
    try {const auto default_text=EncodeReference(archive,ReferenceStorageLimit3D,transfer_memory::Add(caller,encoded.capacity()));CHECK(default_text==encoded);}
    catch(const std::exception& e){default_refused=true;default_reason=e.what();CHECK(default_reason.find("budget")!=std::string::npos);}
    const std::string filename="saved_m6_publication.native_ref";
    WriteReference(filename,archive,memory_limit,transfer_memory::Add(caller,encoded.capacity()));
    ReferenceState loaded;bool found=false;size_t peak=0;std::string why;
    const auto held=transfer_memory::Add(caller,ReferenceStorageBytes(archive),encoded.capacity());
    REQUIRE(LoadReference(filename,loaded,found,why,memory_limit,held,peak));REQUIRE(found);CHECK(peak<=memory_limit);
    const auto load_peak=peak;
    REQUIRE(loaded.original->Parameters());
    CHECK(loaded.original->Parameters()->GeometryTolerance()==tolerance);
    CHECK(loaded.original->Parameters()->Mobility().identity==entity->Mobility().identity);
    CHECK(EncodeReference(loaded,memory_limit,held)==encoded);
    const auto immutable=EncodeReference(loaded,memory_limit,held);
    CHECK_FALSE(LoadReference(filename,loaded,found,why,1,
        transfer_memory::Add(held,ReferenceStorageBytes(loaded),immutable.capacity()),peak));CHECK_FALSE(found);
    CHECK(EncodeReference(loaded,memory_limit,transfer_memory::Add(held,immutable.capacity()))==immutable);
    std::ofstream result("native_m6_reference_publication_result.json");REQUIRE(bool(result));
    result<<std::boolalpha<<"{\"roundtrip_complete\":true,\"wire_bytes\":"<<encoded.size()
          <<",\"ceiling\":"<<memory_limit<<",\"load_peak_bytes\":"<<load_peak<<",\"default_refused\":"<<default_refused
          <<",\"default_reason\":"<<std::quoted(default_reason)<<",\"reference_facets\":"<<archive.facets.size()
          <<",\"current_surface_faces\":"<<entity->Surface().size()
          <<",\"scope\":\"Saved original M6 authority with entity/mobility policy, not the lost291 current atlas or accepted-mesh replay\"}\n";
    result.close();REQUIRE(bool(result));return;
  }
  AtlasBudget budget;budget.maximum_work=work_limit;budget.maximum_bytes=memory_limit;budget.maximum_integer_bits=size_t(1)<<20;
  budget.caller_bytes=reference.original->ResidentBytes()+geometry->ResidentBytes()+restored->ResidentBytes()+entity->ResidentBytes()+
      payload.capacity()+bytes.capacity()+queries.capacity()*sizeof(Query)+keys.capacity()*sizeof(Face);
  geometry->GeometryStatsSnapshot(true);size_t processed=0,refused=0,direct=0;double maximum=0;std::string reason;
  const auto started=std::chrono::steady_clock::now();
  try {for(const auto& q:queries){budget.CheckTime();REQUIRE(entity->ContainsEntityFace(q.face.facet,q.points));
      std::array<Point,3> physical;std::array<SurfaceBinding,3> binding;bool same_facet=true;
      for(unsigned k=0;k<3;++k){physical[k]=q.points[k].node.p;binding[k]=q.points[k].binding;
        REQUIRE(geometry->Admissible(binding[k],physical[k]));same_facet=same_facet&&geometry->Supports(q.face.facet,binding[k]);}
      direct+=same_facet;
      const auto bound=entity->EntityFaceError(q.face.facet, binding, physical, &budget, SU2NativeGeometry::SurfaceQueryNeed::Magnitude());REQUIRE(std::isfinite(bound));REQUIRE(bound>=0);
      maximum=std::max(maximum,bound);refused+=bound>tolerance;++processed;
    }}catch(const std::exception& error){reason=error.what();}
  const auto stats=geometry->GeometryStatsSnapshot();
  std::ofstream output("native_facewise_geometry_result.json");REQUIRE(bool(output));
  output<<std::setprecision(17)<<std::boolalpha<<"{\"complete\":"<<(processed==queries.size())<<",\"faces\":"<<count
        <<",\"processed\":"<<processed<<",\"direct_faces\":"<<direct<<",\"over_tolerance\":"<<refused<<",\"maximum_upper\":"<<maximum
        <<",\"work\":"<<budget.work<<",\"work_limit\":"<<work_limit<<",\"work_exhausted\":"<<budget.work_exhausted<<",\"peak_bytes\":"<<budget.peak_bytes
        <<",\"seconds\":"<<std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()
        <<",\"upper_calls\":"<<stats.upper_calls<<",\"direct_calls\":"<<stats.direct_calls<<",\"reason\":"<<std::quoted(reason)
        <<",\"scope\":\"Fresh complete-face mesh-to-model bounds only; no global forward or accepted mesh claim\"}\n";
  output.close();REQUIRE(bool(output));INFO(reason);CHECK(processed>0);CHECK((processed==queries.size()||budget.work_exhausted));CHECK(refused==0);
}

TEST_CASE("Saved complete M6 faces certify fresh entity reverse bounds without a global target union",
          "[.][NativeM6FacewiseGeometry3D]") {SavedM6EntityFaces(false);}
TEST_CASE("Saved M6 entity authority publishes and reloads within its admitted budget",
          "[.][NativeM6ReferencePublication3D]") {SavedM6EntityFaces(true);}

TEST_CASE("Magnitude outside width encloses a known flat-face distance", "[NativeMagnitudeInterval3D]") {
  using namespace SU2Native3D;
  const auto facets=ComponentCube(false);const auto reference=std::make_shared<PlanarReference>(facets);
  std::map<Id,double> errors;for(const auto& face:facets)errors.emplace(face.id,1e-12);
  MappedFacetReference geometry(reference,errors,29);
  const auto& face=facets.front();std::vector<std::array<Point,3>> physical(1);
  for(unsigned k=0;k<3;++k){REQUIRE(face.v[k].p.z==0);physical[0][k]=face.v[k].p;physical[0][k].z=.125;}
  for(double precision:{.01,.0025})for(unsigned repeat=0;repeat<2;++repeat) {
    auto budget=GeometryAtlasBudget();
    const double upper=geometry.BoundPhysicalSurface({face.id},physical,precision,budget,MappedFacetReference::SurfaceBoundPurpose::ErrorMagnitude);
    const double lower=upper>precision?std::max(0.,std::nextafter(upper-precision,-INFINITY)):0.;
    CHECK(lower<=.125);CHECK(upper>=.125);CHECK(lower<=upper);CHECK(budget.caller_bytes==0);
  }
  for(auto& point:physical[0])point.z=0;
  auto inside=GeometryAtlasBudget();CHECK(geometry.BoundPhysicalSurface({face.id},physical,.01,inside,MappedFacetReference::SurfaceBoundPurpose::ErrorMagnitude)<=.01);
  auto exhausted=GeometryAtlasBudget();exhausted.maximum_work=0;
  CHECK_THROWS(geometry.BoundPhysicalSurface({face.id},physical,.01,exhausted,MappedFacetReference::SurfaceBoundPurpose::ErrorMagnitude));
  CHECK(exhausted.work_exhausted);
}

TEST_CASE("Surface cutoff bounds cannot poison complete magnitude memo entries", "[NativeMagnitudeInterval3D][NativeFaceQueryNeed3D]") {
  using namespace SU2Native3D;
  CurvedAtlasFixture fixture(0,0),uncached(0,0,0);
  auto& geometry=*fixture.geometry;auto& oracle=*uncached.geometry;const auto& facets=fixture.facets;
  REQUIRE(geometry.GeometryStatsSnapshot().memo_limit>0);
  const auto& face=facets.front();std::vector<std::array<Point,3>> physical(1);
  for(unsigned k=0;k<3;++k){physical[0][k]=face.v[k].p;physical[0][k].z=.125;}
  using Purpose=MappedFacetReference::SurfaceBoundPurpose;
  auto limited=GeometryAtlasBudget();
  const auto lower=geometry.BoundPhysicalSurface({face.id},physical,.01,limited,Purpose::ErrorLimit,.02);
  CHECK(lower>.02);CHECK(lower<=.125);
  auto complete=GeometryAtlasBudget(),cold=GeometryAtlasBudget();
  const auto magnitude=geometry.BoundPhysicalSurface({face.id},physical,.01,complete,Purpose::ErrorMagnitude);
  CHECK(magnitude==oracle.BoundPhysicalSurface({face.id},physical,.01,cold,Purpose::ErrorMagnitude));
  CHECK(magnitude>=.125);
  auto accepted=GeometryAtlasBudget();
  CHECK(geometry.BoundPhysicalSurface({face.id},physical,.01,accepted,Purpose::ErrorLimit,.5)==magnitude);
  auto invalid=GeometryAtlasBudget();
  CHECK_THROWS(geometry.BoundPhysicalSurface({face.id},physical,.01,invalid,Purpose::ErrorLimit,.005));
  for(auto& point:physical.front())point.z=.001;
  auto legacy=GeometryAtlasBudget();const auto inside=geometry.BoundPhysicalSurface({face.id},physical,.01,legacy);
  REQUIRE(inside<=.01);

}

TEST_CASE("Numeric surface memo shares the admitted query quota without changing bounds", "[NativeSurfaceMemo3D][NativeSurfaceCache3D]") {
  CurvedAtlasFixture fixture;const auto& curves=fixture.geometry->Curves();
  std::map<Id,double> errors;for(const auto& face:fixture.facets)errors.emplace(face.id,1e-12);
  auto definition=std::make_shared<SU2Native3D::PlanarReference>(fixture.facets);
  const size_t quota=size_t(64)<<20;
  MappedFacetReference bounded(definition,errors,29,SIZE_MAX,false,curves,quota);
  MappedFacetReference uncached(definition,errors,29,SIZE_MAX,false,curves,0);
  const auto storage=bounded.GeometryStatsSnapshot();
  CHECK(storage.memo_limit>fixture.geometry->GeometryStatsSnapshot().memo_limit);
  CHECK(storage.prepared_limit+storage.memo_limit<quota);
  CHECK(quota-storage.prepared_limit-storage.memo_limit<4096);
  CHECK(bounded.ResidentBytes()==uncached.ResidentBytes()+quota);
  const auto& face=fixture.facets.front();
  const std::vector<std::array<SU2Native3D::Point,3>> physical{{{face.v[0].p,face.v[1].p,face.v[2].p}}};
  auto warm=GeometryAtlasBudget(),cold=GeometryAtlasBudget();
  const auto bound=bounded.BoundPhysicalSurface({face.id},physical,.01,warm);
  CHECK(bound==uncached.BoundPhysicalSurface({face.id},physical,.01,cold));
  auto repeated=GeometryAtlasBudget();CHECK(bounded.BoundPhysicalSurface({face.id},physical,.01,repeated)==bound);
  CHECK(bounded.GeometryStatsSnapshot().memo_bytes<=storage.memo_limit);
  const auto resolutions=bounded.GeometryStatsSnapshot().facet_resolutions;
  CHECK(resolutions==1);
  CHECK(bounded.GeometryStatsSnapshot(true).facet_resolutions==resolutions);
  CHECK(bounded.GeometryStatsSnapshot().facet_resolutions==resolutions);
}

TEST_CASE("x87 adjacent stepping matches nextafter across zero subnormal and exp1 boundaries", "[NativeAffineAdjacent]") {
  using SU2NativeGeometry::detail::Adjacent;
  const long double denorm = std::numeric_limits<long double>::denorm_min();
  const long double min_normal = std::numeric_limits<long double>::min();
  const long double max_subnormal = std::nextafter(min_normal, 0.0L);
  const long double exp1_max = std::nextafter(2*min_normal, 0.0L);
  const long double one = 1.0L;
  const long double top_fast_boundary = std::ldexp(1.L, std::numeric_limits<long double>::max_exponent-1);
  const long double below_top_fast_boundary = std::nextafter(top_fast_boundary, 0.0L);
  const long double finite_below_overflow = std::nextafter(std::numeric_limits<long double>::max(), 0.0L);
  const std::vector<long double> values{
    0.0L, -0.0L, denorm, -denorm,
    max_subnormal, -max_subnormal,
    min_normal, -min_normal, std::nextafter(min_normal, INFINITY), -std::nextafter(min_normal, INFINITY),
    exp1_max, -exp1_max, 2*min_normal, -2*min_normal,
    one, -one, std::nextafter(one, 0.0L), std::nextafter(one, INFINITY),
    top_fast_boundary, -top_fast_boundary, below_top_fast_boundary, -below_top_fast_boundary,
    finite_below_overflow, -finite_below_overflow,
    std::numeric_limits<long double>::max(), -std::numeric_limits<long double>::max(),
    INFINITY, -INFINITY, std::numeric_limits<long double>::quiet_NaN()
  };
  auto same = [](long double a, long double b) {
#if defined(__x86_64__) && defined(__LDBL_MANT_DIG__) && __LDBL_MANT_DIG__ == 64 && \
    defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return std::memcmp(&a, &b, 10) == 0;
#else
    return a == b && (a != 0 || std::signbit(a) == std::signbit(b));
#endif
  };
  for (long double x : values) for (bool upward : {false, true}) {
    const auto expected = std::nextafter(x, upward ? INFINITY : -INFINITY);
    const auto actual = Adjacent(x, upward);
    if (std::isnan(expected)) CHECK(std::isnan(actual));
    else CHECK(same(actual, expected));
  }
#if defined(__x86_64__) && defined(__LDBL_MANT_DIG__) && __LDBL_MANT_DIG__ == 64
  // Exercise sign, underflow and exponent-boundary transitions.
  CHECK(Adjacent(0.0L, true) == denorm);
  CHECK(Adjacent(0.0L, false) == -denorm);
  CHECK(Adjacent(-0.0L, true) == denorm);
  CHECK(Adjacent(-0.0L, false) == -denorm);
  CHECK(Adjacent(denorm, false) == 0.0L);
  CHECK(same(Adjacent(-denorm, true),std::nextafter(-denorm,INFINITY)));
  CHECK(Adjacent(max_subnormal, true) == min_normal);
  CHECK(Adjacent(-max_subnormal, false) == -min_normal);
  CHECK(Adjacent(min_normal, false) == max_subnormal);
  CHECK(Adjacent(-min_normal, true) == -max_subnormal);
  CHECK(Adjacent(exp1_max, true) == 2*min_normal);
  CHECK(Adjacent(-exp1_max, false) == -2*min_normal);
#endif
}
namespace {
using namespace SU2Native3D;
using namespace SU2NativeGeometry;
constexpr int D9DiagnosticSeconds = 540;
constexpr size_t D9WorkLimit = size_t(1) << 24;
constexpr size_t D9WorkspaceLimit = size_t(8) << 30;
constexpr size_t D9HeldMemoryLimit = size_t(12) << 30;
constexpr size_t D9IntegerLimit = 4096;
using D9Clock = std::chrono::steady_clock;
using D9Deadline = D9Clock::time_point;
bool D9WithinTime(D9Deadline started) { return D9Clock::now() - started < std::chrono::seconds(D9DiagnosticSeconds); }
std::vector<char> D9ReadBytes(const std::string& path) {
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  if (!input) throw std::runtime_error("cannot open diagnostic input: " + path);
  const auto size = input.tellg();
  if (size <= 0) throw std::runtime_error("diagnostic input is empty: " + path);
  std::vector<char> bytes(static_cast<size_t>(size));
  input.seekg(0);
  input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  if (!input) throw std::runtime_error("cannot read diagnostic input: " + path);
  return bytes;
}
std::set<int> D9Markers(const char* text) {
  std::set<int> result;
  if (!text || !*text) return result;
  std::stringstream stream(text);
  std::string token;
  while (std::getline(stream, token, ',')) {
    size_t used = 0;
    const int marker = std::stoi(token, &used);
    if (used != token.size() || !result.insert(marker).second)
      throw std::invalid_argument("invalid or duplicate D9 wall marker");
  }
  return result;
}
bool D9Selected(const BoundaryParameterState& state, Id facet, const std::set<int>& markers) {
  return markers.empty() || markers.count(state.Authority()->Reference().Get(facet).marker) != 0;
}
std::string D9Csv(std::string value) {
  std::string result = "\"";
  for (char c : value) {
    if (c == '\"') result += '\"';
    result += c;
  }
  return result + '\"';
}
struct D9EdgeRow {
  Edge edge;
  std::set<Id> anchors;
  double score = 0;
  bool need = false;
  bool evaluated = false;
  Id side_a = 0;
  Id side_b = 0;
};
struct D9Inventory {
  std::map<Edge, D9EdgeRow> edges;
  std::map<Face, SurfaceFace> faces;
  std::set<Id> need_vertices;
  size_t valid_edges = 0;
  size_t unsupported_sides = 0;
  size_t unvisited_edges = 0;
};
struct D9FaceStats {
  size_t success = 0;
  size_t over_tolerance = 0;
  size_t current_demand_faces = 0;
  size_t query_errors = 0;
  size_t examined = 0;
  size_t attempted = 0;
  size_t visited = 0;
  size_t missing_points = 0;
  size_t direct = 0;
  size_t upper = 0;
  size_t mixed = 0;
  size_t work = 0;
  size_t peak = 0;
  size_t unvisited_deadline = 0;
};
struct D9ProjectionStats {
  size_t success = 0;
  size_t refusals = 0;
  size_t context_failures = 0;
  size_t bind_failures = 0;
  size_t work = 0;
  size_t peak = 0;
  size_t attempted = 0;
  size_t selected = 0;
  size_t unattempted_deadline = 0;
  double bind_seconds = 0;
  double context_seconds = 0;
};
struct D9Loaded {
  std::vector<char> bytes;
  ReferenceState reference;
  std::shared_ptr<BoundaryParameterState> parameters;
  std::shared_ptr<const MappedFacetReference> authority;
  std::shared_ptr<const PlanarReference> base;
  size_t held = 0;
  bool entity_geometry = false;
  double query_tolerance = 0;
};
D9Inventory D9BuildInventory(const BoundaryParameterState& parameters, const std::set<int>& markers) {
  D9Inventory inventory;
  for (const auto& row : parameters.Surface()) {
    const auto& face = row.second;
    if (!D9Selected(parameters, face.facet, markers)) continue;
    inventory.faces.emplace(row.first, face);
    for (unsigned k = 0; k < 3; ++k) {
      Edge edge{face.v[k], face.v[(k + 1) % 3]};
      std::sort(edge.begin(), edge.end());
      auto& entry = inventory.edges[edge];
      entry.edge = edge;
      entry.anchors.insert(face.facet);
    }
  }
  return inventory;
}
void D9CheckNeedScaling() {
  MappedFacetReference::SurfaceEvaluation surface;
  surface.normal = {0, 0, 1};
  surface.direction1 = {1, 0, 0};
  surface.direction2 = {0, 1, 0};
  surface.curvature1 = 8;
  surface.curvature2 = 0;
  CHECK(WallEndpointNeedScore(surface, {1, 0, 0}) == 1);
  CHECK(WallEndpointNeedScore(surface, {2, 0, 0}) == 4);
  CHECK(WallEndpointNeedScore(surface, {0, 0, 4}) == 1);
}
void D9EvaluateEdges(D9Inventory& inventory, const BoundaryParameterState& parameters,
                     const MappedFacetReference& authority, double tau, const std::function<bool()>& within_time,
                     std::set<Id>& needed, size_t& valid_edges, size_t& unsupported_sides, std::ofstream& csv) {
  csv << "edge_a,edge_b,score_max,tau,need_threshold,need,limiting_side_a,limiting_side_b,supported_sides_a,supported_"
         "sides_b,unsupported_sides_a,unsupported_sides_b\n";
  auto it = inventory.edges.begin();
  for (; it != inventory.edges.end(); ++it) {
    if (!within_time()) break;
    auto& entry = it->second;
    const auto* a = parameters.Find(entry.edge[0]);
    const auto* b = parameters.Find(entry.edge[1]);
    if (!a || !b) continue;
    const Point chord{b->node.p.x - a->node.p.x, b->node.p.y - a->node.p.y, b->node.p.z - a->node.p.z};
    const double length = std::hypot(chord.x, chord.y, chord.z);
    if (!(length > 0 && std::isfinite(length))) continue;
    std::set<Id> supports_a, supports_b;
    authority.ForFacets(a->binding, [&](Id side) { supports_a.insert(side); });
    authority.ForFacets(b->binding, [&](Id side) { supports_b.insert(side); });
    const auto score_a = ScoreWallEndpoint(supports_a, entry.anchors, parameters, a->binding, chord);
    const auto score_b = ScoreWallEndpoint(supports_b, entry.anchors, parameters, b->binding, chord);
    entry.score = std::max(score_a.score, score_b.score);
    entry.side_a = score_a.limiting_side;
    entry.side_b = score_b.limiting_side;
    entry.evaluated = score_a.supported > 0 && score_b.supported > 0 &&
                      score_a.unsupported == 0 && score_b.unsupported == 0;
    unsupported_sides += score_a.unsupported + score_b.unsupported;
    if (entry.evaluated) ++valid_edges;
    entry.need = EstimateSaysNeed({entry.evaluated, entry.score}, tau);
    if (entry.need) {
      needed.insert(entry.edge[0]);
      needed.insert(entry.edge[1]);
    }
    csv << entry.edge[0] << ',' << entry.edge[1] << ',' << std::setprecision(17) << entry.score << ',' << tau << ','
        << 3 * tau / 4 << ',' << (entry.need ? 1 : 0) << ',' << entry.side_a << ',' << entry.side_b << ','
        << score_a.supported << ',' << score_b.supported << ',' << score_a.unsupported << ',' << score_b.unsupported
        << '\n';
  }
  inventory.unvisited_edges = std::distance(it, inventory.edges.end());
}
bool D9FaceHasNeed(const SurfaceFace& face, const std::map<Edge, D9EdgeRow>& edges) {
  for (unsigned k = 0; k < 3; ++k) {
    Edge edge{face.v[k], face.v[(k + 1) % 3]};
    std::sort(edge.begin(), edge.end());
    const auto found = edges.find(edge);
    if (found != edges.end() && found->second.need) return true;
  }
  return false;
}
struct D9FaceResult {
  std::string status;
  double value = std::numeric_limits<double>::quiet_NaN();
  double seconds = 0;
  size_t work = 0;
  size_t peak = 0;
  bool attempted = false;
};
D9FaceResult D9ClassifyFace(const SurfaceFace& face, const std::array<Point, 3>& triangle, const PlanarReference& base,
                            const MappedFacetReference& authority, bool entity_geometry, double query_tolerance,
                            size_t held, const std::function<bool()>& within_time) {
  D9FaceResult result;
  result.status = "unsupported_non_entity_geometry";
  if (!entity_geometry) return result;
  AtlasBudget budget = GeometryAtlasBudget();
  budget.maximum_work = D9WorkLimit;
  budget.maximum_bytes = D9WorkspaceLimit;
  budget.maximum_integer_bits = D9IntegerLimit;
  budget.caller_bytes = held;
  budget.within_time = within_time;
  auto scoped = base.WithAtlasReservation(budget);
  const auto started = D9Clock::now();
  try {
    if (!scoped) throw std::invalid_argument("WithAtlasReservation returned no classifier context.");
    result.attempted = true;
    result.value = scoped->SurfaceDeviation(face.facet, triangle, SurfaceQueryNeed::Classify(), false);
    result.status = result.value <= query_tolerance ? "certified_within_tolerance" : "not_certified_within_tolerance";
  } catch (const std::exception& error) {
    result.status = std::string("exception:") + error.what();
  }
  result.seconds = std::chrono::duration<double>(D9Clock::now() - started).count();
  result.work = budget.work;
  result.peak = budget.peak_bytes;
  return result;
}
void D9WriteFaceRow(std::ofstream& csv, const Face& key, const SurfaceFace& face, int marker, bool incident_need,
                    bool entity_geometry, const D9FaceResult& result, const MappedFacetReference::GeometryStats& before,
                    const MappedFacetReference::GeometryStats& after, double magnitude, double magnitude_seconds,
                    size_t magnitude_work) {
  csv << D9Csv(std::to_string(key[0]) + ":" + std::to_string(key[1]) + ":" + std::to_string(key[2])) << ','
      << face.facet << ',' << marker << ',' << face.v[0] << ',' << face.v[1] << ',' << face.v[2] << ','
      << (incident_need ? 1 : 0) << ',' << (entity_geometry ? 1 : 0) << ',' << D9Csv(result.status) << ','
      << std::setprecision(17) << result.value << ',' << result.seconds << ',' << result.work << ','
      << after.direct_calls - before.direct_calls << ',' << after.direct_exceptions - before.direct_exceptions << ','
      << after.upper_calls - before.upper_calls << ',' << after.upper_refusals - before.upper_refusals << ','
      << after.classification_calls - before.classification_calls << ','
      << after.classification_work - before.classification_work << ',' << after.upper_work - before.upper_work << ','
      << after.direct_seconds - before.direct_seconds << ',' << after.upper_seconds - before.upper_seconds << ','
      << magnitude << ',' << magnitude_seconds << ',' << magnitude_work << ','
      << D9Csv(result.status.rfind("exception:", 0) == 0 ? result.status.substr(10) : "") << '\n';
}
void D9MeasureFaces(const D9Loaded& loaded, const D9Inventory& inventory, const std::function<bool()>& within_time,
                    D9FaceStats& stats, std::ofstream& csv) {
  csv << "face_key,facet,marker,v0,v1,v2,geometry_need_incident,classify_supported,classify_status,classify_value,"
         "classify_seconds,classify_work,direct_calls,direct_exceptions,upper_calls,upper_refusals,classification_"
         "calls,classification_work,upper_work,direct_seconds,union_seconds,magnitude_value,magnitude_seconds,"
         "magnitude_work,error\n";
  stats.current_demand_faces = std::count_if(inventory.faces.begin(), inventory.faces.end(),
      [&](const auto& row) { return D9FaceHasNeed(row.second, inventory.edges); });
  for (const auto& row : inventory.faces) {
    if (!within_time()) break;
    ++stats.visited;
    const auto& face = row.second;
    const Id facet = face.facet;
    std::array<Point, 3> triangle;
    bool points_ok = true;
    for (unsigned k = 0; k < 3; ++k) {
      const auto* point = loaded.parameters->Find(face.v[k]);
      if (!point) {
        points_ok = false;
        break;
      }
      triangle[k] = point->node.p;
    }
    if (!points_ok) {
      ++stats.missing_points;
      continue;
    }
    const bool incident_need = D9FaceHasNeed(face, inventory.edges);
    const auto before = loaded.authority->GeometryStatsSnapshot(false);
    const auto result = D9ClassifyFace(face, triangle, *loaded.base, *loaded.authority, loaded.entity_geometry,
                                       loaded.query_tolerance, loaded.held, within_time);
    if (result.attempted) ++stats.attempted;
    stats.work += result.work;
    stats.peak = std::max(stats.peak, result.peak);
    const auto after = loaded.authority->GeometryStatsSnapshot(false);
    const auto direct = after.direct_calls - before.direct_calls;
    const auto upper = after.upper_calls - before.upper_calls;
    if (direct) ++stats.direct;
    if (upper) ++stats.upper;
    if (direct && upper) ++stats.mixed;
    double magnitude = std::numeric_limits<double>::quiet_NaN();
    double magnitude_seconds = 0;
    size_t magnitude_work = 0;
    if (incident_need && loaded.entity_geometry && std::isfinite(result.value) &&
        result.value > loaded.query_tolerance) {
      ++stats.over_tolerance;
      ++stats.examined;
      AtlasBudget budget = GeometryAtlasBudget();
      budget.maximum_work = D9WorkLimit;
      budget.maximum_bytes = D9WorkspaceLimit;
      budget.maximum_integer_bits = D9IntegerLimit;
      budget.caller_bytes = loaded.held;
      budget.within_time = within_time;
      auto scoped = loaded.base->WithAtlasReservation(budget);
      const size_t before_work = budget.work;
      const auto started = D9Clock::now();
      try {
        magnitude = scoped->SurfaceDeviation(facet, triangle, SurfaceQueryNeed::Magnitude(), false);
      } catch (const std::exception&) {
        ++stats.query_errors;
      }
      magnitude_seconds = std::chrono::duration<double>(D9Clock::now() - started).count();
      magnitude_work = budget.work - before_work;
      stats.work += budget.work;
    } else if (incident_need && result.status.rfind("exception:", 0) == 0) {
      ++stats.query_errors;
    } else if (incident_need && loaded.entity_geometry && std::isfinite(result.value) &&
               result.value <= loaded.query_tolerance) {
      ++stats.success;
      ++stats.examined;
    }
    const int marker = loaded.authority->Reference().Get(facet).marker;
    D9WriteFaceRow(csv, row.first, face, marker, incident_need, loaded.entity_geometry, result, before, after,
                   magnitude, magnitude_seconds, magnitude_work);
  }
  stats.unvisited_deadline = inventory.faces.size() - stats.visited;
}
struct D9ProjectionContext {
  std::vector<char> bytes;
  ReferenceState reference;
  std::shared_ptr<BoundaryParameterState> parameters;
  std::shared_ptr<const PlanarReference> base;
  size_t held = 0;
};
size_t D9HeldReferenceBytes(const ReferenceState& reference,
                           const std::shared_ptr<BoundaryParameterState>& parameters,
                           const std::vector<char>& raw, const PlanarReference& view) {
  const auto extra_parameters = parameters.get() == reference.original->Parameters() ? 0 : parameters->ResidentBytes();
  // ReferenceStorageBytes already owns the accepted parameter state, authority and its reserved query storage.
  return transfer_memory::Add(ReferenceStorageBytes(reference), extra_parameters,
                             transfer_memory::Bytes(raw), view.ParameterOverlayBytes());
}
D9ProjectionContext D9MakeProjectionContext(const D9Loaded& loaded, const char* parameter_path) {
  D9ProjectionContext result;
  result.bytes = loaded.bytes;
  result.reference = DecodeReference(std::string(result.bytes.begin(), result.bytes.end()), D9HeldMemoryLimit);
  if (!result.reference.original) throw std::runtime_error("projection reference has no original state");
  if (parameter_path) {
    const auto authority = result.reference.original->Parameters()->Authority();
    const auto payload = D9ReadBytes(parameter_path);
    result.parameters = BoundaryParameterState::FromPayload(authority, payload, D9HeldMemoryLimit,
                                                            result.reference.original->ResidentBytes());
  } else {
    result.parameters = std::make_shared<BoundaryParameterState>(*result.reference.original->Parameters());
  }
  if (result.parameters->Snapshot() != loaded.parameters->Snapshot())
    throw std::runtime_error("fresh projection state differs from measured state");
  result.base = result.reference.original->WithParameterState(result.parameters);
  result.held = transfer_memory::Add(loaded.held,
      D9HeldReferenceBytes(result.reference, result.parameters, result.bytes, *result.base));
  if (result.held > D9HeldMemoryLimit) throw std::runtime_error("projection held memory model exceeded");
  return result;
}
size_t D9OverlayBytes(const Patch& overlay) {
  return transfer_memory::Add(
      transfer_memory::Bytes(overlay.surface),
      transfer_memory::Mul(overlay.parameters.size(), sizeof(BoundaryPoints::value_type) + 3 * sizeof(void*)));
}
Patch D9ProjectionOverlay(const Edge& edge, const D9Inventory& inventory, const BoundaryParameterState& parameters,
                          std::set<Id>& incident) {
  Patch overlay;
  for (const auto& row : inventory.faces) {
    const auto& face = row.second;
    bool has_a = false;
    bool has_b = false;
    for (Id id : face.v) {
      has_a = has_a || id == edge[0];
      has_b = has_b || id == edge[1];
    }
    if (!has_a || !has_b) continue;
    incident.insert(face.facet);
    overlay.surface.push_back(face);
    for (Id id : face.v) {
      const auto* point = parameters.Find(id);
      if (point) overlay.parameters.emplace(id, *point);
    }
  }
  return overlay;
}
Node D9MidpointNode(const Edge& edge, const BoundaryParameterState& parameters, Id id) {
  const auto* a = parameters.Find(edge[0]);
  const auto* b = parameters.Find(edge[1]);
  if (!a || !b) throw std::runtime_error("need-edge endpoint missing from parameter state");
  const Point midpoint{double(((long double)a->node.p.x + b->node.p.x) / 2),
                       double(((long double)a->node.p.y + b->node.p.y) / 2),
                       double(((long double)a->node.p.z + b->node.p.z) / 2)};
  return Node{id, midpoint};
}
void D9MeasureProjection(const Edge& edge, const D9ProjectionContext& context, const D9Inventory& inventory,
                         Id& next_id, const std::function<bool()>& within_time, D9ProjectionStats& stats,
                         std::ofstream& csv) {
  if (!within_time()) return;
  std::set<Id> incident;
  const auto overlay = D9ProjectionOverlay(edge, inventory, *context.parameters, incident);
  if (!within_time()) return;
  if (incident.empty() || next_id == std::numeric_limits<Id>::max()) return;
  AtlasBudget budget = GeometryAtlasBudget();
  budget.maximum_work = D9WorkLimit;
  budget.maximum_bytes = D9WorkspaceLimit;
  budget.maximum_integer_bits = D9IntegerLimit;
  budget.caller_bytes = transfer_memory::Add(context.held, D9OverlayBytes(overlay));
  budget.within_time = within_time;
  const auto setup_start = D9Clock::now();
  const size_t setup_work_before = budget.work;
  std::unique_ptr<PlanarReference> private_view;
  std::string error;
  bool success = false;
  Node projected;
  try {
    projected = D9MidpointNode(edge, *context.parameters, next_id++);
    private_view = context.base->PrivateParameters(overlay, &budget);
    if (!private_view) throw std::invalid_argument("PrivateParameters returned no projection context.");
  } catch (const std::exception& failure) {
    error = failure.what();
  }
  const double setup_seconds = std::chrono::duration<double>(D9Clock::now() - setup_start).count();
  const size_t setup_work = budget.work - setup_work_before;
  stats.context_seconds += setup_seconds;
  double bind_seconds = 0;
  size_t bind_work = 0;
  if (private_view) {
    const auto bind_start = D9Clock::now();
    const size_t bind_work_before = budget.work;
    try {
      projected = private_view->BindNewPoint(projected, incident, &edge);
      success = true;
    } catch (const std::exception& failure) {
      error = failure.what();
      ++stats.bind_failures;
    }
    bind_seconds = std::chrono::duration<double>(D9Clock::now() - bind_start).count();
    bind_work = budget.work - bind_work_before;
    stats.bind_seconds += bind_seconds;
  } else {
    ++stats.context_failures;
  }
  if (success)
    ++stats.success;
  else
    ++stats.refusals;
  ++stats.attempted;
  stats.work += budget.work;
  stats.peak = std::max(stats.peak, budget.peak_bytes);
  csv << edge[0] << ',' << edge[1] << ',' << incident.size() << ',' << std::setprecision(17) << setup_seconds << ','
      << setup_work << ',' << bind_seconds << ',' << bind_work << ',' << (success ? 1 : 0) << ',' << projected.p.x
      << ',' << projected.p.y << ',' << projected.p.z << ',' << budget.peak_bytes << ',' << D9Csv(error) << '\n';
}
void D9MeasureProjections(const D9Loaded& loaded, const char* parameter_path, const D9Inventory& inventory,
                          const std::function<bool()>& within_time, D9ProjectionStats& stats, std::ofstream& csv) {
  const auto context = D9MakeProjectionContext(loaded, parameter_path);
  Id next_id = 0;
  for (const auto& row : loaded.parameters->Records()) {
    if (row.first >= next_id) next_id = row.first == std::numeric_limits<Id>::max() ? row.first : row.first + 1;
  }
  for (const auto& row : inventory.edges) {
    if (!row.second.need) continue;
    if (!within_time()) break;
    D9MeasureProjection(row.first, context, inventory, next_id, within_time, stats, csv);
    if (stats.attempted || !within_time()) break;
  }
  if (!within_time()) stats.unattempted_deadline = stats.selected - stats.attempted;
}
void D9WriteSummary(std::ofstream& summary, const D9Loaded& loaded, const char* reference_path,
                    const char* parameter_path, const char* marker_text, const D9Inventory& inventory,
                    const std::set<Id>& needed, size_t valid_edges, size_t unsupported_sides, const D9FaceStats& faces,
                    const D9ProjectionStats& projections, double tau) {
  summary << std::setprecision(17)
          << "{\"schema\":\"d9_geometry_measurement_v1\",\"status\":\"observed\",\"reference\":"
          << std::quoted(reference_path)
          << ",\"parameter_payload\":" << (parameter_path ? std::string("\"") + parameter_path + "\"" : "null")
          << ",\"marker_filter\":" << std::quoted(marker_text ? marker_text : "")
          << ",\"entity_geometry\":" << (loaded.entity_geometry ? "true" : "false")
          << ",\"query_tolerance\":" << loaded.query_tolerance
          << ",\"geometry_tolerance_matches_M1_tau\":" << (loaded.query_tolerance == tau ? "true" : "false")
          << ",\"M1\":{\"tau\":" << tau << ",\"edge_need_threshold\":" << 3 * tau / 4
          << ",\"unique_selected_edges\":" << inventory.edges.size() << ",\"geometry_need_edges\":"
          << std::count_if(inventory.edges.begin(), inventory.edges.end(),
                           [](const auto& row) { return row.second.need; })
          << ",\"need_vertices\":" << needed.size() << ",\"first_pass_midpoint_candidates\":"
          << std::count_if(inventory.edges.begin(), inventory.edges.end(),
                           [](const auto& row) { return row.second.need; })
          << ",\"edges_with_valid_support_at_both_endpoints\":" << valid_edges
          << ",\"unvisited_edges_at_deadline\":" << inventory.unvisited_edges
          << ",\"unsupported_endpoint_side_evaluations\":" << unsupported_sides
          << ",\"complete_edge_coverage\":" << (valid_edges == inventory.edges.size() ? "true" : "false")
          << ",\"scope\":\"geometry-only endpoint need; each endpoint uses its own supported frame(s), max across "
             "feature-join sides; midpoint candidates are not completed S1 point count\"}"
          << ",\"M3\":{\"selected_faces\":" << inventory.faces.size() << ",\"direct_path_faces\":" << faces.direct
          << ",\"union_path_faces\":" << faces.upper << ",\"mixed_path_faces\":" << faces.mixed
          << ",\"classify_supported\":" << (loaded.entity_geometry ? "true" : "false")
          << ",\"work_limit_per_face\":" << D9WorkLimit << ",\"workspace_limit_bytes_per_face\":" << D9WorkspaceLimit
          << ",\"aggregate_query_work\":" << faces.work << ",\"faces_visited\":" << faces.visited
          << ",\"faces_attempted\":" << faces.attempted << ",\"faces_missing_input_points\":" << faces.missing_points
          << ",\"faces_unvisited_at_deadline\":" << faces.unvisited_deadline << ",\"complete_classify_census\":"
          << (loaded.entity_geometry && faces.attempted == inventory.faces.size() ? "true" : "false")
          << ",\"held_memory_model_bytes\":" << D9HeldMemoryLimit << ",\"maximum_query_peak_bytes\":" << faces.peak
          << ",\"time_limit_seconds\":" << D9DiagnosticSeconds << "}"
          << ",\"current_demand_face_proof_addendum\":{\"faces\":" << faces.current_demand_faces
          << ",\"classify_success_within_tolerance\":" << faces.success
          << ",\"classify_failures_over_tolerance\":" << faces.over_tolerance
          << ",\"query_errors\":" << faces.query_errors << ",\"examined\":" << faces.examined
          << ",\"scope\":\"additional proof on old faces incident to current geometry-demand edges; not an S1 plan\"}"
          << ",\"M13\":{\"status\":\"unavailable_pending_qualified_S1_plan\",\"reason\":\"current-demand faces are old "
             "faces and do not identify planned new faces\"}"
          << ",\"M5\":{\"selected_need_edges\":" << projections.selected << ",\"attempted\":" << projections.attempted
          << ",\"successful_bind_new_point\":" << projections.success
          << ",\"refused_or_unavailable\":" << projections.refusals
          << ",\"context_failures\":" << projections.context_failures
          << ",\"bind_new_point_failures\":" << projections.bind_failures
          << ",\"need_edges_unattempted_at_deadline\":" << projections.unattempted_deadline
          << ",\"projection_seconds\":" << projections.bind_seconds
          << ",\"private_context_seconds\":" << projections.context_seconds
          << ",\"aggregate_work\":" << projections.work << ",\"maximum_projection_peak_bytes\":" << projections.peak
          << ",\"work_limit_per_edge\":" << D9WorkLimit << ",\"workspace_limit_bytes_per_edge\":" << D9WorkspaceLimit
          << ",\"held_memory_model_bytes\":" << D9HeldMemoryLimit
          << ",\"complete_need_edge_census\":" << (projections.attempted == projections.selected ? "true" : "false")
          << ",\"fresh_cache_context\":true,\"scope\":\"one first-demand-edge sample of BindNewPoint; private-context setup "
             "reported separately; not an all-edge projection census\"}"
          << ",\"full_composed_target_loaded\":false,\"budgets\":{\"held_memory_model_bytes\":" << D9HeldMemoryLimit
          << ",\"workspace_bytes_per_operation\":" << D9WorkspaceLimit << ",\"work_per_operation\":" << D9WorkLimit
          << ",\"within_time_deadline_seconds\":" << D9DiagnosticSeconds << ",\"integer_bit_limit\":" << D9IntegerLimit
          << "},\"output_files\":[\"d9_geometry_edges.csv\",\"d9_geometry_faces.csv\",\"d9_geometry_projections.csv\"]"
          << ",\"production_workflow_launched\":false}\n";
}
}  // namespace
TEST_CASE("D9 geometry need and exact wall proof measurements", "[.][NativeD9Geometry]") {
  D9CheckNeedScaling();
  const double tau = 1e-4;  // Established M1 fixture input, independent of serialized entity mode.
  World world;
  REQUIRE(world.size == 1);
  const char* reference_path = std::getenv("SU2_D9_REFERENCE");
  REQUIRE(reference_path);
  const char* parameter_path = std::getenv("SU2_D9_PARAMETERS");
  const char* marker_text = std::getenv("SU2_D9_WALL_MARKERS");
  const auto markers = D9Markers(marker_text);
  const auto started = D9Clock::now();
  const auto within_time = [started]() { return D9WithinTime(started); };
  D9Loaded loaded;
  loaded.bytes = D9ReadBytes(reference_path);
  loaded.reference = DecodeReference(std::string(loaded.bytes.begin(), loaded.bytes.end()), D9HeldMemoryLimit);
  REQUIRE(loaded.reference.original);
  std::ofstream summary("d9_geometry_summary.json");
  REQUIRE(bool(summary));
  if (parameter_path) {
    const auto* initial = loaded.reference.original->Parameters();
    const auto authority = initial ? initial->Authority() : std::shared_ptr<const MappedFacetReference>{};
    if (!authority) {
      summary << "{\"schema\":\"d9_geometry_measurement_v1\",\"status\":\"unsupported_reference_has_no_geometry_"
                 "authority\",\"production_workflow_launched\":false}\n";
      return;
    }
    const auto payload = D9ReadBytes(parameter_path);
    loaded.parameters = BoundaryParameterState::FromPayload(authority, payload, D9HeldMemoryLimit,
                                                            loaded.reference.original->ResidentBytes());
  } else if (loaded.reference.original->Parameters()) {
    loaded.parameters = std::make_shared<BoundaryParameterState>(*loaded.reference.original->Parameters());
  }
  if (!loaded.parameters) {
    summary << "{\"schema\":\"d9_geometry_measurement_v1\",\"status\":\"unsupported_missing_parameter_state\","
               "\"production_workflow_launched\":false}\n";
    return;
  }
  loaded.authority = loaded.parameters->Authority();
  REQUIRE(loaded.authority);
  loaded.entity_geometry = loaded.parameters->EntityGeometry();
  loaded.query_tolerance = loaded.parameters->GeometryTolerance();
  loaded.base = loaded.reference.original->WithParameterState(loaded.parameters);
  loaded.held = D9HeldReferenceBytes(loaded.reference, loaded.parameters, loaded.bytes, *loaded.base);
  REQUIRE(loaded.held <= D9HeldMemoryLimit);
  auto inventory = D9BuildInventory(*loaded.parameters, markers);
  std::ofstream edge_csv("d9_geometry_edges.csv");
  std::ofstream face_csv("d9_geometry_faces.csv");
  std::ofstream projection_csv("d9_geometry_projections.csv");
  REQUIRE(bool(edge_csv));
  REQUIRE(bool(face_csv));
  REQUIRE(bool(projection_csv));
  projection_csv << "edge_a,edge_b,incident_facets,context_seconds,context_work,bind_seconds,bind_work,success,projected_x,"
                    "projected_y,projected_z,peak_bytes,error\n";
  std::set<Id> needed;
  size_t valid_edges = 0;
  size_t unsupported_sides = 0;
  D9EvaluateEdges(inventory, *loaded.parameters, *loaded.authority, tau, within_time, needed, valid_edges, unsupported_sides,
                  edge_csv);
  D9ProjectionStats projection_stats;
  projection_stats.selected =
      std::count_if(inventory.edges.begin(), inventory.edges.end(), [](const auto& row) { return row.second.need; });
  if (within_time())
    D9MeasureProjections(loaded, parameter_path, inventory, within_time, projection_stats, projection_csv);
  else
    projection_stats.unattempted_deadline = projection_stats.selected;
  D9FaceStats face_stats;
  D9MeasureFaces(loaded, inventory, within_time, face_stats, face_csv);
  D9WriteSummary(summary, loaded, reference_path, parameter_path, marker_text, inventory, needed, valid_edges,
                 unsupported_sides, face_stats, projection_stats, tau);
  REQUIRE(bool(edge_csv));
  REQUIRE(bool(face_csv));
  REQUIRE(bool(projection_csv));
  REQUIRE(bool(summary));
}

TEST_CASE("Wall geometry law is planar, symmetric and rejects absent matching support", "[NativeWallGeometryLaw3D]") {
  using namespace SU2Native3D;
  const auto facets = ComponentCube(false);
  auto base = std::make_shared<PlanarReference>(facets);
  std::map<Id, double> errors;
  for (const auto& facet : facets) errors.emplace(facet.id, 1e-12);
  auto geometry = std::make_shared<MappedFacetReference>(base, errors, 7, SIZE_MAX, true);
  auto state = ComponentState(geometry, facets);
  const auto a = facets[0].v[0], b = facets[0].v[1];
  const auto forward = EstimateWallEdge(*state, a, b, facets[0].id);
  const auto reverse = EstimateWallEdge(*state, b, a, facets[0].id);
  REQUIRE(forward.supported);
  REQUIRE(reverse.supported);
  CHECK(forward.value == 0);
  CHECK(reverse.value == forward.value);
  CHECK_FALSE(EstimateSaysNeed(forward, 1e-4));
  CHECK_FALSE(EstimateWallEdge(*state, a, b, facets[2].id).supported);
  auto missing = a;
  missing.id = 9999;
  CHECK_FALSE(EstimateWallEdge(*state, missing, b, facets[0].id).supported);
  CHECK(EstimateSaysNeed({true, 1}, 1));
  CHECK_FALSE(EstimateSaysNeed({false, 1}, 1));
  CHECK_FALSE(EstimateSaysNeed({true, .75}, 1));
}

#include "fixtures/native_lane_census3d_tests.inc"

#include "fixtures/native_requirements3d_tests.inc"

#include "fixtures/native_wall_diagnostics68_tests.inc"

#include "fixtures/native_m25_split_observation.inc"

#include "fixtures/native_wall_law_b2_tests.inc"

namespace {
constexpr double P1PublicTolerance = 1e-4;
constexpr double P1PublicLength = 1. / 32;
using P1PublicTriangle = std::array<Point, 3>;
const std::vector<Id> P1PublicSupport{0, 1};

struct P1PublicReference {
  std::vector<P1PublicTriangle> top;
  std::unique_ptr<MappedFacetReference> geometry;

  P1PublicReference() {
    using namespace SU2Native3D;
    constexpr double length = P1PublicLength;
    const Node a{0, {0, 0, 0}}, b{1, {0, length, 0}};
    const Node left{2, {-length, length / 2, 0}}, right{3, {length, length / 2, 0}};
    const Node below{4, {0, length / 2, -length}};
    const std::vector<Facet> facets{
        {0, 0, {a, b, left}}, {1, 0, {b, a, right}},
        {2, 0, {left, b, below}}, {3, 0, {a, left, below}},
        {4, 0, {right, a, below}}, {5, 0, {b, right, below}}};
    constexpr unsigned powers[10][3] = {
        {3, 0, 0}, {0, 3, 0}, {0, 0, 3}, {2, 1, 0}, {1, 2, 0},
        {0, 2, 1}, {0, 1, 2}, {1, 0, 2}, {2, 0, 1}, {1, 1, 1}};
    MappedFacetReference::CurvedNets controls;
    std::map<Id, double> errors;
    for (const auto& facet : facets) {
      if (facet.id < 2) top.push_back({facet.v[0].p, facet.v[1].p, facet.v[2].p});
      errors.emplace(facet.id, 1e-12);
      auto& net = controls[facet.id];
      for (unsigned q = 0; q < net.size(); ++q) {
        Point weighted{0, 0, 0};
        for (unsigned k = 0; k < 3; ++k) {
          weighted.x += powers[q][k] * facet.v[k].p.x;
          weighted.y += powers[q][k] * facet.v[k].p.y;
          weighted.z += powers[q][k] * facet.v[k].p.z;
        }
        net[q] = {weighted.x / 3, weighted.y / 3, weighted.z / 3};
      }
    }
    // Perturb only the interior control, so the finer patch keeps the flat shared seam.
    controls[1][9].z = 1.5e-5;
    const size_t quota = facets.size() * (size_t(1) << 16);
    geometry.reset(new MappedFacetReference(std::make_shared<PlanarReference>(facets),
                                            errors, 1, SIZE_MAX, false, controls, quota));
  }
};

double P1PublicUpper(const char* name, const P1PublicTriangle& face,
                     MappedFacetReference::SurfaceBoundPurpose purpose) {
  P1PublicReference reference;
  auto budget = GeometryAtlasBudget();
  std::fprintf(stderr, "FP2_P1_PUBLIC BEGIN case=%s\n", name);
  const double bound = reference.geometry->BoundPhysicalSurface(
      P1PublicSupport, {face}, P1PublicTolerance, budget, purpose,
      purpose == MappedFacetReference::SurfaceBoundPurpose::ErrorLimit ? P1PublicTolerance : INFINITY);
  std::fprintf(stderr, "FP2_P1_PUBLIC END case=%s bound=%a\n", name, bound);
  CHECK(budget.caller_bytes == 0);
  REQUIRE(std::isfinite(bound));
  return bound;
}

void P1PublicEviction() {
  P1PublicReference reference;
  const auto& geometry = *reference.geometry;
  auto query = [&](const char* step, double tolerance) {
    if (step) std::fprintf(stderr, "FP2_P1_PUBLIC BEGIN case=%s\n", step);
    auto budget = GeometryAtlasBudget();
    const auto result = geometry.BoundSurfaceUnion(P1PublicSupport, reference.top, tolerance, budget);
    CHECK(budget.caller_bytes == 0);
    REQUIRE(result.within_tolerance);
    if (step) std::fprintf(stderr, "FP2_P1_PUBLIC END case=%s mesh=%a model=%a\n",
                           step, result.mesh_to_model, result.model_to_mesh);
    return result;
  };
  const auto first = query("cache_first", P1PublicTolerance);
  const auto stored = geometry.GeometryStatsSnapshot();
  REQUIRE(stored.scope_entries == 1);
  REQUIRE(stored.scope_builds == 1);
  const auto warm = query("cache_warm", P1PublicTolerance);
  const auto hit = geometry.GeometryStatsSnapshot();
  REQUIRE(hit.scope_hits == stored.scope_hits + 1);
  REQUIRE(hit.scope_builds == stored.scope_builds);
  CHECK(warm.mesh_to_model == first.mesh_to_model);
  CHECK(warm.model_to_mesh == first.model_to_mesh);

  // Competing exact tolerances create separate scopes in the same bounded pool.
  std::fprintf(stderr, "FP2_P1_PUBLIC BEGIN case=cache_competitors\n");
  for (unsigned i = 1; i <= 96; ++i) query(nullptr, P1PublicTolerance + i * 1e-10);
  const auto before = geometry.GeometryStatsSnapshot();
  std::fprintf(stderr, "FP2_P1_PUBLIC END case=cache_competitors evictions=%zu\n",
               before.evictions - hit.evictions);
  REQUIRE(before.evictions > hit.evictions);
  const auto rebuilt = query("cache_rebuilt", P1PublicTolerance);
  const auto after = geometry.GeometryStatsSnapshot();
  REQUIRE(after.scope_misses == before.scope_misses + 1);
  REQUIRE(after.scope_builds == before.scope_builds + 1);
  REQUIRE(after.scope_hits == before.scope_hits);
  CHECK(rebuilt.mesh_to_model == first.mesh_to_model);
  CHECK(rebuilt.model_to_mesh == first.model_to_mesh);
}
}

TEST_CASE("Conforming joined witness is exercised by public surface queries",
          "[.][NativeFP2P1ClosurePublic]") {
  using Purpose = MappedFacetReference::SurfaceBoundPurpose;
  constexpr double l = P1PublicLength;
  const double improved = P1PublicUpper("improvement", {{{-l/8, l/4, 0}, {l/8, l/4, 0}, {0, 3*l/4, 0}}},
                                        Purpose::Classification);
  CHECK(improved <= P1PublicTolerance);

  const auto complete = P1PublicUpper("lower_complete", {{{-l, 4*l, 0}, {l, -l, 0}, {l, 4*l, 0}}},
                                      Purpose::ErrorLimit);
  const auto cropped = P1PublicUpper("lower_cropped", {{{-l, 4*l, 0}, {l, 3*l/4, 0}, {l, 4*l, 0}}},
                                     Purpose::ErrorLimit);
  // The root samples are directly above the seam tip in the XY plane. Every model y is at most l.
  CHECK(complete > P1PublicTolerance);
  CHECK(complete <= 7*l/4);
  CHECK(cropped > complete);
  CHECK(cropped <= 35*l/16);
  P1PublicEviction();
}

#include "../../../Common/src/adaptation/CNativeConformingWitness.hpp"
#include <cstring>

namespace {
using P1Chord = witness::Chord;
using P1Chords = std::vector<P1Chord>;

constexpr double P1Resolution = 1.;
constexpr double P1Error = 1. / 64;
constexpr Point P1A{0, 0, 0}, P1B{1, 0, 0}, P1C{0, 1, 0}, P1D{.5, -2, 0}, P1M{.5, 0, 0};

P1Chords P1Soup(const std::vector<Point>& chain, Point apex = P1C, Point neighbor = P1D) {
  P1Chords chords{{{chain.front(), chain.back(), apex}, P1Error}};
  for (size_t i = 1; i < chain.size(); ++i)
    chords.push_back({{chain[i], chain[i - 1], neighbor}, P1Error / 2});
  return chords;
}

witness::Result P1Close(const P1Chords& chords) {
  auto budget = GeometryAtlasBudget();
  return witness::Close(chords, P1Resolution, budget);
}

bool P1SameBits(double a, double b) { return std::memcmp(&a, &b, sizeof(double)) == 0; }

void P1Expect(const witness::Result& result, const P1Chords& expected, const std::vector<size_t>& origin,
              const witness::Counters& counts) {
  REQUIRE(result.origin == origin);
  REQUIRE(result.chords.size() == expected.size());
  for (size_t i = 0; i < result.chords.size(); ++i) {
    CAPTURE(i);
    const auto& actual = result.chords[i];
    const auto& want = expected[i];
    for (size_t k = 0; k < 3; ++k) {
      CAPTURE(k);
      CHECK(P1SameBits(actual.points[k].x, want.points[k].x));
      CHECK(P1SameBits(actual.points[k].y, want.points[k].y));
      CHECK(P1SameBits(actual.points[k].z, want.points[k].z));
    }
    CHECK(P1SameBits(actual.error, want.error));
  }
  const auto& actual = result.counters;
  CHECK(actual.splits == counts.splits);
  CHECK(actual.children == counts.children);
  CHECK(actual.chain2 == counts.chain2);
  CHECK(actual.chain3 == counts.chain3);
  CHECK(actual.chain4 == counts.chain4);
  CHECK(actual.chain5_8 == counts.chain5_8);
  CHECK(actual.reject_long == counts.reject_long);
  CHECK(actual.reject_tie == counts.reject_tie);
  CHECK(actual.reject_fan_key == counts.reject_fan_key);
  CHECK(actual.reject_chain_key == counts.reject_chain_key);
  CHECK(actual.reject_not_finite == counts.reject_not_finite);
  CHECK(actual.reject_orientation == counts.reject_orientation);
  CHECK(actual.reject_projection == counts.reject_projection);
  CHECK(actual.cap == counts.cap);
}

std::vector<size_t> P1Originals(size_t size) {
  std::vector<size_t> origin;
  for (size_t i = 0; i < size; ++i) origin.push_back(i);
  return origin;
}

void P1ExpectUnchanged(const P1Chords& input, const witness::Counters& counts = {}) {
  P1Expect(P1Close(input), input, P1Originals(input.size()), counts);
}

void P2ExpectFan(const P1Chords& input, const std::vector<Point>& chain, Point apex = P1C,
                 double displacement = 0., size_t work = 0) {
  auto expected = input;
  auto origin = P1Originals(input.size());
  const size_t edges = chain.size() - 1;
  // Even collinear chain vertices have a positive outward-rounded norm enclosure.
  const double error = std::nextafter(P1Error + displacement, INFINITY);
  expected[0] = {{chain[0], chain[1], apex}, error};
  for (size_t i = 1; i < edges; ++i) {
    expected.push_back({{chain[i], chain[i + 1], apex}, error});
    origin.push_back(0);
  }
  witness::Counters counts{};
  counts.splits = 1;
  counts.children = edges;
  counts.chain2 = edges == 2;
  counts.chain3 = edges == 3;
  counts.chain4 = edges == 4;
  counts.chain5_8 = edges >= 5;
  auto budget = GeometryAtlasBudget();
  P1Expect(witness::Close(input, P1Resolution, budget), expected, origin, counts);
  if (work) CHECK(budget.work == work);
}

void P1ExpectFan(const std::vector<Point>& chain, Point apex = P1C, Point neighbor = P1D, double displacement = 0.) {
  P2ExpectFan(P1Soup(chain, apex, neighbor), chain, apex, displacement);
}

std::vector<Point> P1Eighths() {
  std::vector<Point> points;
  for (unsigned i = 0; i <= 8; ++i) points.push_back({i / 8., 0, 0});
  return points;
}

template <class CheckPoint>
void P1TriangleGrid(const std::array<Point, 3>& triangle, CheckPoint check) {
  constexpr unsigned side = 16;
  for (unsigned i = 0; i <= side; ++i) {
    for (unsigned j = 0; i + j <= side; ++j) {
      const double u = i / double(side), v = j / double(side), w = 1 - u - v;
      const auto& [a, b, c] = triangle;
      check(Point{w * a.x + u * b.x + v * c.x, w * a.y + u * b.y + v * c.y, w * a.z + u * b.z + v * c.z});
    }
  }
}

double P1ModelHeight(double x, double y) { return 4 * P1Error * x * (1 - x - y); }

/* The analytic graph and the child are both evaluated at the same (x,y).
 * Their vertical distance is an upper bound for Euclidean distance. */
bool P1CoveredFromAbove(Point model, const P1Chord& child) {
  const auto& [a, b, c] = child.points;
  const double denominator = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
  const double u = ((model.x - a.x) * (c.y - a.y) - (c.x - a.x) * (model.y - a.y)) / denominator;
  const double v = ((b.x - a.x) * (model.y - a.y) - (model.x - a.x) * (b.y - a.y)) / denominator;
  const double w = 1 - u - v;
  if (u < 0 || v < 0 || w < 0) return false;
  return std::abs(model.z - (w * a.z + u * b.z + v * c.z)) <= child.error;
}
}  // namespace

TEST_CASE("FP2-P2 direct witness closure preserves certificates and chord order", "[.][NativeFP2P1ClosureDirect]") {
  SECTION("Depth-one junction between two facets") {
    P1ExpectFan({P1A, P1M, P1B});
  }
  SECTION("Depth-one junction within the triangular domain of one facet") {
    P1ExpectFan({{1, 0, 0}, {.5, .5, 0}, {0, 1, 0}}, {0, 0, 0}, {1, 1, 0});
  }
  SECTION("Quartered edge without half-edge keys") {
    P1ExpectFan({P1A, {.25, 0, 0}, P1M, {.75, 0, 0}, P1B});
  }
  SECTION("Mixed half-edge and quarter-edge segments") {
    P1ExpectFan({P1A, P1M, {.75, 0, 0}, P1B});
  }
  SECTION("Two edges on one parent use the same original error") {
    const Point m{.5, 0, P1Error}, n{0, .5, P1Error}, left{-2, .5, 0};
    auto input = P1Soup({P1A, m, P1B});
    input.push_back({{n, P1C, left}, P1Error / 2});
    input.push_back({{P1A, n, left}, P1Error / 2});
    auto expected = input;
    const double error = std::nextafter(2 * P1Error, INFINITY);
    expected[0] = {{P1C, n, m}, error};
    expected.push_back({{m, P1B, P1C}, error});
    expected.push_back({{n, P1A, m}, error});
    witness::Counters counts{};
    counts.splits = counts.chain2 = 2;
    counts.children = 4;
    P1Expect(P1Close(input), expected, {0, 1, 2, 3, 4, 0, 0}, counts);
  }
  SECTION("Far false neighbor is excluded before any choice") {
    P1ExpectUnchanged(P1Soup({P1A, {.5, 0, .25}, P1B}));
  }
  SECTION("Near false neighbor increases the certified error by its offset") {
    P1ExpectFan({P1A, {.5, 0, P1Error}, P1B}, P1C, P1D, P1Error);
  }
  SECTION("Seven inner vertices give eight children") {
    P1ExpectFan(P1Eighths());
  }
  SECTION("Eight inner vertices reject the edge") {
    auto chain = P1Eighths();
    chain.insert(chain.begin() + 1, {1. / 16, 0, 0});
    witness::Counters counts{};
    counts.reject_long = 1;
    counts.reject_chain_key = 1;
    counts.reject_fan_key = 1;
    P1ExpectUnchanged(P1Soup(chain), counts);
  }
  SECTION("A fan edge already in the incidence table blocks closure") {
    auto input = P1Soup({P1A, P1M, P1B});
    input.push_back({{P1M, P1C, {9, 3, 0}}, P1Error / 2});
    witness::Counters counts{};
    counts.reject_fan_key = 1;
    P1ExpectUnchanged(input, counts);
  }
  SECTION("An inverted child blocks closure") {
    witness::Counters counts{};
    counts.reject_orientation = 1;
    counts.reject_chain_key = 2;
    P1ExpectUnchanged(P1Soup({P1A, {.5, 1. / 16, 0}, P1B}, {.5, 1. / 32, 0}), counts);
  }
  SECTION("A zero-area child blocks closure") {
    witness::Counters counts{};
    counts.reject_orientation = 1;
    counts.reject_fan_key = 1;
    counts.reject_chain_key = 1;
    P1ExpectUnchanged(P1Soup({P1A, {.25, 1. / 64, 0}, P1B}, {.5, 1. / 32, 0}), counts);
  }
  SECTION("A parent with zero projection sign is skipped") {
    P1ExpectUnchanged(P1Soup({P1A, P1M, P1B}, {-1, 0, 0}));
  }
  SECTION("A key shared by three chords is not open") {
    auto input = P1Soup({P1A, P1M, P1B});
    input.push_back({{P1B, P1A, {0, -2, 0}}, P1Error / 2});
    input.push_back({{P1A, P1B, {1, 2, 0}}, P1Error / 2});
    P1ExpectUnchanged(input);
  }
  SECTION("Already conforming chords preserve all bits including signed zero") {
    P1ExpectUnchanged({{{P1A, P1B, {0, 1, -0.}}, P1Error}, {{P1B, P1A, P1D}, P1Error / 2}});
  }
  SECTION("Half seam with only A-M ends with an open M-B") {
    P2ExpectFan({{{P1A, P1B, P1C}, P1Error}, {{P1M, P1A, P1D}, P1Error / 2}}, {P1A, P1M, P1B});
  }
  SECTION("Half seam with only M-B ends with an open A-M") {
    P2ExpectFan({{{P1A, P1B, P1C}, P1Error}, {{P1B, P1M, P1D}, P1Error / 2}}, {P1A, P1M, P1B});
  }
  SECTION("A corner contact without either half key can split") {
    P2ExpectFan({{{P1A, P1B, P1C}, P1Error}, {{P1M, {-2, -2, 0}, {2, -2, 0}}, P1Error / 2}},
                {P1A, P1M, P1B});
  }
  SECTION("A closed seam vertex is still charged in the frozen slice") {
    auto input = P1Soup({P1A, P1M, P1B});
    // M projects at t=1/2 with offset 1/16 onto the first edge of the later chord.
    const Point a{.5, -.25, .0625}, b{.5, .25, .0625}, c{.5, 0, 1};
    input.push_back({{a, b, c}, P1Error / 2});
    // Four inputs, eight border ids, 16 inspections, 44 slice visits and two children.
    P2ExpectFan(input, {P1A, P1M, P1B}, P1C, 0., 74);
  }
  SECTION("Two candidates at the same parameter reject the edge") {
    const Point other{.5, 0, .0625};
    witness::Counters counts{};
    counts.reject_tie = 1;
    P1ExpectUnchanged({{{P1A, P1B, P1C}, P1Error},
                       {{P1M, {.5, -2, -2}, {-2, -2, -2}}, P1Error / 2},
                       {{other, {.5, -2, 2}, {-2, -2, 2}}, P1Error / 2}}, counts);
  }
  SECTION("A chain key with two owners rejects the fan") {
    witness::Counters counts{};
    counts.reject_chain_key = 1;
    P1ExpectUnchanged({{{P1A, P1B, P1C}, P1Error}, {{P1M, P1A, P1D}, P1Error / 2},
                       {{P1A, P1M, {-2, -2, 0}}, P1Error / 2}}, counts);
  }
  SECTION("A chain key with a forward owner rejects the fan") {
    witness::Counters counts{};
    counts.reject_chain_key = 1;
    P1ExpectUnchanged({{{P1A, P1B, P1C}, P1Error}, {{P1A, P1M, P1D}, P1Error / 2}}, counts);
  }
  SECTION("A single owner with both directions still rejects the fan") {
    witness::Counters counts{};
    counts.reject_chain_key = 1;
    P1ExpectUnchanged({{{P1A, P1B, P1C}, P1Error}, {{P1M, P1A, P1M}, P1Error / 2}}, counts);
  }
  SECTION("Only a sixth certified fan sets the five-input cap") {
    const Point a0{0, 0, 0}, b0{2, 0, 0}, c0{0, 2, 0}, m0{1, 0, 0}, n0{0, 1, 0};
    const Point a1{10, 0, 0}, b1{12, 0, 0}, c1{10, 2, 0}, m1{11, 0, 0}, n1{10, 1, 0};
    const Point a2{0, 10, 0}, b2{2, 10, 0}, c2{0, 12, 0}, m2{1, 10, 0}, n2{0, 11, 0};
    const P1Chords input{{{a0, b0, c0}, P1Error}, {{a1, b1, c1}, P1Error}, {{a2, b2, c2}, P1Error},
                         {{m0, m1, m2}, P1Error / 2}, {{n0, n1, n2}, P1Error / 2}};
    const double error = std::nextafter(P1Error, INFINITY);
    const P1Chords expected{{{c0, n0, m0}, error}, {{c1, n1, m1}, error}, {{a2, m2, c2}, error},
                            input[3], input[4], {{m0, b0, c0}, error}, {{n0, a0, m0}, error},
                            {{m1, b1, c1}, error}, {{n1, a1, m1}, error}, {{m2, b2, c2}, error}};
    witness::Counters counts{};
    counts.splits = counts.chain2 = 5;
    counts.children = 10;
    counts.cap = 1;
    auto budget = GeometryAtlasBudget();
    P1Expect(witness::Close(input, P1Resolution, budget), expected, {0, 1, 2, 3, 4, 0, 0, 1, 1, 2}, counts);
    CHECK(budget.work == 119);
  }
  SECTION("The binary64 outward range end is inclusive") {
    const double hi = std::nextafter(1. + P1Resolution / 8, INFINITY);
    const Point end{hi, 0, 0};
    P1Chords input{{{P1A, P1B, P1C}, P1Error}, {{end, {4, 2, 0}, {4, -2, 0}}, P1Error / 2}};
    auto budget = GeometryAtlasBudget();
    P1Expect(witness::Close(input, P1Resolution, budget), input, {0, 1}, {});
    CHECK(budget.work == 34);
    input[1].points[0].x = std::nextafter(hi, INFINITY);
    budget = GeometryAtlasBudget();
    P1Expect(witness::Close(input, P1Resolution, budget), input, {0, 1}, {});
    CHECK(budget.work == 30);
  }
}

TEST_CASE("FP2-P2 witness child errors cover a curved analytic graph in both directions", "[.][NativeFP2P1ClosureDirect]") {
  // The graph has height 4 e x (1-x-y) over the original triangle, with |height| <= e.
  // Dyadic samples and weights in this fixture allow exact binary64 vertical distance checks.
  P1Chords input;
  SECTION("Collinear midpoint") { input = P1Soup({P1A, P1M, P1B}); }
  SECTION("Off-edge midpoint") { input = P1Soup({P1A, {.5, 0, P1Error}, P1B}); }
  SECTION("Off-edge corner with neither half seam") {
    const Point corner{.5, 0, P1Error};
    input = {{{P1A, P1B, P1C}, P1Error}, {{corner, {-2, -2, 0}, {2, -2, 0}}, P1Error / 2}};
  }
  SECTION("Collinear midpoint with one half seam") {
    input = {{{P1A, P1B, P1C}, P1Error}, {{P1M, P1A, P1D}, P1Error / 2}};
  }
  const auto result = P1Close(input);
  REQUIRE(result.counters.splits == 1);

  std::vector<const P1Chord*> children;
  for (size_t i = 0; i < result.chords.size(); ++i) {
    if (result.origin[i] != 0) continue;
    const auto& child = result.chords[i];
    children.push_back(&child);
    P1TriangleGrid(child.points, [&](Point p) { CHECK(std::abs(p.z - P1ModelHeight(p.x, p.y)) <= child.error); });
  }
  REQUIRE(children.size() == 2);
  P1TriangleGrid({P1A, P1B, P1C}, [&](Point p) {
    p.z = P1ModelHeight(p.x, p.y);
    CHECK(std::any_of(children.begin(), children.end(), [p](const auto* child) { return P1CoveredFromAbove(p, *child); }));
  });
}

// PREP1: shared policy edge loop, shared trace resolve and face checks, and the policy reuse of the output validation.
namespace {
using SU2Native3D::BoundaryParameterState;
using SU2Native3D::PreparationRanks;

struct Prep1State {
  CurvedAtlasFixture fixture;
  std::shared_ptr<BoundaryParameterState> state;
  std::map<int, int> roles;
  Prep1State() {
    using namespace SU2Native3D;
    BoundaryPoints points;
    std::vector<SurfaceFace> skin;
    for (const auto& f : fixture.facets) {
      skin.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
      roles.emplace(f.marker, 2);
      for (auto n : f.v) points.emplace(n.id, BoundaryPoint{n, fixture.geometry->Vertex(n.id)});
    }
    state = std::make_shared<BoundaryParameterState>(fixture.geometry, points, skin);
  }
};

// The whole observable result of a preparation: payload, snapshot, atlas bytes, facet-face index, modeled resident
// bytes (capacities included: they enter every later storage admission) and budget.
struct Prep1Result {
  std::vector<char> payload, snapshot, atlas;
  std::vector<std::pair<SU2Native3D::Id, SU2Native3D::Face>> facet_faces;
  size_t resident = 0, work = 0, peak = 0;
  bool operator==(const Prep1Result& other) const {
    return payload == other.payload && snapshot == other.snapshot && atlas == other.atlas &&
           facet_faces == other.facet_faces && resident == other.resident && work == other.work && peak == other.peak;
  }
};
Prep1Result Prep1Observe(const BoundaryParameterState& state, const AtlasBudget& budget) {
  Prep1Result result;
  result.payload = state.Payload();
  result.snapshot = state.Snapshot();
  result.atlas = SU2Native3D::EncodeBoundaryAtlas(state.Coverage(), state.Mobility());
  // With entity geometry every facet of a surface entity maps to the entity key, so many facets return the SAME
  // range. Copy each key's range once: copying it per facet made the copy facets x faces long (M6: tens of GB).
  std::set<SU2Native3D::Id> copied;
  for (const auto& row : state.Geometry().Reference().Facets()) {
    const auto range = state.FacesOnOriginalFacet(row.first);
    if (range.first == range.second || !copied.insert(range.first->first).second) continue;
    for (auto it = range.first; it != range.second; ++it) result.facet_faces.push_back(*it);
  }
  result.resident = state.ResidentBytes();
  result.work = budget.work;
  result.peak = budget.peak_bytes;
  return result;
}

// Decisions of all edges, decided in `parts` contiguous blocks as the ranks would, concatenated in order.
MobilityEdgeDecisions Prep1Blocks(const MappedFacetReference& geometry, double angle, int parts) {
  MobilityEdgeDecisions all;
  for (int r = 0; r < parts; ++r) {
    const PreparationRanks owner{{}, r, parts};
    const auto block = owner.Block(geometry.MobilityEdgeCount());
    const auto part = geometry.DecideMobilityEdges(angle, block.first, block.second);
    REQUIRE_FALSE(part.failed);
    all.protect.insert(all.protect.end(), part.protect.begin(), part.protect.end());
    all.units.insert(all.units.end(), part.units.begin(), part.units.end());
  }
  return all;
}
PreparationRanks Prep1World() {
  const auto comm = SU2_MPI::GetComm();
  return {comm, CPassiveComm::Rank(comm), CPassiveComm::Size(comm)};
}
// The shared edge decisions of the fixture, with the window of WithMobilityPolicy(caller 0, ceiling SIZE_MAX).
std::optional<MobilityEdgeDecisions> Prep1Edges(const Prep1State& fixture, const AtlasBudget& budget,
                                                const PreparationRanks& ranks) {
  const auto live = transfer_memory::Add(fixture.fixture.geometry->ResidentBytes(), fixture.state->ResidentBytes());
  return SU2Native3D::SharedMobilityEdges(*fixture.fixture.geometry, 60, budget, live, SIZE_MAX, ranks);
}
// The inputs of the agreement for this fixture (roles of the fixture, no marker tolerance table).
SU2Native3D::PreparationInputs Prep1Inputs(const Prep1State& fixture, double angle, double tolerance) {
  return SU2Native3D::PreparationInputsOf(*fixture.fixture.geometry, angle, tolerance, fixture.roles, nullptr);
}
// The ranks agree to share only where the floating-point environment is complete (x86-64; Codex PREP1 pass 2,
// blocker 3); the same condition as the production switch.
#if defined(__x86_64__) && defined(__SSE2__) && (defined(__GNUC__) || defined(__clang__))
constexpr bool kPrep1Shares = true;
#else
constexpr bool kPrep1Shares = false;
#endif
// The policy memo answers only where the environment is complete (the same switch).
constexpr size_t kPrep1Memo = kPrep1Shares ? 1 : 0;
// The x87 control word (precision and rounding control of `long double`), where the platform has one.
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
constexpr bool kPrep1X87 = true;
unsigned short Prep1X87() {
  unsigned short word = 0;
  __asm__ __volatile__("fnstcw %0" : "=m"(word));
  return word;
}
void Prep1SetX87(unsigned short word) { __asm__ __volatile__("fldcw %0" ::"m"(word)); }
#else
constexpr bool kPrep1X87 = false;
unsigned short Prep1X87() { return 0; }
void Prep1SetX87(unsigned short) {}
#endif
// The x87 control word with 53-bit (double) precision instead of the current precision control.
unsigned short Prep1DoublePrecision(unsigned short word) { return (unsigned short)((word & ~0x0300u) | 0x0200u); }
}  // namespace

TEST_CASE("PREP1 replayed edge decisions give the serial policy, work and failures", "[NativePrep1]") {
  Prep1State fixture;
  auto serial_budget = GeometryAtlasBudget();
  const auto serial = fixture.state->WithMobilityPolicy(60, fixture.roles, serial_budget);
  const auto expected = Prep1Observe(*serial, serial_budget);
  REQUIRE(fixture.fixture.geometry->MobilityEdgeCount() > 4);
  for (const int parts : {1, 2, 3, 4, 7}) {
    INFO("parts=" << parts);
    const auto decided = Prep1Blocks(*fixture.fixture.geometry, 60, parts);
    REQUIRE(decided.protect.size() == fixture.fixture.geometry->MobilityEdgeCount());
    auto budget = GeometryAtlasBudget();
    const auto replayed = fixture.state->WithMobilityPolicy(60, fixture.roles, budget, SIZE_MAX, 0, decided);
    CHECK(Prep1Observe(*replayed, budget) == expected);
  }
  const auto decided = Prep1Blocks(*fixture.fixture.geometry, 60, 3);
  // Work exhaustion stops the replay at the same charge and with the same reason as the serial loop.
  const size_t full = serial_budget.work - GeometryAtlasBudget().work;
  for (const size_t short_by : {size_t(1), full / 2}) {
    auto serial_short = GeometryAtlasBudget();
    serial_short.maximum_work = serial_short.work + full - short_by;
    auto replay_short = serial_short;
    MobilityPolicy a, b;
    std::string serial_reason, replay_reason;
    CHECK_FALSE(fixture.fixture.geometry->BuildMobilityPolicy(60, fixture.roles, a, serial_short, serial_reason));
    CHECK_FALSE(
        fixture.fixture.geometry->BuildMobilityPolicy(60, fixture.roles, b, replay_short, replay_reason, &decided));
    CHECK(replay_reason == serial_reason);
    CHECK(replay_short.work == serial_short.work);
    CHECK(replay_short.work_exhausted == serial_short.work_exhausted);
  }
  // A recorded failure is thrown at its edge after its own charges.
  auto failing = decided;
  const size_t at = failing.protect.size() / 2;
  size_t before = 0;
  for (size_t e = 0; e < at; ++e) before += failing.units[e];
  failing.protect.resize(at);
  failing.units.resize(at);
  failing.failed = true;
  failing.failed_units = 2;
  failing.message = "PREP1 recorded edge failure.";
  auto budget = GeometryAtlasBudget();
  const size_t start = budget.work;
  MobilityPolicy policy;
  std::string reason;
  CHECK_FALSE(fixture.fixture.geometry->BuildMobilityPolicy(60, fixture.roles, policy, budget, reason, &failing));
  CHECK(reason == failing.message);
  CHECK(budget.work - start == before + 2);
}

// Rev 6 (PREP1_PLAN.md, supported scope): more than 64 ranks prepare alone; nothing is communicated for them.
TEST_CASE("PREP1 more than 64 ranks prepare alone", "[NativePrep1]") {
  using SU2Native3D::PreparationRanks;
  CHECK_FALSE(PreparationRanks{{}, 0, 1}.Shared());
  CHECK(PreparationRanks{{}, 0, 2}.Shared());
  CHECK(PreparationRanks{{}, 63, 64}.Shared());
  CHECK_FALSE(PreparationRanks{{}, 0, 65}.Shared());
  CHECK_FALSE(PreparationRanks{{}, 255, 256}.Shared());
  // Not shared: the proposal is returned without a collective (the serial path of PrepareMobility).
  Prep1State fixture;
  CHECK(SU2Native3D::AgreedPreparation(2, Prep1Inputs(fixture, 60, .1), PreparationRanks{{}, 0, 65}) == 2);
}

TEST_CASE("PREP1 policy inputs compare bitwise", "[NativePrep1]") {
  CurvedAtlasFixture first, same, other(0, .031);
  CHECK(first.geometry->SameMobilityInputs(*first.geometry));
  CHECK(first.geometry->SameMobilityInputs(*same.geometry));
  CHECK_FALSE(first.geometry->SameMobilityInputs(*other.geometry));
}

TEST_CASE("PREP1 the output validation decode reuses the recorded policy", "[NativePrep1]") {
  using namespace SU2Native3D;
  Prep1State fixture;
  auto budget = GeometryAtlasBudget();
  auto state = fixture.state->WithMobilityPolicy(60, fixture.roles, budget);
  state = state->WithEntityGeometry(.1, budget);
  ReferenceState archive;
  archive.original = PlanarReference::WithParameters(fixture.fixture.definition, state);
  archive.facets = fixture.fixture.facets;
  archive.marker_names = {"body"};
  const size_t before = MobilityPolicyReplays();
  const auto encoded = EncodeReference(archive);
  REQUIRE(encoded.find("SU2_NATIVE_REFERENCE_3D 9\n") == 0);
  // The validation decode inside EncodeReference builds a new authority with the same inputs: one memo answer.
  CHECK(MobilityPolicyReplays() == before + kPrep1Memo);
  // A plain decode has no source authority: it builds the policy (no memo answer), with the same bytes.
  const auto decoded = DecodeReference(encoded);
  CHECK(MobilityPolicyReplays() == before + kPrep1Memo);
  CHECK(EncodeReference(decoded) == encoded);
  CHECK(MobilityPolicyReplays() == before + 2 * kPrep1Memo);
}

TEST_CASE("PREP1 shared preparation equals the serial preparation", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  Prep1State fixture;
  auto serial_budget = GeometryAtlasBudget();
  const auto serial_policy = fixture.state->WithMobilityPolicy(60, fixture.roles, serial_budget);
  const auto policy_expected = Prep1Observe(*serial_policy, serial_budget);

  const auto inputs = Prep1Inputs(fixture, 60, .1);
  CHECK(SU2Native3D::AgreedPreparation(2, inputs, ranks) == (ranks.Shared() && !kPrep1Shares ? 0 : 2));
  CHECK(SU2Native3D::AgreedPreparation(ranks.rank == 0 ? 1 : 2, inputs, ranks) == (ranks.Shared() ? 0 : 1));

  auto budget = GeometryAtlasBudget();
  auto decided = Prep1Edges(fixture, budget, ranks);
  REQUIRE(decided);
  CHECK_FALSE(decided->failed);
  const auto policy = fixture.state->WithMobilityPolicy(60, fixture.roles, budget, SIZE_MAX, 0, std::move(decided));
  CHECK(Prep1Observe(*policy, budget) == policy_expected);
}

// Rev 6 (Codex PREP1 pass 5, blocker 2): the payload goes in rounds of a fixed chunk. Chunks of 1 to 7 words cut the
// slots of the fixture (at least 8 words each) at many positions, so a round holds parts of one or two records; the
// gathered decisions give the serial policy. Every rank sets the same chunk.
TEST_CASE("PREP1 the payload in small rounds gives the serial preparation", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  Prep1State fixture;
  auto serial_budget = GeometryAtlasBudget();
  const auto serial_policy = fixture.state->WithMobilityPolicy(60, fixture.roles, serial_budget);
  const auto policy_expected = Prep1Observe(*serial_policy, serial_budget);
  for (const size_t chunk : {1, 2, 3, 5, 7}) {
    INFO("chunk " << chunk << " words");
    SU2Native3D::SetPreparationChunkWords(chunk);
    auto budget = GeometryAtlasBudget();
    auto decided = Prep1Edges(fixture, budget, ranks);
    SU2Native3D::SetPreparationChunkWords(0);
    REQUIRE(decided);
    const auto policy = fixture.state->WithMobilityPolicy(60, fixture.roles, budget, SIZE_MAX, 0, std::move(decided));
    CHECK(Prep1Observe(*policy, budget) == policy_expected);
  }
}

// Rev 2 (Codex PREP1 pass 1, blocker 1): one failing rank, at any stage of the shared step, makes every rank take the
// serial path; no rank waits in a collective that another rank does not reach.
TEST_CASE("PREP1 a failing rank makes every rank prepare alone", "[NativePrep1MPI]") {
  using SU2Native3D::PreparationFault;
  const auto ranks = Prep1World();
  if (!ranks.Shared()) {
    SUCCEED("one rank: no shared step");
    return;
  }
  Prep1State fixture;
  auto serial_budget = GeometryAtlasBudget();
  const auto serial_policy = fixture.state->WithMobilityPolicy(60, fixture.roles, serial_budget);
  const auto policy_expected = Prep1Observe(*serial_policy, serial_budget);
  for (const auto point :
       {PreparationFault::EdgeBlock, PreparationFault::EdgeBuffers, PreparationFault::EdgeAssembly}) {
    INFO("fault point " << int(point) << " on rank " << ranks.size - 1);
    SU2Native3D::InjectPreparationFault(point, ranks.size - 1);
    auto budget = GeometryAtlasBudget();
    auto decided = Prep1Edges(fixture, budget, ranks);
    SU2Native3D::InjectPreparationFault(PreparationFault::None, -1);
    CHECK_FALSE(decided);
    const auto policy = fixture.state->WithMobilityPolicy(60, fixture.roles, budget, SIZE_MAX, 0, std::move(decided));
    CHECK(Prep1Observe(*policy, budget) == policy_expected);
  }
}

// Rev 2 (Codex PREP1 pass 1, blocker 2): a rank whose budget window cannot take the step makes every rank work alone.
// Since rev 3 the refusal comes at the first admission that fails, the local record's (Codex PREP1 pass 2, blocker 1)
// or the transport's.
TEST_CASE("PREP1 a transport that does not fit one rank's window is not shared", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  if (!ranks.Shared()) {
    SUCCEED("one rank: no shared step");
    return;
  }
  Prep1State fixture;
  // The last rank's window: the live bytes of the edge step leave no room above the policy storage.
  auto budget = GeometryAtlasBudget();
  const auto live = transfer_memory::Add(fixture.fixture.geometry->ResidentBytes(), fixture.state->ResidentBytes());
  const size_t ceiling = ranks.rank == ranks.size - 1
                             ? transfer_memory::Add(live, fixture.fixture.geometry->MobilityPolicyStorageBytes())
                             : SIZE_MAX;
  CHECK_FALSE(SU2Native3D::SharedMobilityEdges(*fixture.fixture.geometry, 60, budget, live, ceiling, ranks));
}

// Codex PREP1 pass 2, blocker 1: a rank whose local record does not fit its window refuses before the work.
TEST_CASE("PREP1 a local record that does not fit one rank's window is refused before the work", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  if (!ranks.Shared()) {
    SUCCEED("one rank: no shared step");
    return;
  }
  Prep1State fixture;
  const bool last = ranks.rank == ranks.size - 1;
  // One byte above the policy storage, below any record.
  auto budget = GeometryAtlasBudget();
  const auto live = transfer_memory::Add(fixture.fixture.geometry->ResidentBytes(), fixture.state->ResidentBytes());
  const size_t ceiling =
      last ? transfer_memory::Add(live, fixture.fixture.geometry->MobilityPolicyStorageBytes(), 1) : SIZE_MAX;
  const size_t refusals = SU2Native3D::PreparationStagingRefusals();
  CHECK_FALSE(SU2Native3D::SharedMobilityEdges(*fixture.fixture.geometry, 60, budget, live, ceiling, ranks));
  CHECK(SU2Native3D::PreparationStagingRefusals() == refusals + (last ? 1 : 0));
}

// Codex PREP1 pass 3 blocker 2 and pass 4 blocker 2: the gathered decisions are released before the policy state copy.
// The window is the larger of two ceilings found by bisection (no byte formula is assumed): the smallest at which the
// serial policy build succeeds and the smallest at which the shared edge step shares. At that window and one byte
// below, a fresh gather at that ceiling is moved into the policy build as production does; the result (or refusal) is
// the serial one, and the tests-only hook MobilityDecisionsAtCopy shows that no decision array is allocated when the
// state copy starts (moving the release after the copy makes the hook count and this test fail).
TEST_CASE("PREP1 the decisions and the policy copy share one window one after the other", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  Prep1State fixture;
  const auto live = transfer_memory::Add(fixture.fixture.geometry->ResidentBytes(), fixture.state->ResidentBytes());
  // 0: built (then observed), 1: length_error, 2: another exception.
  const auto build = [&](size_t ceiling, std::optional<MobilityEdgeDecisions> decided,
                         std::optional<Prep1Result>& seen) {
    auto budget = GeometryAtlasBudget();
    try {
      const auto policy = fixture.state->WithMobilityPolicy(60, fixture.roles, budget, ceiling, 0, std::move(decided));
      seen = Prep1Observe(*policy, budget);
      return 0;
    } catch (const std::length_error&) {
      return 1;
    } catch (const std::exception&) {
      return 2;
    }
  };
  // Collective: every rank gets the same answer (the outcome election), so every rank bisects in step.
  const auto gather = [&](size_t ceiling) {
    auto budget = GeometryAtlasBudget();
    return SU2Native3D::SharedMobilityEdges(*fixture.fixture.geometry, 60, budget, live, ceiling, ranks);
  };
  const auto smallest = [&](const auto& passes) {
    size_t refused = live, admitted = size_t(1) << 40;
    REQUIRE_FALSE(passes(refused));
    REQUIRE(passes(admitted));
    while (admitted - refused > 1) {
      const size_t middle = refused + (admitted - refused) / 2;
      (passes(middle) ? admitted : refused) = middle;
    }
    return admitted;
  };
  std::optional<Prep1Result> unused;
  const size_t serial_from = smallest([&](size_t ceiling) { return build(ceiling, std::nullopt, unused) == 0; });
  const size_t shared_from = smallest([&](size_t ceiling) { return bool(gather(ceiling)); });
  const size_t window = std::max(serial_from, shared_from);
  INFO("serial build from " << serial_from << ", shared step from " << shared_from << ", live " << live);
  for (const size_t ceiling : {window, window - 1}) {
    INFO("ceiling " << ceiling);
    std::optional<Prep1Result> serial_seen, shared_seen;
    const int serial_outcome = build(ceiling, std::nullopt, serial_seen);
    auto decided = gather(ceiling);  // A fresh gather at this ceiling.
    if (ceiling == window) CHECK(decided);
    const size_t before = SU2Native3D::MobilityDecisionsAtCopy();
    CHECK(build(ceiling, std::move(decided), shared_seen) == serial_outcome);
    CHECK(SU2Native3D::MobilityDecisionsAtCopy() == before);
    CHECK(shared_seen == serial_seen);
  }
}

// Rev 2 (Codex PREP1 pass 1, blocker 3): another x87 precision control on one rank selects the serial work.
TEST_CASE("PREP1 another x87 control word on one rank selects the serial work", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  if (!kPrep1X87 || !ranks.Shared()) {
    SUCCEED("no x87 control word or one rank");
    return;
  }
  Prep1State fixture;
  const unsigned short saved = Prep1X87();
  if (ranks.rank == ranks.size - 1) Prep1SetX87(Prep1DoublePrecision(saved));
  auto budget = GeometryAtlasBudget();
  const auto decided = Prep1Edges(fixture, budget, ranks);
  Prep1SetX87(saved);
  CHECK_FALSE(decided);
}

// Codex PREP1 pass 2, blocker 2: another feature angle or geometry tolerance on one rank selects the serial work.
TEST_CASE("PREP1 another angle or tolerance on one rank selects the serial work", "[NativePrep1MPI]") {
  const auto ranks = Prep1World();
  if (!ranks.Shared()) {
    SUCCEED("one rank: no shared step");
    return;
  }
  Prep1State fixture;
  const bool last = ranks.rank == ranks.size - 1;
  const double angle = last ? 61 : 60, tolerance = last ? .2 : .1;
  // The agreement: the same code with another angle, or another tolerance, is not shared.
  CHECK(SU2Native3D::AgreedPreparation(2, Prep1Inputs(fixture, angle, .1), ranks) == 0);
  CHECK(SU2Native3D::AgreedPreparation(2, Prep1Inputs(fixture, 60, tolerance), ranks) == 0);
  CHECK(SU2Native3D::AgreedPreparation(2, Prep1Inputs(fixture, 60, .1), ranks) == (kPrep1Shares ? 2 : 0));
  // The edge records: the last rank decides its block with another angle; no rank assembles the decisions.
  auto budget = GeometryAtlasBudget();
  const auto live = transfer_memory::Add(fixture.fixture.geometry->ResidentBytes(), fixture.state->ResidentBytes());
  CHECK_FALSE(SU2Native3D::SharedMobilityEdges(*fixture.fixture.geometry, angle, budget, live, SIZE_MAX, ranks));
}

TEST_CASE("PREP1 the policy memo key holds the x87 control word", "[NativePrep1]") {
  using namespace SU2Native3D;
  if (!kPrep1X87) {
    SUCCEED("no x87 control word");
    return;
  }
  Prep1State fixture;
  auto budget = GeometryAtlasBudget();
  auto state = fixture.state->WithMobilityPolicy(60, fixture.roles, budget);
  state = state->WithEntityGeometry(.1, budget);
  ReferenceState archive;
  archive.original = PlanarReference::WithParameters(fixture.fixture.definition, state);
  archive.facets = fixture.fixture.facets;
  archive.marker_names = {"body"};
  const unsigned short saved = Prep1X87();
  const size_t before = MobilityPolicyReplays();
  Prep1SetX87(Prep1DoublePrecision(saved));
  bool encoded = true;
  try {
    EncodeReference(archive);
  } catch (const std::exception&) {
    encoded = false;
  }
  Prep1SetX87(saved);
  CHECK(encoded);
  // The policy was recorded under the other control word: the validation decode builds it (no memo answer).
  CHECK(MobilityPolicyReplays() == before);
  EncodeReference(archive);
  CHECK(MobilityPolicyReplays() == before + 1);
}

// Hidden: the M6 sidecar (SU2_NATIVE_PREP1_REFERENCE; SU2_NATIVE_PREP1_ANGLE, SU2_NATIVE_PREP1_HAUSD). The shared
// preparation must give the serial bytes and work. Roles: kind 0 for markers whose name contains "sym", else 2 (the
// comparison needs equal roles in both preparations, not the roles of a configuration).
TEST_CASE("PREP1 shared M6 preparation equals the serial preparation", "[.][NativePrep1M6]") {
  using namespace SU2Native3D;
  const char* path = std::getenv("SU2_NATIVE_PREP1_REFERENCE");
  REQUIRE(path);
  const double angle = std::getenv("SU2_NATIVE_PREP1_ANGLE") ? std::atof(std::getenv("SU2_NATIVE_PREP1_ANGLE")) : 60;
  const double hausd = std::getenv("SU2_NATIVE_PREP1_HAUSD") ? std::atof(std::getenv("SU2_NATIVE_PREP1_HAUSD")) : 1e-4;
  const auto ranks = Prep1World();
  std::ifstream file(path, std::ios::binary);
  REQUIRE(file);
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  const auto reference = DecodeReference(text);
  REQUIRE(reference.original->Parameters());
  const auto* accepted = reference.original->Parameters();
  std::map<int, int> roles;
  for (size_t m = 0; m < reference.marker_names.size(); ++m) {
    std::string name = reference.marker_names[m];
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    roles.emplace(int(m), name.find("sym") != std::string::npos ? 0 : 2);
  }
  const size_t ceiling = size_t(8) << 30;
  const auto make_budget = [&] {
    AtlasBudget budget;
    budget.maximum_bytes = ceiling;
    budget.caller_bytes = 0;
    budget.maximum_integer_bits = ceiling * 8;
    budget.maximum_work = (accepted->Geometry().Reference().Facets().size() + accepted->Surface().size()) *
                          MappedFacetReference::ClearanceWork;
    return budget;
  };
  const bool build = !accepted->Mobility().identity;
  bool gathered = false;  // The shared run's edge step gave decisions (no serial fallback).
  const auto prepare = [&](AtlasBudget& budget, const PreparationRanks* shared) {
    std::optional<MobilityEdgeDecisions> decided;
    if (shared && build) {
      const auto live = transfer_memory::Add(accepted->Geometry().ResidentBytes(), accepted->ResidentBytes());
      decided = SharedMobilityEdges(accepted->Geometry(), angle, budget, live, ceiling, *shared);
      gathered = decided.has_value();
    }
    std::shared_ptr<BoundaryParameterState> policy;
    if (build) policy = accepted->WithMobilityPolicy(angle, roles, budget, ceiling, 0, std::move(decided));
    const auto* active = policy ? policy.get() : accepted;
    return active->WithEntityGeometry(hausd, budget, ceiling, policy ? policy->ResidentBytes() : 0);
  };
  auto serial_budget = make_budget(), shared_budget = make_budget();
  const auto started = std::chrono::steady_clock::now();
  const auto serial = prepare(serial_budget, nullptr);
  const auto middle = std::chrono::steady_clock::now();
  const auto shared = prepare(shared_budget, &ranks);
  const auto finished = std::chrono::steady_clock::now();
  // Rev 6 (Codex PREP1 pass 5, blocker 3): on the supported shared runs (x86-64, 2 to 64 ranks) the M6 sidecar has a
  // policy to build and the comparison must be of the gathered decisions, not of a serial fallback.
  if (kPrep1Shares && ranks.Shared()) {
    REQUIRE(build);
    REQUIRE(gathered);
  }
  CHECK(Prep1Observe(*shared, shared_budget) == Prep1Observe(*serial, serial_budget));
  if (ranks.rank == 0)
    std::cout << "PREP1_M6 ranks=" << ranks.size
              << " serial_s=" << std::chrono::duration<double>(middle - started).count()
              << " shared_s=" << std::chrono::duration<double>(finished - middle).count()
              << " work=" << serial_budget.work << " protected_edges=" << serial->Mobility().features.size()
              << " traces=" << serial->Coverage().traces.size() << std::endl;
}

// ======================================================================================================================
// GB3 (identity item): the flat planar-reference construction (C1, C2, C3a, C4) and the plane-lift shortcuts (P1, P2)
// against test-only copies of the former code (build 700, source f35680f9aa). Random cases, fixed contact cases and,
// in a hidden test, the recorded groups of the M6 reference. Results must be equal: verdicts, exception texts, border
// arrays, components, bound bits and the sequence of work charges.
// ======================================================================================================================
// (GB3 includes moved to the top of the file: CNativeGeometryValidation2D.hpp must precede the file-level using-directives.)

namespace SU2Native3D {
/*! Read access to the construction results of a PlanarReference (a friend of the class). */
struct PlanarReferenceTestAccess {
  static const std::map<Id, std::vector<Edge>>& Boundaries(const PlanarReference& r) { return r.boundaries; }
  static const std::set<Id>& Nonconvex(const PlanarReference& r) { return r.nonconvex; }
  static const std::map<Id, Id>& Canonical(const PlanarReference& r) { return r.canonical; }
  static const auto& AffineDomains(const PlanarReference& r) { return r.affine_domains; }
};
}  // namespace SU2Native3D
namespace SU2NativeGeometry {
/*! Read access to the borders and components of a FinitePlaneReference (a friend of the class). */
struct FinitePlaneReferenceTestAccess {
  static const std::vector<SU2Native3D::Edge>& Borders(const FinitePlaneReference& r) { return r.borders; }
  static const std::vector<Id>& Components(const FinitePlaneReference& r) { return r.components; }
};
}  // namespace SU2NativeGeometry

namespace gb3 {
using SU2Native3D::Edge;
using SU2Native3D::Face;
using SU2Native3D::Facet;
using SU2Native3D::Node;
using SU2Native3D::PlanarReference;
using SU2Native3D::PlanarReferenceTestAccess;
using SU2NativeGeometry::FinitePlaneReferenceTestAccess;

// ---- Test-only copies of the former helpers of CNativeBoundary3D.cpp (anonymous there) ---------------------------
long double OldProjected(Point a, Point b, Point c, size_t axis) {
  auto project = [axis](Point p) {
    return axis == 0 ? Point{p.y, p.z, 0} : axis == 1 ? Point{p.x, p.z, 0} : Point{p.x, p.y, 0};
  };
  return SU2Native3D::Orientation(project(a), project(b), project(c), {0, 0, 1}, nullptr);
}
bool OldOnEdge(Point a, Point b, Point p) {
  if (!(p.x >= std::min(a.x, b.x) && p.x <= std::max(a.x, b.x) && p.y >= std::min(a.y, b.y) &&
        p.y <= std::max(a.y, b.y) && p.z >= std::min(a.z, b.z) && p.z <= std::max(a.z, b.z)))
    return false;
  for (size_t axis = 0; axis < 3; ++axis)
    if (OldProjected(a, b, p, axis) != 0) return false;
  return true;
}
Point OldPlaneCoordinates(Point p, size_t axis) {
  return axis == 0 ? Point{p.y, p.z, 0} : axis == 1 ? Point{p.x, p.z, 0} : Point{p.x, p.y, 0};
}
std::vector<Edge> OldStraightBorders(const std::vector<Edge>& border, const std::map<Id, Node>& nodes) {
  std::map<Id, Id> next, previous;
  for (auto edge : border)
    if (!next.emplace(edge[0], edge[1]).second || !previous.emplace(edge[1], edge[0]).second) return border;
  std::set<Id> corners;
  for (const auto& edge : next) {
    const auto before = previous.find(edge.first);
    if (before == previous.end()) return border;
    if (!OldOnEdge(nodes.at(before->second).p, nodes.at(edge.second).p, nodes.at(edge.first).p))
      corners.insert(edge.first);
  }
  std::vector<Edge> result;
  size_t walked = 0;
  for (Id first : corners) {
    Id last = first;
    do {
      if (++walked > border.size()) return border;
      last = next.at(last);
    } while (!corners.count(last));
    result.push_back({first, last});
  }
  return walked == border.size() ? result : border;
}

/*! The construction results that GB3 changes: the planar components (canonical roots of the facets that are not
 * declared), their borders and the nonconvex roots. */
struct PlanarResult {
  std::map<Id, std::vector<Edge>> boundaries;
  std::set<Id> nonconvex;
  std::map<Id, Id> canonical;
  bool operator==(const PlanarResult& other) const {
    return boundaries == other.boundaries && nonconvex == other.nonconvex && canonical == other.canonical;
  }
};

/*! Test-only copy of the former PlanarReference constructor (build 700): its first loop and its planar component
 * search. Facets in `declared` (analytic / affine geometry) are skipped as there; the later steps do not touch the
 * planar results. */
PlanarResult OldPlanarConstruction(const std::vector<Facet>& input, const std::set<Id>& declared) {
  std::map<Id, Node> nodes;
  std::map<Id, Facet> facets;
  for (const auto& f : input) {
    std::set<Id> ids;
    for (auto n : f.v) {
      ids.insert(n.id);
      const auto old = nodes.emplace(n.id, n);
      if (!old.second &&
          (old.first->second.p.x != n.p.x || old.first->second.p.y != n.p.y || old.first->second.p.z != n.p.z))
        throw std::invalid_argument("Inconsistent native 3D reference node coordinates.");
    }
    bool area = false;
    for (size_t axis = 0; axis < 3; ++axis) area = OldProjected(f.v[0].p, f.v[1].p, f.v[2].p, axis) != 0 || area;
    if (ids.size() != 3 || !area || !facets.emplace(f.id, f).second)
      throw std::invalid_argument("Native 3D reference has a duplicate or degenerate facet.");
  }
  PlanarResult result;
  std::map<Edge, std::vector<Id>> owners;
  for (const auto& row : facets) {
    result.canonical.emplace(row.first, row.first);
    for (size_t i = 0; i < 3; ++i) {
      Edge edge{row.second.v[i].id, row.second.v[(i + 1) % 3].id};
      std::sort(edge.begin(), edge.end());
      owners[edge].push_back(row.first);
    }
  }
  std::set<Id> seen;
  for (const auto& root : facets) {
    if (seen.count(root.first) || declared.count(root.first)) continue;
    const auto& reference = root.second;
    size_t axis = 0;
    while (OldProjected(reference.v[0].p, reference.v[1].p, reference.v[2].p, axis) == 0) ++axis;
    const auto sign = OldProjected(reference.v[0].p, reference.v[1].p, reference.v[2].p, axis);
    std::vector<Id> component{root.first};
    seen.insert(root.first);
    for (size_t j = 0; j < component.size(); ++j) {
      const auto& f = facets.at(component[j]);
      for (size_t i = 0; i < 3; ++i) {
        Edge edge{f.v[i].id, f.v[(i + 1) % 3].id};
        std::sort(edge.begin(), edge.end());
        const auto& adjacent = owners.at(edge);
        if (adjacent.size() != 2) continue;
        for (Id id : adjacent) {
          if (seen.count(id) || declared.count(id)) continue;
          const auto& next = facets.at(id);
          if (next.marker != reference.marker) continue;
          bool coplanar = true;
          for (auto n : next.v)
            coplanar =
                coplanar && SU2Native3D::Orientation(reference.v[0].p, reference.v[1].p, reference.v[2].p, n.p) == 0;
          const auto area = OldProjected(next.v[0].p, next.v[1].p, next.v[2].p, axis);
          if (coplanar && ((sign > 0 && area > 0) || (sign < 0 && area < 0))) {
            component.push_back(id);
            seen.insert(id);
          }
        }
      }
    }
    if (component.size() == 1) continue;
    std::vector<Face> triangles;
    std::map<Edge, std::vector<Edge>> edges;
    std::set<Id> vertices;
    for (Id id : component) {
      const auto& f = facets.at(id);
      triangles.push_back({f.v[0].id, f.v[1].id, f.v[2].id});
      for (size_t i = 0; i < 3; ++i) {
        vertices.insert(f.v[i].id);
        const Edge oriented{f.v[i].id, f.v[(i + 1) % 3].id};
        auto key = oriented;
        std::sort(key.begin(), key.end());
        edges[key].push_back(oriented);
      }
    }
    bool valid = true;
    try {
      SU2Native3D::ValidateSurfaceTopology(triangles, false, SIZE_MAX, nullptr, true);
    } catch (const std::invalid_argument&) {
      valid = false;
    }
    std::set<std::array<double, 3>> coordinates;
    for (Id id : vertices) {
      const auto p = nodes.at(id).p;
      valid = coordinates.insert({p.x, p.y, p.z}).second && valid;
    }
    std::vector<Edge> border;
    for (const auto& entry : edges) {
      const auto& uses = entry.second;
      if (uses.size() == 1)
        border.push_back(uses[0]);
      else if (uses.size() != 2 || uses[0][0] != uses[1][1] || uses[0][1] != uses[1][0])
        valid = false;
    }
    if (valid) border = OldStraightBorders(border, nodes);
    bool convex = true;
    for (auto edge : border) {
      for (Id id : vertices) {
        const auto side = OldProjected(nodes.at(edge[0]).p, nodes.at(edge[1]).p, nodes.at(id).p, axis);
        if ((sign > 0 && side < 0) || (sign < 0 && side > 0)) {
          convex = false;
          break;
        }
      }
      if (!convex) break;
    }
    if (!convex && valid)
      for (size_t i = 0; i < border.size(); ++i)
        for (size_t j = 0; j < i; ++j) {
          const auto a = border[i], b = border[j];
          const auto p = OldPlaneCoordinates(nodes.at(a[0]).p, axis), q = OldPlaneCoordinates(nodes.at(a[1]).p, axis);
          const auto r = OldPlaneCoordinates(nodes.at(b[0]).p, axis), t = OldPlaneCoordinates(nodes.at(b[1]).p, axis);
          if (std::max(p.x, q.x) < std::min(r.x, t.x) || std::max(r.x, t.x) < std::min(p.x, q.x) ||
              std::max(p.y, q.y) < std::min(r.y, t.y) || std::max(r.y, t.y) < std::min(p.y, q.y))
            continue;
          auto opposite = [](long double x, long double y) { return (x < 0 && y > 0) || (x > 0 && y < 0); };
          if (opposite(OldProjected(p, q, r, 2), OldProjected(p, q, t, 2)) &&
              opposite(OldProjected(r, t, p, 2), OldProjected(r, t, q, 2)))
            valid = false;
          for (unsigned k = 0; k < 2; ++k) {
            if (a[k] != b[0] && a[k] != b[1] && OldOnEdge(r, t, k ? q : p)) valid = false;
            if (b[k] != a[0] && b[k] != a[1] && OldOnEdge(p, q, k ? t : r)) valid = false;
          }
        }
    if (!valid) continue;
    if (!convex) result.nonconvex.insert(root.first);
    result.boundaries.emplace(root.first, std::move(border));
    for (Id id : component) result.canonical.at(id) = root.first;
  }
  for (Id id : declared) result.canonical.erase(id);
  return result;
}

/*! The same results of a constructed (new) PlanarReference. */
PlanarResult NewPlanarConstruction(const PlanarReference& reference, const std::set<Id>& declared) {
  PlanarResult result{PlanarReferenceTestAccess::Boundaries(reference), PlanarReferenceTestAccess::Nonconvex(reference),
                      PlanarReferenceTestAccess::Canonical(reference)};
  for (Id id : declared) result.canonical.erase(id);
  return result;
}

/*! Old and new construction of one input: the same exception text, or the same results (and `stats` counts). */
struct PlanarStats {
  size_t cases = 0, thrown = 0, components = 0, nonconvex = 0, invalid_components = 0;
};
void ComparePlanar(const std::vector<Facet>& input, PlanarStats& stats) {
  ++stats.cases;
  std::string old_error, new_error;
  PlanarResult before, after;
  try {
    before = OldPlanarConstruction(input, {});
  } catch (const std::invalid_argument& e) {
    old_error = e.what();
  }
  try {
    const PlanarReference reference(input);
    after = NewPlanarConstruction(reference, {});
  } catch (const std::invalid_argument& e) {
    new_error = e.what();
  }
  CHECK(old_error == new_error);
  stats.thrown += !old_error.empty();
  if (!old_error.empty() || !new_error.empty()) return;
  CHECK(before == after);
  stats.components += before.boundaries.size();
  stats.nonconvex += before.nonconvex.size();
  std::set<Id> roots;
  for (const auto& row : before.canonical) roots.insert(row.second);
  stats.invalid_components += roots.size() - before.boundaries.size();
}

// ---- Random planar inputs ------------------------------------------------------------------------------------------
using Random = std::mt19937_64;
int Uniform(Random& random, int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(random); }
bool Chance(Random& random, double p) { return std::uniform_real_distribution<double>(0, 1)(random) < p; }

/*! Triangles with positive orientation (in the xy projection) between consecutive rungs {inner, outer} of a strip. */
std::vector<Facet> Strip(const std::vector<std::array<Node, 2>>& rungs) {
  std::vector<Facet> facets;
  auto add = [&](Node a, Node b, Node c) {
    if (OldProjected(a.p, b.p, c.p, 2) < 0) std::swap(b, c);
    facets.push_back({Id(facets.size()), 0, {a, b, c}});
  };
  for (size_t k = 0; k + 1 < rungs.size(); ++k) {
    add(rungs[k][0], rungs[k][1], rungs[k + 1][1]);
    add(rungs[k][0], rungs[k + 1][1], rungs[k + 1][0]);
  }
  return facets;
}

/*! A strip around the square hole [1, 3] x [1, 3] that ends in the cell above its start. The last rung is at height
 * `end_y`: 1 makes its points touch the first cell's border edge, 1.25 leaves a gap, 0.5 overlaps the first cell. */
std::vector<Facet> RingStrip(double end_y) {
  Id next = 0;
  auto node = [&](double x, double y) { return Node{next++, Point{x, y, 0}}; };
  std::vector<std::array<Node, 2>> rungs{{node(0, 1), node(0, 0)}, {node(1, 1), node(1, 0)},
                                         {node(2, 1), node(2, 0)}, {node(3, 1), node(4, 0)},
                                         {node(3, 2), node(4, 2)}, {node(3, 3), node(4, 4)},
                                         {node(2, 3), node(2, 4)}, {node(1, 3), node(0, 4)},
                                         {node(1, 2), node(0, 2)}, {node(0.75, end_y), node(0.25, end_y)}};
  return Strip(rungs);
}

/*! A spiral strip of `turns` turns (radius growth `growth` per turn, width 0.5): overlapping when growth < 0.5. */
std::vector<Facet> SpiralStrip(double turns, double growth) {
  std::vector<std::array<Node, 2>> rungs;
  const int steps = int(24 * turns);
  for (int k = 0; k <= steps; ++k) {
    const double angle = 2 * std::acos(-1.0) * k / 24, radius = 1 + growth * k / 24;
    rungs.push_back(
        {Node{Id(2 * k), Point{radius * std::cos(angle), radius * std::sin(angle), 0}},
         Node{Id(2 * k + 1), Point{(radius + 0.5) * std::cos(angle), (radius + 0.5) * std::sin(angle), 0}}});
  }
  return Strip(rungs);
}

/*! A grid patch on the plane z = a x + b y (integer points, exact): random diagonals, holes, relabelled and flipped
 * triangles, an optional slit (duplicated points of different ids), a lifted vertex and a nonmanifold fin. */
std::vector<Facet> GridPatch(Random& random) {
  const int nx = Uniform(random, 1, 6), ny = Uniform(random, 1, 6), a = Uniform(random, -1, 2),
            b = Uniform(random, -1, 1);
  std::vector<Id> ids((nx + 1) * (ny + 1));
  for (size_t k = 0; k < ids.size(); ++k) ids[k] = 7 * Id(k) + 3;
  std::shuffle(ids.begin(), ids.end(), random);
  auto node = [&](int i, int j) {
    return Node{ids[j * (nx + 1) + i], Point{double(i), double(j), double(a * i + b * j)}};
  };
  const double hole = std::uniform_real_distribution<double>(0, 0.35)(random);
  std::vector<Facet> facets;
  Id next_facet = Id(Uniform(random, 0, 40));
  for (int i = 0; i < nx; ++i)
    for (int j = 0; j < ny; ++j) {
      const auto p = node(i, j), q = node(i + 1, j), r = node(i + 1, j + 1), s = node(i, j + 1);
      const bool diagonal = Chance(random, 0.5);
      const std::array<std::array<Node, 3>, 2> halves{
          diagonal ? std::array<Node, 3>{p, q, r} : std::array<Node, 3>{p, q, s},
          diagonal ? std::array<Node, 3>{p, r, s} : std::array<Node, 3>{q, r, s}};
      for (const auto& t : halves) {
        if (Chance(random, hole)) continue;
        Facet f{next_facet, Chance(random, 0.05) ? 1 : 0, t};
        next_facet += Id(Uniform(random, 1, 3));
        if (Chance(random, 0.03)) std::swap(f.v[1], f.v[2]);
        facets.push_back(f);
      }
    }
  if (ny >= 2 && Chance(random, 0.25)) {  // a slit along row `row` between the columns `from` and `to`
    const int row = Uniform(random, 1, ny - 1), from = Uniform(random, 0, nx - 1), to = Uniform(random, from + 1, nx);
    for (auto& f : facets) {
      bool above = true;
      for (const auto& n : f.v) above = above && n.p.y >= row && n.p.x >= from && n.p.x <= to;
      if (!above) continue;
      for (auto& n : f.v)
        if (n.p.y == row && n.p.x > from && n.p.x < to) n.id += 1000000;
    }
  }
  if (!facets.empty() && Chance(random, 0.1)) {  // lift one vertex out of the plane, consistently
    const Id lifted = facets[Uniform(random, 0, int(facets.size()) - 1)].v[0].id;
    for (auto& f : facets)
      for (auto& n : f.v)
        if (n.id == lifted) n.p.z += 1;
  }
  if (!facets.empty() && Chance(random, 0.1)) {  // a fin on an existing edge: three owners or a non-coplanar neighbour
    const auto f = facets[Uniform(random, 0, int(facets.size()) - 1)];
    facets.push_back({next_facet++, 0, {f.v[1], f.v[0], Node{999999, Point{f.v[0].p.x, f.v[0].p.y, f.v[0].p.z + 5}}}});
  }
  // Rare invalid inputs: the first loop's exceptions.
  if (!facets.empty() && Chance(random, 0.02)) facets[0].v[2] = facets[0].v[0];
  if (facets.size() > 1 && Chance(random, 0.02)) facets[1].id = facets[0].id;
  if (facets.size() > 1 && Chance(random, 0.02)) facets.back().v[0].p.x += 0.5;
  std::shuffle(facets.begin(), facets.end(), random);
  return facets;
}

/*! Random relabelling of the vertex and facet ids of fixed cases, and a random lift onto z = a x + b y. */
std::vector<Facet> Relabel(std::vector<Facet> facets, Random& random) {
  std::map<Id, Id> renamed;
  const int a = Uniform(random, -1, 1), b = Uniform(random, -1, 1);
  for (auto& f : facets) {
    f.id = 3 * f.id + Id(Uniform(random, 0, 2));
    for (auto& n : f.v) {
      const auto inserted = renamed.emplace(n.id, Id(Uniform(random, 0, 1 << 20)) * 4096 + renamed.size());
      n.id = inserted.first->second;
      n.p.z = a * n.p.x + b * n.p.y;
    }
  }
  std::shuffle(facets.begin(), facets.end(), random);
  return facets;
}

// ---- Copy of the interval arithmetic of CNativeAffineReference.cpp (anonymous there) -------------------------------
namespace interval {
using SU2NativeGeometry::detail::Adjacent;
struct Range {
  long double lo = 0, hi = 0;
};
Range Add(Range a, Range b) {
  if (a.lo == 0 && a.hi == 0) return b;
  if (b.lo == 0 && b.hi == 0) return a;
  return {Adjacent(a.lo + b.lo, false), Adjacent(a.hi + b.hi, true)};
}
Range Multiply(Range a, long double b) {
  if (b == 1) return a;
  if (b == -1) return {-a.hi, -a.lo};
  if ((b == 0 || (a.lo == 0 && a.hi == 0)) && std::isfinite(a.lo) && std::isfinite(a.hi) && std::isfinite(b)) return {};
  return b >= 0 ? Range{Adjacent(a.lo * b, false), Adjacent(a.hi * b, true)}
                : Range{Adjacent(a.hi * b, false), Adjacent(a.lo * b, true)};
}
Range Subtract(Range a, Range b) { return Add(a, {-b.hi, -b.lo}); }
Range Multiply(Range a, Range b) {
  if (a.lo == a.hi && std::isfinite(a.lo)) return Multiply(b, a.lo);
  if (b.lo == b.hi && std::isfinite(b.lo)) return Multiply(a, b.lo);
  const long double p[] = {a.lo * b.lo, a.lo * b.hi, a.hi * b.lo, a.hi * b.hi};
  return {Adjacent(*std::min_element(p, p + 4), false), Adjacent(*std::max_element(p, p + 4), true)};
}
Range DividePositive(Range a, long double d) {
  return Multiply(a, Range{Adjacent(1 / d, false), Adjacent(1 / d, true)});
}

using SU2NativeGeometry::plane_lift::Row;
/*! Test-only copy of the former `maximum` lambda of the lift (build 700); `charges` records its op.Work calls. */
long double OldMaximum(const Row& c, const std::array<Row, 3>& constraints, const Row& lower, const Row& upper,
                       long double threshold, std::vector<size_t>& charges) {
  charges.push_back(3);
  long double best = INFINITY;
  for (auto pivot : c) {
    Range value{pivot, pivot};
    for (unsigned i = 0; i < 3; ++i)
      value = Add(value, Multiply({lower[i], upper[i]}, Subtract({c[i], c[i]}, {pivot, pivot})));
    best = std::min(best, value.hi);
  }
  if (best > threshold) {
    auto certify = [&](unsigned e, long double mu, unsigned f, long double nu) {
      if (!std::isfinite(mu) || !std::isfinite(nu) || mu < 0 || nu < 0) return;
      charges.push_back(1);
      long double bound = -INFINITY;
      for (unsigned i = 0; i < 3; ++i) {
        const auto value =
            Add(Add({c[i], c[i]}, Multiply({mu, mu}, constraints[e][i])), Multiply({nu, nu}, constraints[f][i]));
        if (!std::isfinite(value.hi)) return;
        bound = std::max(bound, value.hi);
      }
      best = std::min(best, bound);
    };
    for (unsigned e = 0; e < 3; ++e) {
      for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = i + 1; j < 3; ++j) {
          const auto d = constraints[e][i] - constraints[e][j];
          if (d != 0) certify(e, (c[j] - c[i]) / d, e, 0);
        }
      for (unsigned f = e + 1; f < 3; ++f) {
        const auto a = constraints[e][0] - constraints[e][1], b = constraints[f][0] - constraints[f][1],
                   d = constraints[e][0] - constraints[e][2], e2 = constraints[f][0] - constraints[f][2];
        const auto determinant = a * e2 - d * b;
        if (determinant != 0)
          certify(e, ((c[1] - c[0]) * e2 - (c[2] - c[0]) * b) / determinant, f,
                  (a * (c[2] - c[0]) - d * (c[1] - c[0])) / determinant);
      }
    }
  }
  return best;
}
/*! The lift's contribution of one face for a residual height v (the same expression as the lift's face_bound). */
double FaceBound(long double v, long double denominator, double error, double slack) {
  return std::nextafter(double(Add(Add(DividePositive({0, v}, denominator), {error, error}), {0, slack}).hi), INFINITY);
}
}  // namespace interval

template <class T>
bool SameBits(T a, T b) {
  const size_t bytes =
      std::is_same<T, long double>::value && std::numeric_limits<long double>::digits == 64 ? 10 : sizeof(T);
  return std::memcmp(&a, &b, bytes) == 0;
}

/*! Old copy of the FinitePlaneReference constructor (build 700): its borders and components, or its exception. */
struct FinitePlaneResult {
  std::vector<Edge> borders;
  std::vector<Id> components;
};
FinitePlaneResult OldFinitePlane(const SU2NativeGeometry::AffineAuthority& authority,
                                 const std::vector<Facet>& facets) {
  using SU2NativeGeometry::AffineChart;
  const AffineChart chart(authority);
  auto values = [](Point p) { return std::array<double, 3>{p.x, p.y, p.z}; };
  auto flat_point = [](Point p) { return SU2Native2D::Point{p.x, p.y}; };
  if (authority.dimension != 3 || facets.empty())
    throw std::invalid_argument("Finite plane reference requires 3D facets.");
  FinitePlaneResult result;
  std::map<Id, Point> nodes;
  auto flat = facets;
  std::map<Edge, std::vector<Edge>> uses;
  std::map<Id, Point> physical;
  for (auto& f : flat) {
    f.marker = 0;
    for (auto& n : f.v) {
      if (chart.ErrorBound(n.p) > authority.maximum_error)
        throw std::invalid_argument("Finite plane vertex leaves its declared authority.");
      const auto original = physical.emplace(n.id, n.p);
      if (!original.second && values(original.first->second) != values(n.p))
        throw std::invalid_argument("Inconsistent shared finite plane vertex coordinates.");
      n.p = chart.Coordinates(n.p);
      const auto old = nodes.emplace(n.id, n.p);
      if (!old.second && values(old.first->second) != values(n.p))
        throw std::invalid_argument("Inconsistent finite plane vertex.");
    }
    if (SU2Native3D::Orientation(f.v[0].p, f.v[1].p, f.v[2].p, {0, 0, 1}) == 0)
      throw std::invalid_argument("Degenerate finite plane facet.");
    for (unsigned k = 0; k < 3; ++k) {
      Edge edge{f.v[k].id, f.v[(k + 1) % 3].id}, key = edge;
      std::sort(key.begin(), key.end());
      uses[key].push_back(edge);
    }
  }
  std::vector<SU2NativeBoundary2D::PolylineReference::Face> boundary;
  int orientation = 0;
  for (const auto& f : flat) {
    const int sign = SU2Native3D::Orientation(f.v[0].p, f.v[1].p, f.v[2].p, {0, 0, 1}) > 0 ? 1 : -1;
    if (orientation && sign != orientation) throw std::invalid_argument("Inconsistent finite plane facet orientation.");
    orientation = sign;
  }
  for (const auto& row : uses) {
    if (row.second.size() == 1) {
      auto edge = row.second[0];
      result.borders.push_back(edge);
      if (orientation < 0) std::swap(edge[0], edge[1]);
      boundary.push_back({{edge[0], flat_point(nodes.at(edge[0]))}, {edge[1], flat_point(nodes.at(edge[1]))}, 0});
    } else if (row.second.size() != 2 || row.second[0][0] != row.second[1][1] || row.second[0][1] != row.second[1][0])
      throw std::invalid_argument("Nonmanifold/inconsistently oriented finite plane edge.");
  }
  SU2NativeBoundary2D::ValidatePhysicalGraph(boundary);
  const auto reference = std::make_shared<PlanarReference>(std::move(flat));
  std::set<Id> roots;
  for (const auto& f : facets) roots.insert(reference->Canonical(f.id));
  result.components.assign(roots.begin(), roots.end());
  return result;
}

/*! Old and new FinitePlaneReference of one input: the same exception text or the same borders and components. */
bool CompareFinitePlane(const SU2NativeGeometry::AffineAuthority& authority, const std::vector<Facet>& facets) {
  std::string old_error, new_error;
  FinitePlaneResult before, after;
  try {
    before = OldFinitePlane(authority, facets);
  } catch (const std::invalid_argument& e) {
    old_error = e.what();
  }
  try {
    const SU2NativeGeometry::FinitePlaneReference plane(authority, facets);
    after = {FinitePlaneReferenceTestAccess::Borders(plane), FinitePlaneReferenceTestAccess::Components(plane)};
  } catch (const std::invalid_argument& e) {
    new_error = e.what();
  }
  CHECK(old_error == new_error);
  if (old_error.empty() && new_error.empty()) {
    CHECK(before.borders == after.borders);
    CHECK(before.components == after.components);
  }
  return !old_error.empty();
}
}  // namespace gb3

TEST_CASE("GB3 flat topology verdict equals ValidateSurfaceTopology on random triangle sets", "[GB3]") {
  gb3::Random random(20261208);
  size_t valid = 0, invalid = 0;
  for (int trial = 0; trial < 40000; ++trial) {
    std::vector<SU2Native3D::Face> triangles;
    const int vertices = gb3::Uniform(random, 3, 9), count = gb3::Uniform(random, 0, 9);
    for (int k = 0; k < count; ++k) {
      SU2Native3D::Face t{};
      do {
        for (auto& id : t) id = Id(gb3::Uniform(random, 0, vertices - 1));
      } while (t[0] == t[1] || t[0] == t[2] || t[1] == t[2]);
      triangles.push_back(t);
    }
    if (trial % 4 == 0) {  // a fan around vertex 0, open or closed (often valid), possibly broken
      triangles.clear();
      const int spokes = gb3::Uniform(random, 1, 7);
      const bool closed = spokes > 2 && gb3::Chance(random, 0.5);
      for (int k = 0; k < spokes; ++k) {
        const Id next = closed ? Id(1 + (k + 1) % spokes) : Id(2 + k);
        triangles.push_back({0, Id(1 + k), next});
      }
      if (gb3::Chance(random, 0.3)) triangles.erase(triangles.begin() + gb3::Uniform(random, 0, spokes - 1));
      if (gb3::Chance(random, 0.2)) triangles.push_back({Id(1), Id(2), Id(spokes + 2)});
      if (!triangles.empty() && gb3::Chance(random, 0.2)) std::swap(triangles[0][1], triangles[0][2]);
    }
    bool before = true;
    try {
      SU2Native3D::ValidateSurfaceTopology(triangles, false, SIZE_MAX, nullptr, true);
    } catch (const std::invalid_argument&) {
      before = false;
    }
    const bool after = SU2Native3D::planar_patch::OpenPatchTopologyValid(triangles);
    CHECK(before == after);
    (before ? valid : invalid)++;
  }
  CHECK(valid > 1000);
  CHECK(invalid > 1000);
}

TEST_CASE("GB3 flat edge owners, borders, distinct points and overlap pairs equal the map versions", "[GB3]") {
  using namespace SU2Native3D;
  gb3::Random random(7);
  for (int trial = 0; trial < 3000; ++trial) {
    // Edge owners: facet ids increasing, three distinct edges per facet.
    std::map<Edge, std::vector<Id>> owners;
    planar_patch::EdgeOwners flat;
    Id facet = 0;
    const int faces = gb3::Uniform(random, 0, 12), vertices = gb3::Uniform(random, 3, 8);
    for (int k = 0; k < faces; ++k) {
      facet += Id(gb3::Uniform(random, 1, 4));
      Face t{};
      do {
        for (auto& id : t) id = Id(gb3::Uniform(random, 0, vertices - 1));
      } while (t[0] == t[1] || t[0] == t[2] || t[1] == t[2]);
      for (size_t i = 0; i < 3; ++i) {
        const Edge key{std::min(t[i], t[(i + 1) % 3]), std::max(t[i], t[(i + 1) % 3])};
        owners[key].push_back(facet);
        flat.Add(key, facet);
      }
    }
    flat.Seal();
    for (Id a = 0; a < Id(vertices); ++a)
      for (Id b = a + 1; b < Id(vertices); ++b) {
        const auto found = owners.find({a, b});
        std::vector<Id> listed;
        for (Id id : flat.Of({a, b})) listed.push_back(id);
        CHECK(listed == (found == owners.end() ? std::vector<Id>{} : found->second));
      }
    // Oriented edge groups and the border.
    std::map<Edge, std::vector<Edge>> uses;
    std::vector<planar_patch::OrientedEdge> edges;
    const int count = gb3::Uniform(random, 0, 14);
    for (int k = 0; k < count; ++k) {
      Edge oriented{Id(gb3::Uniform(random, 0, 5)), Id(gb3::Uniform(random, 0, 5))};
      if (oriented[0] == oriented[1]) continue;
      Edge key = oriented;
      std::sort(key.begin(), key.end());
      uses[key].push_back(oriented);
      edges.push_back({key, oriented});
    }
    bool old_valid = true, new_valid = true;
    std::vector<Edge> old_border;
    for (const auto& entry : uses) {
      const auto& u = entry.second;
      if (u.size() == 1)
        old_border.push_back(u[0]);
      else if (u.size() != 2 || u[0][0] != u[1][1] || u[0][1] != u[1][0])
        old_valid = false;
    }
    CHECK(planar_patch::ComponentBorder(edges, new_valid) == old_border);
    CHECK(old_valid == new_valid);
    // Distinct points: the std::set insertion test, with -0 and +0.
    std::vector<std::array<double, 3>> points;
    std::set<std::array<double, 3>> set;
    bool distinct = true;
    const int n = gb3::Uniform(random, 0, 10);
    for (int k = 0; k < n; ++k) {
      std::array<double, 3> p{};
      for (auto& x : p) x = gb3::Uniform(random, -1, 1) * (gb3::Chance(random, 0.5) ? 0.5 : 1.0);
      if (p[0] == 0 && gb3::Chance(random, 0.5)) p[0] = -0.0;
      points.push_back(p);
      distinct = set.insert(p).second && distinct;
    }
    CHECK(planar_patch::DistinctPoints(points) == distinct);
    // Overlapping pairs of closed intervals: the sweep against the double loop.
    std::vector<std::array<double, 2>> spans;
    const int m = gb3::Uniform(random, 0, 16);
    for (int k = 0; k < m; ++k) {
      const double lo = gb3::Uniform(random, 0, 10) * 0.5, length = gb3::Uniform(random, 0, 4) * 0.5;
      spans.push_back({lo, lo + length});
    }
    std::set<std::pair<size_t, size_t>> expected, visited;
    for (size_t i = 0; i < spans.size(); ++i)
      for (size_t j = 0; j < i; ++j)
        if (!(spans[i][1] < spans[j][0] || spans[j][1] < spans[i][0])) expected.insert({i, j});
    size_t visits = 0;
    planar_patch::ForEachOverlappingPair(spans, [&](size_t i, size_t j) {
      CHECK(i > j);
      visited.insert({i, j});
      ++visits;
    });
    CHECK(visited == expected);
    CHECK(visits == expected.size());
  }
}

TEST_CASE("GB3 PlanarReference components and borders equal the former construction", "[GB3]") {
  gb3::Random random(20261209);
  gb3::PlanarStats stats;
  for (int trial = 0; trial < 3000; ++trial) gb3::ComparePlanar(gb3::GridPatch(random), stats);
  // Fixed contact cases (and their relabelled copies): touching, separated and overlapping strip ends; spirals.
  const std::vector<std::vector<SU2Native3D::Facet>> fixed{gb3::RingStrip(1),          gb3::RingStrip(1.25),
                                                           gb3::RingStrip(0.5),        gb3::SpiralStrip(0.8, 0.3),
                                                           gb3::SpiralStrip(1.5, 0.3), gb3::SpiralStrip(1.5, 0.7)};
  for (const auto& facets : fixed) {
    gb3::ComparePlanar(facets, stats);
    for (int copy = 0; copy < 20; ++copy) gb3::ComparePlanar(gb3::Relabel(facets, random), stats);
  }
  // The fixed cases decide as designed (one component each, or rejected by the cross-check).
  auto components = [](const std::vector<SU2Native3D::Facet>& facets) {
    return gb3::OldPlanarConstruction(facets, {}).boundaries.size();
  };
  CHECK(components(gb3::RingStrip(1)) == 0);
  CHECK(components(gb3::RingStrip(1.25)) == 1);
  CHECK(components(gb3::RingStrip(0.5)) == 0);
  CHECK(components(gb3::SpiralStrip(0.8, 0.3)) == 1);
  CHECK(components(gb3::SpiralStrip(1.5, 0.3)) == 0);
  CHECK(components(gb3::SpiralStrip(1.5, 0.7)) == 1);
  INFO("cases " << stats.cases << " thrown " << stats.thrown << " components " << stats.components << " nonconvex "
                << stats.nonconvex << " rejected " << stats.invalid_components);
  CHECK(stats.thrown > 20);
  CHECK(stats.components > 1000);
  CHECK(stats.nonconvex > 300);
  CHECK(stats.invalid_components > 100);
}

TEST_CASE("GB3 FinitePlaneReference borders, components and exceptions equal the former construction", "[GB3]") {
  gb3::Random random(11);
  size_t thrown = 0, built = 0;
  for (const auto& definition : Definitions()) {
    if (definition.dimension != 3) continue;
    const AffineChart chart(definition);
    for (int trial = 0; trial < 400; ++trial) {
      const int nx = gb3::Uniform(random, 1, 5), ny = gb3::Uniform(random, 1, 5);
      std::vector<Id> ids((nx + 1) * (ny + 1));
      for (size_t k = 0; k < ids.size(); ++k) ids[k] = 5 * Id(k) + 1;
      std::shuffle(ids.begin(), ids.end(), random);
      auto node = [&](int i, int j) {
        return SU2Native3D::Node{ids[j * (nx + 1) + i], chart.Lift({double(i), double(j), 0})};
      };
      std::vector<SU2Native3D::Facet> facets;
      const double hole = std::uniform_real_distribution<double>(0, 0.3)(random);
      for (int i = 0; i < nx; ++i)
        for (int j = 0; j < ny; ++j) {
          const auto p = node(i, j), q = node(i + 1, j), r = node(i + 1, j + 1), s = node(i, j + 1);
          for (const auto& t : {std::array<SU2Native3D::Node, 3>{p, q, r}, std::array<SU2Native3D::Node, 3>{p, r, s}})
            if (!gb3::Chance(random, hole))
              facets.push_back({Id(facets.size() * 2 + 1), gb3::Uniform(random, 0, 2), t});
        }
      if (facets.empty()) continue;
      auto pick = [&] { return gb3::Uniform(random, 0, int(facets.size()) - 1); };
      // Faults, several per case at random positions: the first in input order must decide the exception.
      if (gb3::Chance(random, 0.3)) facets[pick()].v[gb3::Uniform(random, 0, 2)].p = chart.Lift({0.5, 0.25, 0});
      if (gb3::Chance(random, 0.15)) facets[pick()].v[gb3::Uniform(random, 0, 2)].p.z += 1e-5;
      if (gb3::Chance(random, 0.15)) {
        auto& f = facets[pick()];
        const auto a = chart.Coordinates(f.v[0].p), b = chart.Coordinates(f.v[1].p);
        f.v[2] = {777777, chart.Lift({(a.x + b.x) / 2, (a.y + b.y) / 2, 0})};
      }
      if (gb3::Chance(random, 0.15)) {
        auto& f = facets[pick()];
        std::swap(f.v[1], f.v[2]);
      }
      if (gb3::Chance(random, 0.1)) facets.push_back(facets[pick()]);
      if (gb3::Chance(random, 0.1)) facets[pick()].v[0].p = chart.Lift({-0.5, -0.5, 0});
      std::shuffle(facets.begin(), facets.end(), random);
      (gb3::CompareFinitePlane(definition, facets) ? thrown : built)++;
    }
  }
  CHECK(thrown > 100);
  CHECK(built > 100);
}

TEST_CASE("GB3 plane-lift maximum: same bound bits and work charges as the former lambda", "[GB3]") {
  using gb3::interval::FaceBound;
  using gb3::interval::OldMaximum;
  using Range = gb3::interval::Range;
  using Row = SU2NativeGeometry::plane_lift::Row;
  using SU2NativeGeometry::detail::Adjacent;
  using SU2NativeGeometry::plane_lift::SimplexMaximum;
  gb3::Random random(42);
  std::uniform_real_distribution<double> unit(-1, 1), share(0, 1), exponent(-12, 0);
  size_t settled_cases = 0, refined_cases = 0, certified = 0;
  for (int trial = 0; trial < 200000; ++trial) {
    Row lower{}, upper{};
    std::array<Row, 3> constraints{};
    std::array<Range, 3> residual{};
    const double scale = std::pow(10.0, exponent(random));
    long double vertical = 0;
    for (unsigned i = 0; i < 3; ++i) {
      const double a = unit(random) * scale, b = unit(random) * scale;
      residual[i] = {std::min(a, b), std::max(a, b)};
      vertical = std::max(vertical, std::max(std::abs(residual[i].lo), std::abs(residual[i].hi)));
      lower[i] = share(random) * 0.5;
      upper[i] = gb3::Chance(random, 0.2) ? lower[i] : lower[i] + share(random) * (1 - lower[i]);
      for (auto& row : constraints) row[i] = gb3::Chance(random, 0.1) ? 0 : unit(random);
    }
    const long double denominator = 0.05 + share(random), threshold = std::pow(10.0, exponent(random)) * scale;
    const double error = gb3::Chance(random, 0.3) ? 0 : std::pow(10.0, -16 + 6 * share(random)) * scale;
    const double slack = std::pow(10.0, -16 + 8 * share(random)) * scale;
    const double unrefined = FaceBound(vertical, denominator, error, slack);
    const int choice = gb3::Uniform(random, 0, 5);
    const double bound = choice == 0   ? 0.0
                         : choice == 1 ? unrefined
                         : choice == 2 ? std::nextafter(unrefined, 0.0)
                         : choice == 3 ? unrefined * (1 + share(random))
                         : choice == 4 ? unrefined * share(random)
                                       : INFINITY;
    // The former lift: both maxima refined; then the face's update of `bound`.
    std::vector<size_t> old_charges, new_charges;
    const bool positive = std::any_of(residual.begin(), residual.end(), [](Range r) { return r.hi > 0; });
    const bool negative = std::any_of(residual.begin(), residual.end(), [](Range r) { return r.lo < 0; });
    auto values = [&](bool negate) {
      Row v;
      for (unsigned i = 0; i < 3; ++i) v[i] = negate ? -residual[i].lo : residual[i].hi;
      return v;
    };
    auto old_maximum = [&](bool negate) {
      return OldMaximum(values(negate), constraints, lower, upper, threshold, old_charges);
    };
    const long double old_vertical =
        std::min(vertical, std::max({0.L, positive ? old_maximum(false) : 0.L, negative ? old_maximum(true) : 0.L}));
    const double old_bound = std::max(bound, FaceBound(old_vertical, denominator, error, slack));
    // The new lift (P1 always, P2 when settled), as in the production code.
    const bool settled = std::isfinite(Adjacent(1 / denominator, true)) && std::isfinite(error) &&
                         std::isfinite(slack) && unrefined <= bound;
    auto new_maximum = [&](bool negate) {
      return SimplexMaximum<Range>(values(negate), constraints, lower, upper, threshold, !settled,
                                   [&](size_t n) { new_charges.push_back(n); });
    };
    const long double new_vertical =
        std::min(vertical, std::max({0.L, positive ? new_maximum(false) : 0.L, negative ? new_maximum(true) : 0.L}));
    const double new_bound = std::max(bound, FaceBound(new_vertical, denominator, error, slack));
    CHECK(gb3::SameBits(old_bound, new_bound));
    CHECK(old_charges == new_charges);
    if (!settled) {  // P1 alone: the refined height itself is bit-identical
      CHECK(gb3::SameBits(old_vertical, new_vertical));
      ++refined_cases;
    } else {
      ++settled_cases;
    }
    // P1 at the kernel level, both signs: identical result bits and charges with refine = true.
    for (bool negate : {false, true}) {
      std::vector<size_t> a, b;
      const auto x = OldMaximum(values(negate), constraints, lower, upper, threshold, a);
      const auto y = SimplexMaximum<Range>(values(negate), constraints, lower, upper, threshold, true,
                                           [&](size_t n) { b.push_back(n); });
      CHECK(gb3::SameBits(x, y));
      CHECK(a == b);
      certified += a.size() > 1;
    }
  }
  CHECK(settled_cases > 10000);
  CHECK(refined_cases > 10000);
  CHECK(certified > 10000);
}

// Hidden: the recorded groups of a reference sidecar (SU2_NATIVE_GB3_REFERENCE, e.g. the M6 m6.su2.native_ref of the
// G5 replays): the planar components of the whole reference and every affine plane group against the former code.
TEST_CASE("GB3 recorded M6 planar groups equal the former construction", "[.][GB3M6]") {
  using namespace SU2Native3D;
  const char* path = std::getenv("SU2_NATIVE_GB3_REFERENCE");
  REQUIRE(path);
  std::ifstream file(path, std::ios::binary);
  REQUIRE(file);
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  const auto state = DecodeReference(text);
  const auto definition = state.original->DefinitionHandle() ? state.original->DefinitionHandle() : state.original;
  std::set<Id> declared;
  for (const auto& row : definition->Analytic()) declared.insert(row.first);
  for (const auto& row : definition->Affine()) declared.insert(row.first);
  const auto before = gb3::OldPlanarConstruction(state.facets, declared);
  const auto after = gb3::NewPlanarConstruction(*definition, declared);
  CHECK(before == after);
  // The affine plane groups, in the constructor's order: (identity, marker) keys, facets in facet-id order.
  std::map<std::pair<Id, int>, std::vector<Facet>> groups;
  std::map<Id, SU2NativeGeometry::AffineAuthority> definitions;
  for (const auto& row : definition->Affine()) {
    definitions.emplace(row.second.identity, row.second);
    const auto& f = definition->Get(row.first);
    groups[{row.second.identity, f.marker}].push_back(f);
  }
  const auto& domains = PlanarReferenceTestAccess::AffineDomains(*definition);
  REQUIRE(domains.size() == groups.size());
  size_t slot = 0, borders = 0;
  for (const auto& group : groups) {
    const auto old = gb3::OldFinitePlane(definitions.at(group.first.first), group.second);
    CHECK(old.borders == FinitePlaneReferenceTestAccess::Borders(*domains[slot]));
    CHECK(old.components == FinitePlaneReferenceTestAccess::Components(*domains[slot]));
    borders += old.borders.size();
    ++slot;
  }
  std::cout << "GB3_M6 facets=" << state.facets.size() << " declared=" << declared.size()
            << " planar_components=" << after.boundaries.size() << " nonconvex=" << after.nonconvex.size()
            << " plane_groups=" << groups.size() << " plane_borders=" << borders << std::endl;
}
