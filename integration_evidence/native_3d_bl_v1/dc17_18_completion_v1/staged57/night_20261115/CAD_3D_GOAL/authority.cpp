#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <iostream>
#include <sys/resource.h>

// Keep the complete configured affine reference when regenerating only the initial atlas in the saved base.
int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    World world(MPI_COMM_WORLD);
    if (world.size!=6) throw std::runtime_error("Need the six original owners");
    const double begin=MPI_Wtime();
    const size_t ceiling=size_t(19073)<<20;
    std::string reason;
    auto read=[&](const std::string& path) {
      ReferenceState ref;
      size_t peak=0;
      bool loaded=false;
      if (!LoadReference(path,ref,loaded,reason,ceiling,0,peak,true) || !loaded)
        throw std::runtime_error(path+" "+reason);
      return ref;
    };
    auto old=read("../prebl1/initial.native_ref"), fresh=read("../goal_pair1/initial.native_ref");
    if (old.marker_names!=fresh.marker_names || old.first_height_tol!=fresh.first_height_tol ||
        old.facets.size()!=fresh.facets.size() || old.original->Affine().size()!=7074 ||
        old.original->Affine().size()!=fresh.original->Affine().size()) throw std::runtime_error("Reference mismatch");
    auto same=[](Point a,Point b){return a.x==b.x && a.y==b.y && a.z==b.z;};
    for (const auto& pair:old.original->Affine()) {
      const auto& a=pair.second;
      const auto& b=fresh.original->Affine().at(pair.first);
      if (a.identity!=b.identity || a.version!=b.version || !same(a.origin,b.origin) || !same(a.normal,b.normal) ||
          a.maximum_error!=b.maximum_error || a.dimension!=b.dimension) throw std::runtime_error("Affine change");
    }
    const auto* a=old.original->Parameters();
    const auto* b=fresh.original->Parameters();
    if (!a || !b || a->Mobility().roles!=b->Mobility().roles || a->Mobility().bodies!=b->Mobility().bodies ||
        a->Mobility().angle!=b->Mobility().angle || !a->Mobility().identity || !b->Mobility().identity ||
        a->GeometryTolerance()!=b->GeometryTolerance() || a->Records().size()!=b->Records().size() ||
        a->Surface().size()!=b->Surface().size()) throw std::runtime_error("Initial support or policy");
    for (const auto& pair:a->Records()) {
      const auto& p=pair.second.point;
      const auto& q=b->Records().at(pair.first).point;
      if (!same(p.node.p,q.node.p) || p.binding.dimension || q.binding.dimension || p.binding.feature!=q.binding.feature)
        throw std::runtime_error("Original point mismatch");
    }
    for (const auto& pair:a->Surface())
      if (pair.second.facet!=b->Surface().at(pair.first).facet) throw std::runtime_error("Facet mismatch");
    size_t changed=0;
    for (const auto& item:a->Geometry().Curves()) {
      const auto& net=b->Geometry().Curves().at(item.first);
      bool equal=true;
      for (size_t j=0;j<10;++j) if (!same(item.second[j],net[j])) {
        if (j<3) throw std::runtime_error("Corner mismatch");
        equal=false;
      }
      changed+=!equal;
    }
    if (changed!=12) throw std::runtime_error("Control count");
    double maximum=0;
    for (const auto& f:old.facets) for (const auto& v:f.v)
      maximum=std::max({maximum,std::abs(v.p.x),std::abs(v.p.y),std::abs(v.p.z)});
    MarkerTolerance3D table({{"Fuselage",0.05},{"WingLower",0.02},{"WingUpper",0.02},{"WingTEIB",0.005},
                             {"WingTEOB",0.005},{"WingTip",0.01},{"Farfield",50.0},{"Symmetry",1.0}},
                            old.marker_names,maximum);
    active_marker_tolerance=&table;
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(world,"../prebl1/input.bin",old.original,ceiling,base,reason)) throw std::runtime_error(reason);
    if (base.wall_faces!=77264 || base.reference->Parameters()->Payload()!=a->Payload())
      throw std::runtime_error("Saved input was not the initial boundary");
    if (!bl::WriteBLFreeBase(world,"control.bin",base,reason)) throw std::runtime_error(reason);
    base.reference=fresh.original;
    if (!bl::WriteBLFreeBase(world,"prepared.bin",base,reason)) throw std::runtime_error(reason);
    base={};
    if (!bl::ReadBLFreeBase(world,"prepared.bin",fresh.original,ceiling,base,reason) ||
        base.reference->Parameters()->Payload()!=b->Payload()) throw std::runtime_error("Re-read "+reason);
    active_marker_tolerance=nullptr;
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Reading peak");
    const auto sum=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
    if (sum>19073*1024 || MPI_Wtime()-begin>5400) throw std::runtime_error("Resources");
    if (!world.rank)
      std::cout << "BASE_RESTORED changed=" << changed << " affine=" << old.original->Affine().size()
                << " before=" << a->Mobility().identity << " after=" << b->Mobility().identity
                << " sum_KiB=" << sum << " elapsed=" << MPI_Wtime()-begin << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "Initial volume exception " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
}
