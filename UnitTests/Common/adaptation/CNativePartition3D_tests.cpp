/*!
 * \file CNativePartition3D_tests.cpp
 * \brief Weighted tetrahedral dual graphs, explicit subsets, byte preservation and rejection.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativePartition3D.hpp"
#include "../../../Common/include/adaptation/CNativeEngine3D.hpp"
#include "../../../Common/include/adaptation/CNativeImport3D.hpp"
#include "../../../Common/include/adaptation/CNativeGenerationProgress3D.hpp"
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
using namespace SU2Native3D;
namespace {
std::vector<char> Bytes(OwnedCell row) { std::vector<char> b;RecordStream s(b);s(row);return b; }
std::vector<char> Bytes(const Owned& rows) { std::vector<char> b;RecordStream s(b);for(auto r:rows) s(r.second);return b; }
std::vector<char> Bytes(const std::vector<DonorCell>& rows) { std::vector<char> b;RecordStream s(b);for(auto r:rows) s(r);return b; }
void Log(World& world,const std::string& text) {
  const auto b=CPassiveComm::Allgatherv(std::vector<char>(text.begin(),text.end()),nullptr,world.comm);
  if (!world.rank && !b.empty()) std::cout.write(b.data(),b.size())<<std::flush;
}
std::array<Face,4> Faces(Cell c) {auto v=c.v;return {{{v[1].id,v[2].id,v[3].id},{v[0].id,v[3].id,v[2].id},
    {v[0].id,v[1].id,v[3].id},{v[0].id,v[2].id,v[1].id}}};}
Owned Grid(int n) {
  Owned result;const std::array<unsigned,6> ring{1,2,3,7,4,5};
  auto node=[&](int x,int y,int z) { return Node{(Id(1)<<56)+Id((z*(n+1)+y)*(n+1)+x),{double(x)/n,double(y)/n,double(z)/n}}; };
  for (int z=0;z<n;++z) for (int y=0;y<n;++y) for (int x=0;x<n;++x) {
    const std::array<Node,8> v{{node(x,y,z),node(x+1,y,z),node(x+1,y+1,z),node(x,y+1,z),
        node(x,y,z+1),node(x+1,y,z+1),node(x+1,y+1,z+1),node(x,y+1,z+1)}};
    for (size_t k=0;k<6;++k) {
      const Id index=6*Id((z*n+y)*n+x)+k,id=(Id(1)<<60)+13*index;
      OwnedCell row;row.cell={id,{v[0],v[6],v[ring[k]],v[ring[(k+1)%6]]}};row.version=(Id(1)<<55)+index%49;
      auto& t=row.cell.v;
      if (Orientation(t[0].p,t[1].p,t[2].p,t[3].p)<0) std::swap(t[0],t[1]);
      const auto faces=Faces(row.cell);std::map<Id,Point> p;for(auto v:t)p.emplace(v.id,v.p);
      for(size_t i=0;i<4;++i) {
        row.physical[i].facet=900000+index*4+i;  // Preserve even unused payload fields.
        const auto f=faces[i];
        for(size_t axis=0;axis<3;++axis) for(double side:{0.,1.}) {
          auto coord=[&](Id id) {auto q=p.at(id);return axis==0?q.x:axis==1?q.y:q.z;};
          if(coord(f[0])==side && coord(f[1])==side && coord(f[2])==side)
            row.physical[i]={true,1000+2*axis+Id(side)};
        }
      }
      result.emplace(id,row);
    }
  }
  return result;
}
Owned Layout(const Owned& all,World& world,int layout) {
  const int owners=layout==0?1:layout==1?std::max(1,world.size-1):world.size;
  Owned result;size_t i=0;for(auto r:all) {if(i++%owners==unsigned(world.rank))result.emplace(r);}
  return result;
}
uint32_t Prescribed(OwnedCell row) {return Centroid(row.cell).x<.5 ? 4 : 1;}
void Rows(const std::string& label,const char* stage,World& world,const Owned& rows) {
  std::ostringstream s;
  for(auto r:rows) {
    s<<"PART_ROW "<<label<<' '<<stage<<' '<<world.rank<<' '<<Prescribed(r.second)<<' ';
    for(unsigned char c:Bytes(r.second))s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c);
    s<<std::dec<<'\n';
  }
  Log(world,s.str());
}
}
TEST_CASE("Native tetrahedral weights preserve sensor volume and compose every actual sample", "[NativeMesh3D][NativePartition3D]") {
  const auto all=Grid(1);std::vector<DonorCell> source;std::vector<Cell> cells;
  for(auto r:all) {DonorCell d;d.cell=r.second.cell;d.sensor.fill({1,0,0,1,0,1});source.push_back(d);cells.push_back(d.cell);}
  FrozenField plain(source);const auto weights=WorkWeights(cells,plain);CHECK(weights.size()==6);
  uint64_t calls=0;
  FrozenField thin(source,[&](Point p,Tensor m) {++calls;if(p.z==0)m.zz=1e12;return m;});
  const auto first=WorkWeights(cells,thin);const auto second=WorkWeights(cells,thin);
  CHECK(calls==60);CHECK(thin.Statistics().requests==60);CHECK(thin.Statistics().hits>=30);CHECK(first==second);
  for(size_t i=0;i<6;++i) {CHECK(first[i]>weights[i]);CHECK(first[i]<100);}
  CHECK(plain.Statistics().compositions==0);
  FrozenField strong(source,[&](Point,Tensor) {return Tensor{NAN,0,0,1,0,1};});
  CHECK_THROWS(WorkWeights(cells,strong));CHECK_THROWS(WorkWeights(std::vector<Cell>(129,cells[0]),plain));
  auto bad=cells;std::swap(bad[0].v[0],bad[0].v[1]);CHECK_THROWS(WorkWeights(bad,plain));
  // Sensor refinement strength is retained in volume demand, unlike a sampled thin geometric constraint.
  for(auto& d:source)d.sensor.fill({1,0,0,1,0,1e12});FrozenField fine(source);
  for(auto weight:WorkWeights(cells,fine))CHECK(weight==MaximumPartitionWeight);
}
TEST_CASE("Native vertex-star census returns exact global incidence atomically", "[NativeDistributed3D][NativePartition3D]") {
  World world;const auto all=Grid(1);std::map<Id,uint64_t> expected;
  for(const auto& row:all)for(const auto& node:row.second.cell.v)++expected[node.id];
  for(int layout:{0,1,2}) {
    const auto input=Layout(all,world,layout);std::set<Id> local_vertices;
    for(const auto& row:input)for(const auto& node:row.second.cell.v)local_vertices.insert(node.id);
    std::map<Id,uint64_t> output{{UINT64_MAX,77}};std::string reason;
    REQUIRE(VertexStarSizes(world,input,output,reason));CHECK(reason.empty());CHECK(output.size()==local_vertices.size());
    for(Id vertex:local_vertices)CHECK(output.at(vertex)==expected.at(vertex));
  }
  const auto input=Layout(all,world,0);std::map<Id,uint64_t> unchanged{{123456,789}};const auto saved=unchanged;
  std::string reason;CHECK_FALSE(VertexStarSizes(world,input,unchanged,reason,1));
  CHECK(unchanged==saved);CHECK_FALSE(reason.empty());
}
TEST_CASE("Native tetrahedral partition migrates two constraints with atomic records and explicit worlds", "[NativeDistributed3D][NativePartition3D]") {
  World world;const auto all=Grid(4);
  for(int layout:{0,1,2}) for(int parts:std::set<int>{1,world.size,std::max(1,world.size-1),std::max(1,world.size/2)}) {
    auto input=Layout(all,world,layout);const auto saved=Bytes(input);std::vector<uint32_t> weights;
    for(auto r:input)weights.push_back(Prescribed(r.second));
    PartitionStats rejected;std::string reason;
    CHECK_FALSE(Repartition(world,input,weights,parts,rejected,reason,world.rank==0?1:SIZE_MAX));
    CHECK(Bytes(input)==saved);CHECK_FALSE(reason.empty());
    PartitionStats stats;
    REQUIRE(Repartition(world,input,weights,parts,stats,reason));CHECK(reason.empty());
    CHECK(std::accumulate(stats.cells_after.begin(),stats.cells_after.end(),uint64_t(0))==384);
    CHECK(std::accumulate(stats.work_after.begin(),stats.work_after.end(),uint64_t(0))==960);
    CHECK(stats.destinations.size()==weights.size());CHECK(stats.maximum_native_bytes>0);
    CHECK(stats.total_seconds>=stats.graph_seconds+stats.partition_seconds+stats.migration_seconds-1e-12);
    for(auto r:input)CHECK(Bytes(r.second)==Bytes(all.at(r.first)));
    if(world.rank>=parts)CHECK(input.empty());
    CHECK(*std::max_element(stats.cells_after.begin(),stats.cells_after.end())<=1.30*384/parts);
    CHECK(*std::max_element(stats.work_after.begin(),stats.work_after.end())<=1.30*960/parts);
    const std::string name="grid4_l"+std::to_string(layout)+"_m"+std::to_string(parts);
    Rows(name,"input",world,Layout(all,world,layout));Rows(name,"output",world,input);
    std::ostringstream log;
    log<<std::setprecision(17)<<"PART_PROFILE case="<<name<<" rank="<<world.rank<<" ranks="<<world.size<<" parts="<<parts
        <<" total_s="<<stats.total_seconds<<" graph_s="<<stats.graph_seconds<<" partition_s="<<stats.partition_seconds
        <<" migration_s="<<stats.migration_seconds<<" other_s="<<stats.other_seconds<<" directory_nested_s="<<stats.directory_seconds
        <<" native_bytes="<<stats.maximum_native_bytes<<" arcs="<<stats.graph_arcs<<" edgecut="<<stats.edgecut
        <<" moved="<<stats.moved_cells<<" cells_after="<<stats.cells_after[world.rank]<<" work_after="<<stats.work_after[world.rank]<<'\n';
    Log(world,log.str());
  }
}
TEST_CASE("Sole native destination preserves cells and donors with uniform routing weights", "[NativeDistributed3D][NativePartition3D]") {
  World world; const auto all=Grid(1);
  for(int layout:{0,1,2}) {
    const auto original=Layout(all,world,layout); auto uniform=original,weighted=original;
    std::vector<uint32_t> unit(original.size(),1),work,geometry;
    std::vector<DonorCell> donors;
    for(const auto& row:original) {
      work.push_back(Prescribed(row.second));geometry.push_back(MaximumPartitionWeight);
      DonorCell donor;donor.cell=row.second.cell;donor.sensor.fill({2,0,0,3,0,4});donors.push_back(donor);
    }
    PartitionStats a,b;std::string reason;
    REQUIRE(Repartition(world,weighted,work,1,a,reason,SIZE_MAX,0,geometry));
    REQUIRE(Repartition(world,uniform,unit,1,b,reason));
    CHECK(a.destinations==b.destinations);CHECK(Bytes(uniform)==Bytes(weighted));
    CHECK(uniform.size()==(world.rank==0?all.size():0));
    CHECK(std::all_of(b.destinations.begin(),b.destinations.end(),[](int rank){return rank==0;}));
    std::vector<std::vector<DonorCell>> send(world.size);size_t j=0;
    for(const auto& donor:donors)send.at(b.destinations.at(j++)).push_back(donor);
    bool admitted=false;auto received=world.exchange(send,&admitted,SIZE_MAX,0);REQUIRE(admitted);
    CHECK(received.size()==uniform.size());
    for(const auto& donor:received) {
      CHECK(Bytes(OwnedCell{donor.cell})==Bytes(OwnedCell{all.at(donor.cell.id).cell}));
      for(const auto& tensor:donor.sensor)CHECK(tensor.xx==2);
    }
    auto rejected=original;const auto saved=Bytes(rejected);PartitionStats refusal;
    CHECK_FALSE(Repartition(world,rejected,unit,1,refusal,reason,world.rank==0?1:SIZE_MAX));
    CHECK(Bytes(rejected)==saved);
  }
}
TEST_CASE("Geometry work attributes closed flat surface faces and edge shares once", "[NativePartition3D][NativeGeometryWeight3D]") {
  auto cells=Grid(1);std::vector<Facet> facets;
  for(auto& item:cells) {
    auto& row=item.second;const auto faces=Faces(row.cell);
    for(unsigned k=0;k<4;++k)if(row.physical[k].present) {
      Facet facet;facet.id=facets.size();row.physical[k].facet=facet.id;
      for(unsigned j=0;j<3;++j)for(const auto& node:row.cell.v)if(node.id==faces[k][j])facet.v[j]=node;
      facets.push_back(facet);
    }
  }
  const PlanarReference reference(facets);const std::array<Tensor,4> metric{{Tensor{},Tensor{},Tensor{},Tensor{}}};
  const auto saved=Bytes(cells);double operations=0,work=0;uint64_t faces=0;
  for(const auto& item:cells) {
    const auto a=EstimateGeometryWork(item.second,metric,reference,1e-4);
    const auto b=EstimateGeometryWork(item.second,metric,reference,1e-4);
    std::array<long double,6> lengths{};unsigned slot=0;
    for(unsigned i=0;i<4;++i)for(unsigned j=i+1;j<4;++j)
      lengths[slot++]=std::max(MetricNorm(item.second.cell.v[i].p,item.second.cell.v[j].p,metric[i]),
                              MetricNorm(item.second.cell.v[i].p,item.second.cell.v[j].p,metric[j]));
    const auto frozen=EstimateGeometryWork(item.second,reference,1e-4,lengths);
    CHECK(a.operations==b.operations);CHECK(a.work==b.work);CHECK(a.faces==b.faces);
    CHECK(frozen.operations==a.operations);CHECK(frozen.work==a.work);CHECK(frozen.faces==a.faces);
    CHECK(a.cross_chart_faces==0);operations+=a.operations;work+=a.work;faces+=a.faces;
    auto changed=lengths;changed.fill(2.0L);
    CHECK(EstimateGeometryWork(item.second,reference,1e-4,changed).work!=frozen.work);
    changed[0]=0;CHECK_THROWS(EstimateGeometryWork(item.second,reference,1e-4,changed));
    changed[0]=std::numeric_limits<long double>::quiet_NaN();
    CHECK_THROWS(EstimateGeometryWork(item.second,reference,1e-4,changed));
    std::array<long double,6> missing{};CHECK_THROWS(EstimateGeometryWork(item.second,reference,1e-4,missing));
  }
  CHECK(faces==12);CHECK(operations==Approx(30));CHECK(work>0);CHECK(Bytes(cells)==saved);
  auto definition=std::make_shared<PlanarReference>(facets);std::map<Id,double> errors;
  for(const auto& f:facets)errors.emplace(f.id,1e-12);
  auto authority=std::make_shared<SU2NativeGeometry::MappedFacetReference>(definition,errors,1);
  BoundaryPoints points;std::vector<SurfaceFace> surface;
  for(const auto& f:facets){SurfaceFace face;face.facet=f.id;
    for(unsigned k=0;k<3;++k){face.v[k]=f.v[k].id;points.emplace(f.v[k].id,BoundaryPoint{f.v[k],authority->Vertex(f.v[k].id)});}
    surface.push_back(face);}
  auto state=std::make_shared<BoundaryParameterState>(authority,points,surface);
  auto mapped=PlanarReference::WithParameters(definition,state);double mapped_operations=0;
  const auto before_query=authority->GeometryStatsSnapshot();
  for(const auto& item:cells) {
    mapped_operations+=EstimateGeometryWork(item.second,metric,*mapped,1e-4).operations;
    std::array<long double,6> lengths{};unsigned slot=0;
    for(unsigned i=0;i<4;++i)for(unsigned j=i+1;j<4;++j)
      lengths[slot++]=std::max(MetricNorm(item.second.cell.v[i].p,item.second.cell.v[j].p,metric[i]),
                              MetricNorm(item.second.cell.v[i].p,item.second.cell.v[j].p,metric[j]));
    CHECK(EstimateGeometryWork(item.second,*mapped,1e-4,lengths).operations==
          EstimateGeometryWork(item.second,metric,*mapped,1e-4).operations);
  }
  const auto after_query=authority->GeometryStatsSnapshot();
  CHECK(mapped_operations==Approx(38)); // 12 faces, 18 edges, 8 vertices, each attributed once.
  CHECK(authority->GeometryStatsSnapshot().upper_calls==0);
  CHECK(after_query.upper_calls==before_query.upper_calls);CHECK(after_query.full_calls==before_query.full_calls);
  CHECK(after_query.scope_builds==before_query.scope_builds);CHECK(after_query.facet_misses==before_query.facet_misses);
  World world;auto local=Layout(cells,world,0);
  for(auto& row:local){row.second.sensor_present=true;row.second.sensor.fill(Tensor{});}
  DonorImport source(world);BridgeStats prediction;std::string reason;std::vector<uint32_t> weights,geometry_weights;
  REQUIRE(WorkingWeights(world,local,source,weights,reason,prediction,{},SIZE_MAX,0,true,mapped.get(),1e-4,&geometry_weights));
  CHECK(weights.size()==local.size());CHECK(geometry_weights.size()==local.size());
  CHECK(prediction.requests==5*local.size());CHECK(prediction.geometry_weight_scale>0);
  for(auto w:geometry_weights){CHECK(w>0);CHECK(w<=MaximumPartitionWeight);}
  for(auto w:weights)CHECK(w==WorkWeights({cells.begin()->second.cell},[](Point){return FieldSample{};}).front());
  auto interior=cells.begin()->second;for(auto& face:interior.physical)face.present=false;
  const auto empty=EstimateGeometryWork(interior,metric,reference,1e-4);
  CHECK(empty.faces==0);CHECK(empty.operations==0);CHECK(empty.work==0);
  CHECK_THROWS(EstimateGeometryWork(interior,metric,reference,0));
}

TEST_CASE("Geometry partition weight failures preserve outputs collectively", "[NativePartition3D][NativeGeometryWeight3D]") {
  World world;const auto cells=Layout(Grid(1),world,0);DonorImport source(world);BridgeStats stats;std::string reason;
  const PlanarReference geometry(std::vector<Facet>{{0,0,{{{0,{0,0,0}},{1,{1,0,0}},{2,{0,1,0}}}}}});
  std::vector<uint32_t> work{11},geometric{17};
  CHECK_FALSE(WorkingWeights(world,cells,source,work,reason,stats,{},1,0,true,&geometry,1e-4,&geometric));
  CHECK(work==std::vector<uint32_t>{11});CHECK(geometric==std::vector<uint32_t>{17});
  CHECK_FALSE(WorkingWeights(world,cells,source,work,reason,stats,{},SIZE_MAX,0,true,&geometry,1e-4,nullptr));
  CHECK(work==std::vector<uint32_t>{11});CHECK(geometric==std::vector<uint32_t>{17});
}

TEST_CASE("Native partition balances geometry independently of metric and cell count", "[NativeDistributed3D][NativePartition3D]") {
  World world;const auto all=Grid(6);Owned input;
  for(const auto& row:all)if(std::min(world.size-1,int(Centroid(row.second.cell).y*world.size))==world.rank)input.emplace(row);
  std::vector<uint32_t> work,geometry;
  for(const auto& row:input) {
    work.push_back(Prescribed(row.second));
    const auto& c=row.second.cell;double y=0;for(auto n:c.v)y+=n.p.y;
    geometry.push_back(y<2 ? 16 : 0);
  }
  PartitionStats stats;std::string reason;
  REQUIRE(Repartition(world,input,work,world.size,stats,reason,SIZE_MAX,0,geometry));
  const auto total=std::accumulate(stats.geometry_before.begin(),stats.geometry_before.end(),uint64_t(0));
  REQUIRE(total>0);CHECK(std::accumulate(stats.geometry_after.begin(),stats.geometry_after.end(),uint64_t(0))==total);
  CHECK(std::accumulate(stats.cells_after.begin(),stats.cells_after.end(),uint64_t(0))==all.size());
  CHECK(std::accumulate(stats.work_before.begin(),stats.work_before.end(),uint64_t(0))==
        std::accumulate(stats.work_after.begin(),stats.work_after.end(),uint64_t(0)));
  for(const auto& row:input)CHECK(Bytes(row.second)==Bytes(all.at(row.first)));
  const auto maximum_geometry=*std::max_element(stats.geometry_after.begin(),stats.geometry_after.end());
  const auto maximum_before=*std::max_element(stats.geometry_before.begin(),stats.geometry_before.end());
  CHECK(maximum_geometry<=1.3*total/world.size);
  const auto total_work=std::accumulate(stats.work_after.begin(),stats.work_after.end(),uint64_t(0));
  CHECK(*std::max_element(stats.work_after.begin(),stats.work_after.end())<=1.3*total_work/world.size);
  CHECK(*std::max_element(stats.cells_after.begin(),stats.cells_after.end())<=1.3*all.size()/world.size);
  if(world.size>1){CHECK(maximum_geometry<maximum_before);CHECK(stats.edgecut<stats.graph_arcs/4);}
  if(world.size<=6&&6%world.size==0) {
    CHECK(*std::min_element(stats.cells_before.begin(),stats.cells_before.end())==*std::max_element(stats.cells_before.begin(),stats.cells_before.end()));
    CHECK(*std::min_element(stats.work_before.begin(),stats.work_before.end())==*std::max_element(stats.work_before.begin(),stats.work_before.end()));
  }
  std::ostringstream balance;balance<<"PART_GEOMETRY_BALANCE rank="<<world.rank<<" cells="<<stats.cells_after[world.rank]
      <<" metric="<<stats.work_after[world.rank]<<" geometry_before="<<stats.geometry_before[world.rank]
      <<" geometry_after="<<stats.geometry_after[world.rank]<<" edgecut="<<stats.edgecut<<" arcs="<<stats.graph_arcs<<'\n';
  Log(world,balance.str());
  auto zero=Layout(all,world,2);std::vector<uint32_t> ones(zero.size(),1),empty_geometry(zero.size(),0);
  PartitionStats zero_stats;REQUIRE(Repartition(world,zero,ones,world.size,zero_stats,reason,SIZE_MAX,0,empty_geometry));
  CHECK(std::accumulate(zero_stats.geometry_after.begin(),zero_stats.geometry_after.end(),uint64_t(0))==0);
  auto invalid=Layout(all,world,2);const auto saved=Bytes(invalid);
  std::vector<uint32_t> iw(invalid.size(),1),ig(invalid.size(),0);
  if(!world.rank && !ig.empty())ig[0]=MaximumPartitionWeight+1;
  CHECK_FALSE(Repartition(world,invalid,iw,world.size,stats,reason,SIZE_MAX,0,ig));CHECK(Bytes(invalid)==saved);
  if(!world.rank && !ig.empty()){ig[0]=0;ig.pop_back();}
  CHECK_FALSE(Repartition(world,invalid,iw,world.size,stats,reason,SIZE_MAX,0,ig));CHECK(Bytes(invalid)==saved);
}
TEST_CASE("Native partition balances quality debt independently and keeps clean cells at zero", "[NativeDistributed3D][NativePartition3D]") {
  World world;const auto all=Grid(6);Owned input;
  for(const auto& row:all)if(std::min(world.size-1,int(Centroid(row.second.cell).y*world.size))==world.rank)input.emplace(row);
  std::vector<uint32_t> work,debt;
  for(const auto& row:input) {
    work.push_back(1);
    debt.push_back(Centroid(row.second.cell).y<.5?16:0);
  }
  PartitionStats stats;std::string reason;
  REQUIRE(Repartition(world,input,work,world.size,stats,reason,SIZE_MAX,0,{},debt));
  const auto total=std::accumulate(stats.quality_debt_before.begin(),stats.quality_debt_before.end(),uint64_t(0));
  REQUIRE(total>0);
  CHECK(std::accumulate(stats.quality_debt_after.begin(),stats.quality_debt_after.end(),uint64_t(0))==total);
  CHECK(std::accumulate(stats.cells_after.begin(),stats.cells_after.end(),uint64_t(0))==all.size());
  CHECK(std::accumulate(stats.work_before.begin(),stats.work_before.end(),uint64_t(0))==
        std::accumulate(stats.work_after.begin(),stats.work_after.end(),uint64_t(0)));
  for(const auto& row:input)CHECK(Bytes(row.second)==Bytes(all.at(row.first)));
  const auto maximum_debt=*std::max_element(stats.quality_debt_after.begin(),stats.quality_debt_after.end());
  CHECK(maximum_debt<=1.3*total/world.size);
  if(world.size>1)CHECK(maximum_debt<*std::max_element(stats.quality_debt_before.begin(),stats.quality_debt_before.end()));

  auto zero=Layout(all,world,2);std::vector<uint32_t> ones(zero.size(),1),clean(zero.size(),0);
  PartitionStats zero_stats;REQUIRE(Repartition(world,zero,ones,world.size,zero_stats,reason,SIZE_MAX,0,{},clean));
  CHECK(std::accumulate(zero_stats.quality_debt_after.begin(),zero_stats.quality_debt_after.end(),uint64_t(0))==0);
  auto invalid=Layout(all,world,2);const auto invalid_saved=Bytes(invalid);
  std::vector<uint32_t> iw(invalid.size(),1),bad_debt(invalid.size(),0);
  if(!world.rank&&!bad_debt.empty())bad_debt[0]=MaximumPartitionWeight+1;
  CHECK_FALSE(Repartition(world,invalid,iw,world.size,stats,reason,SIZE_MAX,0,{},bad_debt));CHECK(Bytes(invalid)==invalid_saved);
  if(!world.rank&&!bad_debt.empty()){bad_debt[0]=0;bad_debt.pop_back();}
  CHECK_FALSE(Repartition(world,invalid,iw,world.size,stats,reason,SIZE_MAX,0,{},bad_debt));CHECK(Bytes(invalid)==invalid_saved);
}
TEST_CASE("Native tetrahedral partition rejects invalid input without ownership changes", "[NativeDistributed3D][NativePartition3D]") {
  World world;const auto initial=Layout(Grid(1),world,0);
  for(int problem=0;problem<7;++problem) {
    auto input=initial;std::vector<uint32_t> weights(input.size(),1);int parts=1;
    if(world.rank==0) {
      if(problem==0)parts=0;
      if(problem==1)weights.pop_back();
      if(problem==2)weights[0]=0;
      if(problem==3)input.begin()->second.physical[0].present=!input.begin()->second.physical[0].present;
      if(problem==4)input.begin()->second.cell.v[0].p.x+=.125;
      if(problem==5) {auto row=input.begin()->second;row.cell.id+=10000;input.emplace(row.cell.id,row);weights.push_back(1);}
    }
    const auto saved=Bytes(input);PartitionStats stats;std::string reason;
    CHECK_FALSE(Repartition(world,input,weights,parts,stats,reason,SIZE_MAX,problem==6&&world.rank==0?SIZE_MAX:0));
    CHECK(Bytes(input)==saved);CHECK_FALSE(reason.empty());
  }
}
#ifdef HAVE_MPI
TEST_CASE("Native weighted tetrahedral worker migration preserves original sensors and returns adapted records", "[NativeDistributed3D][NativePartition3D]") {
  World parent;const auto all=Grid(1);const auto initial=Layout(all,parent,2);const auto initial_bytes=Bytes(initial);
  std::vector<DonorCell> global,local;
  for(auto r:all) {DonorCell d;d.cell=r.second.cell;d.sensor.fill({4,0,0,4,0,4});global.push_back(d);}
  for(auto d:global)if(initial.count(d.cell.id))local.push_back(d);
  const auto source_bytes=Bytes(local);std::vector<Facet> facets;
  std::map<Id,Node> nodes;for(auto r:all)for(auto n:r.second.cell.v)nodes.emplace(n.id,n);
  for(auto face:Incidence([&]{std::vector<Cell> c;for(auto r:all)c.push_back(r.second.cell);return c;}()).Boundary()) {
    const Id id=facets.size();facets.push_back({id,int(id)+10,{nodes.at(face[0]),nodes.at(face[1]),nodes.at(face[2])}});
  }
  // Bind the small adaptation fixture to its actual immutable original triangle authority.
  Owned fixture=initial;
  for(auto& r:fixture) {const auto f=Faces(r.second.cell);for(size_t i=0;i<4;++i)if(r.second.physical[i].present)
    for(auto ref:facets){auto key=Face{ref.v[0].id,ref.v[1].id,ref.v[2].id},actual=f[i];std::sort(key.begin(),key.end());std::sort(actual.begin(),actual.end());
      if(key==actual)r.second.physical[i].facet=ref.id;}}
  const PlanarReference geometry(facets);
  for(int m:std::set<int>{1,parent.size,std::max(1,parent.size-1),std::max(1,parent.size/2)}) {
    auto working=fixture;std::vector<Cell> cells;for(auto r:working)cells.push_back(r.second.cell);
    std::vector<uint32_t> weights;{FrozenField oracle(global);weights=WorkWeights(cells,oracle);}
    PartitionStats stats;std::string reason;REQUIRE(Repartition(parent,working,weights,m,stats,reason));
    std::vector<std::vector<DonorCell>> send(parent.size);
    for(size_t i=0;i<local.size();++i)send[stats.destinations[i]].push_back(local[i]);
    const auto migrated=parent.exchange(send);MPI_Comm comm=MPI_COMM_NULL;
    MPI_Comm_split(parent.comm,parent.rank<m?0:MPI_UNDEFINED,parent.rank,&comm);
    Owned refined;bool valid=true;
    if(comm!=MPI_COMM_NULL) {
      World workers(comm);
      // This second partition proves graph collectives use this subset, never the parent/global communicator.
      std::vector<uint32_t> ones(working.size(),1);PartitionStats subset;
      CHECK(Repartition(workers,working,ones,m,subset,reason));
      EngineOptions options;options.timings=true;
      auto result=Refine(workers,working,migrated,geometry,{},options);valid=result.valid;refined.swap(result.cells);
      MPI_Comm_free(&comm);
    }
    CHECK_FALSE(parent.maximum(!valid));std::vector<std::vector<OwnedCell>> to(parent.size);
    for(auto r:refined)to[r.first%parent.size].push_back(r.second);
    Owned returned;for(auto r:parent.exchange(to))returned.emplace(r.cell.id,r);
    const std::string label="engine_m"+std::to_string(m);
    Rows(label,"input",parent,fixture);Rows(label,"output",parent,returned);
    std::vector<std::vector<OwnedCell>> gather(parent.size);for(auto r:returned)gather[0].push_back(r.second);
    const auto complete=parent.exchange(gather);bool checked=true;
    if(!parent.rank) {
      std::vector<Cell> fresh;for(auto r:complete)fresh.push_back(r.cell);
      FrozenField target(global);PatchMetric measured;checked=ValidateMetricPatch(fresh,target,measured,reason);
      CHECK(complete.size()>6);CHECK(complete.size()<=128);
    }
    CHECK_FALSE(parent.maximum(!checked));CHECK(Bytes(initial)==initial_bytes);CHECK(Bytes(local)==source_bytes);
    std::ostringstream report;report<<"PART_ENGINE rank="<<parent.rank<<" ranks="<<parent.size<<" workers="<<m<<" valid="<<valid
        <<" returned="<<returned.size()<<" source_preserved="<<(Bytes(local)==source_bytes)<<'\n';Log(parent,report.str());
  }
}
#endif

TEST_CASE("Generation edge progress deduplicates replicas without publication", "[NativeGenerationProgress3D]") {
  World world;std::vector<EdgeProgressSample> samples{{{2,1},2.,false,2,9,1},{{1,2},3.,true,4,2,3},
      {{3,4},4.,false,1,0},{{5,6},1.,false,0,0}};
  GenerationProgress3D result;std::string reason;
  REQUIRE(MeasureGenerationProgress(world,samples,result,reason));CHECK(result.unique_edges==3);
  CHECK(result.long_surface==1);CHECK(result.long_interior==1);CHECK((result.histogram==std::array<uint64_t,3>{1,1,1}));
  CHECK(result.hinge_squared==Approx(std::pow(3./MaximumMetricEdge-1,2)+std::pow(4./MaximumMetricEdge-1,2)));
  REQUIRE(result.top.size()==3);CHECK((result.top[0].edge==Edge{3,4}));CHECK((result.top[1].edge==Edge{1,2}));
  CHECK(result.top[1].surface);CHECK(result.top[1].age==4);CHECK(result.top[1].disposition==2);CHECK(result.top[1].disposition_round==3);
  GenerationProgress3D unchanged;unchanged.unique_edges=77;unchanged.top.push_back({{9,10},1,false,0,0});
  CHECK_FALSE(MeasureGenerationProgress(world,samples,unchanged,reason,1));
  CHECK(unchanged.unique_edges==77);REQUIRE(unchanged.top.size()==1);CHECK((unchanged.top[0].edge==Edge{9,10}));
  samples[0].length=std::numeric_limits<double>::infinity();
  CHECK_FALSE(MeasureGenerationProgress(world,samples,unchanged,reason));CHECK(unchanged.unique_edges==77);
}
TEST_CASE("MEM1 RepartitionInto keeps its input and equals Repartition", "[NativePartition3D][NativeBoundedExchange]") {
  World world;const auto all=Grid(4);
  for(int layout:{0,1,2}) {
    const auto input=Layout(all,world,layout);std::vector<uint32_t> weights,geometry;
    for(auto r:input) {weights.push_back(Prescribed(r.second));geometry.push_back(Centroid(r.second.cell).y<.5 ? 8 : 0);}
    // Reference: the in-place partition of a copy.
    auto in_place=input;PartitionStats expected;std::string reason;
    REQUIRE(Repartition(world,in_place,weights,world.size,expected,reason,SIZE_MAX,0,geometry));
    // MEM1: the same partition into a separate map; the input stays as it was.
    Owned output{{1,OwnedCell{}}};PartitionStats stats;
    REQUIRE(RepartitionInto(world,input,output,weights,world.size,stats,reason,SIZE_MAX,0,geometry));
    CHECK(reason.empty());
    CHECK(Bytes(input)==Bytes(Layout(all,world,layout)));
    CHECK(Bytes(output)==Bytes(in_place));
    CHECK(stats.destinations==expected.destinations);
    CHECK(stats.moved_cells==expected.moved_cells);CHECK(stats.edgecut==expected.edgecut);
    CHECK(stats.graph_arcs==expected.graph_arcs);
    CHECK(stats.cells_before==expected.cells_before);CHECK(stats.cells_after==expected.cells_after);
    CHECK(stats.work_before==expected.work_before);CHECK(stats.work_after==expected.work_after);
    CHECK(stats.geometry_before==expected.geometry_before);CHECK(stats.geometry_after==expected.geometry_after);
    // A refusal leaves the input unchanged and the output empty.
    Owned refused{{1,OwnedCell{}}};PartitionStats rejected;
    CHECK_FALSE(RepartitionInto(world,input,refused,weights,world.size,rejected,reason,world.rank==0?1:SIZE_MAX,0,geometry));
    CHECK_FALSE(reason.empty());CHECK(refused.empty());CHECK(Bytes(input)==Bytes(Layout(all,world,layout)));
  }
}

TEST_CASE("Native 3D WW1 mixed weights and relaxed input-cell tolerance", "[NativeWorkWeights3D]") {
  // Mixed weights include predicted output metric-volume and split demand; Coarsening omits both.
  const Cell unit_tet{1, {{{1, {0, 0, 0}}, {2, {1, 0, 0}}, {3, {0, 1, 0}}, {4, {0, 0, 1}}}}};
  const Tensor fine = {64, 0, 0, 64, 0, 64};  // h = 1/8 -> long edges and high metric density
  auto sample = [&](Point) { return FieldSample{fine, fine}; };
  const auto w_mixed = WorkWeights({unit_tet}, sample, PartitionWorkPhase::Mixed);
  const auto w_coarse = WorkWeights({unit_tet}, sample, PartitionWorkPhase::Coarsening);
  REQUIRE(w_mixed.size() == 1);
  REQUIRE(w_coarse.size() == 1);
  CHECK(w_mixed[0] > w_coarse[0]);
  CHECK(w_coarse[0] == 1);

  World world;
  const auto all = Grid(4);
  const auto input = Layout(all, world, 0);
  std::vector<uint32_t> weights;
  weights.reserve(input.size());
  for (const auto& row : input) weights.push_back(row.first % 3 == 0 ? 64 : 1);

  PartitionStats stats1, stats2;
  std::string reason;
  auto copy1 = input;
  auto copy2 = input;
  REQUIRE(Repartition(world, copy1, weights, world.size, stats1, reason, SIZE_MAX, 0, {}, {}, 1.60));
  REQUIRE(Repartition(world, copy2, weights, world.size, stats2, reason, SIZE_MAX, 0, {}, {}, 1.60));
  CHECK(stats1.destinations == stats2.destinations);
  CHECK(stats1.cells_after == stats2.cells_after);
  CHECK(stats1.work_after == stats2.work_after);

  // Invalid cell_balance_tolerance is rejected without mutating input.
  auto invalid = input;
  PartitionStats bad_stats;
  CHECK_FALSE(Repartition(world, invalid, weights, world.size, bad_stats, reason, SIZE_MAX, 0, {}, {}, 0.90));
  CHECK_FALSE(reason.empty());
  CHECK(Bytes(invalid) == Bytes(input));
}
