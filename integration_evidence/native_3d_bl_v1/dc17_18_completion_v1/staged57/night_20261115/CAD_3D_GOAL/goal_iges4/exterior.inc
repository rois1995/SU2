
void AuditExterior(const Owned& cells, int rank, const std::string& tag, const BLProtectionState* protect) {
  rows::Ledger tally;
  rows::Quality all;
  std::ofstream out(tag + "-" + std::to_string(rank) + ".csv");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out.precision(17);
  size_t count = 0;
  for (const auto& entry : cells) {
    if (protect && protect->IsProtectedCell(entry.first)) continue;
    ++count;
    const auto before = all.any;
    all.Count(entry.second);
    if (!before && all.any) {
      rows::Quality first;
      first.Count(entry.second);
      out << entry.first << ',' << first.qmin << ',' << first.jmin << ',' << first.lmax << '\n';
    }
  }
  tally.add(all,count);
  out << "total" << tally << ',' << all.qmin << ',' << all.jmin << ',' << all.lmax << '\n';
  out.close();
}
void AuditExterior(const Owned& cells,int rank,const std::string& tag) { AuditExterior(cells,rank,tag,nullptr); }
