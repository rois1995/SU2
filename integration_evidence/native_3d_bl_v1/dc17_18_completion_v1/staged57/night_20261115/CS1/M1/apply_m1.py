"""CS1 M1 print-only probe (CS1/CS1_FIX_RESEARCH.txt, measurement M1). Scratch only: the chain restores the clean
files afterwards. Written against production HEAD ef1bfee226 (PORT1A Part A); every edit asserts its anchor.

At each split that the spoke rule refuses (Refusal::Size in Mesh::Split, SurfaceRefusal::Size in Mesh::SplitSurface),
and only when the pass reports (options.timings -> PassStats::report / the surface `report` flag), the probe evaluates
the SAME rule (both halves and every m-rim spoke shorter than the old edge) with two other tensors at the new point:
  AI : the affine-invariant geometric mean A#B = A^1/2 (A^-1/2 B A^-1/2)^1/2 A^1/2
  LE : the log-Euclidean mean exp((log A + log B)/2)
It also measures: the longest new edge with the production average (worst_avg; worst_avg / old = the rho a relaxed
rule needs), whether every other edge of every ring cell is <= the old edge (ring_longest), and the swell
det((A+B)/2) / sqrt(det A det B). The decision and the mesh are unchanged: the probe only reads.
Rows (stderr of each rank):
  CS1M1_REF  : one in four refusals (detail).
  CS1M1_PASS : after each reported pass (after ReportResult), the unsampled counts of that pass, one row per kind
               (volume, surface); seq = the reported-pass number of this rank.
Usage: apply_m1.py [root]   (root = the repository root; default: the current directory). A different root allows a
dry run on copies of the HEAD files."""
from pathlib import Path
import sys

ROOT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.')
L = ROOT / 'Common/src/adaptation/native_local'
CHANGES = L / 'CNativeLocalCore3DChanges.cpp'
SURFACE = L / 'CNativeLocalCore3DSurface.cpp'
PASS = L / 'CNativeLocalCore3DPass.cpp'


def edit(path, pairs):
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, f'{path}: anchor not unique or missing:\n{old}'
        text = text.replace(old, new)
    path.write_text(text)


# ---- The probe body at one refusal (the same text in both sites). Needs: a, b, middle (PointRow), ring, edge, limit,
# and M1_OLD (the old metric length) in scope; members cells_ and points_.
def probe(kind, old):
    return f"""      {{  // CS1 M1 probe (print-only): the same rule with other tensors at the new point.
        const auto m1_rule = [&](const PointRow& m) {{
          if (!TrialEdgeShorter(a, m, limit) || !TrialEdgeShorter(m, b, limit)) return false;
          for (auto m1_cell : ring.cells)
            for (auto rim : cells_[m1_cell].vertices)
              if (rim != edge[0] && rim != edge[1] && !TrialEdgeShorter(m, points_[rim], limit)) return false;
          return true;
        }};
        double m1_worst = std::max(TrialLength(a, middle), TrialLength(middle, b));
        bool m1_longest = true;
        for (auto m1_cell : ring.cells) {{
          const auto& m1_v = cells_[m1_cell].vertices;
          for (unsigned i = 0; i < 4; ++i) {{
            if (m1_v[i] != edge[0] && m1_v[i] != edge[1])
              m1_worst = std::max(m1_worst, TrialLength(middle, points_[m1_v[i]]));
            for (unsigned j = i + 1; j < 4; ++j) {{
              const bool m1_ab = (m1_v[i] == edge[0] && m1_v[j] == edge[1]) || (m1_v[i] == edge[1] && m1_v[j] == edge[0]);
              if (!m1_ab && !(TrialLength(points_[m1_v[i]], points_[m1_v[j]]) <= {old})) m1_longest = false;
            }}
          }}
        }}
        PointRow m1_ai = middle, m1_le = middle;
        const bool m1_ai_ok = M1Mean(a.tensor, b.tensor, true, m1_ai.tensor);
        const bool m1_le_ok = M1Mean(a.tensor, b.tensor, false, m1_le.tensor);
        const bool m1_pass_ai = m1_ai_ok && m1_rule(m1_ai);
        const bool m1_pass_le = m1_le_ok && m1_rule(m1_le);
        M1Record({kind}, {old}, m1_worst, m1_ai_ok, m1_pass_ai, m1_le_ok, m1_pass_le, m1_longest,
                 M1Swell(a.tensor, b.tensor), ring.cells.size());
      }}
"""


