"""CS1 research prototype (scratch only; the chain restores the clean files). On top of the QC3 print probe
(QC3/apply_probe.py): the core splits a long edge at its METRIC midpoint instead of the physical midpoint.
With the tensor linear along the edge, q(s) = qa + s (qb - qa) (q = |b - a|^2 in the tensor at s), the length up to t is
(2/3)(q(t)^1.5 - qa^1.5)/(qb - qa); equal halves give q(t) = ((qa^1.5 + qb^1.5)/2)^(2/3), t = (q(t) - qa)/(qb - qa).
The new point gets the tensor (1 - t) Ma + t Mb (the same linear field). Run from the repository root."""
import runpy
from pathlib import Path

runpy.run_path(str(Path(__file__).resolve().parent.parent / 'QC3/apply_probe.py'))
path = Path('Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp')
t = path.read_text()
a = """  const Point p{0.5 * (a.node.p.x + b.node.p.x), 0.5 * (a.node.p.y + b.node.p.y), 0.5 * (a.node.p.z + b.node.p.z)};
  const PointRow middle{{point_ids.Peek(), p}, Midpoint(a.tensor, b.tensor)};"""
b = """  // CS1 prototype: split at the metric midpoint of the linear tensor field along the edge.
  double cs1_t = 0.5;
  {
    const double dx = b.node.p.x - a.node.p.x, dy = b.node.p.y - a.node.p.y, dz = b.node.p.z - a.node.p.z;
    const auto norm2 = [&](const Tensor& m) {
      return dx * (m.xx * dx + m.xy * dy + m.xz * dz) + dy * (m.xy * dx + m.yy * dy + m.yz * dz) +
             dz * (m.xz * dx + m.yz * dy + m.zz * dz);
    };
    const double qa = norm2(a.tensor), qb = norm2(b.tensor);
    if (std::isfinite(qa) && std::isfinite(qb) && qa > 0 && qb > 0 && std::abs(qb - qa) > 1e-9 * std::max(qa, qb)) {
      const double qt = std::pow(0.5 * (std::pow(qa, 1.5) + std::pow(qb, 1.5)), 2. / 3.);
      cs1_t = std::min(0.95, std::max(0.05, (qt - qa) / (qb - qa)));
    }
  }
  const Point p{a.node.p.x + cs1_t * (b.node.p.x - a.node.p.x), a.node.p.y + cs1_t * (b.node.p.y - a.node.p.y),
                a.node.p.z + cs1_t * (b.node.p.z - a.node.p.z)};
  const Tensor cs1_m{(1 - cs1_t) * a.tensor.xx + cs1_t * b.tensor.xx, (1 - cs1_t) * a.tensor.xy + cs1_t * b.tensor.xy,
                     (1 - cs1_t) * a.tensor.xz + cs1_t * b.tensor.xz, (1 - cs1_t) * a.tensor.yy + cs1_t * b.tensor.yy,
                     (1 - cs1_t) * a.tensor.yz + cs1_t * b.tensor.yz, (1 - cs1_t) * a.tensor.zz + cs1_t * b.tensor.zz};
  const PointRow middle{{point_ids.Peek(), p}, cs1_m};"""
assert t.count(a) == 1, 'split anchor'
path.write_text(t.replace(a, b))
print('CS1 split prototype applied')
