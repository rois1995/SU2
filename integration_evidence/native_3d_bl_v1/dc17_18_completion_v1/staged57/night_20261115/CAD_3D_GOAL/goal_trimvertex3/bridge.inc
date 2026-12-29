#include <chrono>
#include "../../../Common/include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../Common/include/adaptation/CNativeMarkerTolerance3D.hpp"

TEST_CASE("A CAD junction survives the real volume split, exchange and reload", "[.][BridgeReplay]") {
  using namespace SU2Native3D;
  World world;
  REQUIRE(world.size == 6);
  const auto start = std::chrono::steady_clock::now();
  const auto stage = [&](const char* name) {
    if (!world.rank) std::cout << "BRIDGE_TIME step=" << name << " elapsed="
      << std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count() << std::endl;
  };
  constexpr size_t ceiling = size_t(19073) << 20;
  constexpr Edge edge{600,601};
  size_t peak = 0;
  bool loaded = false;
  std::string reason;
  ReferenceState state;
  if (!LoadReference("../goal_fresh2/initial.native_ref",state,loaded,reason,ceiling,0,peak,true)) FAIL(reason << " peak " << peak);
  REQUIRE(loaded);
  stage("load");
    std::set<int> planes,excluded;
    for (size_t i=0; i<state.marker_names.size(); ++i) {
      if (state.marker_names[i]=="Symmetry") planes.insert(i);
      if (state.marker_names[i]=="Farfield") excluded.insert(i);
    }
    double maximum=0;
    const auto include=[&](Point p){maximum=std::max({maximum,std::abs(p.x),std::abs(p.y),std::abs(p.z)});};
    for (const auto& item:state.original->Facets())
      for (const auto& node:item.second.v) include(node.p);
    for (const auto& item:state.original->Parameters()->Geometry().Curves())
      for (const auto& point:item.second) include(point);
    MarkerTolerance3D table({{"Fuselage",0.05},{"WingLower",0.02},{"WingUpper",0.02},{"WingTEIB",0.005},
                             {"WingTEOB",0.005},{"WingTip",0.01},{"Farfield",50.0},{"Symmetry",1.0}},
                            state.marker_names,maximum);
    active_marker_tolerance=&table;
    auto ref=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,std::getenv("SU2_NATIVE_CAD_TEST_MIXED"),"IN",excluded);

  stage("cad");
  const auto& original = *ref->Parameters();
  REQUIRE(original.Mobility().version == 2);
  REQUIRE(original.Mobility().features.count(edge));
  local::BLFreeBase base;
  if (!local::ReadBLFreeBase(world,"../goal_fresh2/input.bin",ref,ceiling,base,reason)) FAIL(reason << " peak " << peak);
  stage("base");
  REQUIRE(base.reference->Parameters()->Payload() == original.Payload());
  auto& work = base.working;
  auto sum = [&](size_t n) { return world.reduce<uint64_t>(n,CPassiveComm::Op::SUM); };
  REQUIRE(sum(work.size()) == 1224216);
  Id largest = 0;
  size_t ring = 0;
  for (const auto& row : work) {
    unsigned hits = 0;
    for (const auto& v : row.second.cell.v) {
      largest = std::max(largest,v.id);
      if (v.id == edge[0] || v.id == edge[1]) ++hits;
    }
    ring += hits==2;
  }
  REQUIRE(sum(ring) == 2);
  REQUIRE(sum(ring!=0) == 1);
  const int owner = world.maximum(ring ? world.rank : -1);
  const Id last = world.reduce<uint64_t>(largest,CPassiveComm::Op::MAX);
  local::IdSequence ids(last,world.rank,world.size);
  local::IdSequence cells(world.reduce<uint64_t>(work.rbegin()->first,CPassiveComm::Op::MAX),world.rank,world.size);
  const Id id = world.reduce<uint64_t>(ring ? ids.Peek() : 0, CPassiveComm::Op::MAX);
  SU2NativeGeometry::AtlasBudget budget;
  budget.maximum_bytes = ceiling;
  budget.maximum_integer_bits = local::SurfaceAtlasIntegerBits();
  budget.maximum_work = 65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
  local::StateSurfaceGeometry geometry(base.reference,budget);
  local::MemoryBudget memory{ceiling,0,sizeof(Owned::value_type)+4*sizeof(void*)};
  const auto charge = [&] { return memory.OwnedBytes(work.size()) + ref->ResidentBytes() + geometry.ResidentBytes(); };
  const Edge refused[] = {{600,601},{5601,5602},{5622,5623},{5646,5647},{5755,5756},{5779,5780},
                          {8233,9675},{25533,42443}};
  for (const auto& pair : refused) {
    const auto faces = original.IncidentFaces(pair);
    REQUIRE((faces[0] && faces[1]));
    const auto a = original.Find(pair[0])->node, b = original.Find(pair[1])->node;
    const auto query = SU2NativeCAD::ProjectCurveSplit(original,*original.Find(a.id),*original.Find(b.id),
                                                      faces[0]->facet,faces[1]->facet,{id,Midpoint(a.p,b.p)});
    REQUIRE(query.point);
    const auto& bp = *query.point;
    const auto* alias = original.Find(bp.binding.feature);
    const auto actual = geometry.Place({a,b},{*faces[0],*faces[1]},id);
    size_t invalid=0,count=0;
    for (const auto& row : work) {
      auto nodes = row.second.cell.v;
      int mask=0;
      for (const auto& v : nodes) mask |= v.id==a.id ? 1 : v.id==b.id ? 2 : 0;
      if (mask!=3) continue;
      for (auto& end : nodes) if (end.id==a.id || end.id==b.id) {
        const auto old=end;
        end=bp.node;
        ++count;
        invalid+=Orientation(nodes[0].p,nodes[1].p,nodes[2].p,nodes[3].p)<=0;
        end=old;
      }
    }
    const auto total=sum(count), bad=sum(invalid);
    if (!world.rank) std::cout << "BRIDGE_CHECK edge=" << a.id << ',' << b.id << " dim=" << bp.binding.dimension
        << " key=" << bp.binding.feature << " alias=" << bool(alias) << " children=" << total << " invalid=" << bad
        << " result=" << int(actual.refusal) << " reason=" << actual.reason << std::endl;
    CHECK(bp.binding.dimension==0);
    CHECK((alias && alias->binding.dimension==0 && alias->binding.version==7 &&
           alias->binding.feature==bp.binding.feature));
    CHECK(original.Find(bp.node.p)==nullptr);
    CHECK(actual.Accepted());
    CHECK((pair == edge) != original.FrozenSeamEdge(pair));
    if (pair == edge) continue;
    std::array<SurfaceFace,2> parents{*faces[0],*faces[1]};
    std::array<SurfaceFace,4> children;
    BoundaryPoints points;
    size_t i = 0;
    for (const auto& face : parents) {
      for (Id vertex : face.v) points.emplace(vertex,*original.Find(vertex));
      for (Id end : pair) {
        auto child = face;
        *std::find(child.v.begin(),child.v.end(),end) = id;
        children[i++] = child;
      }
    }
    points.emplace(id,bp);
    CHECK_NOTHROW(original.CheckSeamSplit(pair,parents,children,points,id));
    points.at(id).node.p.x += .00001;
    CHECK_THROWS_WITH(original.CheckSeamSplit(pair,parents,children,points,id),SU2NativeGeometry::FrozenSeamChanged);
    points.at(id) = bp;
    points.at(id).binding.feature = 63;
    REQUIRE(original.CADAttachment()->model->EvaluateVertex(63,points.at(id).node.p));
    CHECK_THROWS_WITH(original.CheckSeamSplit(pair,parents,children,points,id),SU2NativeGeometry::FrozenSeamChanged);
  }
  const auto* mapped = geometry.Find(63);
  REQUIRE(mapped);
  REQUIRE(mapped->binding.version == 7);
  REQUIRE(mapped->binding.dimension == 0);
  REQUIRE(mapped->binding.feature == 63);
  const auto faces = original.IncidentFaces(edge);
  REQUIRE((faces[0] && faces[1]));
  const auto proposal = geometry.Place({original.Find(600)->node,original.Find(601)->node},{*faces[0],*faces[1]},id);
  INFO(proposal.reason);
  REQUIRE(proposal.Accepted());
  REQUIRE(proposal.point.binding.feature == 63);
  REQUIRE(proposal.point.binding.dimension == 0);
  REQUIRE(SU2NativeGeometry::IsCADBinding(proposal.point.binding));
  REQUIRE(proposal.children.size() == 2);
  REQUIRE(world.maximum(!geometry.Feature(edge)) == 0);
  if (!world.rank) std::cout << "BRIDGE_OFFER owner=" << owner << " mesh=" << last << " id=" << id << std::endl;
  {
    const auto meeting = local::MeetBorderPoints(world,work,memory);
    auto remote = local::GatherRemoteSurface(world,work,local::SurfaceContactMargin(geometry.Tolerance()),memory,
                                             charge(),true,true);
    SplitBridge(world,owner,work,meeting,geometry,edge,ids,cells,remote);
    geometry.Exchange(world,memory,charge());
  }
  REQUIRE(sum(work.size()) == 1224218);
  REQUIRE(world.maximum(!geometry.Find(id)) == 0);
  REQUIRE(geometry.Dimension(id) == 0);
  REQUIRE_FALSE(geometry.Feature(edge));
  for (Id a : edge) REQUIRE(geometry.Feature({a,id}));
  for (bool same_key : {false,true}) {
    local::SurfacePlacement duplicate;
    duplicate.point = proposal.point;
    duplicate.point.node.id = id+7;
    if (same_key) duplicate.point.node.p.x += .01;
    else duplicate.point.binding.feature++;
    REQUIRE_THROWS_WITH(geometry.Accept(std::move(duplicate)), "Native local surface attempted a duplicate or refused publication.");
  }
  const auto contacts = local::VerifyPassContact(world,work,memory,charge(),true);
  const auto rebuilt = local::BuildSurfaceState(world,work,geometry,memory,memory.OwnedBytes(work.size())+ref->ResidentBytes());
  REQUIRE(rebuilt.state);
  REQUIRE(rebuilt.splits == 1);
  const auto& after = *rebuilt.state;
  REQUIRE(after.Surface().size() == original.Surface().size()+2);
  REQUIRE(after.Records().size() == original.Records().size()+1);
  REQUIRE(after.Coverage().traces.size() == original.Coverage().traces.size()+1);
  REQUIRE(after.Find(63)->binding.version == 7);
  REQUIRE(after.Find(id)->binding.version == 100);
  if (!world.rank) std::cout << "BRIDGE_VOLUME cells=1224218 contact=" << contacts.verify_calls
      << " traces=" << after.Coverage().traces.size() << " peak=" << rebuilt.modeled_peak << std::endl;
  state.original = ref->WithParameterState(rebuilt.state);
  WriteReference("bridge.native_ref",state,ceiling);
  stage("write");
  ReferenceState disk;
  if (!LoadReference("bridge.native_ref",disk,loaded,reason,ceiling,0,peak,true)) FAIL(reason << " peak " << peak);
  REQUIRE(loaded);
  stage("read");
  disk.original = SU2NativeCAD::AttachCADToExistingReference(disk.original,disk.facets,planes,
                     std::getenv("SU2_NATIVE_CAD_TEST_MIXED"),"IN",excluded);
  const auto* restart = disk.original->Parameters();
  stage("reattach");
  REQUIRE(restart->Payload() == after.Payload());
  for (Id a : edge) {
    const auto f = restart->IncidentFaces({a,id});
    REQUIRE((f[0] && f[1]));
    const auto first = restart->Find(a)->node;
    const auto second = restart->Find(id)->node;
    const auto next = SU2NativeCAD::ProjectCurveSplit(*restart,*restart->Find(a),*restart->Find(id),
                                     f[0]->facet,f[1]->facet,{id+9,Midpoint(first.p,second.p)});
    REQUIRE(next.point);
    REQUIRE(next.point->binding.dimension == 1);
    REQUIRE(next.point->binding.feature == (a==600 ? 69 : 70));
  }
  stage("children");
  WriteReference("resume.native_ref",disk,ceiling);
  stage("done");
  if (!world.rank) std::cout << "BRIDGE_RESTORED children=69,70 bytes=" << restart->Payload().size() << std::endl;
  active_marker_tolerance=nullptr;
}