HELPERS = r"""// ---- CS1 M1 probe (print-only, scratch): midpoint-tensor alternatives at the size refusals of the splits. ----
using M1Matrix = std::array<std::array<double, 3>, 3>;

M1Matrix M1FromTensor(const Tensor& t) { return {{{t.xx, t.xy, t.xz}, {t.xy, t.yy, t.yz}, {t.xz, t.yz, t.zz}}}; }

Tensor M1ToTensor(const M1Matrix& m) {
  return {m[0][0], 0.5 * (m[0][1] + m[1][0]), 0.5 * (m[0][2] + m[2][0]),
          m[1][1], 0.5 * (m[1][2] + m[2][1]), m[2][2]};
}

M1Matrix M1Product(const M1Matrix& x, const M1Matrix& y) {
  M1Matrix z{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k) z[i][j] += x[i][k] * y[k][j];
  return z;
}

// Cyclic Jacobi eigen solver of a symmetric 3x3 matrix (fixed order, so deterministic): a = v diag(w) v^T.
bool M1Eigen(M1Matrix a, std::array<double, 3>& w, M1Matrix& v) {
  v = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  for (int sweep = 0; sweep < 64; ++sweep) {
    const double off = a[0][1] * a[0][1] + a[0][2] * a[0][2] + a[1][2] * a[1][2];
    const double scale = a[0][0] * a[0][0] + a[1][1] * a[1][1] + a[2][2] * a[2][2] + 2 * off;
    if (!std::isfinite(scale)) return false;
    if (!(off > 1e-32 * scale)) break;
    for (int p = 0; p < 2; ++p)
      for (int q = p + 1; q < 3; ++q) {
        if (a[p][q] == 0) continue;
        const double theta = (a[q][q] - a[p][p]) / (2 * a[p][q]);
        const double t = (theta >= 0 ? 1. : -1.) / (std::abs(theta) + std::sqrt(theta * theta + 1));
        const double c = 1 / std::sqrt(t * t + 1), s = t * c;
        for (int k = 0; k < 3; ++k) {  // a <- a J
          const double kp = a[k][p], kq = a[k][q];
          a[k][p] = c * kp - s * kq;
          a[k][q] = s * kp + c * kq;
        }
        for (int k = 0; k < 3; ++k) {  // a <- J^T a
          const double pk = a[p][k], qk = a[q][k];
          a[p][k] = c * pk - s * qk;
          a[q][k] = s * pk + c * qk;
        }
        for (int k = 0; k < 3; ++k) {  // v <- v J
          const double kp = v[k][p], kq = v[k][q];
          v[k][p] = c * kp - s * kq;
          v[k][q] = s * kp + c * kq;
        }
      }
  }
  for (int i = 0; i < 3; ++i) w[i] = a[i][i];
  return std::isfinite(w[0]) && std::isfinite(w[1]) && std::isfinite(w[2]);
}

// out = v f(w) v^T. With `positive`, every eigenvalue must be > 0 (a metric); false on any non-finite value.
template <class F>
bool M1Function(const M1Matrix& m, F f, bool positive, M1Matrix& out) {
  std::array<double, 3> w;
  M1Matrix v;
  if (!M1Eigen(m, w, v)) return false;
  if (positive && !(w[0] > 0 && w[1] > 0 && w[2] > 0)) return false;
  std::array<double, 3> fw;
  for (int k = 0; k < 3; ++k) fw[k] = f(w[k]);
  out = M1Matrix{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) {
      for (int k = 0; k < 3; ++k) out[i][j] += v[i][k] * fw[k] * v[j][k];
      if (!std::isfinite(out[i][j])) return false;
    }
  return true;
}

// The geometric mean of two metric tensors: affine-invariant A#B (affine) or log-Euclidean (!affine).
bool M1Mean(const Tensor& ta, const Tensor& tb, bool affine, Tensor& result) {
  const auto A = M1FromTensor(ta), B = M1FromTensor(tb);
  M1Matrix mean;
  if (affine) {
    M1Matrix root, inverse_root, inner_root;
    if (!M1Function(A, [](double x) { return std::sqrt(x); }, true, root) ||
        !M1Function(A, [](double x) { return 1 / std::sqrt(x); }, true, inverse_root))
      return false;
    auto inner = M1Product(M1Product(inverse_root, B), inverse_root);
    for (int i = 0; i < 3; ++i)
      for (int j = i + 1; j < 3; ++j) inner[i][j] = inner[j][i] = 0.5 * (inner[i][j] + inner[j][i]);
    if (!M1Function(inner, [](double x) { return std::sqrt(x); }, true, inner_root)) return false;
    mean = M1Product(M1Product(root, inner_root), root);
  } else {
    M1Matrix log_a, log_b;
    if (!M1Function(A, [](double x) { return std::log(x); }, true, log_a) ||
        !M1Function(B, [](double x) { return std::log(x); }, true, log_b))
      return false;
    M1Matrix half;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) half[i][j] = 0.5 * (log_a[i][j] + log_b[i][j]);
    if (!M1Function(half, [](double x) { return std::exp(x); }, false, mean)) return false;
  }
  result = M1ToTensor(mean);
  return true;
}

double M1Det(const Tensor& m) {
  return m.xx * (m.yy * m.zz - m.yz * m.yz) - m.xy * (m.xy * m.zz - m.xz * m.yz) + m.xz * (m.xy * m.yz - m.xz * m.yy);
}

// det of the component average over the geometric mean of the end determinants (1 = no swelling).
double M1Swell(const Tensor& a, const Tensor& b) {
  const Tensor mean{0.5 * (a.xx + b.xx), 0.5 * (a.xy + b.xy), 0.5 * (a.xz + b.xz),
                    0.5 * (a.yy + b.yy), 0.5 * (a.yz + b.yz), 0.5 * (a.zz + b.zz)};
  return M1Det(mean) / std::sqrt(M1Det(a) * M1Det(b));
}

struct M1Counts {
  unsigned long long refused = 0, pass_ai = 0, pass_le = 0, ai_math = 0, le_math = 0, ring_longest = 0;
  unsigned long long rho110 = 0, rho125 = 0, rho150 = 0;
};
M1Counts m1_counts[2];  // 0 volume, 1 surface
unsigned long long m1_sample = 0, m1_sequence = 0;

void M1Record(bool surface, double old_length, double worst_average, bool ai_ok, bool pass_ai, bool le_ok,
              bool pass_le, bool ring_longest, double swell, size_t ring) {
  auto& c = m1_counts[surface ? 1 : 0];
  const double limit = old_length * (1 - 1e-12);
  ++c.refused;
  c.pass_ai += pass_ai;
  c.pass_le += pass_le;
  c.ai_math += !ai_ok;
  c.le_math += !le_ok;
  c.ring_longest += ring_longest;
  c.rho110 += worst_average < 1.10 * limit;
  c.rho125 += worst_average < 1.25 * limit;
  c.rho150 += worst_average < 1.50 * limit;
  if (++m1_sample % 4 == 0)
    std::fprintf(stderr,
                 "CS1M1_REF seq=%llu kind=%s len=%.9g worst_avg=%.9g ai_ok=%d pass_ai=%d le_ok=%d pass_le=%d "
                 "ring_longest=%d swell=%.9g ring=%zu\n",
                 m1_sequence, surface ? "surface" : "volume", old_length, worst_average, int(ai_ok), int(pass_ai),
                 int(le_ok), int(pass_le), int(ring_longest), swell, ring);
}

void M1PrintPass() {
  for (int k = 0; k < 2; ++k) {
    const auto& c = m1_counts[k];
    std::fprintf(stderr,
                 "CS1M1_PASS seq=%llu kind=%s refused=%llu pass_ai=%llu pass_le=%llu ai_math=%llu le_math=%llu "
                 "ring_longest=%llu rho110=%llu rho125=%llu rho150=%llu\n",
                 m1_sequence, k ? "surface" : "volume", c.refused, c.pass_ai, c.pass_le, c.ai_math, c.le_math,
                 c.ring_longest, c.rho110, c.rho125, c.rho150);
    m1_counts[k] = M1Counts{};
  }
  ++m1_sequence;
}
// ---- end of the CS1 M1 probe helpers. ----

"""

