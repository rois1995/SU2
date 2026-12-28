// Diagnostic on the original H8 target. Outer volume edges can compete with the H7 front for the same cell budget.
#include "adaptation/CNativeLocalBL3D.hpp"
#include "adaptation/CNativeLocalCore3D.hpp"
#include "parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sys/resource.h>

using namespace SU2Native3D;
namespace core = SU2NativeLocal3D;
using TriangleIds = std::array<Id, 3>;
using Pair = std::array<Id, 2>;

static void check(bool valid, const char* message) {
  if (!valid) throw std::runtime_error(message);
}

static Pair edge(Id a, Id b) { return {std::min(a,b), std::max(a,b)}; }

static void run(bool transition) {
  struct rlimit job;
  check(!getrlimit(RLIMIT_AS,&job) && job.rlim_cur == (size_t(19073)<<20), "job limit");
  World world;
  core::BLFreeBase outer, inner;
  std::string reason;
  for (auto part : {&outer, &inner}) {
    const std::string path = part==&outer ? "front-outer.bin" : "front-protected.bin";
    if (!core::ReadBLFreeBase(world, "../h8observer2/"+path, nullptr, job.rlim_cur, *part, reason))
      throw std::runtime_error(reason);
  }
  check(outer.working.size()==215411 && inner.working.size()==1645164, "cell counts");
  std::vector<TriangleIds> front;
  std::unordered_set<Id> skin, outer_vertices;
  std::ifstream faces("../h8observer2/front-wall.txt");
  TriangleIds f{};
  while (faces >> f[0] >> f[1] >> f[2]) {
    front.push_back(f);
    skin.insert(f.begin(),f.end());
  }
  check(faces.eof() && front.size()==16128 && skin.size()==8181, "front inventory");
  const auto initial = outer.working.size();
  Id maximum = 0;
  for (const auto& entry : outer.working)
    for (const auto& v : entry.second.cell.v) {
      outer_vertices.insert(v.id);
      maximum = std::max(maximum,v.id);
    }
  for (auto it=inner.working.begin(); it!=inner.working.end();) {
    auto cell=it++;
    bool touches=false;
    for (const auto& v : cell->second.cell.v) {
      maximum=std::max(maximum,v.id);
      check(!outer_vertices.count(v.id) || skin.count(v.id), "unexpected shared vertex");
      touches |= skin.count(v.id)!=0;
    }
    if (touches) check(outer.working.insert(inner.working.extract(cell)).inserted, "duplicate cell");
  }
  inner.working.clear();
  core::IdSequence ids(maximum);
  const size_t limit = outer.working.size() + 3*initial + 1000; // Count new cells on both sides against H8 growth.
  core::CoreOptions opts;
  opts.cap_repair = true;
  opts.min_euclidean_tet_ratio = 1./(50*5); // Same as run.cfg (ARMAX 1E6) and default surface AR.
  check(opts.split_progress, "split guard");
  core::Mesh mesh(outer.working, true, opts);
  outer.working.clear();
  mesh.Check();
  std::cout << std::setprecision(12) << "band=" << mesh.Cells().size() << " limit=" << limit << std::endl;
  core::PassStats stats;
  stats.report=true;
  const auto node = [&](core::Slot i) { return mesh.Points().at(i).node.id; };
  auto report = [&]() {
    size_t exterior=0, low=0, ambiguous=0;
    for (const auto& cell : mesh.Cells()) if (cell.live) {
      bool inside=false, outside=false;
      for (auto i : cell.vertices) if (!skin.count(node(i))) {
        inside |= !outer_vertices.count(node(i));
        outside |= outer_vertices.count(node(i))!=0;
      }
      check(!(inside && outside), "cross-interface tet");
      if (outside) {
        ++exterior;
        low += mesh.Margin(cell.vertices)<1;
      }
      ambiguous += !inside && !outside;
    }
    std::cout << "exterior=" << exterior << " low=" << low << " all_skin=" << ambiguous << std::endl;
  };
  report();
  for (unsigned sweep=1;sweep<=50;++sweep) {
    std::set<Pair> chords;
    for (const auto& tri : front)
      for (unsigned k=0;k<3;++k) chords.insert(edge(tri[k],tri[(k+1)%3]));
    std::vector<std::tuple<double,Pair,core::Edge,core::Slot>> todo;
    size_t count=0, open=0, needed=0, long_skin=0;
    for (const auto& use : mesh.Edges()) {
      auto e=use.edge;
      const auto key=edge(node(e[0]),node(e[1]));
      const bool on_front=chords.count(key);
      if (on_front) ++count;
      else if (!transition || !outer_vertices.count(key[0]) || !outer_vertices.count(key[1]) ||
               (skin.count(key[0]) && skin.count(key[1]))) continue;
      const double length=mesh.Length(e);
      if (length<=MaximumMetricEdge) continue;
      if (on_front) {
        ++long_skin;
        needed+=std::ceil(length/MaximumMetricEdge)-1;
        if (!mesh.ClosedRing(e,use.cell)) ++open;
      }
      todo.emplace_back(-length,key,e,use.cell);
    }
    check(count==chords.size(),"missing interface edge");
    if (sweep==1) check(count==24308 && long_skin==21186,"different target");
    std::sort(todo.begin(),todo.end());
    std::map<Pair,Id> split;
    std::unordered_set<Id> busy;
    std::map<core::Refusal,size_t> status;
    for (const auto& [score,key,e,seed] : todo) {
      if (busy.count(key[0]) || busy.count(key[1])) continue;
      const auto& row=mesh.Cells().at(seed);
      if (!row.live || row.stamp==sweep) continue;
      const Id id=ids.Peek();
      auto r=mesh.Split(e,seed,ids,sweep,limit,stats);
      ++status[r];
      if (r==core::Refusal::None) {
        busy.insert(key.begin(),key.end());
        check(outer_vertices.insert(id).second,"outer id conflict");
        if (chords.count(key))
          check(split.emplace(key,id).second && skin.insert(id).second,"front id conflict");
      }
    }
    std::cout << "step=" << sweep << " tri=" << front.size() << " long=" << long_skin << " open=" << open
              << " outer_long=" << todo.size()-long_skin
              << " interval_min=" << needed << " worst=" << (todo.empty()?0:-std::get<0>(todo.front()))
              << " accepted=" << split.size();
    for (auto [r,n] : status) std::cout << " r" << int(r) << "=" << n;
    std::cout << std::endl;
    if (busy.empty()) break;
    size_t old=front.size();
    for (size_t i=0;i<old;++i) {
      for (unsigned k=0;k<3;++k) {
        const auto it=split.find(edge(front[i][k], front[i][(k+1)%3]));
        if (it==split.end()) continue;
        const auto middle=it->second;
        auto other=front[i];
        other[k]=middle;
        front[i][(k+1)%3]=middle;
        front.push_back(other);
        break;
      }
    }
    check(front.size()==old+2*split.size(),"front incidence");
  }
  mesh.Check();
  std::cout << "accepted=" << stats.splits << " final_tri=" << front.size() << std::endl;
  report();
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  int result=0;
  try {
    check(argc==1 || (argc==2 && std::string(argv[1])=="--transition"),"unexpected arguments");
    run(argc==2);
  }
  catch(const std::exception& e){ std::cerr << e.what() << '\n'; result=1; }
  SU2_MPI::Finalize();
  return result;
}
