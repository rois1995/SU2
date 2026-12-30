// Private provenance of the last successful advance and first failed proposal.
namespace study {
Id first;
std::string tag;
std::vector<uint8_t> level, reason;
void Advance(Id id, unsigned k) {
  const size_t slot = id - first;
  if (slot >= level.size()) level.resize(slot + 1);
  if (!k || k > 48 || level.at(slot)) throw std::logic_error("BL site was already used");
  level[slot] = k;
}
void CheckStops(const BLExtrusionResult& result, int rank, const BLWallFrame& frame,
                const std::vector<double>& depth) {
  auto count = [](int code) { return size_t(std::count(reason.begin(), reason.end(), code)); };
  if (count(1) != result.stopped_by_thickness || count(2) != result.stopped_by_collision ||
      count(3) + count(4) != result.stopped_by_validity) throw std::runtime_error("BL stop accounting");
  if (rank) return;
  std::ofstream out("stopping-" + tag + ".csv");
  out.exceptions(std::ios::badbit | std::ios::failbit);
  out.precision(17);
  out << "reason,depth,crease\n";
  for (size_t i = 0; i < reason.size(); ++i)
    out << unsigned(reason[i]) << ',' << depth.at(i) << ',' << unsigned(frame.crease_kind.at(i)) << '\n';
  out.close();
}
}
