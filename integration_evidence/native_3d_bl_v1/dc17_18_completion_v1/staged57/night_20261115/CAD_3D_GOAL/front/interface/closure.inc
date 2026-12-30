#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <sys/resource.h>

namespace SU2NativeLocal3D {
static void Trial(World& world, const std::string& path, const std::string& prefix) {
  {
    std::ifstream input(prefix + "-skin.bin", std::ios::binary);
    std::array<Id, 3> face{};
    fixed_front.clear();
    while (input.read(reinterpret_cast<char*>(face.data()), sizeof(face)))
      if (!std::is_sorted(face.begin(), face.end()) || !fixed_front.insert(face).second)
        throw std::runtime_error("Invalid skin");
    if (!input.eof() || input.gcount() || fixed_front.empty()) throw std::runtime_error("Incomplete skin");
  }
  const size_t ceiling = size_t(196608) << 20;
  const auto start = world.seconds();
  auto report = [&](const std::string& stage) {
    struct rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("Peak");
    const auto sum = world.reduce<uint64_t>(usage.ru_maxrss, CPassiveComm::Op::SUM);
    std::ostringstream line;
    line << "COST case=" << prefix << " stage=" << stage << " rank=" << world.rank << " kib=" << usage.ru_maxrss
         << " sum=" << sum << " elapsed=" << world.seconds() - start;
    std::cout << line.str() << std::endl;
  };
  {
    std::string reason;
    BLFreeBase base;
    if (!ReadBLFreeBase(world, path + "/after.bin", nullptr, ceiling, base, reason)) throw std::runtime_error(reason);
    auto& cells = base.working;
    if (base.reference || cells.empty()) throw std::runtime_error("Wrong exterior input");
    transition::CheckCuts();
    // The test reloads only the exterior. Keep new cell IDs in a separate range.
    constexpr Id reserved = Id(1) << 48;
    if (cells.rbegin()->first >= reserved) throw std::runtime_error("Overlapping cell ID ranges");
    IdSequence cids(reserved, world.rank, world.size);
    const auto original = cells.size();
    const auto limit = 4 * original + 1000;
    const std::string stage = "reconnect";
    report(stage + "_load");
    MemoryBudget budget{ceiling, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    size_t sent = 0, received = 0;
    {
      for (int i = 0; i < int(FocusShiftRounds); ++i) {
        const auto f = FocusBorders(world, cells, budget, true, SIZE_MAX, true);
        sent += f.shift.sent;
        received += f.shift.received;
      }
      report(stage + "_shift");
    }
    if (cells.size() > limit) throw std::runtime_error("Migration consumed local capacity");
    transition::Moves stats;
    const auto grouped = cells.size();
    {
      CoreOptions options;
      options.min_euclidean_tet_ratio = 1. / (50 * 5);
      Mesh mesh(cells, true, options);
      mesh.Check();
      stats = transition::Reconnect(mesh, limit - grouped);
      mesh.Check();
      mesh.WriteBack(cells, cids);
    }
    if (cells.size() + stats.erased != grouped + stats.made) throw std::runtime_error("Changed cavity count");
    if (cells.size() > limit) throw std::runtime_error("Exterior capacity");
    std::array<uint64_t, 5> counts{};
    for (const auto& [id, row] : cells) {
      const auto& v = row.cell.v;
      if (!row.sensor_present || !(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0))
        throw std::runtime_error("Invalid cell " + std::to_string(id));
      const auto m = NodalMeasures(row);
      const bool q = m.mean_ratio < SU2Native3D::MinimumMeanRatio;
      const bool j = m.minimum_scaled_jacobian < SU2Native3D::MinimumScaledJacobian;
      bool large = false;
      for (unsigned a = 1; a < 4; ++a)
        for (unsigned b = 0; b < a; ++b) large |= NodalEdgeLength(row, a, b) > SU2Native3D::MaximumMetricEdge;
      counts[0] += q;
      counts[1] += j;
      counts[2] += q || j;
      counts[3] += large;
      counts[4] += q || j || large;
    }
    std::ostringstream line;
    line << "ARM case=" << prefix << " stage=" << stage << " rank=" << world.rank << " original=" << original
         << " grouped=" << grouped << " sent=" << sent << " received=" << received << " seeds=" << stats.seeds
         << " tests=" << stats.trials << " infeasible=" << stats.infeasible << " refused=" << stats.refused
         << " done=" << stats.done << " erased=" << stats.erased << " made=" << stats.made << " width=" << stats.widest
         << " limit=" << limit << " cells=" << cells.size() << " q=" << counts[0] << " J=" << counts[1]
         << " shape=" << counts[2] << " long=" << counts[3] << " bad=" << counts[4];
    std::cout << line.str() << std::endl;
    report(stage + "_closure");
    if (!WriteBLFreeBase(world, prefix + "-" + stage + ".bin", base, reason)) throw std::runtime_error(reason);
    report(stage + "_saved");
  }
}
}  // namespace SU2NativeLocal3D

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  try {
    if (argc != 3 || SU2_MPI::GetSize() != 6) throw std::runtime_error("Expected six owners and two arguments");
    SU2Native3D::World world(MPI_COMM_WORLD);
    SU2NativeLocal3D::Trial(world, argv[1], argv[2]);
  } catch (const CElectedFailure& e) {
    std::cerr << e.message << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
  }
  SU2_MPI::Finalize();
  return 0;
}
