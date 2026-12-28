// Apply the unmodified distributed H8 pass to a saved exterior before and after the proposed normal extension.
#include "adaptation/CNativeLocalBL3D.hpp"
#include "adaptation/CNativeLocalCore3D.hpp"
#include "parallelization/mpi_structure.hpp"
#include <fstream>
#include <iostream>
#include <sys/resource.h>

using namespace SU2Native3D;
namespace bl = SU2NativeLocal3D;

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    World world;
    SetShapeAdmission(ShapeAdmission::ValidityOnly);
    if (world.size!=6 || argc!=3) throw std::runtime_error("Need six workers, input and output");
    bl::BLFreeBase base;
    std::string err;
    if (!bl::ReadBLFreeBase(world,argv[1],nullptr,size_t(19073)<<20,base,err))
      throw std::runtime_error(err);
    auto& cells = base.working;
    Id max_point=0, max_cell=0;
    if (!(std::ifstream("ids.txt") >> max_point >> max_cell)) throw std::runtime_error("ID bounds");
    bl::IdSequence pids(max_point,world.rank,world.size), cids(max_cell,world.rank,world.size);
    auto audit = [&](const char* stage) {
      uint64_t shape=0, large=0, any=0;
      for (const auto& [id,row] : cells) {
        const auto& v = row.cell.v;
        if (!row.sensor_present || Orientation(v[0].p,v[1].p,v[2].p,v[3].p)<=0)
          throw std::runtime_error("Missing tensor or invalid cell "+std::to_string(id));
        bool exceeds = false;
        for (unsigned j=1; j<4; ++j)
          for (unsigned i=0; i<j; ++i)
            exceeds |= bl::NodalEdgeLength(row,i,j)>MaximumMetricEdge;
        const bool poor = bl::NodalMargin(row)<1.;
        shape+=poor; large+=exceeds; any+=poor||exceeds;
      }
      const auto sum = [&](uint64_t n) {return world.reduce<uint64_t>(n,CPassiveComm::Op::SUM);};
      const auto count=sum(cells.size()), low=sum(shape), high=sum(large), bad=sum(any);
      if (world.rank==0)
        std::cout << stage << " cells=" << count << " shape=" << low << " long=" << high << " any=" << bad << std::endl;
    };
    audit("before");
    const auto start=world.seconds();
    {
      bl::Mesh mesh(cells,true);
      mesh.Check();
      bl::CoreOptions opts;
      opts.cap_repair=true;
      opts.min_euclidean_tet_ratio=1./(50*5);
      const auto limit=cells.size()*4+1000;
      const auto stats=mesh.RunPass(pids,limit,true,opts);
      mesh.Check();
      mesh.WriteBack(cells,cids);
      if (cells.size()>limit) throw std::runtime_error("Exceeded H8 cell budget");
      std::cout << "H8 rank=" << world.rank << " cells=" << cells.size() << " limit=" << limit
                << " splits=" << stats.splits << " collapses=" << stats.collapses << " swaps=" << stats.face_swaps
                << " moves=" << stats.moves << " time=" << world.seconds()-start << std::endl;
    }
    audit("after");
    if (!bl::WriteBLFreeBase(world,argv[2],base,err)) throw std::runtime_error(err);
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Peak RSS");
    const auto peak=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
    if (world.rank==0) std::cout << "peak_KiB=" << peak << std::endl;
    if (peak>19073*1024 || world.maximum(world.seconds()-start>5400 ? 1:0))
      throw std::runtime_error("Exceeded event budget");
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
