#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <sys/resource.h>

namespace SU2NativeLocal3D {
static void Trial(World& world, const std::string& path, const std::string& prefix) {
  {
    std::ifstream input(prefix+"-skin.bin",std::ios::binary);
    std::array<Id,3> face{};
    fixed_front.clear();
    while (input.read(reinterpret_cast<char*>(face.data()),sizeof(face)))
      if (!std::is_sorted(face.begin(),face.end()) || !fixed_front.insert(face).second)
        throw std::runtime_error("Invalid skin");
    if (!input.eof() || input.gcount() || fixed_front.empty()) throw std::runtime_error("Incomplete skin");
  }
  const size_t ceiling=size_t(196608)<<20;
  const auto start=world.seconds();
  auto report=[&](const std::string& stage) {
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Peak");
    const auto sum=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
    std::ostringstream line;
    line<<"COST case="<<prefix<<" stage="<<stage<<" rank="<<world.rank<<" kib="<<usage.ru_maxrss
        <<" sum="<<sum<<" elapsed="<<world.seconds()-start;
    std::cout<<line.str()<<std::endl;
  };
  for (int pass=0;pass<2;++pass) {
    std::string reason;
    BLFreeBase base;
    if (!ReadBLFreeBase(world,path+"/after.bin",nullptr,ceiling,base,reason)) throw std::runtime_error(reason);
    auto& cells=base.working;
    if (base.reference || cells.empty()) throw std::runtime_error("Wrong exterior input");
    Id max_point=0,max_cell=0;
    for (const auto& [id,row] : cells) {
      max_cell=std::max(max_cell,id);
      for (const auto& node : row.cell.v) max_point=std::max(max_point,node.id);
    }
    IdSequence pids(world.reduce<uint64_t>(max_point,CPassiveComm::Op::MAX),world.rank,world.size);
    IdSequence cids(world.reduce<uint64_t>(max_cell,CPassiveComm::Op::MAX),world.rank,world.size);
    const auto original=cells.size();
    const auto limit=4*original+1000;
    const std::string stage=pass?"focus":"local";
    report(stage+"_load");
    MemoryBudget budget{ceiling,0,sizeof(Owned::value_type)+4*sizeof(void*)};
    size_t sent=0,received=0;
    if (pass) {
      for (int i=0;i<2;++i) {
        const auto f=FocusBorders(world,cells,budget,true,SIZE_MAX,true);
        sent+=f.shift.sent;
        received+=f.shift.received;
      }
      report(stage+"_shift");
    }
    if (cells.size()>limit) throw std::runtime_error("Migration consumed local capacity");
    PassStats stats;
    const auto grouped=cells.size();
    {
      Mesh mesh(cells,true);
      mesh.Check();
      CoreOptions options;
      options.patch_only=options.closure=options.port1_split=true;
      options.min_euclidean_tet_ratio=1./(50*5);
      stats=mesh.RunPass(pids,limit,true,options);
      mesh.Check();
      mesh.WriteBack(cells,cids);
    }
    if (cells.size()>limit) throw std::runtime_error("Exterior capacity");
    std::array<uint64_t,5> counts{};
    for (const auto& [id,row] : cells) {
      const auto& v=row.cell.v;
      if (!row.sensor_present || !(SU2Native3D::Orientation(v[0].p,v[1].p,v[2].p,v[3].p)>0))
        throw std::runtime_error("Invalid cell "+std::to_string(id));
      const auto m=NodalMeasures(row);
      const bool q=m.mean_ratio<SU2Native3D::MinimumMeanRatio;
      const bool j=m.minimum_scaled_jacobian<SU2Native3D::MinimumScaledJacobian;
      bool large=false;
      for (unsigned a=1;a<4;++a)
        for (unsigned b=0;b<a;++b) large|=NodalEdgeLength(row,a,b)>SU2Native3D::MaximumMetricEdge;
      counts[0]+=q; counts[1]+=j; counts[2]+=q||j; counts[3]+=large; counts[4]+=q||j||large;
    }
    std::ostringstream line;
    line<<"ARM case="<<prefix<<" stage="<<stage<<" rank="<<world.rank<<" original="<<original
        <<" grouped="<<grouped<<" sent="<<sent<<" received="<<received<<" splits="<<stats.splits
        <<" moves="<<stats.moves<<" limit="<<limit<<" cells="<<cells.size()
        <<" q="<<counts[0]<<" J="<<counts[1]<<" shape="<<counts[2]<<" long="<<counts[3]<<" bad="<<counts[4];
    std::cout<<line.str()<<std::endl;
    report(stage+"_closure");
    if (!WriteBLFreeBase(world,prefix+"-"+stage+".bin",base,reason)) throw std::runtime_error(reason);
    report(stage+"_saved");
  }
}
}

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    if (argc!=3 || SU2_MPI::GetSize()!=6) throw std::runtime_error("Expected six owners and two arguments");
    SU2Native3D::World world(MPI_COMM_WORLD);
    SU2NativeLocal3D::Trial(world,argv[1],argv[2]);
  } catch (const CElectedFailure& e) {
    std::cerr<<e.message<<std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  } catch (const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
