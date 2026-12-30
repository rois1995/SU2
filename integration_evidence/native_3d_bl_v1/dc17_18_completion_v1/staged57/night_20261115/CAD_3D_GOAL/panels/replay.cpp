/*! Six-rank reader of the exact chart and vertex data retained by the growth observer. */
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sys/resource.h>
#include <cstring>

using namespace SU2NativeLocal3D;
namespace {
void require(bool ok, const std::string& msg) {
  if (!ok) throw std::runtime_error(msg);
}

template <class T>
std::vector<T> load(const std::string& name) {
  static_assert(std::is_trivially_copyable<T>::value);
  std::ifstream input(name, std::ios::binary | std::ios::ate);
  input.exceptions(std::ios::failbit | std::ios::badbit);
  const size_t size = input.tellg();
  require(size % sizeof(T) == 0, "Invalid width " + name);
  std::vector<T> v(size / sizeof(T));
  input.seekg(0);
  if (size) input.read(reinterpret_cast<char*>(v.data()), size);
  return v;
}

void receipt(World& world, const char* stage, double t) {
  struct rusage u {};
  require(!getrusage(RUSAGE_SELF, &u), "rusage");
  const auto sum = world.reduce<uint64_t>(u.ru_maxrss, CPassiveComm::Op::SUM);
  const auto elapsed = world.reduce<double>(world.seconds() - t, CPassiveComm::Op::MAX);
  std::cout << "COST " << stage << " rank=" << world.rank << " kib=" << u.ru_maxrss << " sum=" << sum
            << " elapsed=" << elapsed << std::endl;
  require(sum <= 6ull * 24 * 1024 * 1024 && elapsed < 5400, "Stage budget");
}

auto physical(const Owned& layers) {
  std::map<std::array<Id, 3>, Id> faces;
  for (const auto& item : layers) {
    const auto& row = item.second;
    for (unsigned j = 0; j < 4; ++j)
      if (row.physical[j].present) {
        std::array<Id, 3> f;
        for (unsigned k = 0; k < 3; ++k) f[k] = row.cell.v[(j + k + 1) % 4].id;
        if (j % 2) std::swap(f[0], f[1]);
        std::rotate(f.begin(), std::min_element(f.begin(), f.end()), f.end());
        require(faces.emplace(f, row.physical[j].facet).second, "Duplicate oriented physical face");
      }
  }
  return faces;
}
struct Record {
  Node node;
  Tensor sensor;
};
struct CellData {
  Id id;
  std::array<uint32_t, 4> v;
  uint32_t panel, level;
};
static_assert(sizeof(Record) == 80 && sizeof(CellData) == 32 && sizeof(BLRowCell) == 16);

void solve(World& world) {
  require(world.size == 6, "Incorrect rank count");
  const auto start = world.seconds();
  auto local = [&](std::string prefix) { return prefix + "-" + std::to_string(world.rank) + ".bin"; };
  const auto columns = load<std::array<double, 15>>("columns.bin");
  const auto last = load<Id>("last.bin");
  require(last.size() == 2, "Identifier bounds");
  WallSurfaceMesh wall;
  BLWallFrame frame;
  BLExtrusionResult extrusion;
  wall.triangles = load<std::array<uint32_t, 3>>("triangles.bin");
  wall.vertex_ids = load<Id>("wall.bin");
  wall.tri_spec.resize(wall.triangles.size());
  require(columns.size() == wall.vertex_ids.size() && columns.size() > 0, "Wall count");
  std::vector<BLWallSpec> specs(1);
  specs[0].growth = columns[0][8];
  for (const auto& data : columns) {
    require(data[8] == specs[0].growth, "Nonuniform growth in replay input");
    wall.coords.push_back({data[0], data[1], data[2]});
    frame.growth_dir.push_back({data[3], data[4], data[5]});
    frame.miter_scale.push_back(data[6]);
    frame.h0_loc.push_back(data[7]);
    frame.vertex_spec.push_back(0);
    extrusion.wall_sensors.push_back({data[9], data[10], data[11], data[12], data[13], data[14]});
  }
  wall.BuildIndex();
  BLFreeBase base;
  std::string reason;
  if (!ReadBLFreeBase(world, "explicit.bin", nullptr, 24ull << 30, base, reason))
    throw std::runtime_error("BL read " + reason);
  auto& layers = base.working;
  {
    auto vertices = load<Record>(local("vertices"));
    for (const auto& c : load<CellData>(local("interior"))) {
      OwnedCell row;
      row.cell.id = c.id;
      row.sensor_present = true;
      for (unsigned i = 0; i < 4; ++i) {
        const auto& v = vertices.at(c.v[i]);
        row.cell.v[i] = v.node;
        row.sensor[i] = v.sensor;
      }
      require(layers.emplace(c.id, std::move(row)).second, "Duplicate BL cell");
    }
  }
  BLProtectionState protection;
  extrusion.local_rows = load<BLRowCell>(local("labels"));
  require(extrusion.local_rows.size() == layers.size(), "Label count");
  std::unordered_map<Id, Record> nodes;
  auto it = layers.begin();
  std::vector<int> owned(wall.triangles.size());
  for (const auto& label : extrusion.local_rows) {
    require(label.id == it->first && label.level > 0 && label.panel < owned.size(), "Invalid cell provenance");
    protection.cell_layer.emplace(label.id, label.level);
    owned[label.panel] = 1;
    extrusion.layers_built = std::max<unsigned>(extrusion.layers_built, label.level);
    const auto& row = (it++)->second;
    for (unsigned j = 0; j < 4; ++j) {
      const auto& v = row.cell.v[j];
      require(v.id <= last[0] && label.id <= last[1] && row.sensor_present, "Invalid original range");
      Record actual{v, row.sensor[j]};
      const auto hit = nodes.emplace(v.id, actual);
      require(hit.second || !std::memcmp(&actual, &hit.first->second, sizeof(Record)), "Inconsistent input node");
    }
  }
  extrusion.layers_built = world.reduce(extrusion.layers_built, CPassiveComm::Op::MAX);
  const auto oldphys = physical(layers);
  IdSequence ids(last[1], world.rank, world.size);
  receipt(world, "loaded", start);
  const auto change = RecombineBLRows(world, wall, frame, specs, extrusion, .10, last[0], ids, layers, protection);
  receipt(world, "remesh", start);
  if (!world.rank)
    std::cout << "APPLIED points=" << change.points << " removed=" << change.removed << " inserted=" << change.inserted
              << " before=" << change.before << " after=" << change.after << " unmeasured=" << change.unmeasured
              << std::endl;
  require(change.unmeasured == 0 && change.after < change.before, "Missing or ineffective BL repair");
  require(oldphys == physical(layers), "Physical binding, face or orientation changed");
  constexpr Id reserved = Id{1} << 62;
  const auto rebase = [&](Id p) { return p > reserved ? last[0] + (p - reserved) : p; };
  auto fresh = layers.upper_bound(last[1]);
  IdSequence expected(last[1], world.rank, world.size);
  std::vector<std::vector<bool>> retired(extrusion.layers_built + 1, std::vector<bool>(owned.size()));
  size_t added = 0;
  for (unsigned k = 2; k <= extrusion.layers_built; k += 2) {
    auto path = [&](std::string prefix) { return prefix + "-" + std::to_string(k) + ".bin"; };
    for (auto pt : load<std::array<Id, 3>>(path("points"))) {
      require(pt[0] == reserved + (++added), "Missing reference point");
      if (!nodes.count(pt[1]) || !nodes.count(pt[2])) continue;
      auto a = nodes.at(pt[1]), b = nodes.at(pt[2]);
      double x[9], y[9];
      std::memcpy(x, &a.node.p, 3 * sizeof(double));
      std::memcpy(y, &b.node.p, 3 * sizeof(double));
      std::memcpy(x + 3, &a.sensor, 6 * sizeof(double));
      std::memcpy(y + 3, &b.sensor, 6 * sizeof(double));
      for (unsigned j = 0; j < 9; ++j) x[j] = .5 * (x[j] + y[j]);
      a.node.id = rebase(pt[0]);
      std::memcpy(&a.node.p, x, 3 * sizeof(double));
      std::memcpy(&a.sensor, x + 3, 6 * sizeof(double));
      require(nodes.emplace(a.node.id, a).second, "Repeated new point");
    }
    for (const auto& child : load<std::array<Id, 8>>(path("cells"))) {
      if (!owned.at(child[1])) continue;
      retired.at(child[2])[child[1]] = true;
      require(fresh != layers.end() && fresh->first == expected.Take(), "Missing or unordered owner cell");
      const auto& row = fresh->second;
      require(row.cell.id == fresh->first && row.sensor_present && row.version == 0 &&
                  protection.cell_layer.at(fresh->first) == child[2],
              "Metadata");
      const auto& v = row.cell.v;
      for (unsigned j = 0; j < 4; ++j) {
        const auto& ref = nodes.at(rebase(child[j + 3]));
        require(
            !std::memcmp(&v[j], &ref.node, sizeof(Node)) && !std::memcmp(&row.sensor[j], &ref.sensor, sizeof(Tensor)),
            "Different connectivity, coordinates or vertex sensor at " + std::to_string(row.cell.id));
      }
      require(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0, "Inverted replacement");
      ++fresh;
    }
  }
  require(added == change.points && fresh == layers.end() && layers.size() == protection.cell_layer.size(),
          "Excess cells");
  auto keep = layers.begin();
  for (const auto& cell : extrusion.local_rows) {
    if (retired[cell.level][cell.panel]) continue;
    require(keep != layers.end() && keep->first == cell.id && protection.cell_layer.at(cell.id) == cell.level,
            "Wrong retirement");
    ++keep;
  }
  require(keep == layers.upper_bound(last[1]), "Missing retirement");
  receipt(world, "compared", start);
  const auto audit = VerifyBLFirstHeights(world, layers, wall, specs, protection, .10, &frame);
  require(audit.passed && audit.total_wall_faces == wall.triangles.size(), "H9");
  if (!world.rank)
    std::cout << std::setprecision(17) << "MATCHED h9=" << audit.total_wall_faces << " min=" << audit.min_ratio
              << " max=" << audit.max_ratio << std::endl;
  receipt(world, "H9", start);
}
}  // namespace

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  try {
    World world(MPI_COMM_WORLD);
    solve(world);
  } catch (const std::exception& e) {
    std::cerr << "PANEL_ERROR " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
  }
  SU2_MPI::Finalize();
}