DECLARATIONS = """// CS1 M1 probe (print-only, scratch): helpers defined in CNativeLocalCore3DChanges.cpp.
bool M1Mean(const Tensor& ta, const Tensor& tb, bool affine, Tensor& result);
double M1Swell(const Tensor& a, const Tensor& b);
void M1Record(bool surface, double old_length, double worst_average, bool ai_ok, bool pass_ai, bool le_ok,
              bool pass_le, bool ring_longest, double swell, size_t ring);

"""

# ---- Changes.cpp: helpers before Mesh::Split, the probe at the volume Size refusal. ----------------------------------
SPLIT = 'Refusal Mesh::Split(Edge edge, Slot seed, IdSequence& point_ids, uint32_t stamp, size_t cell_limit, PassStats& stats) {'
VOLUME_REFUSAL = """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);
      return Refusal::Size;
    }"""
edit(CHANGES, [
    ('#include <algorithm>\n#include <cmath>\n', '#include <algorithm>\n#include <array>\n#include <cmath>\n#include <cstdio>\n'),
    (SPLIT, HELPERS + SPLIT),
    (VOLUME_REFUSAL, """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      if (stats.report)
""" + probe('false', 'old_length') + """      stats.Count(Refusal::Size);
      return Refusal::Size;
    }"""),
])

