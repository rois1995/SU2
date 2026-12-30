"""Recover the pre-BL driver of 690273, retaining every sample and rebuilding the frame live."""
from pathlib import Path
import sys
from hashlib import sha256
assert __debug__
source=Path(sys.argv[1])/'grow.cpp'
assert sha256(source.read_bytes()).hexdigest()=='3ddabb0af7a614871ba0eb80d2a6d4adef7a52b485a74bd079f0995f3a61c93f'
old=source.read_text().splitlines(True)
def take(lo,hi):
    return ''.join(old[lo-1:hi])
driver=take(8267,8294).replace('private/Common/include','../../../include')
driver+="""
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeMetric3D.hpp"
namespace SU2NativeLocal3D {
void AuditExterior(const Owned&, int, const std::string&);
void AuditFinal(const Owned&, const std::vector<BLWallSpec>&, const Owned&, int);
void CheckMotion(World&);
void Improve(World&, BLExtrusionResult&, const std::vector<BLWallSpec>&, Owned&, Owned&, double);
}
"""
driver+=take(8295,8297)+take(8305,8361)+take(8366,8597)+take(8649,8749)+take(8767,8790)+take(8750,8766)+take(8791,8798)+take(8800,8800)+take(8802,8812)
driver+="""
    constexpr size_t row_bytes = sizeof(Owned::value_type) + 4 * sizeof(void*);
    bl::MemoryBudget budget{ceiling,working.size()*row_bytes,row_bytes};
    const auto prior = workers.reduce<uint64_t>(outer_cells.size(), CPassiveComm::Op::SUM);
    const auto edits = bl::ReconnectBLExterior(workers, extrusion.outer_skin, outer_cells, cids, min_tet_ratio, budget);
    const auto accounted = workers.reduce<uint64_t>(outer_cells.size()+edits.erased, CPassiveComm::Op::SUM);
    if (accounted != prior+workers.reduce<uint64_t>(edits.made, CPassiveComm::Op::SUM))
      throw std::logic_error("Exterior cavity census");
    receipt(workers,"join",start);
    bl::AuditExterior(outer_cells,workers.rank,"outer-after-1");
    bl::AuditFinal(working,specs,outer_cells,workers.rank);
    receipt(workers,"comparison",start);
    const auto terminal = [&](const char* path) {
      if (workers.rank) return;
      const auto& skin = extrusion.outer_skin;
      std::ofstream out(path);
      out.exceptions(std::ios::failbit | std::ios::badbit);
      out << std::setprecision(17);
      for (size_t i = 0; i < skin.coords.size(); ++i) {
        const auto v = extrusion.source.empty() ? i : extrusion.source.at(i);
        const auto& x = skin.coords[i];
        out << skin.vertex_ids.at(i) << ',' << v << ',' << x.x << ',' << x.y << ',' << x.z << '\\n';
      }
      out.close();
    };
    terminal("terminal-1.csv");
    bl::Improve(workers,extrusion,specs,working,outer_cells,min_tet_ratio);
    terminal("terminal-2.csv");
    receipt(workers,"redistribute",start);
"""
driver+=take(8815,8821)+take(8828,8834)
assert 'bl::front' not in driver and 'frame_path' not in driver and driver.count('int main')==1
driver=driver.replace("    if (argc!=7", """    if (argc==2 && std::string(argv[1])=="--controls") {
      bl::CheckMotion(workers);
      SU2_MPI::Finalize();
      return 0;
    }
    if (argc!=7""")
driver=driver.replace('6*24*1024*1024','6*32*1024*1024').replace('size_t(24*1024)','size_t(32*1024)')
Path('driver.cpp').write_text(driver)
