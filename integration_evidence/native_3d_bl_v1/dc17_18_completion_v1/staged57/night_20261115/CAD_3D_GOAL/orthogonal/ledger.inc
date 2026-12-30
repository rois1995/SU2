struct Ledger {
  uint64_t count = 0, q = 0, jac = 0, length = 0, shape = 0, any = 0;
  void add(const Quality& result, size_t n) {
    count += n;
    q += result.q;
    jac += result.jac;
    length += result.large;
    shape += result.shape;
    any += result.any;
  }
  friend std::ostream& operator<<(std::ostream& out, const Ledger& l) {
    return out << ',' << l.count << ',' << l.q << ',' << l.jac << ',' << l.length << ',' << l.shape << ',' << l.any;
  }
};
std::array<Ledger, 256> original, retired, inserted;