# ---- Surface.cpp: the same probe at the surface Size refusal. The production rule is evaluated by one lambda with the
# same predicates (pure functions), so the decision is unchanged. -------------------------------------------------------
SURFACE_SPLIT = 'SurfaceRefusal Mesh::SplitSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, IdSequence& point_ids,'
SURFACE_RULE = """  if (progress_test && options_.split_progress) {
    const auto limit = Length(edge) * (1 - 1e-12);
    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit))
      return refuse(SurfaceRefusal::Size);
    for (auto cell : ring.cells)
      for (auto p : cells_[cell].vertices)
        if (p != edge[0] && p != edge[1] && !TrialEdgeShorter(middle, points_[p], limit))
          return refuse(SurfaceRefusal::Size);
  }"""
edit(SURFACE, [
    ('#include <algorithm>\n#include <cmath>\n', '#include <algorithm>\n#include <cmath>\n#include <cstdio>\n'),
    (SURFACE_SPLIT, DECLARATIONS + SURFACE_SPLIT),
    (SURFACE_RULE, """  if (progress_test && options_.split_progress) {
    const auto limit = Length(edge) * (1 - 1e-12);
    const auto production_rule = [&]() {
      if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit)) return false;
      for (auto cell : ring.cells)
        for (auto p : cells_[cell].vertices)
          if (p != edge[0] && p != edge[1] && !TrialEdgeShorter(middle, points_[p], limit)) return false;
      return true;
    };
    if (!production_rule()) {
      if (report) {
        const double m1_old = Length(edge);
""" + probe('true', 'm1_old') + """      }
      return refuse(SurfaceRefusal::Size);
    }
  }"""),
])

# ---- Pass.cpp: the per-pass summary after ReportResult (only in reported passes). ------------------------------------
edit(PASS, [
    ('void Mesh::ReportResult(PassStats& stats) const {',
     '// CS1 M1 probe (print-only, scratch): defined in CNativeLocalCore3DChanges.cpp.\nvoid M1PrintPass();\n\n'
     'void Mesh::ReportResult(PassStats& stats) const {'),
    ("""    ReportResult(stats);
    stats.seconds_quality = check_start - quality_start;""",
     """    ReportResult(stats);
    M1PrintPass();
    stats.seconds_quality = check_start - quality_start;"""),
])
print('CS1 M1 probe applied')
