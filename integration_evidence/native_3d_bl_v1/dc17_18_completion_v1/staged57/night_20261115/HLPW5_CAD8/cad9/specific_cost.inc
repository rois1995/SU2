// Read-only counters around the expensive face solve, including returns without a projection.
namespace cost {
using Clock = std::chrono::steady_clock;
using Key = std::tuple<int, double, double, double, bool, bool>;
static bool active = false;
static size_t trim = 0, finite = 0;
static std::map<Key, CADProjection> seen;
static uint64_t total, repeats, changes, out_trim, fallback, fallback_repeats;
static double seconds, duplicate_seconds, fallback_seconds;
struct Probe {
  Key key;
  const CADProjection& result;
  bool slow = false;
  Clock::time_point start = Clock::now();
  ~Probe() {
    if (!active) return;
    const auto t = std::chrono::duration<double>(Clock::now()-start).count();
    ++total;
    seconds += t;
    out_trim += !result.valid || !result.in_trim;
    fallback += slow;
    if (slow) fallback_seconds += t;
    auto [it, fresh] = seen.emplace(key, result);
    if (!fresh) {
      ++repeats;
      duplicate_seconds += t;
      fallback_repeats += slow;
      const auto values = [](const CADProjection& x) {
        return std::tie(x.valid,x.in_trim,x.has_curvature,x.face_id,x.point.x,x.point.y,x.point.z,
                        x.u,x.v,x.distance,x.normal.x,x.normal.y,x.normal.z,x.d1.x,x.d1.y,x.d1.z,
                        x.d2.x,x.d2.y,x.d2.z,x.k1,x.k2);
      };
      changes += values(result) != values(it->second);
    }
  }
};
}
