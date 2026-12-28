"""Reproduce the two shared-vertex misses in the pinned P0.2 implementation."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

path = "Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp"
code = subprocess.check_output(["git", "show", "16b4b99db6:" + path], text=True)
probe = r"""
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
struct Point { double x, y, z; };
""" + code[code.index("bool TriangleIntersectsTet"):code.index("// P0.2: Lazy")] + r"""
int main() {
  const Point o{0,0,0}, x{1,0,0}, y{0,1,0}, z{0,0,1};
  const std::array<Point,4> tet{o,x,y,z};
  auto check = [&](const char* name, Point a, Point b, Point c, bool before) {
    const bool got = TriangleImproperlyIntersectsTet({a,b,c}, tet);
    std::cout << name << " closed=" << TriangleIntersectsTet({a,b,c}, tet)
              << " reported=" << got << " expected=1\n";
    assert(TriangleIntersectsTet({a,b,c}, tet) && got == before);
  };
  check("review",o,{1,.2,.2},{.2,1,.2},true);
  check("review_offset",{.001,0,0},{1,.2,.2},{.2,1,.2},true);
  // The clipped triangle starts beyond the entire tetrahedron despite
  // (.25,.25,.25) being inside both original shapes.
  check("shared_clipped",o,{2e9,0,1e9},{0,2e9,1e9},false);
  check("near_unrelated",{1e-12,1e-12,1e-12},{-1,0,0},{0,-1,0},false);
}
"""
with TemporaryDirectory() as work:
    exe = Path(work) / "before"
    subprocess.run(["g++", "-std=c++17", "-x", "c++", "-", "-o", str(exe)], input=probe, text=True, check=True)
    subprocess.run([str(exe)], check=True)
