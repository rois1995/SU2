/*!
 * \file p1_flux_variants.cpp
 * \brief Identities of the P1 flux variants, on small meshes (MPI safe, checks owned nodes only).
 * \version 8.6.0 "Harrier"
 *
 * SU2 Project Website: https://su2code.github.io
 *
 * The SU2 Project is maintained by the SU2 Foundation
 * (http://su2foundation.org)
 *
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md)
 *
 * SU2 is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * SU2 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with SU2. If not, see <http://www.gnu.org/licenses/>.
 */

#include "catch.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <array>
#include <map>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <vector>
#include "../../Common/include/CConfig.hpp"
#include "../../Common/include/geometry/CPhysicalGeometry.hpp"
#include "../../Common/include/linear_algebra/CSysMatrix.hpp"
#include "../../Common/include/toolboxes/boundary_closure.hpp"
#include "../../Common/include/toolboxes/p1_simplex.hpp"
#include "../../Common/include/toolboxes/p1_mixed.hpp"
#include "../../Common/include/geometry/primal_grid/CHexahedron.hpp"
#include "../../Common/include/geometry/primal_grid/CPrism.hpp"
#include "../../Common/include/geometry/primal_grid/CPyramid.hpp"
#include "../../Common/include/geometry/primal_grid/CQuadrilateral.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_viscous_entropy.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_ale_entropy.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_positive_update.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_boundary_ghost.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_boundary_closure.hpp"
#include "../../SU2_CFD/include/numerics/flow/jst_weak_wall.hpp"
#include "../../SU2_CFD/include/numerics/flow/jst_entropy_fourth.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_strong_slip.hpp"
#include "../../SU2_CFD/include/gradients/correctGradientsSymmetry.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_sst_matched.hpp"
#include "../../SU2_CFD/include/numerics/turbulent/p1_turb_galerkin.hpp"
#include "../../SU2_CFD/include/numerics/flow/p1_pair_jst.hpp"
#include "../../SU2_CFD/include/numerics_simd/flow/convection/common.hpp"
#include "../../SU2_CFD/include/numerics_simd/flow/variables.hpp"
#include "../../SU2_CFD/include/solvers/CEulerSolver.hpp"
#include "../../SU2_CFD/include/solvers/CSolverFactory.hpp"
#include "../../SU2_CFD/include/variables/CNSVariable.hpp"
#include "tecno_adjoint_checks.hpp"

namespace {

/*--- Node index on a structured lattice. ---*/
inline unsigned long Lattice(unsigned long i, unsigned long j, unsigned long k, unsigned long n) {
  return (i * (n + 1) + j) * (n + 1) + k;
}

/*!
 * \brief Write a jittered triangle (2D) or Kuhn tet (3D) mesh of the unit square/cube. Interior nodes move,
 *        boundary nodes stay on the box, the z scale stretches the cells. Markers: bottom, rest. An optional map
 *        moves every point (x, y, z) after the stretch (e.g. bends the box so that the bottom wall is curved).
 */
void WriteSimplexMesh(const std::string& name, int nDim, unsigned long n, double jitter, double stretch,
                      void (*map)(double*) = nullptr, bool alternateDiagonals = true) {
  if (SU2_MPI::GetRank() != MASTER_NODE) return;

  std::mt19937 gen(1234);
  std::uniform_real_distribution<double> rnd(-0.5, 0.5);
  std::ofstream f(name);
  f.precision(17);
  std::ostringstream elems, points;
  unsigned long nElem = 0, nPoint = 0;

  if (nDim == 2) {
    auto id = [&](unsigned long i, unsigned long j) { return i * (n + 1) + j; };
    for (auto i = 0ul; i < n; ++i) {
      for (auto j = 0ul; j < n; ++j) {
        const unsigned long q[] = {id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)};
        if (!alternateDiagonals || (i + j) % 2 == 0) {
          elems << "5 " << q[0] << " " << q[1] << " " << q[2] << "\n5 " << q[0] << " " << q[2] << " " << q[3] << "\n";
        } else {
          elems << "5 " << q[0] << " " << q[1] << " " << q[3] << "\n5 " << q[1] << " " << q[2] << " " << q[3] << "\n";
        }
        nElem += 2;
      }
    }
    for (auto i = 0ul; i <= n; ++i) {
      for (auto j = 0ul; j <= n; ++j) {
        const bool inner = (i > 0) && (j > 0) && (i < n) && (j < n);
        const double x = (i + (inner ? jitter * rnd(gen) : 0.0)) / n;
        const double y = (j + (inner ? jitter * rnd(gen) : 0.0)) / n;
        double p[3] = {x, y * stretch, 0.0};
        if (map) map(p);
        points << p[0] << " " << p[1] << "\n";
        ++nPoint;
      }
    }
    f << "NDIME= 2\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << nPoint << "\n" << points.str();
    f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i, 0) << " " << id(i + 1, 0) << "\n";
    f << "MARKER_TAG= rest\nMARKER_ELEMS= " << 3 * n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i + 1, n) << " " << id(i, n) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(0, j + 1) << " " << id(0, j) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(n, j) << " " << id(n, j + 1) << "\n";
    return;
  }

  static const int kuhn[6][4] = {{0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}, {0, 5, 1, 6}};
  for (auto i = 0ul; i < n; ++i) {
    for (auto j = 0ul; j < n; ++j) {
      for (auto k = 0ul; k < n; ++k) {
        const unsigned long h[] = {Lattice(i, j, k, n),         Lattice(i + 1, j, k, n),
                                   Lattice(i + 1, j + 1, k, n), Lattice(i, j + 1, k, n),
                                   Lattice(i, j, k + 1, n),     Lattice(i + 1, j, k + 1, n),
                                   Lattice(i + 1, j + 1, k + 1, n), Lattice(i, j + 1, k + 1, n)};
        for (const auto& t : kuhn) {
          elems << "10 " << h[t[0]] << " " << h[t[1]] << " " << h[t[2]] << " " << h[t[3]] << "\n";
          ++nElem;
        }
      }
    }
  }
  for (auto i = 0ul; i <= n; ++i) {
    for (auto j = 0ul; j <= n; ++j) {
      for (auto k = 0ul; k <= n; ++k) {
        const bool inner = (i > 0) && (j > 0) && (k > 0) && (i < n) && (j < n) && (k < n);
        const double x = (i + (inner ? jitter * rnd(gen) : 0.0)) / n;
        const double y = (j + (inner ? jitter * rnd(gen) : 0.0)) / n;
        const double z = (k + (inner ? jitter * rnd(gen) : 0.0)) / n;
        double p[3] = {x, y, z * stretch};
        if (map) map(p);
        points << p[0] << " " << p[1] << " " << p[2] << "\n";
        ++nPoint;
      }
    }
  }
  f << "NDIME= 3\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << nPoint << "\n" << points.str();

  /*--- The two triangles of each box face follow the diagonal of the Kuhn split. ---*/
  std::ostringstream bottom, rest;
  auto quad = [&](std::ostringstream& os, unsigned long a, unsigned long b, unsigned long c, unsigned long d) {
    os << "5 " << a << " " << b << " " << c << "\n5 " << a << " " << c << " " << d << "\n";
  };
  for (auto u = 0ul; u < n; ++u) {
    for (auto v = 0ul; v < n; ++v) {
      quad(bottom, Lattice(u, v, 0, n), Lattice(u, v + 1, 0, n), Lattice(u + 1, v + 1, 0, n), Lattice(u + 1, v, 0, n));
      quad(rest, Lattice(u, v, n, n), Lattice(u + 1, v, n, n), Lattice(u + 1, v + 1, n, n), Lattice(u, v + 1, n, n));
      quad(rest, Lattice(u, 0, v, n), Lattice(u + 1, 0, v, n), Lattice(u + 1, 0, v + 1, n), Lattice(u, 0, v + 1, n));
      quad(rest, Lattice(u, n, v, n), Lattice(u, n, v + 1, n), Lattice(u + 1, n, v + 1, n), Lattice(u + 1, n, v, n));
      quad(rest, Lattice(0, u, v, n), Lattice(0, u, v + 1, n), Lattice(0, u + 1, v + 1, n), Lattice(0, u + 1, v, n));
      quad(rest, Lattice(n, u, v, n), Lattice(n, u + 1, v, n), Lattice(n, u + 1, v + 1, n), Lattice(n, u, v + 1, n));
    }
  }
  f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << 2 * n * n << "\n" << bottom.str();
  f << "MARKER_TAG= rest\nMARKER_ELEMS= " << 10 * n * n << "\n" << rest.str();
}

/*!
 * \brief Write a jittered quadrilateral (2D) mesh, or a 3D mesh of hexahedra (kind 0), prisms (1) or pyramids (2).
 *        The pyramids of a lattice cell share a new center point. Markers: bottom, rest.
 */
void WriteGeneralMesh(const std::string& name, int nDim, int kind, unsigned long n, double jitter, double stretch) {
  if (SU2_MPI::GetRank() != MASTER_NODE) return;

  std::mt19937 gen(4321);
  std::uniform_real_distribution<double> rnd(-0.5, 0.5);
  std::ofstream f(name);
  f.precision(17);
  std::ostringstream elems, points, bottom, rest;
  unsigned long nElem = 0, nPoint = 0, nBottom = 0, nRest = 0;

  if (nDim == 2) {
    auto id = [&](unsigned long i, unsigned long j) { return i * (n + 1) + j; };
    for (auto i = 0ul; i < n; ++i) {
      for (auto j = 0ul; j < n; ++j) {
        elems << "9 " << id(i, j) << " " << id(i + 1, j) << " " << id(i + 1, j + 1) << " " << id(i, j + 1) << "\n";
        ++nElem;
      }
    }
    for (auto i = 0ul; i <= n; ++i) {
      for (auto j = 0ul; j <= n; ++j) {
        const bool inner = (i > 0) && (j > 0) && (i < n) && (j < n);
        points << (i + (inner ? jitter * rnd(gen) : 0.0)) / n << " "
               << (j + (inner ? jitter * rnd(gen) : 0.0)) / n * stretch << "\n";
        ++nPoint;
      }
    }
    f << "NDIME= 2\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << nPoint << "\n" << points.str();
    f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i, 0) << " " << id(i + 1, 0) << "\n";
    f << "MARKER_TAG= rest\nMARKER_ELEMS= " << 3 * n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i + 1, n) << " " << id(i, n) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(0, j + 1) << " " << id(0, j) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(n, j) << " " << id(n, j + 1) << "\n";
    return;
  }

  std::vector<std::array<double, 3>> coord;
  for (auto i = 0ul; i <= n; ++i) {
    for (auto j = 0ul; j <= n; ++j) {
      for (auto k = 0ul; k <= n; ++k) {
        const bool inner = (i > 0) && (j > 0) && (k > 0) && (i < n) && (j < n) && (k < n);
        coord.push_back({(i + (inner ? jitter * rnd(gen) : 0.0)) / n, (j + (inner ? jitter * rnd(gen) : 0.0)) / n,
                         (k + (inner ? jitter * rnd(gen) : 0.0)) / n * stretch});
      }
    }
  }

  static const int pyramids[6][4] = {{0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}};
  for (auto i = 0ul; i < n; ++i) {
    for (auto j = 0ul; j < n; ++j) {
      for (auto k = 0ul; k < n; ++k) {
        const unsigned long h[] = {Lattice(i, j, k, n),             Lattice(i + 1, j, k, n),
                                   Lattice(i + 1, j + 1, k, n),     Lattice(i, j + 1, k, n),
                                   Lattice(i, j, k + 1, n),         Lattice(i + 1, j, k + 1, n),
                                   Lattice(i + 1, j + 1, k + 1, n), Lattice(i, j + 1, k + 1, n)};
        if (kind == 0) {
          elems << "12";
          for (const auto node : h) elems << " " << node;
          elems << "\n";
          ++nElem;
        } else if (kind == 1) {
          elems << "13 " << h[0] << " " << h[1] << " " << h[2] << " " << h[4] << " " << h[5] << " " << h[6] << "\n";
          elems << "13 " << h[0] << " " << h[2] << " " << h[3] << " " << h[4] << " " << h[6] << " " << h[7] << "\n";
          nElem += 2;
        } else {
          std::array<double, 3> center = {0.0, 0.0, 0.0};
          for (const auto node : h) {
            for (int iDim = 0; iDim < 3; ++iDim) center[iDim] += coord[node][iDim] / 8;
          }
          const auto apex = coord.size();
          coord.push_back(center);
          for (const auto& p : pyramids) {
            elems << "14 " << h[p[0]] << " " << h[p[1]] << " " << h[p[2]] << " " << h[p[3]] << " " << apex << "\n";
            ++nElem;
          }
        }
      }
    }
  }
  for (const auto& x : coord) points << x[0] << " " << x[1] << " " << x[2] << "\n";
  nPoint = coord.size();

  auto quad = [&](std::ostringstream& os, unsigned long& count, bool tris, unsigned long a, unsigned long b,
                  unsigned long c, unsigned long d) {
    if (tris) {
      os << "5 " << a << " " << b << " " << c << "\n5 " << a << " " << c << " " << d << "\n";
      count += 2;
    } else {
      os << "9 " << a << " " << b << " " << c << " " << d << "\n";
      ++count;
    }
  };
  const bool prism = (kind == 1);
  for (auto u = 0ul; u < n; ++u) {
    for (auto v = 0ul; v < n; ++v) {
      quad(bottom, nBottom, prism, Lattice(u, v, 0, n), Lattice(u, v + 1, 0, n), Lattice(u + 1, v + 1, 0, n), Lattice(u + 1, v, 0, n));
      quad(rest, nRest, prism, Lattice(u, v, n, n), Lattice(u + 1, v, n, n), Lattice(u + 1, v + 1, n, n), Lattice(u, v + 1, n, n));
      quad(rest, nRest, false, Lattice(u, 0, v, n), Lattice(u + 1, 0, v, n), Lattice(u + 1, 0, v + 1, n), Lattice(u, 0, v + 1, n));
      quad(rest, nRest, false, Lattice(u, n, v, n), Lattice(u, n, v + 1, n), Lattice(u + 1, n, v + 1, n), Lattice(u + 1, n, v, n));
      quad(rest, nRest, false, Lattice(0, u, v, n), Lattice(0, u, v + 1, n), Lattice(0, u + 1, v + 1, n), Lattice(0, u + 1, v, n));
      quad(rest, nRest, false, Lattice(n, u, v, n), Lattice(n, u + 1, v, n), Lattice(n, u + 1, v + 1, n), Lattice(n, u, v + 1, n));
    }
  }
  f << "NDIME= 3\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << nPoint << "\n" << points.str();
  f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << nBottom << "\n" << bottom.str();
  f << "MARKER_TAG= rest\nMARKER_ELEMS= " << nRest << "\n" << rest.str();
}

/*!
 * \brief Config and partitioned geometry of a mesh file.
 */
struct MeshCase {
  using PointPartition = int (*)(unsigned long);
  std::unique_ptr<CConfig> config;
  std::unique_ptr<CGeometry> geometry;

  explicit MeshCase(const std::string& mesh, const std::string& extra = "",
                    const std::string& solver = "EULER", bool noSlip = false, bool linearPartition = false,
                    bool custom = false, PointPartition partition = nullptr) {
    SU2_MPI::Barrier(SU2_MPI::GetComm());
    auto* buf = std::cout.rdbuf();
    std::cout.rdbuf(nullptr);

    std::stringstream options;
    options << "SOLVER= " << solver << "\nMESH_FORMAT= SU2\nMESH_FILENAME= " << mesh << "\n"
            << (custom ? "MARKER_CUSTOM= ( bottom, rest )\n"
                       : noSlip ? "MARKER_HEATFLUX= ( bottom, 0.0 )\nMARKER_FAR= ( rest )\n"
                                : "MARKER_EULER= ( bottom )\nMARKER_FAR= ( rest )\n")
            << "MACH_NUMBER= 0.5\nINIT_OPTION= TD_CONDITIONS\n" << extra;
    config = std::unique_ptr<CConfig>(new CConfig(options, SU2_COMPONENT::SU2_CFD, false));
    {
      auto aux = std::unique_ptr<CGeometry>(new CPhysicalGeometry(config.get(), 0, 1));
      if (linearPartition || partition) {
        // The reader loads a linear slice on each rank but initializes every point color to zero.
        for (auto i = 0ul; i < aux->GetnPoint(); ++i) {
          const auto color = partition ? partition(aux->nodes->GetGlobalIndex(i)) : SU2_MPI::GetRank();
          aux->nodes->SetColor(i, color);
        }
      }
      geometry = std::unique_ptr<CGeometry>(new CPhysicalGeometry(aux.get(), config.get()));
    }
    geometry->SetSendReceive(config.get());
    geometry->SetBoundaries(config.get());
    geometry->SetPoint_Connectivity();
    geometry->SetElement_Connectivity();
    geometry->SetBoundVolume();
    geometry->Check_IntElem_Orientation(config.get());
    geometry->Check_BoundElem_Orientation(config.get());
    geometry->SetEdges();
    geometry->SetVertex(config.get());
    geometry->SetControlVolume(config.get(), ALLOCATE);
    geometry->SetBoundControlVolume(config.get(), ALLOCATE);
    geometry->SetBoundCVCoeffs(config.get(), ALLOCATE);

    std::cout.rdbuf(buf);
  }
};

/*--- A linear flux F(x) = A x + b for one equation, its divergence is the trace of A. ---*/
struct LinearFlux {
  su2double A[3][3] = {{1.3, -0.4, 0.7}, {0.2, 2.1, -0.9}, {-0.6, 0.5, 0.8}};
  su2double b[3] = {0.3, -1.1, 0.6};
  su2double Eval(const CGeometry& geometry, unsigned long iPoint, unsigned short iDim) const {
    su2double val = b[iDim];
    for (auto jDim = 0u; jDim < geometry.GetnDim(); ++jDim) val += A[iDim][jDim] * geometry.nodes->GetCoord(iPoint, jDim);
    return val;
  }
  su2double Div(unsigned short nDim) const {
    su2double div = 0.0;
    for (auto iDim = 0u; iDim < nDim; ++iDim) div += A[iDim][iDim];
    return div;
  }
};

/*--- Edge sum of the central flux for one equation, added to R at both end points. ---*/
std::vector<su2double> EdgeSum(const CGeometry& geometry, const LinearFlux& flux) {
  std::vector<su2double> R(geometry.GetnPoint(), 0.0);
  for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
    const auto iPoint = geometry.edges->GetNode(iEdge, 0);
    const auto jPoint = geometry.edges->GetNode(iEdge, 1);
    const auto* normal = geometry.edges->GetNormal(iEdge);
    su2double phi = 0.0;
    for (auto iDim = 0u; iDim < geometry.GetnDim(); ++iDim) {
      phi += 0.5 * (flux.Eval(geometry, iPoint, iDim) + flux.Eval(geometry, jPoint, iDim)) * normal[iDim];
    }
    R[iPoint] += phi;
    R[jPoint] -= phi;
  }
  return R;
}

/*--- Largest relative error of R/V against the divergence, over owned nodes of all ranks. ---*/
su2double MaxDivError(const CGeometry& geometry, const std::vector<su2double>& R, su2double div) {
  su2double local = 0.0, global = 0.0;
  for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
    local = std::max(local, fabs(R[iPoint] / geometry.nodes->GetVolume(iPoint) - div) / fabs(div));
  }
  SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  return global;
}

}  // namespace

TEST_CASE("Boundary closure makes the edge sum exact for a linear flux", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_closure_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, 1.0);
    MeshCase test(mesh);
    const auto& geometry = *test.geometry;
    LinearFlux flux;

    auto closure = EdgeSum(geometry, flux);
    auto plain = closure;

    for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
      if (test.config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;

      for (auto iDim = 0u; iDim < geometry.GetnDim(); ++iDim) {
        su2activematrix face(geometry.GetnVertex(iMarker), geometry.GetnDim());
        face = su2double(0.0);
        auto field = [&](unsigned long iPoint) { return flux.Eval(geometry, iPoint, iDim); };
        BoundaryClosure::AddMarkerFlux(geometry, iMarker, field, face);

        for (auto iVertex = 0ul; iVertex < geometry.GetnVertex(iMarker); ++iVertex) {
          const auto iPoint = geometry.vertex[iMarker][iVertex]->GetNode();
          closure[iPoint] += face(iVertex, iDim);
          /*--- The vertex normal points into the domain. ---*/
          plain[iPoint] -= flux.Eval(geometry, iPoint, iDim) * geometry.vertex[iMarker][iVertex]->GetNormal()[iDim];
        }
      }
    }
    const auto div = flux.Div(nDim);
    INFO("nDim " << nDim);
    CHECK(MaxDivError(geometry, closure, div) < 1e-10);
    CHECK(MaxDivError(geometry, plain, div) > 1e-2);
  }
}

TEST_CASE("Median edge sum is the P1 integral of the group flux at interior nodes", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string mesh = "p1_group_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, stretch);
      MeshCase test(mesh);
      const auto& geometry = *test.geometry;

      /*--- A nonlinear nodal flux, the identity holds for any nodal values. ---*/
      auto F = [&](unsigned long iPoint, unsigned short iDim) {
        const auto* x = geometry.nodes->GetCoord(iPoint);
        return sin(3.0 * x[0] + iDim) * cos(2.0 * x[1]) + x[nDim - 1] * x[nDim - 1] * (iDim + 1);
      };

      std::vector<su2double> edgeSum(geometry.GetnPoint(), 0.0), cellSum(geometry.GetnPoint(), 0.0);

      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto iPoint = geometry.edges->GetNode(iEdge, 0);
        const auto jPoint = geometry.edges->GetNode(iEdge, 1);
        const auto* normal = geometry.edges->GetNormal(iEdge);
        su2double phi = 0.0;
        for (auto iDim = 0; iDim < nDim; ++iDim) phi += 0.5 * (F(iPoint, iDim) + F(jPoint, iDim)) * normal[iDim];
        edgeSum[iPoint] += phi;
        edgeSum[jPoint] -= phi;
      }

      for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
        auto* elem = geometry.elem[iElem];
        const su2double* x[4];
        for (auto iNode = 0u; iNode <= unsigned(nDim); ++iNode) x[iNode] = geometry.nodes->GetCoord(elem->GetNode(iNode));
        su2double grad[4][3];
        const auto size = fabs(P1Simplex::ShapeGradients(nDim, x, grad));
        su2double div = 0.0;
        for (auto iNode = 0u; iNode <= unsigned(nDim); ++iNode) {
          for (auto iDim = 0; iDim < nDim; ++iDim) div += F(elem->GetNode(iNode), iDim) * grad[iNode][iDim];
        }
        for (auto iNode = 0u; iNode <= unsigned(nDim); ++iNode) cellSum[elem->GetNode(iNode)] += size / (nDim + 1) * div;
      }

      su2double local = 0.0, global = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
        local = std::max(local, fabs(edgeSum[iPoint] - cellSum[iPoint]) / (fabs(cellSum[iPoint]) + geometry.nodes->GetVolume(iPoint)));
      }
      SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      INFO("nDim " << nDim << " stretch " << stretch);
      CHECK(global < 1e-10);
    }
  }
}

TEST_CASE("P1 edge form on the modified dual", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string mesh = "p1_edgeform_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, stretch);
      MeshCase test(mesh, "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\n");
      auto& geometry = *test.geometry;
      geometry.SetEdgeFormP1();

      LinearFlux flux;
      std::vector<su2double> R(geometry.GetnPoint(), 0.0);

      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto iPoint = geometry.edges->GetNode(iEdge, 0);
        const auto jPoint = geometry.edges->GetNode(iEdge, 1);
        su2double phi = 0.0;
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          const auto Fi = flux.Eval(geometry, iPoint, iDim);
          const auto Fj = flux.Eval(geometry, jPoint, iDim);
          phi += 0.5 * (Fi + Fj) * geometry.edges->GetFormNormal()(iEdge, iDim);
          phi += (Fj - Fi) * geometry.edges->GetFormE()(iEdge, iDim);
        }
        R[iPoint] += phi;
        R[jPoint] -= phi;
      }

      su2double local = 0.0, global = 0.0;
      const auto div = flux.Div(nDim);
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
        local = std::max(local, fabs(R[iPoint] / geometry.nodes->GetVolume(iPoint) - div) / fabs(div));
      }
      SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      INFO("nDim " << nDim << " stretch " << stretch);
      CHECK(global < 1e-9);
    }
  }
}

TEST_CASE("Boundary closure makes the P1 edge form exact at all nodes", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string mesh = "p1_edgeform_bc_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, stretch);
      MeshCase test(mesh, "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\nBC_WEAK_P1= YES\n");
      auto& geometry = *test.geometry;
      geometry.SetEdgeFormP1();

      LinearFlux flux;
      std::vector<su2double> R(geometry.GetnPoint(), 0.0);
      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto iPoint = geometry.edges->GetNode(iEdge, 0);
        const auto jPoint = geometry.edges->GetNode(iEdge, 1);
        su2double phi = 0.0;
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          const auto Fi = flux.Eval(geometry, iPoint, iDim);
          const auto Fj = flux.Eval(geometry, jPoint, iDim);
          phi += 0.5 * (Fi + Fj) * geometry.edges->GetFormNormal()(iEdge, iDim);
          phi += (Fj - Fi) * geometry.edges->GetFormE()(iEdge, iDim);
        }
        R[iPoint] += phi;
        R[jPoint] -= phi;
      }

      for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
        if (test.config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          su2activematrix face(geometry.GetnVertex(iMarker), nDim);
          face = su2double(0.0);
          auto field = [&](unsigned long iPoint) { return flux.Eval(geometry, iPoint, iDim); };
          BoundaryClosure::AddMarkerFlux(geometry, iMarker, field, face);
          for (auto iVertex = 0ul; iVertex < geometry.GetnVertex(iMarker); ++iVertex) {
            R[geometry.vertex[iMarker][iVertex]->GetNode()] += face(iVertex, iDim);
          }
        }
      }
      INFO("nDim " << nDim << " stretch " << stretch);
      CHECK(MaxDivError(geometry, R, flux.Div(nDim)) < 1e-9);
    }
  }
}

TEST_CASE("P1 edge form reduces to the median normal on the median dual", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_edgeform_median_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, 1.0);
    MeshCase test(mesh);
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1();

    su2double maxE = 0.0, maxDiff = 0.0;
    for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
      if (geometry.nodes->GetDomain(geometry.edges->GetNode(iEdge, 0)) ||
          geometry.nodes->GetDomain(geometry.edges->GetNode(iEdge, 1))) {
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          maxE = std::max(maxE, fabs(geometry.edges->GetFormE()(iEdge, iDim)));
          maxDiff = std::max(maxDiff, fabs(geometry.edges->GetFormNormal()(iEdge, iDim) - geometry.edges->GetNormal(iEdge)[iDim]));
        }
      }
    }
    INFO("nDim " << nDim);
    CHECK(maxE < 1e-13);
    CHECK(maxDiff < 1e-13);
  }
}

/*--- Sum of the split flux of one equation at each node, with the true edges and the extra pairs. ---*/
std::vector<su2double> SplitSum(const CGeometry& geometry, const LinearFlux& flux, bool constant) {
  const auto nDim = geometry.GetnDim();
  std::vector<su2double> R(geometry.GetnPoint(), 0.0);
  auto add = [&](unsigned long iPoint, unsigned long jPoint, const su2double* normal, const su2double* E) {
    su2double phi = 0.0;
    for (auto iDim = 0u; iDim < nDim; ++iDim) {
      if (constant) {
        phi += flux.b[iDim] * normal[iDim];
      } else {
        const auto Fi = flux.Eval(geometry, iPoint, iDim);
        const auto Fj = flux.Eval(geometry, jPoint, iDim);
        phi += 0.5 * (Fi + Fj) * normal[iDim] + (Fj - Fi) * E[iDim];
      }
    }
    R[iPoint] += phi;
    R[jPoint] -= phi;
  };
  for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
    add(geometry.edges->GetNode(iEdge, 0), geometry.edges->GetNode(iEdge, 1), geometry.edges->GetFormNormal()[iEdge],
        geometry.edges->GetFormE()[iEdge]);
  }
  const auto& pairs = geometry.edges->GetSplitNodes();
  for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
    add(pairs[iSplit][0], pairs[iSplit][1], geometry.edges->GetSplitNormal()[iSplit], geometry.edges->GetSplitE()[iSplit]);
  }
  return R;
}

TEST_CASE("Split edges on general cells", "[P1Flux]") {
  struct Kind {
    int nDim, kind;
    unsigned long n;
  };
  for (const auto& mesh : {Kind{2, 0, 10}, Kind{3, 0, 5}, Kind{3, 1, 5}, Kind{3, 2, 4}}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string name = "p1_split_" + std::to_string(mesh.nDim) + "_" + std::to_string(mesh.kind) + ".su2";
      WriteGeneralMesh(name, mesh.nDim, mesh.kind, mesh.n, 0.2, stretch);
      MeshCase test(name, "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n");
      auto& geometry = *test.geometry;
      geometry.SetSplitEdges();
      INFO("nDim " << mesh.nDim << " kind " << mesh.kind << " stretch " << stretch);

      /*--- The split volumes fill the box. ---*/

      su2double local[4] = {}, global[4] = {};
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        local[0] += geometry.edges->GetSplitVolume()[iPoint];
      }

      /*--- A linear flux is exact at interior nodes. ---*/

      LinearFlux flux;
      const auto div = flux.Div(mesh.nDim);
      auto R = SplitSum(geometry, flux, false);
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
        local[1] = std::max(local[1], fabs(R[iPoint] / geometry.edges->GetSplitVolume()[iPoint] - div) / fabs(div));
      }

      /*--- A constant flux closes at every node with the vertex normals, which point into the domain. ---*/

      R = SplitSum(geometry, flux, true);
      for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
        if (test.config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
        for (auto iVertex = 0ul; iVertex < geometry.GetnVertex(iMarker); ++iVertex) {
          const auto iPoint = geometry.vertex[iMarker][iVertex]->GetNode();
          const auto* normal = geometry.vertex[iMarker][iVertex]->GetNormal();
          for (auto iDim = 0u; iDim < geometry.GetnDim(); ++iDim) R[iPoint] -= flux.b[iDim] * normal[iDim];
        }
      }
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (mesh.nDim == 3) {
          for (auto iDim = 0u; iDim < 3; ++iDim) R[iPoint] += flux.b[iDim] * geometry.edges->GetSplitBoundNormal()(iPoint, iDim);
        }
        local[2] = std::max(local[2], fabs(R[iPoint]) / geometry.nodes->GetVolume(iPoint));
        local[3] = std::max(local[3], fabs(geometry.edges->GetSplitVolume()[iPoint] / geometry.nodes->GetVolume(iPoint) - 1.0));
      }

      SU2_MPI::Allreduce(local, global, 1, MPI_DOUBLE, MPI_SUM, SU2_MPI::GetComm());
      SU2_MPI::Allreduce(local + 1, global + 1, 3, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      CHECK(fabs(global[0] - stretch) < 1e-10 * stretch);
      CHECK(global[1] < 1e-8);
      CHECK(global[2] < 1e-8 / stretch);
      CHECK(global[3] < 1e-8);
    }
  }
}

TEST_CASE("Split coefficients follow a moved mesh", "[P1Flux]") {
  struct Kind {
    int nDim, kind;
    unsigned long n;
  };
  for (const auto& mesh : {Kind{2, 0, 10}, Kind{3, 0, 5}, Kind{3, 1, 5}, Kind{3, 2, 4}}) {
    const std::string name = "p1_split_move_" + std::to_string(mesh.nDim) + "_" + std::to_string(mesh.kind) + ".su2";
    WriteGeneralMesh(name, mesh.nDim, mesh.kind, mesh.n, 0.2, 1.0);
    MeshCase test(name, "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n");
    auto& geometry = *test.geometry;
    geometry.UpdateP1FluxCoefficients(test.config.get());

    /*--- A smooth motion of all nodes, the same on every rank. ---*/

    for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
      const su2double x = geometry.nodes->GetCoord(iPoint, 0), y = geometry.nodes->GetCoord(iPoint, 1);
      geometry.nodes->SetCoord(iPoint, 0, x + 0.1 * y * y);
      geometry.nodes->SetCoord(iPoint, 1, y + 0.05 * sin(3.0 * x));
    }
    geometry.SetControlVolume(test.config.get(), UPDATE);
    geometry.SetBoundControlVolume(test.config.get(), UPDATE);
    geometry.SetBoundCVCoeffs(test.config.get(), UPDATE);
    geometry.UpdateP1FluxCoefficients(test.config.get());

    LinearFlux flux;
    const auto div = flux.Div(mesh.nDim);
    const auto R = SplitSum(geometry, flux, false);
    su2double local[2] = {}, global[2] = {};
    for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
      const auto volume = geometry.nodes->GetVolume(iPoint);
      local[0] = std::max(local[0], fabs(geometry.edges->GetSplitVolume()[iPoint] / volume - 1.0));
      if (!geometry.nodes->GetPhysicalBoundary(iPoint)) {
        local[1] = std::max(local[1], fabs(R[iPoint] / volume - div) / fabs(div));
      }
    }
    SU2_MPI::Allreduce(local, global, 2, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
    INFO("nDim " << mesh.nDim << " kind " << mesh.kind);
    CHECK(global[0] < 1e-3);
    CHECK(global[1] < 1e-3);
  }
}

TEST_CASE("Split edges on simplices reduce to the median normal", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_split_simplex_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, 1.0);
    MeshCase test(mesh, "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n");
    auto& geometry = *test.geometry;
    geometry.SetSplitEdges();

    su2double maxDiff = 0.0;
    for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
      if (geometry.nodes->GetDomain(geometry.edges->GetNode(iEdge, 0)) ||
          geometry.nodes->GetDomain(geometry.edges->GetNode(iEdge, 1))) {
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          maxDiff = std::max(maxDiff, fabs(geometry.edges->GetFormNormal()(iEdge, iDim) - geometry.edges->GetNormal(iEdge)[iDim]));
        }
      }
    }
    INFO("nDim " << nDim);
    CHECK(geometry.edges->GetSplitNodes().empty());
    CHECK(maxDiff < 1e-13);
  }
}

namespace {

/*--- Options of a moving mesh, grid velocities are only allocated with them. ---*/
const std::string GridMotion =
    "TIME_DOMAIN= YES\nTIME_MARCHING= DUAL_TIME_STEPPING-2ND_ORDER\nTIME_STEP= 0.01\nGRID_MOVEMENT= RIGID_MOTION\n";

/*--- Rate of a motion x = X + s d(X), nonlinear, with boundary nodes moving along and across the boundary. ---*/
void Displacement(unsigned short nDim, const su2double* X, su2double* d) {
  d[0] = 0.08 * X[1] * X[1] + 0.05 * sin(2.0 * X[0]);
  d[1] = 0.05 * sin(3.0 * X[0]) + 0.06 * X[1] * X[0];
  if (nDim == 3) {
    d[0] += 0.04 * X[2] * X[1];
    d[1] += 0.03 * cos(2.0 * X[2]);
    d[2] = 0.05 * sin(2.0 * X[1]) * X[0] + 0.04 * X[2] * X[2];
  }
}

/*--- Reference coordinates, so that all ranks and all halos follow the same motion. ---*/
std::vector<std::array<su2double, 3>> StoreCoord(const CGeometry& geometry) {
  std::vector<std::array<su2double, 3>> X0(geometry.GetnPoint(), std::array<su2double, 3>{});
  for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
    for (auto iDim = 0u; iDim < geometry.GetnDim(); ++iDim) X0[iPoint][iDim] = geometry.nodes->GetCoord(iPoint, iDim);
  }
  return X0;
}

void MoveMesh(CGeometry& geometry, CConfig* config, const std::vector<std::array<su2double, 3>>& X0, su2double s) {
  const auto nDim = geometry.GetnDim();
  for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
    su2double d[3] = {};
    Displacement(nDim, X0[iPoint].data(), d);
    for (auto iDim = 0u; iDim < nDim; ++iDim) geometry.nodes->SetCoord(iPoint, iDim, X0[iPoint][iDim] + s * d[iDim]);
  }
  geometry.SetControlVolume(config, UPDATE);
  geometry.SetBoundControlVolume(config, UPDATE);
  geometry.SetBoundCVCoeffs(config, UPDATE);
  geometry.UpdateP1FluxCoefficients(config);
}

su2double GlobalMax(su2double local) {
  su2double global = 0.0;
  SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  return global;
}

su2double GlobalSum(su2double local) {
  su2double global = 0.0;
  SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_SUM, SU2_MPI::GetComm());
  return global;
}

su2double OwnedVolume(const CGeometry& geometry) {
  su2double volume = 0.0;
  for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) volume += geometry.nodes->GetVolume(iPoint);
  return GlobalSum(volume);
}

/*--- Grid flux on the mesh at s = 0.5, and dV/dt from the two neighbouring configurations. ---*/
void GridFluxAndVolumeChange(CGeometry& geometry, CConfig* config, std::vector<su2double>& dVdt, su2activevector& G) {
  const auto X0 = StoreCoord(geometry);
  const su2double s = 0.5, eps = 1e-4;
  dVdt.assign(geometry.GetnPointDomain(), 0.0);

  MoveMesh(geometry, config, X0, s + eps);
  for (auto iPoint = 0ul; iPoint < dVdt.size(); ++iPoint) dVdt[iPoint] = geometry.nodes->GetVolume(iPoint) / (2 * eps);
  MoveMesh(geometry, config, X0, s - eps);
  for (auto iPoint = 0ul; iPoint < dVdt.size(); ++iPoint) dVdt[iPoint] -= geometry.nodes->GetVolume(iPoint) / (2 * eps);
  MoveMesh(geometry, config, X0, s);

  for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
    su2double d[3] = {};
    Displacement(geometry.GetnDim(), X0[iPoint].data(), d);
    for (auto iDim = 0u; iDim < geometry.GetnDim(); ++iDim) geometry.nodes->SetGridVel(iPoint, iDim, d[iDim]);
  }
  geometry.SetGridFluxP1(config, G);
}

}  // namespace

TEST_CASE("Grid flux of the median dual with the weak weights is the volume change", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_gcl_median_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 5, 0.4, 1.0);
    MeshCase test(mesh, GridMotion + "CONV_NUM_METHOD_FLOW= JST\nBC_WEAK_P1= YES\n");
    auto& geometry = *test.geometry;

    std::vector<su2double> dVdt;
    su2activevector G;
    GridFluxAndVolumeChange(geometry, test.config.get(), dVdt, G);

    su2double scale = 0.0, error = 0.0;
    for (auto iPoint = 0ul; iPoint < dVdt.size(); ++iPoint) {
      scale = std::max(scale, fabs(dVdt[iPoint]));
      error = std::max(error, fabs(G[iPoint] - dVdt[iPoint]));
    }
    INFO("nDim " << nDim);
    CHECK(GlobalMax(error) < 1e-7 * GlobalMax(scale));
  }
}

TEST_CASE("Grid flux of the P1 forms on moving meshes", "[P1Flux]") {
  struct Kind {
    int nDim, kind;  // kind -1: simplex mesh.
    unsigned long n;
    std::string options;
    bool weak;
  };
  const std::string edge = "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\n";
  const std::string split = "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n";
  const std::vector<Kind> cases = {
      Kind{2, -1, 12, edge + "BC_WEAK_P1= YES\n", true}, Kind{3, -1, 5, edge + "BC_WEAK_P1= YES\n", true},
      Kind{2, -1, 12, edge, false},                      Kind{2, -1, 12, split, false},
      Kind{3, -1, 5, split, false},                      Kind{2, 0, 10, split, false},
      Kind{3, 0, 5, split, false},                       Kind{3, 1, 5, split, false},
      Kind{3, 2, 4, split, false}};

  for (const auto& mesh : cases) {
    const std::string name = "p1_gcl_" + std::to_string(mesh.nDim) + "_" + std::to_string(mesh.kind) + ".su2";
    if (mesh.kind < 0) {
      WriteSimplexMesh(name, mesh.nDim, mesh.n, 0.4, 1.0);
    } else {
      WriteGeneralMesh(name, mesh.nDim, mesh.kind, mesh.n, 0.2, 1.0);
    }
    MeshCase test(name, GridMotion + mesh.options);
    auto& geometry = *test.geometry;
    const auto nDim = geometry.GetnDim();
    INFO("nDim " << mesh.nDim << " kind " << mesh.kind << " weak " << mesh.weak << " " << mesh.options);

    /*--- The total grid flux is the total volume change: it must reach all pairs and all boundaries once. ---*/

    const auto X0 = StoreCoord(geometry);
    const su2double s = 0.5, eps = 1e-4;
    MoveMesh(geometry, test.config.get(), X0, s + eps);
    const auto volumeP = OwnedVolume(geometry);
    MoveMesh(geometry, test.config.get(), X0, s - eps);
    const auto volumeM = OwnedVolume(geometry);
    MoveMesh(geometry, test.config.get(), X0, 0.0);

    std::vector<su2double> dVdt;
    su2activevector G;
    GridFluxAndVolumeChange(geometry, test.config.get(), dVdt, G);

    su2double total = 0.0, scale = 0.0;
    for (auto iPoint = 0ul; iPoint < dVdt.size(); ++iPoint) {
      total += G[iPoint];
      scale = std::max(scale, fabs(dVdt[iPoint]));
    }
    CHECK(fabs(GlobalSum(total) - (volumeP - volumeM) / (2 * eps)) < 1e-7 * GlobalMax(scale));

    /*--- A translation gives no grid flux at any node, the pairs close with the boundary terms. ---*/

    const su2double translation[3] = {0.7, -0.4, 0.3};
    for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
      for (auto iDim = 0u; iDim < nDim; ++iDim) geometry.nodes->SetGridVel(iPoint, iDim, translation[iDim]);
    }
    geometry.SetGridFluxP1(test.config.get(), G);
    su2double closure = 0.0;
    for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
      closure = std::max(closure, fabs(G[iPoint]) / geometry.nodes->GetVolume(iPoint));
    }
    CHECK(GlobalMax(closure) < 1e-9);

    /*--- A linear velocity gives its divergence at interior nodes, and at all nodes with the weak weights. ---*/

    LinearFlux flux;
    for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
      for (auto iDim = 0u; iDim < nDim; ++iDim) {
        geometry.nodes->SetGridVel(iPoint, iDim, flux.Eval(geometry, iPoint, iDim));
      }
    }
    geometry.SetGridFluxP1(test.config.get(), G);
    su2double linear = 0.0;
    const auto div = flux.Div(nDim);
    for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
      if (!mesh.weak && geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
      linear = std::max(linear, fabs(G[iPoint] / geometry.nodes->GetVolume(iPoint) - div) / fabs(div));
    }
    CHECK(GlobalMax(linear) < 1e-8);
  }
}

TEST_CASE("GCL_EXACT_P1 makes the grid flux the BDF difference of the volumes", "[P1Flux]") {
  struct Kind {
    int nDim, kind;  // kind -1: simplex mesh.
    unsigned long n;
    std::string options;
  };
  const std::string edge = "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\n";
  const std::string split = "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n";
  const std::vector<Kind> cases = {
      Kind{2, -1, 12, edge + "BC_WEAK_P1= YES\n"}, Kind{3, -1, 5, edge + "BC_WEAK_P1= YES\n"}, Kind{2, -1, 12, edge},
      Kind{2, -1, 12, split}, Kind{3, -1, 5, split}, Kind{2, 0, 10, split}, Kind{3, 0, 5, split}, Kind{3, 1, 5, split},
      Kind{3, 2, 4, split}};

  for (int order : {1, 2}) {
    for (const auto& mesh : cases) {
      const std::string name = "p1_gcl_exact_" + std::to_string(mesh.nDim) + "_" + std::to_string(mesh.kind) + ".su2";
      if (mesh.kind < 0) {
        WriteSimplexMesh(name, mesh.nDim, mesh.n, 0.4, 1.0);
      } else {
        WriteGeneralMesh(name, mesh.nDim, mesh.kind, mesh.n, 0.2, 1.0);
      }
      const std::string motion = "TIME_DOMAIN= YES\nTIME_MARCHING= DUAL_TIME_STEPPING-" +
                                 std::string(order == 1 ? "1ST" : "2ND") +
                                 "_ORDER\nTIME_STEP= 0.01\nGRID_MOVEMENT= RIGID_MOTION\n";
      MeshCase test(name, motion + mesh.options + "GCL_EXACT_P1= YES\n");
      auto& geometry = *test.geometry;
      const auto config = test.config.get();
      const auto nDim = geometry.GetnDim();
      INFO("BDF" << order << " nDim " << mesh.nDim << " kind " << mesh.kind << " " << mesh.options);

      /*--- A large step, so that the BDF differences are far from the time derivatives. ---*/

      const su2double dt = 0.01, step = 0.1;
      config->SetDelta_UnstTimeND(dt);
      const auto X0 = StoreCoord(geometry);

      MoveMesh(geometry, config, X0, 0.5 - 2 * step);
      geometry.nodes->SetVolume_n();
      geometry.nodes->SetCoord_n();
      MoveMesh(geometry, config, X0, 0.5 - step);
      geometry.nodes->SetVolume_nM1();
      geometry.nodes->SetVolume_n();
      geometry.nodes->SetCoord_n1();
      geometry.nodes->SetCoord_n();
      MoveMesh(geometry, config, X0, 0.5);

      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        const auto* x = geometry.nodes->GetCoord(iPoint);
        const auto* x_n = geometry.nodes->GetCoord_n(iPoint);
        const auto* x_n1 = geometry.nodes->GetCoord_n1(iPoint);
        for (auto iDim = 0u; iDim < nDim; ++iDim) {
          const su2double vel = (order == 1) ? (x[iDim] - x_n[iDim]) / dt
                                             : (1.5 * x[iDim] - 2.0 * x_n[iDim] + 0.5 * x_n1[iDim]) / dt;
          geometry.nodes->SetGridVel(iPoint, iDim, vel);
        }
      }

      geometry.UpdateSweptFluxP1(config);
      su2activevector G;
      geometry.SetGridFluxP1(config, G);

      su2double error = 0.0, scale = 0.0, total = 0.0, totalDV = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        const auto V = geometry.nodes->GetVolume(iPoint);
        const auto V_n = geometry.nodes->GetVolume_n(iPoint);
        const auto V_n1 = geometry.nodes->GetVolume_nM1(iPoint);
        const su2double dVdt = (order == 1) ? (V - V_n) / dt : (1.5 * V - 2.0 * V_n + 0.5 * V_n1) / dt;
        error = std::max(error, fabs(G[iPoint] - dVdt));
        scale = std::max(scale, fabs(dVdt));
        total += G[iPoint];
        totalDV += dVdt;
      }
      CHECK(GlobalMax(error) < 1e-10 * GlobalMax(scale));
      CHECK(fabs(GlobalSum(total) - GlobalSum(totalDV)) < 1e-9 * GlobalMax(scale));
    }
  }
}

namespace {

namespace pve = P1ViscousEntropy;

constexpr su2double kGamma = 1.4, kGas = 0.7;

/*--- Random simplex (z or y stretched by "stretch") and random nodal data of VISC_P1_ENTROPY. ---*/
void RandomElement(std::mt19937& gen, int nDim, double stretch, su2double x[4][3], pve::NodeState* state) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  while (true) {
    for (int a = 0; a <= nDim; ++a) {
      for (int i = 0; i < 3; ++i) x[a][i] = (i < nDim) ? u(gen) : 0.0;
      x[a][nDim - 1] *= stretch;
    }
    su2double g[4][3];
    if (fabs(P1Simplex::ShapeGradients(nDim, x, g)) > 1e-3 * stretch) break;
  }
  for (int a = 0; a <= nDim; ++a) {
    auto& S = state[a];
    S.rho = exp(u(gen));
    S.p = S.rho * kGas * exp(u(gen));
    for (int i = 0; i < 3; ++i) S.vel[i] = (i < nDim) ? 1.5 * u(gen) : 0.0;
    S.mu = exp(2.0 * u(gen) - 1.0);
    S.kappa = exp(2.0 * u(gen));
  }
}

/*--- Full entropy variables of the closure C helpers, w = (w_0, theta v, -theta). ---*/
void FullEntropyVariables(int nDim, const pve::NodeState& S, su2double* w) {
  su2double vel2 = 0.0;
  for (int i = 0; i < nDim; ++i) vel2 += S.vel[i] * S.vel[i];
  const su2double theta = S.rho / S.p, s = log(S.p) - kGamma * log(S.rho);
  w[0] = (kGamma - s) / (kGamma - 1.0) - 0.5 * theta * vel2;
  for (int i = 0; i < nDim; ++i) w[i + 1] = theta * S.vel[i];
  w[nDim + 1] = -theta;
}

/*--- Element flux with the frozen state of E and the nodal entropy variables of "state" (Picard). ---*/
pve::Element FrozenElement(const pve::Element& E, const pve::NodeState* state) {
  pve::Element F = E;
  su2double gT[3] = {}, gM[3][3] = {};
  for (int a = 0; a < E.nNodes; ++a) {
    F.thetaNode[a] = state[a].rho / state[a].p;
    for (int i = 0; i < E.nDim; ++i) F.wMom[a][i] = F.thetaNode[a] * state[a].vel[i];
    for (int j = 0; j < E.nDim; ++j) {
      gT[j] += F.thetaNode[a] * E.grad[a][j];
      for (int i = 0; i < E.nDim; ++i) gM[i][j] += F.wMom[a][i] * E.grad[a][j];
    }
  }
  F.Flux(gT, gM, F.flux);
  return F;
}

void Perturb(int nDim, pve::NodeState& S, int jVar, su2double h) {
  su2double U[5] = {S.rho, 0.0, 0.0, 0.0, 0.0}, vel2 = 0.0;
  for (int i = 0; i < nDim; ++i) {
    U[i + 1] = S.rho * S.vel[i];
    vel2 += S.vel[i] * S.vel[i];
  }
  U[nDim + 1] = S.p / (kGamma - 1.0) + 0.5 * S.rho * vel2;
  U[jVar] += h;
  S.rho = U[0];
  vel2 = 0.0;
  for (int i = 0; i < nDim; ++i) {
    S.vel[i] = U[i + 1] / U[0];
    vel2 += S.vel[i] * S.vel[i];
  }
  S.p = (kGamma - 1.0) * (U[nDim + 1] - 0.5 * S.rho * vel2);
}

}  // namespace

TEST_CASE("VISC_P1_ENTROPY element: entropy dissipation, P1_CELL limit, Picard Jacobian", "[P1Flux]") {
  std::mt19937 gen(4321);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    for (int trial = 0; trial < 200; ++trial) {
      const double stretch = (trial % 2) ? 1.0 : 1e-3;
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, stretch, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      su2double res[4][5];
      E.Residual(res);

      /*--- sum_a w_a . R_a = |T| G:K G >= 0, and the residual is conservative with no mass row. ---*/
      su2double rate = 0.0, scale = 0.0, sum[5] = {};
      for (int a = 0; a < nNodes; ++a) {
        su2double w[5];
        FullEntropyVariables(nDim, state[a], w);
        for (int v = 0; v < nVar; ++v) {
          rate += w[v] * res[a][v];
          scale += fabs(w[v] * res[a][v]);
          sum[v] += res[a][v];
        }
        CHECK(res[a][0] == 0.0);
      }
      CHECK(rate >= -1e-13 * scale);
      su2double maxRes = 0.0;
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) maxRes = std::max(maxRes, fabs(res[a][v]));
      for (int v = 0; v < nVar; ++v) CHECK(fabs(sum[v]) <= 1e-12 * maxRes);

      /*--- Constant temperature and linear velocity: the primitive P1 cell residual (old P1_CELL). ---*/
      pve::NodeState iso[4];
      for (int a = 0; a < nNodes; ++a) {
        iso[a] = state[a];
        iso[a].p = iso[a].rho * kGas * 1.3;
      }
      pve::Element Eiso;
      Eiso.Set(nDim, x, iso, kGas);
      su2double resIso[4][5], gradVel[3][3] = {}, tau[3][3] = {}, meanVel[3] = {}, mu = 0.0;
      Eiso.Residual(resIso);
      for (int a = 0; a < nNodes; ++a) {
        mu += iso[a].mu / nNodes;
        for (int i = 0; i < nDim; ++i) {
          meanVel[i] += iso[a].vel[i] / nNodes;
          for (int j = 0; j < nDim; ++j) gradVel[i][j] += iso[a].vel[i] * Eiso.grad[a][j];
        }
      }
      CNumerics::ComputeStressTensor(nDim, tau, gradVel, mu);
      su2double err = 0.0, ref = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        su2double energy = 0.0;
        for (int i = 0; i < nDim; ++i) {
          su2double mom = 0.0;
          for (int j = 0; j < nDim; ++j) {
            mom += Eiso.size * tau[i][j] * Eiso.grad[a][j];
            energy += Eiso.size * meanVel[j] * tau[j][i] * Eiso.grad[a][i];
          }
          err = std::max(err, fabs(mom - resIso[a][i + 1]));
          ref = std::max(ref, fabs(mom));
        }
        err = std::max(err, fabs(energy - resIso[a][nDim + 1]));
      }
      CHECK(err <= 1e-10 * ref);

      /*--- Picard Jacobian against central differences of the residual with K frozen. ---*/
      su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
      for (int a = 0; a < nNodes; ++a) pve::EntropyVariableJacobian(nDim, kGamma, state[a], dwdu[a]);
      E.Jacobian(dwdu, jac);
      for (int b = 0; b < nNodes; ++b) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          pve::NodeState plus[4], minus[4];
          for (int a = 0; a < nNodes; ++a) plus[a] = minus[a] = state[a];
          Perturb(nDim, plus[b], j, h);
          Perturb(nDim, minus[b], j, -h);
          su2double rp[4][5], rm[4][5];
          FrozenElement(E, plus).Residual(rp);
          FrozenElement(E, minus).Residual(rm);
          for (int a = 0; a < nNodes; ++a) {
            for (int v = 0; v < nVar; ++v) {
              jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
              jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
            }
          }
        }
      }
      CHECK(jacErr <= 1e-6 * jacMax);
    }
  }
}

/*--- Block infinity-entry error relative to the largest entry in the reference block. ---*/
static void CheckPicardBlock(int nVar, const su2double ref[][pve::MAXNVAR], const su2double actual[][pve::MAXNVAR]) {
  su2double error = 0.0, scale = 0.0;
  for (int i = 0; i < nVar; ++i) {
    for (int j = 0; j < nVar; ++j) {
      error = std::max(error, fabs(actual[i][j] - ref[i][j]));
      scale = std::max(scale, fabs(ref[i][j]));
    }
  }
  CHECK(error <= 1e-12 * scale);
}

TEST_CASE("VISC_P1_ENTROPY: closed-form Picard blocks match the flux Jacobian", "[P1Flux]") {
  std::mt19937 gen(39471);
  std::uniform_real_distribution<double> k(0.0, 0.5);
  for (int nDim : {2, 3}) {
    for (int trial = 0; trial < 200; ++trial) {
      CAPTURE(nDim, trial);
      su2double x[4][3], dwdu[4][5][5];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 2) ? 1.0 : 1e-3, x, state);
      pve::Element simplex;
      REQUIRE(simplex.Set(nDim, x, state, kGas) > 0.0);
      for (int b = 0; b < simplex.nNodes; ++b) {
        if (trial % 3) state[b].k = k(gen);
        pve::EntropyVariableJacobian(nDim, kGamma, state[b], dwdu[b]);
      }
      su2double ref[4][4][5][5], actual[4][4][5][5];
      simplex.Jacobian(dwdu, ref);
      simplex.PicardJacobian(dwdu, actual);
      for (int a = 0; a < simplex.nNodes; ++a)
        for (int b = 0; b < simplex.nNodes; ++b) CheckPicardBlock(simplex.nVar, ref[a][b], actual[a][b]);
    }
  }
}

TEST_CASE("BC_WALL_ENTROPY_P1 on one wall element: entropy bound, rest state, Jacobian", "[P1Flux]") {
  std::mt19937 gen(8765);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    const unsigned short faceNodes[3] = {1, 2, 3};
    for (int trial = 0; trial < 200; ++trial) {
      const bool isothermal = (trial % 2 == 1);
      const su2double sipg = (trial % 4 < 2) ? 1.0 : 0.0;
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 3) ? 1.0 : 1e-3, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);

      /*--- Outward normal of the face opposite node 0. ---*/
      su2double N[3] = {};
      if (nDim == 2) {
        N[0] = x[2][1] - x[1][1];
        N[1] = -(x[2][0] - x[1][0]);
      } else {
        const su2double a[3] = {x[2][0] - x[1][0], x[2][1] - x[1][1], x[2][2] - x[1][2]};
        const su2double b[3] = {x[3][0] - x[1][0], x[3][1] - x[1][1], x[3][2] - x[1][2]};
        N[0] = 0.5 * (a[1] * b[2] - a[2] * b[1]);
        N[1] = 0.5 * (a[2] * b[0] - a[0] * b[2]);
        N[2] = 0.5 * (a[0] * b[1] - a[1] * b[0]);
      }
      su2double orient = 0.0;
      for (int i = 0; i < nDim; ++i) orient += N[i] * (x[1][i] - x[0][i]);
      if (orient < 0.0) for (int i = 0; i < nDim; ++i) N[i] = -N[i];

      const su2double wallT = exp(u(gen)), wallTheta = 1.0 / (kGas * wallT);

      /*--- Theorem N6 on one element (m_T = 1): sum_a (w_a - g).(R_a + b_a) >= 0 for c >= 1. ---*/
      su2double res[4][5], wall[4][5];
      E.Residual(res);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wall);
      su2double rate = 0.0, scale = 0.0, resScale = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        su2double w[5];
        FullEntropyVariables(nDim, state[a], w);
        if (isothermal) w[nDim + 1] += wallTheta;
        for (int v = 0; v < nVar; ++v) {
          rate += w[v] * (res[a][v] + wall[a][v]);
          scale += fabs(w[v] * (res[a][v] + wall[a][v]));
          resScale = std::max(resScale, fabs(res[a][v]) + fabs(wall[a][v]));
        }
      }
      CHECK(rate >= -1e-12 * scale);

      /*--- Rest state at the wall temperature: no residual. ---*/
      pve::NodeState rest[4];
      for (int a = 0; a < nNodes; ++a) {
        rest[a] = state[a];
        for (int i = 0; i < 3; ++i) rest[a].vel[i] = 0.0;
        rest[a].p = rest[a].rho * kGas * wallT;
      }
      pve::Element Erest;
      Erest.Set(nDim, x, rest, kGas);
      su2double resRest[4][5], wallRest[4][5];
      Erest.Residual(resRest);
      pve::NoSlipWall(Erest, nDim, faceNodes, N, true, wallTheta, 1, sipg, 2.5, wallRest);
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) CHECK(fabs(resRest[a][v] + wallRest[a][v]) < 1e-9 * resScale);

      /*--- Picard Jacobian (K and sigma frozen) against central differences. ---*/
      su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
      for (int a = 0; a < nNodes; ++a) pve::EntropyVariableJacobian(nDim, kGamma, state[a], dwdu[a]);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wall, dwdu, jac);
      for (int b = 0; b < nNodes; ++b) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          pve::NodeState plus[4], minus[4];
          for (int a = 0; a < nNodes; ++a) plus[a] = minus[a] = state[a];
          Perturb(nDim, plus[b], j, h);
          Perturb(nDim, minus[b], j, -h);
          su2double rp[4][5], rm[4][5];
          pve::NoSlipWall(FrozenElement(E, plus), nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, rp);
          pve::NoSlipWall(FrozenElement(E, minus), nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, rm);
          for (int a = 0; a < nNodes; ++a) {
            for (int v = 0; v < nVar; ++v) {
              jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
              jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
            }
          }
        }
      }
      CHECK(jacErr <= 1e-6 * jacMax);
    }
  }
}

namespace {

/*--- MOD_CENTROIDS face points of a tetrahedron written out independently of CPrimalGrid::getFaceCG:
 * p_f = sum_e w_e m_e / sum_e w_e over the three edges of the face, w_e = (L_e/L_max)^p (P1_VISCOUS_MOVED.md, 1.1). ---*/
struct ModCentroidTet {
  static constexpr unsigned short faces[4][3] = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
  double exponent = 2.0;
  unsigned short GetFaces(unsigned short iFace, unsigned short k) const { return faces[iFace][k]; }
  template <class Coords>
  void getFaceCG(unsigned short iFace, unsigned short, const Coords& x, su2double* cg) const {
    su2double L[3], mid[3][3], Lmax = 0.0;
    for (int e = 0; e < 3; ++e) {
      const auto a = faces[iFace][e], b = faces[iFace][(e + 1) % 3];
      su2double L2 = 0.0;
      for (int i = 0; i < 3; ++i) {
        mid[e][i] = 0.5 * (x[a][i] + x[b][i]);
        L2 += (x[b][i] - x[a][i]) * (x[b][i] - x[a][i]);
      }
      L[e] = sqrt(L2);
      Lmax = std::max(Lmax, L[e]);
    }
    su2double num[3] = {}, den = 0.0;
    for (int e = 0; e < 3; ++e) {
      const su2double w = pow(L[e] / Lmax, exponent);
      den += w;
      for (int i = 0; i < 3; ++i) num[i] += w * mid[e][i];
    }
    for (int i = 0; i < 3; ++i) cg[i] = num[i] / den;
  }
};
constexpr unsigned short ModCentroidTet::faces[4][3];

/*--- Y_T (row major) and the face shifts of a tetrahedron with the MOD_CENTROIDS points above. ---*/
void MovedGeometry(const su2double x[4][3], su2double Y[9], su2double xi[4][3]) {
  ModCentroidTet tet;
  su2double grad[4][3], Ym[3][3];
  const su2double size = fabs(P1Simplex::ShapeGradients(3, x, grad));
  P1Simplex::FaceShifts(tet, x, xi);
  P1Simplex::MovedFaceTensor(size, grad, xi, Ym);
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) Y[3 * i + j] = Ym[i][j];
}

su2double TetVolume(const su2double* a, const su2double* b, const su2double* c, const su2double* d) {
  su2double u[3], v[3], w[3], n[3];
  for (int i = 0; i < 3; ++i) {
    u[i] = b[i] - a[i];
    v[i] = c[i] - a[i];
    w[i] = d[i] - a[i];
  }
  GeometryToolbox::CrossProduct(u, v, n);
  return GeometryToolbox::DotProduct(3, n, w) / 6.0;
}

/*--- Nodal data of a linear velocity field v = v0 + L x at constant temperature (L = rotation + dilatation + eps strain
 * is close to the kernel of K, where the moved form is negative, Theorem MV3). ---*/
void NearKernelStates(std::mt19937& gen, const su2double x[4][3], pve::NodeState* state) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  su2double L[3][3], S[3][3], v0[3];
  const su2double dil = u(gen), eps = pow(10.0, -3.0 + 2.0 * u(gen));
  for (int i = 0; i < 3; ++i) {
    v0[i] = u(gen);
    for (int j = 0; j < 3; ++j) S[i][j] = u(gen);
  }
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) L[i][j] = (i == j) ? dil : 0.0;
  }
  const su2double w[3] = {u(gen), u(gen), u(gen)};
  L[0][1] -= w[2]; L[1][0] += w[2]; L[0][2] += w[1]; L[2][0] -= w[1]; L[1][2] -= w[0]; L[2][1] += w[0];
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) L[i][j] += eps * (S[i][j] + S[j][i]);
  const su2double mu = exp(2.0 * u(gen) - 1.0), kappa = exp(2.0 * u(gen));
  for (int a = 0; a < 4; ++a) {
    state[a].rho = 1.0;
    state[a].p = kGas;
    for (int i = 0; i < 3; ++i) {
      state[a].vel[i] = v0[i];
      for (int j = 0; j < 3; ++j) state[a].vel[i] += L[i][j] * x[a][j];
    }
    state[a].mu = mu;
    state[a].kappa = kappa;
  }
}

}  // namespace

TEST_CASE("VISC_P1_ENTROPY_MOVED: moved test vectors are the dual facets, wall shares", "[P1Flux]") {
  std::mt19937 gen(2468);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int trial = 0; trial < 400; ++trial) {
    su2double x[4][3];
    pve::NodeState state[4];
    RandomElement(gen, 3, pow(10.0, -3.0 * (trial % 4) / 3.0), x, state);
    pve::Element E;
    REQUIRE(E.Set(3, x, state, kGas) > 0.0);
    su2double Y[9], xi[4][3];
    MovedGeometry(x, Y, xi);
    E.SetMovedTest(Y, 1.0);

    /*--- Explicit dual facets (m_ab, p_o, c) with an arbitrary cell point c, oriented as on the median dual:
     * nu_a = -(outward facet areas of C_a in T), Lemma MV1(b, c). ---*/
    ModCentroidTet tet;
    su2double point[4][3], centroid[4][3], cell[3], cellMedian[3] = {}, nu[4][3] = {};
    for (int iFace = 0; iFace < 4; ++iFace) {
      int opposite = 6;
      for (int k = 0; k < 3; ++k) opposite -= tet.GetFaces(iFace, k);
      tet.getFaceCG(iFace, 3, x, point[opposite]);
      for (int i = 0; i < 3; ++i) {
        centroid[opposite][i] = 0.0;
        for (int k = 0; k < 3; ++k) centroid[opposite][i] += x[tet.GetFaces(iFace, k)][i] / 3.0;
      }
    }
    for (int a = 0; a < 4; ++a)
      for (int i = 0; i < 3; ++i) cellMedian[i] += x[a][i] / 4.0;
    for (int i = 0; i < 3; ++i) cell[i] = cellMedian[i] + 0.1 * u(gen) * (x[1][i] - x[0][i]);
    for (int a = 0; a < 4; ++a) {
      for (int b = a + 1; b < 4; ++b) {
        su2double m[3];
        for (int i = 0; i < 3; ++i) m[i] = 0.5 * (x[a][i] + x[b][i]);
        for (int o = 0; o < 4; ++o) {
          if (o == a || o == b) continue;
          const su2double sign = (TetVolume(x[a], m, centroid[o], cellMedian) > 0.0) ? 1.0 : -1.0;
          su2double r[3], s[3], n[3];
          for (int i = 0; i < 3; ++i) {
            r[i] = point[o][i] - m[i];
            s[i] = cell[i] - m[i];
          }
          GeometryToolbox::CrossProduct(r, s, n);
          for (int i = 0; i < 3; ++i) {
            nu[a][i] -= 0.5 * sign * n[i];
            nu[b][i] += 0.5 * sign * n[i];
          }
        }
      }
    }
    su2double scale = 0.0, err = 0.0, errShares = 0.0;
    for (int a = 0; a < 4; ++a)
      for (int i = 0; i < 3; ++i) scale = std::max(scale, fabs(E.size * E.grad[a][i]));
    for (int a = 0; a < 4; ++a)
      for (int i = 0; i < 3; ++i) err = std::max(err, fabs(nu[a][i] - E.test[a][i]));
    CHECK(err <= 1e-9 * scale);

    /*--- tr Y = 0, and nu_a = sum_{o != a} (a_a/|f_o|) N_o with the moved wall shares, N_o = -3|T| g_o (MV1(a)). ---*/
    CHECK(fabs(Y[0] + Y[4] + Y[8]) <= 1e-12 * E.size);
    su2double frac[4][4], nuShares[4][3] = {};
    for (int o = 0; o < 4; ++o) {
      P1Simplex::MovedFaceShares(E.grad, o, xi[o], frac[o]);
      su2double sum = 0.0;
      for (int a = 0; a < 4; ++a) {
        if (a == o) continue;
        sum += frac[o][a];
        CHECK(frac[o][a] >= 0.25 - 1e-12);
        CHECK(frac[o][a] <= 0.5 + 1e-12);
        for (int i = 0; i < 3; ++i) nuShares[a][i] += frac[o][a] * (-3.0 * E.size * E.grad[o][i]);
      }
      CHECK(fabs(sum - 1.0) < 1e-12);

      /*--- beta_a = (w_ab + w_ac)/(2 sum w) of the face weights; with p = 2, w_e is proportional to L_e^2. The face
       * opposite node o is face 3 - o of ModCentroidTet. ---*/
      const int iFace = 3 - o;
      su2double w[3], sumW = 0.0;
      for (int e = 0; e < 3; ++e) {
        w[e] = GeometryToolbox::SquaredDistance(3, x[tet.GetFaces(iFace, e)], x[tet.GetFaces(iFace, (e + 1) % 3)]);
        sumW += w[e];
      }
      for (int k = 0; k < 3; ++k) {
        const auto a = tet.GetFaces(iFace, k);
        /*--- Node k of the face is in edges k-1 and k. ---*/
        const su2double beta = 0.5 * (w[k] + w[(k + 2) % 3]) / sumW;
        errShares = std::max(errShares, fabs(frac[o][a] - 0.5 * (1.0 - beta)));
      }
    }
    CHECK(errShares < 1e-10);
    su2double errNu = 0.0;
    for (int a = 0; a < 4; ++a)
      for (int i = 0; i < 3; ++i) errNu = std::max(errNu, fabs(nuShares[a][i] - E.test[a][i]));
    CHECK(errNu <= 1e-9 * scale);
  }
}

TEST_CASE("VISC_P1_ENTROPY_MOVED element: production identity, conservation, Jacobian", "[P1Flux]") {
  std::mt19937 gen(1357);
  std::uniform_real_distribution<double> u(0.0, 1.0);
  for (int trial = 0; trial < 200; ++trial) {
    su2double x[4][3];
    pve::NodeState state[4];
    RandomElement(gen, 3, (trial % 2) ? 1.0 : 1e-3, x, state);
    if (trial % 3 == 0) NearKernelStates(gen, x, state);
    pve::Element E;
    REQUIRE(E.Set(3, x, state, kGas) > 0.0);
    su2double Y[9], xi[4][3];
    MovedGeometry(x, Y, xi);
    const su2double keep = (trial % 5 == 0) ? 1.0 : u(gen);
    const su2double Dgal = E.GalerkinDissipation(), Pv = E.MovedProduction(Y);
    CHECK(Dgal >= 0.0);
    E.SetMovedTest(Y, keep);

    /*--- sum_a w_a . R_a = D^gal - keep P^v (Lemma MV2), sum_a R_a = 0, no mass row. ---*/
    su2double res[4][5];
    E.Residual(res);
    su2double rate = 0.0, scale = 0.0, sum[5] = {}, maxRes = 0.0;
    for (int a = 0; a < 4; ++a) {
      su2double w[5];
      FullEntropyVariables(3, state[a], w);
      for (int v = 0; v < 5; ++v) {
        rate += w[v] * res[a][v];
        scale += fabs(w[v] * res[a][v]);
        sum[v] += res[a][v];
        maxRes = std::max(maxRes, fabs(res[a][v]));
      }
      CHECK(res[a][0] == 0.0);
    }
    CHECK(fabs(rate - (Dgal - keep * Pv)) <= 1e-11 * (scale + Dgal + fabs(Pv)));
    for (int v = 0; v < 5; ++v) CHECK(fabs(sum[v]) <= 1e-12 * maxRes);

    /*--- Picard Jacobian (K and theta_v frozen, not symmetric) against central differences. ---*/
    su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
    for (int a = 0; a < 4; ++a) pve::EntropyVariableJacobian(3, kGamma, state[a], dwdu[a]);
    E.Jacobian(dwdu, jac);
    for (int b = 0; b < 4; ++b) {
      for (int j = 0; j < 5; ++j) {
        const su2double h = 1e-6;
        pve::NodeState plus[4], minus[4];
        for (int a = 0; a < 4; ++a) plus[a] = minus[a] = state[a];
        Perturb(3, plus[b], j, h);
        Perturb(3, minus[b], j, -h);
        su2double rp[4][5], rm[4][5];
        FrozenElement(E, plus).Residual(rp);
        FrozenElement(E, minus).Residual(rm);
        for (int a = 0; a < 4; ++a) {
          for (int v = 0; v < 5; ++v) {
            jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
            jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
          }
        }
      }
    }
    CHECK(jacErr <= 1e-6 * jacMax);
  }
}

TEST_CASE("VISC_P1_ENTROPY_MOVED one-budget blend: theta in [0,1], element production min(E,0)", "[P1Flux]") {
  std::mt19937 gen(9753);
  std::uniform_real_distribution<double> u(0.0, 1.0);
  int nFiredV = 0, nFiredC = 0;
  for (int trial = 0; trial < 4000; ++trial) {
    /*--- P^c <= D^c (Lemma 3); P^v, D^gal from real elements (near-kernel states every other trial, where the moved
     * form is negative), or synthetic; W_T <= D^gal/c (MV12). ---*/
    su2double Pv, Dgal;
    if (trial % 2 == 0) {
      su2double x[4][3], Y[9], xi[4][3];
      pve::NodeState state[4];
      RandomElement(gen, 3, (trial % 4) ? 1.0 : 1e-3, x, state);
      if (trial % 4 == 0) NearKernelStates(gen, x, state);
      pve::Element E;
      E.Set(3, x, state, kGas);
      MovedGeometry(x, Y, xi);
      Pv = E.MovedProduction(Y);
      Dgal = E.GalerkinDissipation();
    } else {
      Dgal = u(gen);
      Pv = 3.0 * (2.0 * u(gen) - 1.0) * Dgal;
    }
    const su2double scale = Dgal + fabs(Pv) + 1e-300;
    const su2double Dc = (trial % 7 == 0) ? 0.0 : scale * pow(10.0, 2.0 * u(gen) - 1.0);
    const su2double Pc = (2.0 * u(gen) - 1.0) * Dc;
    const su2double W = (trial % 3 == 0) ? (u(gen) * 1.4 - 1.0) * Dgal / pve::NOSLIP_PENALTY : 0.0;

    su2double thetaV = -1.0, thetaC = -1.0;
    pve::OneBudgetBlend(Pc, Dc, Pv, Dgal - W, thetaV, thetaC);
    CHECK(thetaV >= 0.0);
    CHECK(thetaV <= 1.0);
    CHECK(thetaC >= 0.0);
    CHECK(thetaC <= 1.0);
    nFiredV += (thetaV > 0.0);
    nFiredC += (thetaC > 0.0);

    const su2double excess = Pc + Pv - Dgal + W;
    const su2double net = Pc - thetaC * Dc + (1.0 - thetaV) * Pv - Dgal + W;
    CHECK(fabs(net - std::min(excess, su2double(0.0))) <= 1e-12 * (scale + Dc));

    /*--- Lemma MV7: never more convective floor than the B2 blend. ---*/
    if (Dc > 0.0) CHECK(thetaC <= std::max(Pc, su2double(0.0)) / Dc * (1.0 + 1e-12) + 1e-15);
  }
  CHECK(nFiredV > 0);
  CHECK(nFiredC > 0);
}

TEST_CASE("VISC_P1_ENTROPY_MOVED weak wall: moved shares, wall production W_T, Jacobian", "[P1Flux]") {
  std::mt19937 gen(3141);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const unsigned short faceNodes[3] = {1, 2, 3};
  for (int trial = 0; trial < 300; ++trial) {
    const bool isothermal = (trial % 2 == 1);
    su2double x[4][3];
    pve::NodeState state[4];
    RandomElement(gen, 3, (trial % 3) ? 1.0 : 1e-3, x, state);
    pve::Element E;
    REQUIRE(E.Set(3, x, state, kGas) > 0.0);
    su2double Y[9], xi[4][3], frac[4];
    MovedGeometry(x, Y, xi);
    P1Simplex::MovedFaceShares(E.grad, 0, xi[0], frac);
    const su2double share[3] = {frac[1], frac[2], frac[3]};
    const su2double keep = 0.5 * (1.0 + u(gen));

    su2double N[3];
    pve::WallFaceNormal(3, x, 0, faceNodes, N);
    su2double orient = 0.0;
    for (int i = 0; i < 3; ++i) orient += N[i] * (x[1][i] - x[0][i]);
    CHECK(orient > 0.0);
    const su2double wallTheta = 1.0 / (kGas * exp(u(gen)));

    /*--- -sum_c (w_c - g) . b_c = W_f exactly (the g terms vanish with w - g), and W_f <= D^gal / c (MV12, MV13). ---*/
    su2double wall[4][5], res[4][5];
    pve::NoSlipWall(E, 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wall, nullptr,
                    nullptr, share);
    const su2double W = pve::NoSlipWallProduction(E, 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG,
                                                  pve::NOSLIP_PENALTY, share);
    const su2double Dgal = E.GalerkinDissipation(), Pv = E.MovedProduction(Y);
    E.SetMovedTest(Y, keep);
    E.Residual(res);
    su2double rateWall = 0.0, rate = 0.0, scale = 0.0;
    for (int a = 0; a < 4; ++a) {
      su2double w[5];
      FullEntropyVariables(3, state[a], w);
      if (isothermal) w[4] += wallTheta;
      for (int v = 0; v < 5; ++v) {
        rateWall -= w[v] * wall[a][v];
        rate -= w[v] * (res[a][v] + wall[a][v]);
        scale += fabs(w[v] * wall[a][v]) + fabs(w[v] * res[a][v]);
      }
    }
    CHECK(fabs(rateWall - W) <= 1e-11 * scale);
    CHECK(W <= Dgal / pve::NOSLIP_PENALTY + 1e-11 * scale);
    CHECK(fabs(rate - (-Dgal + keep * Pv + W)) <= 1e-11 * (scale + Dgal + fabs(Pv)));

    /*--- Lumped shares 1/3 reproduce the default closure. ---*/
    const su2double third[3] = {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0};
    su2double wallLumped[4][5], wallThird[4][5], maxWall = 0.0, errLumped = 0.0;
    pve::NoSlipWall(E, 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wallLumped);
    pve::NoSlipWall(E, 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wallThird,
                    nullptr, nullptr, third);
    for (int a = 0; a < 4; ++a) {
      for (int v = 0; v < 5; ++v) {
        maxWall = std::max(maxWall, fabs(wallLumped[a][v]));
        errLumped = std::max(errLumped, fabs(wallLumped[a][v] - wallThird[a][v]));
      }
    }
    CHECK(errLumped <= 1e-14 * maxWall);

    /*--- Picard Jacobian of the closure with the moved shares against central differences. ---*/
    su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
    for (int a = 0; a < 4; ++a) pve::EntropyVariableJacobian(3, kGamma, state[a], dwdu[a]);
    pve::NoSlipWall(E, 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wall, dwdu,
                    jac, share);
    for (int b = 0; b < 4; ++b) {
      for (int j = 0; j < 5; ++j) {
        const su2double h = 1e-6;
        pve::NodeState plus[4], minus[4];
        for (int a = 0; a < 4; ++a) plus[a] = minus[a] = state[a];
        Perturb(3, plus[b], j, h);
        Perturb(3, minus[b], j, -h);
        su2double rp[4][5], rm[4][5];
        pve::NoSlipWall(FrozenElement(E, plus), 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG,
                        pve::NOSLIP_PENALTY, rp, nullptr, nullptr, share);
        pve::NoSlipWall(FrozenElement(E, minus), 3, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG,
                        pve::NOSLIP_PENALTY, rm, nullptr, nullptr, share);
        for (int a = 0; a < 4; ++a) {
          for (int v = 0; v < 5; ++v) {
            jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
            jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
          }
        }
      }
    }
    CHECK(jacErr <= 1e-6 * jacMax);
  }
}

TEST_CASE("VISC_P1_ENTROPY_MOVED off and Y = 0: the Galerkin operator", "[P1Flux]") {
  std::mt19937 gen(8642);
  std::uniform_real_distribution<double> u(0.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 2) ? 1.0 : 1e-3, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);

      /*--- Off: R_a = |T| F_T . g_a exactly as before. ---*/
      su2double res[4][5], resMoved[4][5], maxRes = 0.0, err = 0.0;
      E.Residual(res);
      for (int a = 0; a < nNodes; ++a) {
        for (int v = 0; v < nVar; ++v) {
          su2double sum = 0.0;
          for (int j = 0; j < nDim; ++j) sum += E.flux[v][j] * E.grad[a][j];
          err = std::max(err, fabs(res[a][v] - E.size * sum));
          maxRes = std::max(maxRes, fabs(res[a][v]));
        }
      }

      CHECK(err <= 1e-15 * maxRes);
      err = 0.0;

      /*--- Y = 0 (median dual, 2D, equilateral faces): any theta_v gives the Galerkin residual. ---*/
      const su2double zero[9] = {};
      pve::Element Ezero = E;
      Ezero.SetMovedTest(zero, u(gen));
      Ezero.Residual(resMoved);
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) err = std::max(err, fabs(resMoved[a][v] - res[a][v]));
      CHECK(err <= 1e-14 * maxRes);
      CHECK(E.MovedProduction(zero) == 0.0);

      /*--- Lumped default shares in 2D and 3D. ---*/
      const unsigned short faceNodes[3] = {1, 2, 3};
      su2double N[3];
      pve::WallFaceNormal(nDim, x, 0, faceNodes, N);
      const su2double lumped[3] = {1.0 / nDim, 1.0 / nDim, 1.0 / nDim};
      su2double wallA[4][5], wallB[4][5], maxWall = 0.0, errWall = 0.0;
      pve::NoSlipWall(E, nDim, faceNodes, N, false, 1.0, 1, 1.0, 2.5, wallA);
      pve::NoSlipWall(E, nDim, faceNodes, N, false, 1.0, 1, 1.0, 2.5, wallB, nullptr, nullptr, lumped);
      for (int a = 0; a < nNodes; ++a) {
        for (int v = 0; v < nVar; ++v) {
          maxWall = std::max(maxWall, fabs(wallA[a][v]));
          errWall = std::max(errWall, fabs(wallA[a][v] - wallB[a][v]));
        }
      }
      CHECK(errWall <= 1e-14 * maxWall);
    }
  }

  /*--- Regular tetrahedron: all faces equilateral, the face points are the centroids, Y = 0 (MV1(d)). ---*/
  const su2double reg[4][3] = {{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}};
  su2double Y[9], xi[4][3];
  MovedGeometry(reg, Y, xi);
  for (int k = 0; k < 9; ++k) CHECK(fabs(Y[k]) < 1e-14);
}

TEST_CASE("VISC_P1_ENTROPY_MOVED: face tensor of the moved dual on a mesh, constant flux exactness", "[P1Flux]") {
  /*--- EDGE_FORM_P1 needs MOD_CENTROIDS (refused otherwise), so only the moved dual is tested on a mesh; Y = 0 for
   * centroid face points is covered by the regular tetrahedron in the "off and Y = 0" test. ---*/
  for (bool modCentroids : {true}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string mesh = "p1_visc_moved_3d.su2";
      WriteSimplexMesh(mesh, 3, 5, 0.4, stretch);
      MeshCase test(mesh, std::string(modCentroids ? "MOD_CENTROIDS= YES\n" : "") +
                              "CONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\n");
      auto& geometry = *test.geometry;
      geometry.SetEdgeFormBlend(true);
      const auto& blendY = geometry.edges->GetBlendY();

      /*--- Stored Y_T against the independent MOD_CENTROIDS points, and the assembled moved test vectors: zero at
       * interior nodes (constant fluxes are exact, MV1(e)). ---*/
      std::vector<std::array<su2double, 3>> S(geometry.GetnPoint(), {0.0, 0.0, 0.0});
      su2double scale = 0.0, errY = 0.0, maxY = 0.0;
      for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
        const auto* element = geometry.elem[iElem];
        su2double x[4][3], center[3] = {}, grad[4][3];
        for (int a = 0; a < 4; ++a)
          for (int i = 0; i < 3; ++i) center[i] += geometry.nodes->GetCoord(element->GetNode(a), i) / 4.0;
        for (int a = 0; a < 4; ++a)
          for (int i = 0; i < 3; ++i) x[a][i] = geometry.nodes->GetCoord(element->GetNode(a), i) - center[i];
        const su2double size = fabs(P1Simplex::ShapeGradients(3, x, grad));
        su2double Y[9], xi[4][3];
        MovedGeometry(x, Y, xi);
        for (int k = 0; k < 9; ++k) {
          if (modCentroids) errY = std::max(errY, fabs(blendY(iElem, k) - Y[k]) / size);
          maxY = std::max(maxY, fabs(blendY(iElem, k)) / size);
        }
        for (int a = 0; a < 4; ++a) {
          for (int j = 0; j < 3; ++j) {
            su2double nu = size * grad[a][j];
            for (int i = 0; i < 3; ++i) nu += blendY(iElem, 3 * i + j) * grad[a][i];
            S[element->GetNode(a)][j] += nu;
            scale = std::max(scale, fabs(size * grad[a][j]));
          }
        }
      }
      su2double local = 0.0, global = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
        for (int j = 0; j < 3; ++j) local = std::max(local, fabs(S[iPoint][j]) / scale);
      }
      SU2_MPI::Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      /*--- The test geometry may sit on one rank only (empty on the others), so the maxima are reduced. ---*/
      su2double maxYAll = 0.0, errYAll = 0.0;
      SU2_MPI::Allreduce(&maxY, &maxYAll, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      SU2_MPI::Allreduce(&errY, &errYAll, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
      INFO("MOD_CENTROIDS " << modCentroids << " stretch " << stretch);
      CHECK(global < 1e-10);
      CHECK(errYAll < 1e-10);
      if (modCentroids) CHECK(maxYAll > 1e-3);
      else CHECK(maxYAll < 1e-11);
    }
  }
}

/*--- GRID_ENTROPY_P1 (P1_ALE.md): kernels and the semi-discrete ALE entropy balance on moving meshes. The identities
 * that go through the logarithmic mean hold to its series error (u < 1e-2: 1e-9 relative), not to round-off. ---*/

namespace {

namespace ale = P1AleEntropy;

ale::State RandomAleState(std::mt19937& gen, int nDim, double spread = 0.5) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  ale::State S;
  S.rho = exp(2.0 * spread * u(gen));
  S.p = exp(2.0 * spread * u(gen));
  for (int i = 0; i < 3; ++i) S.vel[i] = (i < nDim) ? 0.8 * u(gen) : 0.0;
  return S;
}

/*--- Physical flux F(S).N. ---*/
void AleFluxN(int nDim, const ale::State& S, const su2double* N, su2double* F) {
  su2double vn = 0.0, vel2 = 0.0;
  for (int i = 0; i < nDim; ++i) {
    vn += S.vel[i] * N[i];
    vel2 += S.vel[i] * S.vel[i];
  }
  const su2double E = S.p / (kGamma - 1.0) + 0.5 * S.rho * vel2;
  F[0] = S.rho * vn;
  for (int i = 0; i < nDim; ++i) F[i + 1] = S.rho * vn * S.vel[i] + S.p * N[i];
  F[nDim + 1] = (E + S.p) * vn;
}

}  // namespace

TEST_CASE("GRID_ENTROPY_P1: temporal entropy conservative average and relative Lemma 3", "[P1Flux]") {
  std::mt19937 gen(2468);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int trial = 0; trial < 4000; ++trial) {
    const int nDim = 2 + trial % 2, nVar = nDim + 2;
    const auto a = RandomAleState(gen, nDim, 1.0), b = RandomAleState(gen, nDim, 1.0);
    su2double wa[5], wb[5], ubar[5], uaa[5], Ua[5], Ub[5];
    ale::EntropyVariables(nDim, kGamma, a, wa);
    ale::EntropyVariables(nDim, kGamma, b, wb);
    ale::TemporalAverage(nDim, kGamma, a, b, ubar);

    /*--- [[w]].ubar = [[rho]] (the temporal potential), ubar(U,U) = U. ---*/
    su2double dot = 0.0, scale = 0.0;
    for (int v = 0; v < nVar; ++v) {
      dot += (wb[v] - wa[v]) * ubar[v];
      scale += fabs((wb[v] - wa[v]) * ubar[v]);
    }
    CHECK(fabs(dot - (b.rho - a.rho)) <= 1e-8 * scale);
    ale::TemporalAverage(nDim, kGamma, a, a, uaa);
    ale::Conservative(nDim, kGamma, a, Ua);
    for (int v = 0; v < nVar; ++v) CHECK(fabs(uaa[v] - Ua[v]) <= 1e-14 * (1.0 + fabs(Ua[v])));

    /*--- The vectorized kernel of the edge loop gives the same average. ---*/
    if (nDim == 2) {
      CCompressiblePrimitives<2, 7> Vi, Vj;
      Vi.density() = a.rho; Vi.pressure() = a.p; Vj.density() = b.rho; Vj.pressure() = b.p;
      for (int i = 0; i < 2; ++i) { Vi.velocity(i) = a.vel[i]; Vj.velocity(i) = b.vel[i]; }
      const auto simd = ecTemporalAverage(Double(kGamma), Vi, Vj);
      for (int v = 0; v < nVar; ++v) CHECK(fabs(simd(v)[0] - ubar[v]) <= 1e-13 * (1.0 + fabs(ubar[v])));
    } else {
      CCompressiblePrimitives<3, 8> Vi, Vj;
      Vi.density() = a.rho; Vi.pressure() = a.p; Vj.density() = b.rho; Vj.pressure() = b.p;
      for (int i = 0; i < 3; ++i) { Vi.velocity(i) = a.vel[i]; Vj.velocity(i) = b.vel[i]; }
      const auto simd = ecTemporalAverage(Double(kGamma), Vi, Vj);
      for (int v = 0; v < nVar; ++v) CHECK(fabs(simd(v)[0] - ubar[v]) <= 1e-13 * (1.0 + fabs(ubar[v])));
    }

    /*--- Lemma A12: [[w]].((F_k - F_i).E - (vbar.E)(U_k - U_i)) <= lam_rel [[w]].[[U]],
     * lam_rel = max(0, max(u_i.E, u_k.E) - vbar.E + max(c_i, c_k)|E|), as in centered.hpp and SetEdgeBlendLambda. ---*/
    su2double E[3] = {0.0, 0.0, 0.0}, vbar[3] = {0.0, 0.0, 0.0}, Fa[5], Fb[5];
    for (int i = 0; i < nDim; ++i) {
      E[i] = u(gen);
      vbar[i] = 1.5 * u(gen);
    }
    AleFluxN(nDim, a, E, Fa);
    AleFluxN(nDim, b, E, Fb);
    ale::Conservative(nDim, kGamma, b, Ub);
    su2double areaE = 0.0, projA = 0.0, projB = 0.0, projV = 0.0;
    for (int i = 0; i < nDim; ++i) {
      areaE += E[i] * E[i];
      projA += a.vel[i] * E[i];
      projB += b.vel[i] * E[i];
      projV += vbar[i] * E[i];
    }
    areaE = sqrt(areaE);
    const su2double lam = std::max(su2double(0.0), std::max(projA, projB) - projV +
                                                       sqrt(kGamma * std::max(a.p / a.rho, b.p / b.rho)) * areaE);
    su2double production = 0.0, dissipation = 0.0;
    for (int v = 0; v < nVar; ++v) {
      production += (wb[v] - wa[v]) * ((Fb[v] - Fa[v]) - projV * (Ub[v] - Ua[v]));
      dissipation += (wb[v] - wa[v]) * (Ub[v] - Ua[v]);
    }
    CHECK(production <= lam * dissipation + 1e-12 * fabs(lam * dissipation));
  }
}

TEST_CASE("GRID_ENTROPY_P1: closure C-ALE on one face, moving wall and far field", "[P1Flux]") {
  std::mt19937 gen(1357);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int trial = 0; trial < 1000; ++trial) {
    const int nDim = 2 + trial % 2, nNodes = nDim, nVar = nDim + 2;
    su2double x[3][3] = {}, N[3] = {};
    for (int k = 0; k < nNodes; ++k)
      for (int i = 0; i < nDim; ++i) x[k][i] = u(gen);
    if (nDim == 2) {
      N[0] = x[1][1] - x[0][1];
      N[1] = -(x[1][0] - x[0][0]);
    } else {
      const su2double a[3] = {x[1][0] - x[0][0], x[1][1] - x[0][1], x[1][2] - x[0][2]};
      const su2double b[3] = {x[2][0] - x[0][0], x[2][1] - x[0][1], x[2][2] - x[0][2]};
      GeometryToolbox::CrossProduct(a, b, N);
      for (int i = 0; i < 3; ++i) N[i] *= 0.5;
    }
    ale::State S[3];
    su2double gridVel[3][3] = {}, w[3][5];
    for (int k = 0; k < nNodes; ++k) {
      S[k] = RandomAleState(gen, nDim);
      for (int i = 0; i < nDim; ++i) gridVel[k][i] = u(gen);
      ale::EntropyVariables(nDim, kGamma, S[k], w[k]);
    }
    const su2double kappa = 0.3 * u(gen);
    su2double phi[3][3];
    const su2double weight = ale::FaceRule(nNodes, phi);

    /*--- beta_i = sum_q phi_i(x_q) N_q and g^b_i = sum_q phi_i(x_q) gamma_iq of the face. ---*/
    su2double beta[3][3] = {}, gridFlux[3] = {};
    for (int q = 0; q < nNodes; ++q) {
      su2double vq[3] = {};
      for (int k = 0; k < nNodes; ++k)
        for (int i = 0; i < nDim; ++i) vq[i] += phi[q][k] * gridVel[k][i];
      for (int a = 0; a < nNodes; ++a) {
        su2double gamma = kappa;
        for (int i = 0; i < nDim; ++i) {
          beta[a][i] += phi[q][a] * weight * N[i];
          gamma += 0.5 * (gridVel[a][i] + vq[i]) * weight * N[i];
        }
        gridFlux[a] += phi[q][a] * gamma;
      }
    }
    auto theta = [&](const su2double (*res)[5], su2double& scale) {
      su2double value = 0.0;
      scale = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        for (int i = 0; i < nDim; ++i) value += S[a].rho * S[a].vel[i] * beta[a][i];
        value -= S[a].rho * gridFlux[a];
        for (int v = 0; v < nVar; ++v) {
          value -= w[a][v] * res[a][v];
          scale += fabs(w[a][v] * res[a][v]);
        }
      }
      return value;
    };

    /*--- Moving pressure wall: Theta = 0 for any state (Theorem A13 ii, Lemma A14), no mass flux. ---*/
    su2double res[3][5], scale = 0.0;
    ale::FaceResidual(nDim, nNodes, kGamma, nullptr, N, S, gridVel, kappa, res);
    {
      const su2double thetaValue = theta(res, scale);
      CHECK(fabs(thetaValue) <= 1e-8 * scale);
    }
    su2double mass = 0.0;
    for (int a = 0; a < nNodes; ++a) mass += res[a][0];
    CHECK(fabs(mass) <= 1e-13 * scale);

    /*--- Free stream: b_i = F(U).beta_i - U g^b_i with the far field at the uniform state. ---*/
    const auto inf = RandomAleState(gen, nDim);
    const ale::State uniform[3] = {inf, inf, inf};
    ale::FaceResidual(nDim, nNodes, kGamma, &inf, N, uniform, gridVel, kappa, res);
    su2double Uinf[5];
    ale::Conservative(nDim, kGamma, inf, Uinf);
    for (int a = 0; a < nNodes; ++a) {
      su2double F[5];
      AleFluxN(nDim, inf, beta[a], F);
      for (int v = 0; v < nVar; ++v)
        CHECK(fabs(res[a][v] - (F[v] - Uinf[v] * gridFlux[a])) <= 1e-12 * (fabs(F[v]) + fabs(Uinf[v] * gridFlux[a]) + 1.0));
    }

    /*--- Far field at another state: Theta <= the relative entropy flux of the ghosts (Lemma A15), conservation. ---*/
    ale::FaceResidual(nDim, nNodes, kGamma, &inf, N, S, gridVel, kappa, res);
    su2double area = 0.0;
    for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
    area = sqrt(area);
    su2double unit[3] = {}, Nq[3] = {}, bound = 0.0, sumFstar[5] = {};
    for (int i = 0; i < nDim; ++i) {
      unit[i] = N[i] / area;
      Nq[i] = weight * N[i];
    }
    for (int q = 0; q < nNodes; ++q) {
      su2double wq[5] = {}, vq[3] = {};
      for (int k = 0; k < nNodes; ++k) {
        for (int v = 0; v < nVar; ++v) wq[v] += phi[q][k] * w[k][v];
        for (int i = 0; i < nDim; ++i) vq[i] += phi[q][k] * gridVel[k][i];
      }
      ale::State sq, ghost;
      ale::StateFromEntropyVariables(nDim, kGamma, wq, sq);
      su2double gq = kappa;
      for (int i = 0; i < nDim; ++i) gq += vq[i] * Nq[i];
      const su2double speed = gq / (weight * area);
      ale::RelativeFarFieldGhost(nDim, kGamma, sq, inf, unit, speed, ghost);
      su2double F[5], Uq[5], Ug[5], wg[5];
      ale::AleFlux(nDim, kGamma, sq, ghost, Nq, gq, F);
      su2double vnq = -speed, vng = -speed;
      for (int i = 0; i < nDim; ++i) {
        vnq += sq.vel[i] * unit[i];
        vng += ghost.vel[i] * unit[i];
      }
      const su2double lam = std::max(fabs(vnq) + sqrt(kGamma * sq.p / sq.rho), fabs(vng) + sqrt(kGamma * ghost.p / ghost.rho));
      ale::Conservative(nDim, kGamma, sq, Uq);
      ale::Conservative(nDim, kGamma, ghost, Ug);
      ale::EntropyVariables(nDim, kGamma, ghost, wg);
      for (int v = 0; v < nVar; ++v) F[v] -= 0.5 * lam * weight * area * (Ug[v] - Uq[v]);
      for (int i = 0; i < nDim; ++i) bound += ghost.rho * ghost.vel[i] * Nq[i];
      bound -= ghost.rho * gq;
      for (int v = 0; v < nVar; ++v) {
        bound -= wg[v] * F[v];
        sumFstar[v] += F[v];
      }
    }
    const su2double th = theta(res, scale);
    CHECK(th <= bound + 1e-8 * scale);
    for (int v = 0; v < nVar; ++v) {
      su2double sum = 0.0;
      for (int a = 0; a < nNodes; ++a) sum += res[a][v];
      CHECK(fabs(sum - sumFstar[v]) <= 1e-12 * (fabs(sumFstar[v]) + scale));
    }
  }
}

TEST_CASE("GRID_ENTROPY_P1: moving weak no-slip wall, projector, entropy bound, rest state, Jacobian", "[P1Flux]") {
  std::mt19937 gen(97531);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    const unsigned short faceNodes[3] = {1, 2, 3};
    for (int trial = 0; trial < 200; ++trial) {
      const bool isothermal = (trial % 2 == 1);
      const su2double sipg = (trial % 4 < 2) ? 1.0 : 0.0;
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 3) ? 1.0 : 1e-3, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      su2double N[3] = {};
      pve::WallFaceNormal(nDim, x, 0, faceNodes, N);

      /*--- Nodal wall velocities (deforming wall) for adiabatic walls, one (translating wall) for isothermal ones, where
       * the wall data g = (0, theta_w v_w, -theta_w) is then constant on the element. ---*/
      su2double wallVel[3][3] = {};
      for (int i = 0; i < nDim; ++i) wallVel[0][i] = 1.2 * u(gen);
      for (int k = 1; k < nDim; ++k)
        for (int i = 0; i < nDim; ++i) wallVel[k][i] = isothermal ? wallVel[0][i] : 1.2 * u(gen);

      /*--- P_C is symmetric, idempotent, and P_C w = 0 iff w_m + w_E v_w = 0. ---*/
      su2double P[5][5];
      for (int j = 0; j < nVar; ++j) {
        su2double e[5] = {}, Pe[5];
        e[j] = 1.0;
        pve::MovingWallProjector(nDim, wallVel[0], e, Pe);
        for (int i = 0; i < nVar; ++i) P[i][j] = Pe[i];
      }
      for (int i = 0; i < nVar; ++i) {
        for (int j = 0; j < nVar; ++j) {
          su2double PP = 0.0;
          for (int k = 0; k < nVar; ++k) PP += P[i][k] * P[k][j];
          CHECK(fabs(P[i][j] - P[j][i]) < 1e-14);
          CHECK(fabs(PP - P[i][j]) < 1e-14);
        }
      }
      su2double wWall[5] = {u(gen), 0.0, 0.0, 0.0, -exp(u(gen))}, Pw[5];
      for (int i = 0; i < nDim; ++i) wWall[i + 1] = -wWall[nDim + 1] * wallVel[0][i];
      pve::MovingWallProjector(nDim, wallVel[0], wWall, Pw);
      for (int i = 0; i < nVar; ++i) CHECK(fabs(Pw[i]) < 1e-14 * (1.0 + fabs(wWall[nDim + 1])));

      /*--- Theorem A18 on one element (m_T = 1): sum_a (w_a - g).(R_a + b_a) >= 0. ---*/
      const su2double wallT = exp(u(gen)), wallTheta = 1.0 / (kGas * wallT);
      su2double res[4][5], wall[4][5];
      E.Residual(res);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wall, nullptr, nullptr, nullptr, wallVel);
      su2double rate = 0.0, scale = 0.0, resScale = 0.0, wallRate = 0.0, wallScale = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        su2double w[5];
        FullEntropyVariables(nDim, state[a], w);
        for (int v = 0; v < nVar; ++v) {
          wallRate += w[v] * wall[a][v];
          wallScale += fabs(w[v] * wall[a][v]);
        }
        if (isothermal) {
          w[nDim + 1] += wallTheta;
          for (int i = 0; i < nDim; ++i) w[i + 1] -= wallTheta * wallVel[0][i];
        }
        for (int v = 0; v < nVar; ++v) {
          rate += w[v] * (res[a][v] + wall[a][v]);
          scale += fabs(w[v] * (res[a][v] + wall[a][v]));
          resScale = std::max(resScale, fabs(res[a][v]) + fabs(wall[a][v]));
        }
      }
      CHECK(rate >= -1e-12 * scale);

      /*--- Adiabatic: the production used by the element budget is -sum_c w_c . b_c. ---*/
      if (!isothermal) {
        const su2double production =
            pve::NoSlipWallProduction(E, nDim, faceNodes, N, false, wallTheta, 1, sipg, 2.5, nullptr, wallVel);
        CHECK(fabs(production + wallRate) <= 1e-12 * wallScale);
      }

      /*--- Rest in the wall frame (uniform v = v_w, T = T_w if isothermal): no residual. ---*/
      su2double restVel[3][3] = {};
      for (int k = 0; k < nDim; ++k)
        for (int i = 0; i < nDim; ++i) restVel[k][i] = wallVel[0][i];
      pve::NodeState rest[4];
      for (int a = 0; a < nNodes; ++a) {
        rest[a] = state[a];
        for (int i = 0; i < nDim; ++i) rest[a].vel[i] = wallVel[0][i];
        rest[a].p = rest[a].rho * kGas * (isothermal ? wallT : 0.8);
      }
      pve::Element Erest;
      Erest.Set(nDim, x, rest, kGas);
      su2double resRest[4][5], wallRest[4][5];
      Erest.Residual(resRest);
      pve::NoSlipWall(Erest, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wallRest, nullptr, nullptr, nullptr,
                      restVel);
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) CHECK(fabs(resRest[a][v] + wallRest[a][v]) < 1e-9 * resScale);

      /*--- v_w = 0 is the wall at rest. ---*/
      const su2double zeroVel[3][3] = {};
      su2double wallZero[4][5], wallStatic[4][5];
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wallZero, nullptr, nullptr, nullptr, zeroVel);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wallStatic);
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) CHECK(fabs(wallZero[a][v] - wallStatic[a][v]) <= 1e-13 * resScale);

      /*--- Picard Jacobian (K and sigma frozen) against central differences. ---*/
      su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
      for (int a = 0; a < nNodes; ++a) pve::EntropyVariableJacobian(nDim, kGamma, state[a], dwdu[a]);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, wall, dwdu, jac, nullptr, wallVel);
      for (int b = 0; b < nNodes; ++b) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          pve::NodeState plus[4], minus[4];
          for (int a = 0; a < nNodes; ++a) plus[a] = minus[a] = state[a];
          Perturb(nDim, plus[b], j, h);
          Perturb(nDim, minus[b], j, -h);
          su2double rp[4][5], rm[4][5];
          pve::NoSlipWall(FrozenElement(E, plus), nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, rp, nullptr, nullptr,
                          nullptr, wallVel);
          pve::NoSlipWall(FrozenElement(E, minus), nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, 2.5, rm, nullptr, nullptr,
                          nullptr, wallVel);
          for (int a = 0; a < nNodes; ++a) {
            for (int v = 0; v < nVar; ++v) {
              jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
              jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
            }
          }
        }
      }
      CHECK(jacErr <= 1e-6 * jacMax);
    }
  }
}

namespace {

/*--- Nodal state from the global index, the same on all ranks and halos. ---*/
ale::State GlobalState(unsigned long globalIndex, int nDim) {
  std::mt19937 gen(1000 + globalIndex);
  return RandomAleState(gen, nDim, 0.4);
}

}  // namespace

TEST_CASE("GRID_ENTROPY_P1 on a closed moving domain: exact GCL, swept remainder, entropy balance, free stream", "[P1Flux]") {
  struct Kind {
    int nDim;
    unsigned long n;
    std::string options;
    bool form;
  };
  const std::string common = "CONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_EC_FLUX= YES\nBC_WEAK_P1= YES\nGCL_EXACT_P1= YES\nGRID_ENTROPY_P1= YES\n";
  const std::string moved = "MOD_CENTROIDS= YES\nEDGE_FORM_P1= YES\n" + common;
  const std::string median = "EDGE_DISS_PROJECTED= YES\n" + common;
  const std::vector<Kind> cases = {Kind{2, 8, moved, true}, Kind{3, 3, moved, true}, Kind{2, 8, median, false},
                                   Kind{3, 3, median, false}};

  for (int order : {1, 2}) {
    for (const auto& mesh : cases) {
      const std::string name = "p1_grid_entropy_" + std::to_string(mesh.nDim) + "d.su2";
      WriteSimplexMesh(name, mesh.nDim, mesh.n, 0.4, 1.0);
      const std::string motion = "TIME_DOMAIN= YES\nTIME_MARCHING= DUAL_TIME_STEPPING-" +
                                 std::string(order == 1 ? "1ST" : "2ND") +
                                 "_ORDER\nTIME_STEP= 0.01\nGRID_MOVEMENT= RIGID_MOTION\n";
      MeshCase test(name, motion + mesh.options);
      auto& geometry = *test.geometry;
      const auto config = test.config.get();
      const auto nDim = geometry.GetnDim();
      const unsigned short nVar = nDim + 2;
      INFO("BDF" << order << " nDim " << mesh.nDim << " " << (mesh.form ? "moved dual" : "median dual"));

      /*--- Three levels of a large step of a rotation (angle 0.8 s about the box centre, axis z) composed with the
       * nonlinear deformation of MoveMesh; grid velocity = BDF difference of the coordinates. ---*/
      const su2double dt = 0.01, step = 0.1;
      config->SetDelta_UnstTimeND(dt);
      const auto X0 = StoreCoord(geometry);
      auto moveRotating = [&](su2double s) {
        const su2double c = cos(0.8 * s), sn = sin(0.8 * s);
        for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
          su2double d[3] = {}, y[3] = {};
          Displacement(nDim, X0[iPoint].data(), d);
          for (auto iDim = 0u; iDim < nDim; ++iDim) y[iDim] = X0[iPoint][iDim] + s * d[iDim] - 0.5;
          geometry.nodes->SetCoord(iPoint, 0, 0.5 + c * y[0] - sn * y[1]);
          geometry.nodes->SetCoord(iPoint, 1, 0.5 + sn * y[0] + c * y[1]);
          if (nDim == 3) geometry.nodes->SetCoord(iPoint, 2, 0.5 + y[2]);
        }
        geometry.SetControlVolume(config, UPDATE);
        geometry.SetBoundControlVolume(config, UPDATE);
        geometry.SetBoundCVCoeffs(config, UPDATE);
        geometry.UpdateP1FluxCoefficients(config);
      };
      moveRotating(0.5 - 2 * step);
      geometry.nodes->SetVolume_n();
      geometry.nodes->SetCoord_n();
      moveRotating(0.5 - step);
      geometry.nodes->SetVolume_nM1();
      geometry.nodes->SetVolume_n();
      geometry.nodes->SetCoord_n1();
      geometry.nodes->SetCoord_n();
      moveRotating(0.5);
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        const auto* x = geometry.nodes->GetCoord(iPoint);
        const auto* x_n = geometry.nodes->GetCoord_n(iPoint);
        const auto* x_n1 = geometry.nodes->GetCoord_n1(iPoint);
        for (auto iDim = 0u; iDim < nDim; ++iDim) {
          const su2double vel = (order == 1) ? (x[iDim] - x_n[iDim]) / dt
                                             : (1.5 * x[iDim] - 2.0 * x_n[iDim] + 0.5 * x_n1[iDim]) / dt;
          geometry.nodes->SetGridVel(iPoint, iDim, vel);
        }
      }
      geometry.UpdateSweptFluxP1(config);
      su2activevector G;
      geometry.SetGridFluxP1(config, G);

      /*--- (a) G = D_t V on both duals; (b) the nodal remainder is the sum of kappa_f of the boundary faces. ---*/
      std::vector<su2double> kappaSum(geometry.GetnPoint(), 0.0);
      for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
        if (config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
        for (auto iElem = 0ul; iElem < geometry.GetnElem_Bound(iMarker); ++iElem) {
          const auto* face = geometry.bound[iMarker][iElem];
          unsigned long points[3] = {};
          for (unsigned short k = 0; k < face->GetnNodes(); ++k) points[k] = face->GetNode(k);
          const su2double kappa = geometry.BoundaryFaceKappa(config, face->GetnNodes(), points, face->getNormal());
          for (unsigned short k = 0; k < face->GetnNodes(); ++k) kappaSum[points[k]] += kappa;
        }
      }
      su2double gclError = 0.0, kappaError = 0.0, scale = 0.0, sigmaMax = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        const auto V = geometry.nodes->GetVolume(iPoint);
        const auto V_n = geometry.nodes->GetVolume_n(iPoint);
        const auto V_n1 = geometry.nodes->GetVolume_nM1(iPoint);
        const su2double dVdt = (order == 1) ? (V - V_n) / dt : (1.5 * V - 2.0 * V_n + 0.5 * V_n1) / dt;
        gclError = std::max(gclError, fabs(G[iPoint] - dVdt));
        scale = std::max(scale, fabs(dVdt));
        const su2double sigma = geometry.edges->GetBoundSwept()[iPoint];
        kappaError = std::max(kappaError, fabs(sigma - kappaSum[iPoint]));
        sigmaMax = std::max(sigmaMax, fabs(sigma));
      }
      CHECK(GlobalMax(gclError) < 1e-10 * GlobalMax(scale));
      CHECK(GlobalMax(kappaError) < 1e-10 * GlobalMax(scale));
      CHECK(GlobalMax(sigmaMax) > 1e-6 * GlobalMax(scale));  /*--- The remainder is not trivially zero. ---*/

      /*--- Residual of the entropy conservative central part, the grid term -ubar^EC g_ik of centered.hpp and closure
       * C-ALE at all boundary faces (walls or far field), without the E part (its production is the P_E of the blend).
       * (c) Walls: -sum_i w_i.(R_i + b_i) - sum_i rho_i G_i = 0 (Theorem A10: all grid terms telescope).
       * (d) Far field at the uniform state: R_i + b_i + U G_i = 0 (free stream with the dual time source U G). ---*/
      for (int farField = 0; farField < 2; ++farField) {
        std::vector<ale::State> state(geometry.GetnPoint());
        const auto uniform = GlobalState(12345, nDim);
        for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
          state[iPoint] = farField ? uniform : GlobalState(geometry.nodes->GetGlobalIndex(iPoint), nDim);
        }
        std::vector<std::array<su2double, 5>> R(geometry.GetnPoint(), std::array<su2double, 5>{});

        for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
          const auto iPoint = geometry.edges->GetNode(iEdge, 0), kPoint = geometry.edges->GetNode(iEdge, 1);
          const su2double* normal = mesh.form ? geometry.edges->GetFormNormal()[iEdge] : geometry.edges->GetNormal(iEdge);
          const su2double zero[3] = {0.0, 0.0, 0.0};
          const su2double* formE = mesh.form ? geometry.edges->GetFormE()[iEdge] : zero;
          const auto* v_i = geometry.nodes->GetGridVel(iPoint);
          const auto* v_k = geometry.nodes->GetGridVel(kPoint);
          su2double gridFlux = geometry.edges->GetFormSwept()[iEdge];
          for (auto iDim = 0u; iDim < nDim; ++iDim)
            gridFlux += 0.5 * (v_i[iDim] + v_k[iDim]) * normal[iDim] + (v_k[iDim] - v_i[iDim]) * formE[iDim];
          su2double flux[5];
          ale::AleFlux(nDim, kGamma, state[iPoint], state[kPoint], normal, gridFlux, flux);
          for (unsigned short v = 0; v < nVar; ++v) {
            R[iPoint][v] += flux[v];
            R[kPoint][v] -= flux[v];
          }
        }

        const auto inf = uniform;
        for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
          if (config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
          for (auto iElem = 0ul; iElem < geometry.GetnElem_Bound(iMarker); ++iElem) {
            const auto* face = geometry.bound[iMarker][iElem];
            const auto nFaceNodes = face->GetnNodes();
            unsigned long points[3] = {};
            ale::State faceState[3];
            su2double faceVel[3][3] = {}, faceRes[3][5];
            for (unsigned short k = 0; k < nFaceNodes; ++k) {
              points[k] = face->GetNode(k);
              faceState[k] = state[points[k]];
              for (auto iDim = 0u; iDim < nDim; ++iDim) faceVel[k][iDim] = geometry.nodes->GetGridVel(points[k])[iDim];
            }
            const su2double kappa = geometry.BoundaryFaceKappa(config, nFaceNodes, points, face->getNormal());
            ale::FaceResidual(nDim, nFaceNodes, kGamma, farField ? &inf : nullptr, face->getNormal(), faceState, faceVel,
                              kappa, faceRes);
            for (unsigned short k = 0; k < nFaceNodes; ++k)
              for (unsigned short v = 0; v < nVar; ++v) R[points[k]][v] += faceRes[k][v];
          }
        }

        su2double rate = 0.0, rateScale = 0.0, freeStream = 0.0, freeScale = 0.0;
        for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
          su2double w[5], U[5];
          ale::EntropyVariables(nDim, kGamma, state[iPoint], w);
          ale::Conservative(nDim, kGamma, state[iPoint], U);
          rate -= state[iPoint].rho * G[iPoint];
          rateScale += fabs(state[iPoint].rho * G[iPoint]);
          for (unsigned short v = 0; v < nVar; ++v) {
            rate -= w[v] * R[iPoint][v];
            rateScale += fabs(w[v] * R[iPoint][v]);
            freeStream = std::max(freeStream, fabs(R[iPoint][v] + U[v] * G[iPoint]));
            freeScale = std::max(freeScale, fabs(U[v] * G[iPoint]) + fabs(R[iPoint][v]));
          }
        }
        if (farField) {
          CHECK(GlobalMax(freeStream) < 1e-10 * GlobalMax(freeScale));
        } else {
          CHECK(fabs(GlobalSum(rate)) < 1e-8 * GlobalSum(rateScale));
        }
      }
    }
  }
}

/*--- EDGE_FORM_P1_MIXED (P1_MIXED.md): split averages of quadrilaterals, hexahedra, prisms and pyramids. ---*/

namespace {

/*!
 * \brief Write a conforming mixed mesh. 2D: quadrilaterals and triangle pairs in a checkerboard. 3D (n >= 3): columns
 *        of hexahedra ((i+j) even) and of prism pairs below z = (n-2)/n, a transition layer of pyramids with 4
 *        tetrahedra on the hexahedra and of Kuhn cells on the prisms, Kuhn tetrahedra on top. So every cell type and
 *        every interface (hex-prism quads, hex-pyramid quads, prism-tet and pyramid-tet triangles) occurs. Interior
 *        nodes are jittered, the z scale stretches the cells. Markers: bottom (quads and triangles), rest.
 */
void WriteMixedMesh(const std::string& name, int nDim, unsigned long n, double jitter, double stretch,
                    bool es4WallCut = false) {
  if (SU2_MPI::GetRank() != MASTER_NODE) return;

  std::mt19937 gen(2718);
  std::uniform_real_distribution<double> rnd(-0.5, 0.5);
  std::ofstream f(name);
  f.precision(17);
  std::ostringstream elems, points, bottom, rest;
  unsigned long nElem = 0, nBottom = 0, nRest = 0;

  if (nDim == 2) {
    auto id = [&](unsigned long i, unsigned long j) {
      const auto raw = i * (n + 1) + j;
      // On the ES4 wall fixture (3,1) stays owned by rank 0 and its target (3,2) has sensor-zero chi on rank 1.
      if (es4WallCut && raw == 26) return 34ul;
      if (es4WallCut && raw == 34) return 26ul;
      return raw;
    };
    for (auto i = 0ul; i < n; ++i) {
      for (auto j = 0ul; j < n; ++j) {
        const unsigned long q[] = {id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)};
        if ((i + j) % 2 == 0) {
          elems << "9 " << q[0] << " " << q[1] << " " << q[2] << " " << q[3] << "\n";
          ++nElem;
        } else {
          elems << "5 " << q[0] << " " << q[1] << " " << q[2] << "\n5 " << q[0] << " " << q[2] << " " << q[3] << "\n";
          nElem += 2;
        }
      }
    }
    std::vector<std::array<double, 2>> coordinates((n + 1) * (n + 1));
    for (auto i = 0ul; i <= n; ++i) {
      for (auto j = 0ul; j <= n; ++j) {
        const bool inner = (i > 0) && (j > 0) && (i < n) && (j < n);
        coordinates[id(i, j)] = {{(i + (inner ? jitter * rnd(gen) : 0.0)) / n,
                                  (j + (inner ? jitter * rnd(gen) : 0.0)) / n * stretch}};
      }
    }
    for (const auto& xy : coordinates) points << xy[0] << " " << xy[1] << "\n";
    f << "NDIME= 2\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << (n + 1) * (n + 1) << "\n" << points.str();
    f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i, 0) << " " << id(i + 1, 0) << "\n";
    f << "MARKER_TAG= rest\nMARKER_ELEMS= " << 3 * n << "\n";
    for (auto i = 0ul; i < n; ++i) f << "3 " << id(i + 1, n) << " " << id(i, n) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(0, j + 1) << " " << id(0, j) << "\n";
    for (auto j = 0ul; j < n; ++j) f << "3 " << id(n, j) << " " << id(n, j + 1) << "\n";
    return;
  }

  static const int kuhn[6][4] = {{0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}, {0, 5, 1, 6}};
  for (auto i = 0ul; i < n; ++i) {
    for (auto j = 0ul; j < n; ++j) {
      const bool hexColumn = ((i + j) % 2 == 0);
      for (auto k = 0ul; k < n; ++k) {
        const unsigned long h[] = {Lattice(i, j, k, n),             Lattice(i + 1, j, k, n),
                                   Lattice(i + 1, j + 1, k, n),     Lattice(i, j + 1, k, n),
                                   Lattice(i, j, k + 1, n),         Lattice(i + 1, j, k + 1, n),
                                   Lattice(i + 1, j + 1, k + 1, n), Lattice(i, j + 1, k + 1, n)};
        auto tets = [&](int first) {
          for (int t = first; t < 6; ++t) {
            elems << "10 " << h[kuhn[t][0]] << " " << h[kuhn[t][1]] << " " << h[kuhn[t][2]] << " " << h[kuhn[t][3]] << "\n";
            ++nElem;
          }
        };
        if (k + 2 < n) {
          if (hexColumn) {
            elems << "12";
            for (const auto node : h) elems << " " << node;
            elems << "\n";
            ++nElem;
          } else {
            elems << "13 " << h[0] << " " << h[1] << " " << h[2] << " " << h[4] << " " << h[5] << " " << h[6] << "\n";
            elems << "13 " << h[0] << " " << h[2] << " " << h[3] << " " << h[4] << " " << h[6] << " " << h[7] << "\n";
            nElem += 2;
          }
        } else if ((k + 2 == n) && hexColumn) {
          /*--- The Kuhn tets 0-1-2-6 and 0-2-3-6 merged into the pyramid on the quad face below. ---*/
          elems << "14 " << h[0] << " " << h[1] << " " << h[2] << " " << h[3] << " " << h[6] << "\n";
          ++nElem;
          tets(2);
        } else {
          tets(0);
        }
      }
    }
  }
  for (auto i = 0ul; i <= n; ++i) {
    for (auto j = 0ul; j <= n; ++j) {
      for (auto k = 0ul; k <= n; ++k) {
        const bool inner = (i > 0) && (j > 0) && (k > 0) && (i < n) && (j < n) && (k < n);
        points << (i + (inner ? jitter * rnd(gen) : 0.0)) / n << " " << (j + (inner ? jitter * rnd(gen) : 0.0)) / n << " "
               << (k + (inner ? jitter * rnd(gen) : 0.0)) / n * stretch << "\n";
      }
    }
  }

  /*--- Triangles follow the diagonal of the Kuhn split (or of the prism pair at the bottom). ---*/
  auto quad = [&](std::ostringstream& os, unsigned long& count, bool tris, unsigned long a, unsigned long b,
                  unsigned long c, unsigned long d) {
    if (tris) {
      os << "5 " << a << " " << b << " " << c << "\n5 " << a << " " << c << " " << d << "\n";
      count += 2;
    } else {
      os << "9 " << a << " " << b << " " << c << " " << d << "\n";
      ++count;
    }
  };
  for (auto u = 0ul; u < n; ++u) {
    for (auto v = 0ul; v < n; ++v) {
      const bool side = (v + 2 >= n);
      quad(bottom, nBottom, (u + v) % 2 == 1, Lattice(u, v, 0, n), Lattice(u, v + 1, 0, n), Lattice(u + 1, v + 1, 0, n),
           Lattice(u + 1, v, 0, n));
      quad(rest, nRest, true, Lattice(u, v, n, n), Lattice(u + 1, v, n, n), Lattice(u + 1, v + 1, n, n), Lattice(u, v + 1, n, n));
      quad(rest, nRest, side, Lattice(u, 0, v, n), Lattice(u + 1, 0, v, n), Lattice(u + 1, 0, v + 1, n), Lattice(u, 0, v + 1, n));
      quad(rest, nRest, side, Lattice(u, n, v, n), Lattice(u, n, v + 1, n), Lattice(u + 1, n, v + 1, n), Lattice(u + 1, n, v, n));
      quad(rest, nRest, side, Lattice(0, u, v, n), Lattice(0, u, v + 1, n), Lattice(0, u + 1, v + 1, n), Lattice(0, u + 1, v, n));
      quad(rest, nRest, side, Lattice(n, u, v, n), Lattice(n, u + 1, v, n), Lattice(n, u + 1, v + 1, n), Lattice(n, u, v + 1, n));
    }
  }
  f << "NDIME= 3\nNELEM= " << nElem << "\n" << elems.str() << "NPOIN= " << (n + 1) * (n + 1) * (n + 1) << "\n" << points.str();
  f << "NMARK= 2\nMARKER_TAG= bottom\nMARKER_ELEMS= " << nBottom << "\n" << bottom.str();
  f << "MARKER_TAG= rest\nMARKER_ELEMS= " << nRest << "\n" << rest.str();
}

const std::string MixedOptions =
    "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\nEDGE_FORM_P1_MIXED= YES\nBC_WEAK_P1= YES\n";

/*--- A single cell of a VTK type with local node IDs, and its reference coordinates. ---*/
std::unique_ptr<CPrimalGrid> MakeCell(int vtk) {
  if (vtk == HEXAHEDRON) return std::unique_ptr<CPrimalGrid>(new CHexahedron(0, 1, 2, 3, 4, 5, 6, 7));
  if (vtk == PRISM) return std::unique_ptr<CPrimalGrid>(new CPrism(0, 1, 2, 3, 4, 5));
  if (vtk == PYRAMID) return std::unique_ptr<CPrimalGrid>(new CPyramid(0, 1, 2, 3, 4));
  return std::unique_ptr<CPrimalGrid>(new CQuadrilateral(0, 1, 2, 3));
}

/*--- Reference cell, then a non-affine perturbation, a stretch of the last axis and a rotation. ---*/
std::vector<std::array<su2double, 3>> CellCoords(std::mt19937& gen, int vtk, double perturbation, double stretch) {
  std::vector<std::array<su2double, 3>> x;
  if (vtk == HEXAHEDRON) x = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
  else if (vtk == PRISM) x = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}};
  else if (vtk == PYRAMID) x = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0.5, 0.5, 0.6}};
  else x = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
  const int nDim = (vtk == QUADRILATERAL) ? 2 : 3;
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const double a = 0.7, b = 0.4;
  for (auto& p : x) {
    for (int i = 0; i < nDim; ++i) p[i] += perturbation * u(gen);
    p[nDim - 1] *= stretch;
    const su2double x0 = p[0], x1 = p[1];
    p[0] = cos(a) * x0 - sin(a) * x1;
    p[1] = sin(a) * x0 + cos(a) * x1;
    if (nDim == 3) {
      const su2double y = p[1], z = p[2];
      p[1] = cos(b) * y - sin(b) * z;
      p[2] = sin(b) * y + cos(b) * z;
    }
  }
  return x;
}

/*--- The kept (neighbour-fan) pulling splits of a cell type, each as a list of weight-1 sub-simplices. ---*/
std::vector<std::vector<P1Mixed::Simplex>> KeptSplits(CPhysicalGeometry& geometry, const CPrimalGrid& cell, int nDim) {
  std::vector<std::vector<P1Mixed::Simplex>> splits;
  for (const auto& pattern : geometry.GetSplitPatterns(&cell)) {
    if (!P1Mixed::NeighbourFan(cell, nDim, pattern.simplices)) continue;
    std::vector<P1Mixed::Simplex> split;
    for (const auto& t : pattern.simplices) {
      P1Mixed::Simplex entry;
      entry.nodes = t;
      entry.weight = 1.0;
      split.push_back(entry);
    }
    splits.push_back(split);
  }
  return splits;
}

/*--- Sorted node tuple of a sub-simplex. ---*/
std::array<unsigned short, 4> SimplexKey(const P1Mixed::Simplex& t, int nDim) {
  std::array<unsigned short, 4> key = {{0, 0, 0, 0}};
  for (int a = 0; a <= nDim; ++a) key[a] = t.nodes[a];
  std::sort(key.begin(), key.begin() + nDim + 1);
  return key;
}

/*--- Sizes (oriented like the cell) and gradients of the sub-simplices of a list on coordinates x. ---*/
struct SubSimplices {
  std::vector<su2double> size;
  std::vector<std::array<std::array<su2double, 3>, 4>> grad;
  SubSimplices(int nDim, const std::vector<P1Mixed::Simplex>& list, const std::vector<std::array<su2double, 3>>& x) {
    su2double total = 0.0;
    for (const auto& t : list) {
      const su2double* X[4] = {nullptr, nullptr, nullptr, nullptr};
      for (int a = 0; a <= nDim; ++a) X[a] = x[t.nodes[a]].data();
      su2double g[4][3] = {};
      size.push_back(P1Simplex::ShapeGradients(nDim, X, g));
      std::array<std::array<su2double, 3>, 4> G;
      for (int a = 0; a < 4; ++a)
        for (int i = 0; i < 3; ++i) G[a][i] = g[a][i];
      grad.push_back(G);
      total += t.weight * size.back();
    }
    for (auto& s : size) s *= (total < 0.0) ? -1.0 : 1.0;
  }
};

using PairMap = std::map<std::pair<int, int>, std::array<su2double, 3>>;

/*--- n_ik (from i to k, i < k) of the M0 operator of a list: sum_t omega_t m_t (g_k - g_i), and the masses. With
 * delta != nullptr, the E part sum_t omega_t (delta_i g_k + delta_k g_i)/2 of the weights W = m_t + delta instead. ---*/
PairMap MixedPairs(int nDim, const std::vector<P1Mixed::Simplex>& list, const std::vector<std::array<su2double, 3>>& x,
                   std::vector<su2double>* mass = nullptr,
                   const std::map<std::array<unsigned short, 4>, std::array<su2double, 4>>* delta = nullptr) {
  SubSimplices sub(nDim, list, x);
  PairMap pairs;
  for (size_t t = 0; t < list.size(); ++t) {
    const su2double m = sub.size[t] / (nDim + 1);
    const std::array<su2double, 4>* d = delta ? &delta->at(SimplexKey(list[t], nDim)) : nullptr;
    for (int a = 0; a <= nDim; ++a) {
      if (mass) (*mass)[list[t].nodes[a]] += list[t].weight * m;
      for (int b = a + 1; b <= nDim; ++b) {
        int i = list[t].nodes[a], k = list[t].nodes[b], ia = a, kb = b;
        if (i > k) {
          std::swap(i, k);
          std::swap(ia, kb);
        }
        auto& n = pairs[{i, k}];
        for (int j = 0; j < nDim; ++j) {
          if (d) {
            /*--- delta of each node is stored in the sorted order of the key. ---*/
            const auto key = SimplexKey(list[t], nDim);
            su2double di = 0.0, dk = 0.0;
            for (int c = 0; c <= nDim; ++c) {
              if (key[c] == i) di = (*d)[c];
              if (key[c] == k) dk = (*d)[c];
            }
            n[j] += list[t].weight * 0.5 * (di * sub.grad[t][kb][j] + dk * sub.grad[t][ia][j]);
          } else {
            n[j] += list[t].weight * m * (sub.grad[t][kb][j] - sub.grad[t][ia][j]);
          }
        }
      }
    }
  }
  return pairs;
}

/*--- Lemma 3 speed of a pair piece E and the production / dissipation terms of the pair. ---*/
void PairEntropy(int nDim, const ale::State& Si, const ale::State& Sk, const su2double* E, su2double& production,
                 su2double& dissipation) {
  su2double Fi[5], Fk[5], wi[5], wk[5], Ui[5], Uk[5];
  AleFluxN(nDim, Si, E, Fi);
  AleFluxN(nDim, Sk, E, Fk);
  ale::EntropyVariables(nDim, kGamma, Si, wi);
  ale::EntropyVariables(nDim, kGamma, Sk, wk);
  ale::Conservative(nDim, kGamma, Si, Ui);
  ale::Conservative(nDim, kGamma, Sk, Uk);
  su2double area = 0.0, ui = 0.0, uk = 0.0;
  for (int j = 0; j < nDim; ++j) {
    area += E[j] * E[j];
    ui += Si.vel[j] * E[j];
    uk += Sk.vel[j] * E[j];
  }
  area = sqrt(area);
  const su2double c = sqrt(kGamma * std::max(Si.p / Si.rho, Sk.p / Sk.rho));
  const su2double lam = std::max(su2double(0.0), std::max(ui, uk) + c * area);
  production = 0.0;
  dissipation = 0.0;
  for (int v = 0; v < nDim + 2; ++v) {
    production += (wk[v] - wi[v]) * (Fk[v] - Fi[v]);
    dissipation += lam * (wk[v] - wi[v]) * (Uk[v] - Ui[v]);
  }
}

constexpr int MixedTypes[4] = {HEXAHEDRON, PRISM, PYRAMID, QUADRILATERAL};

}  // namespace

TEST_CASE("EDGE_FORM_P1_MIXED: split averages per cell type, face balance, symmetry, linear exactness", "[P1Flux]") {
  std::mt19937 gen(1357);
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_mixed_cells_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 8 : 4, 0.0, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);

    for (const int vtk : MixedTypes) {
      if ((vtk == QUADRILATERAL) != (nDim == 2)) continue;
      const auto cell = MakeCell(vtk);
      const auto& list = geometry.SetMixedSimplices(cell.get());
      INFO("VTK type " << vtk);

      /*--- Sizes and weights (P1_MIXED.md, 8.1). ---*/
      const size_t expected = (vtk == HEXAHEDRON) ? 24 : (vtk == PRISM) ? 12 : 4;
      CHECK(list.size() == expected);
      su2double sumWeight = 0.0;
      for (const auto& t : list) {
        sumWeight += t.weight;
        if (vtk == PRISM) CHECK(((fabs(t.weight - 1.0 / 6.0) < 1e-14) || (fabs(t.weight - 1.0 / 3.0) < 1e-14)));
        else CHECK(fabs(t.weight - ((vtk == HEXAHEDRON) ? 0.25 : 0.5)) < 1e-14);
      }
      const auto splits = KeptSplits(geometry, *cell, nDim);
      CHECK(splits.size() == ((vtk == HEXAHEDRON) ? 8u : (vtk == PRISM) ? 12u : (vtk == PYRAMID) ? 6u : 4u));
      CHECK(fabs(sumWeight - splits[0].size()) < 1e-12);

      /*--- Face condition (Lemma X2): each sub-triangle of a quad face has weight 1/2, every other face weight 1. ---*/
      auto faceWeight = [&](const std::vector<unsigned short>& face) {
        su2double w = 0.0;
        for (const auto& t : list) {
          size_t found = 0;
          for (const auto node : face)
            for (int a = 0; a <= nDim; ++a) found += (t.nodes[a] == node);
          if (found == face.size()) w += t.weight;
        }
        return w;
      };
      for (unsigned short iFace = 0; iFace < cell->GetnFaces(); ++iFace) {
        const auto nFaceNodes = (nDim == 2) ? 2 : cell->GetnNodesFace(iFace);
        std::vector<unsigned short> face;
        for (unsigned short k = 0; k < nFaceNodes; ++k) face.push_back(cell->GetFaces(iFace, k));
        if (nFaceNodes == 4) {
          for (const auto& tri : P1Mixed::QuadTriangles) {
            CHECK(fabs(faceWeight({face[tri[0]], face[tri[1]], face[tri[2]]}) - 0.5) < 1e-14);
          }
        } else {
          CHECK(fabs(faceWeight(face) - 1.0) < 1e-14);
        }
      }

      /*--- Node-ID independence: the list is invariant under the symmetries of the reference cell. ---*/
      std::vector<std::vector<unsigned short>> maps;
      if (vtk == HEXAHEDRON) maps = {{1, 2, 3, 0, 5, 6, 7, 4}, {4, 5, 6, 7, 0, 1, 2, 3}, {3, 2, 6, 7, 0, 1, 5, 4}};
      if (vtk == PRISM) maps = {{1, 2, 0, 4, 5, 3}, {3, 4, 5, 0, 1, 2}, {0, 2, 1, 3, 5, 4}};
      if (vtk == PYRAMID) maps = {{1, 2, 3, 0, 4}, {0, 3, 2, 1, 4}};
      if (vtk == QUADRILATERAL) maps = {{1, 2, 3, 0}, {0, 3, 2, 1}};
      std::map<std::array<unsigned short, 4>, su2double> weights;
      for (const auto& t : list) weights[SimplexKey(t, nDim)] = t.weight;
      for (const auto& map : maps) {
        for (const auto& t : list) {
          P1Mixed::Simplex image = t;
          for (int a = 0; a <= nDim; ++a) image.nodes[a] = map[t.nodes[a]];
          const auto found = weights.find(SimplexKey(image, nDim));
          REQUIRE(found != weights.end());
          CHECK(fabs(found->second - t.weight) < 1e-14);
        }
      }

      /*--- Single cells (affine, stretched, non-affine), Lemma X1: sum_t omega_t |t| is the mean volume of the kept
       * splits; c_ik = sum_t omega_t m_t g^t_k (rows i of t) is linearly exact, sum_k c_ik (x) x_k = H_i I, with
       * zero row sums; n = c - c^T has sum_k n_ik = -beta_i with sum_i beta_i = 0 (closed cell). ---*/
      for (int draw = 0; draw < 20; ++draw) {
        const auto x = CellCoords(gen, vtk, (draw < 4) ? 0.0 : 0.12, (draw % 2) ? 1e-3 : 1.0);
        const auto nv = x.size();
        SubSimplices sub(nDim, list, x);
        std::vector<su2double> mass(nv, 0.0);
        std::vector<std::array<su2double, 3>> c(nv * nv, {0.0, 0.0, 0.0});
        for (size_t t = 0; t < list.size(); ++t) {
          CHECK(sub.size[t] > 0.0);
          const su2double m = sub.size[t] / (nDim + 1);
          for (int a = 0; a <= nDim; ++a) {
            mass[list[t].nodes[a]] += list[t].weight * m;
            for (int b = 0; b <= nDim; ++b)
              for (int j = 0; j < nDim; ++j) c[list[t].nodes[a] * nv + list[t].nodes[b]][j] += list[t].weight * m * sub.grad[t][b][j];
          }
        }
        su2double volume = 0.0, splitVolume = 0.0;
        for (const auto value : mass) volume += value;
        for (const auto& split : splits) {
          SubSimplices subSplit(nDim, split, x);
          for (const auto s : subSplit.size) splitVolume += s / splits.size();
        }
        CHECK(fabs(volume - splitVolume) < 1e-12 * fabs(volume));

        su2double exactness = 0.0, rowSum = 0.0, gradScale = 0.0;
        for (size_t i = 0; i < nv; ++i) {
          for (int p = 0; p < nDim; ++p) {
            su2double sum = 0.0;
            for (size_t k = 0; k < nv; ++k) {
              sum += c[i * nv + k][p];
              gradScale = std::max(gradScale, fabs(c[i * nv + k][p]));
            }
            rowSum = std::max(rowSum, fabs(sum));
            for (int q = 0; q < nDim; ++q) {
              su2double cx = 0.0;
              for (size_t k = 0; k < nv; ++k) cx += c[i * nv + k][p] * x[k][q];
              exactness = std::max(exactness, fabs(cx - ((p == q) ? mass[i] : 0.0)) / volume);
            }
          }
        }
        CHECK(exactness < 1e-11);
        CHECK(rowSum < 1e-12 * gradScale);

        const auto pairs = MixedPairs(nDim, list, x);
        std::vector<std::array<su2double, 3>> beta(nv, {0.0, 0.0, 0.0});
        su2double maxBeta = 0.0, sumBeta[3] = {0.0, 0.0, 0.0};
        for (const auto& pair : pairs) {
          for (int j = 0; j < nDim; ++j) {
            beta[pair.first.first][j] -= pair.second[j];
            beta[pair.first.second][j] += pair.second[j];
            /*--- n_ik = c_ik - c_ki from the operator above. ---*/
            const auto i = pair.first.first, k = pair.first.second;
            CHECK(fabs(pair.second[j] - (c[i * nv + k][j] - c[k * nv + i][j])) < 1e-12 * gradScale);
          }
        }
        for (const auto& b : beta) {
          for (int j = 0; j < nDim; ++j) {
            sumBeta[j] += b[j];
            maxBeta = std::max(maxBeta, fabs(b[j]));
          }
        }
        for (int j = 0; j < nDim; ++j) CHECK(fabs(sumBeta[j]) < 1e-13 * maxBeta);
      }
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED on a mixed mesh: linear exactness with the form mass, closure on quad faces", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    for (double stretch : {1.0, 1e-3}) {
      const std::string mesh = "p1_mixed_mesh_" + std::to_string(nDim) + "d.su2";
      WriteMixedMesh(mesh, nDim, (nDim == 2) ? 10 : 5, 0.3, stretch);
      MeshCase test(mesh, MixedOptions);
      auto& geometry = *test.geometry;
      geometry.SetEdgeFormP1(true);
      const auto& mass = geometry.edges->GetFormMass();
      INFO("nDim " << nDim << " stretch " << stretch);

      /*--- The masses H_i fill the box (sum over the split averages, faces shared consistently). ---*/
      su2double localVolume = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) localVolume += mass[iPoint];
      CHECK(fabs(GlobalSum(localVolume) - stretch) < 1e-10 * stretch);

      /*--- A linear flux is exact at interior nodes, R_i = H_i div F (true edges and diagonals), and at every node
       * with the boundary closure (quad faces with both diagonals at 1/2). E = 0 on the non-simplex cells. ---*/
      LinearFlux flux;
      const auto div = flux.Div(nDim);
      auto R = SplitSum(geometry, flux, false);
      su2double interior = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
        interior = std::max(interior, fabs(R[iPoint] / mass[iPoint] - div) / fabs(div));
      }
      for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
        if (test.config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
        for (auto iDim = 0; iDim < nDim; ++iDim) {
          su2activematrix face(geometry.GetnVertex(iMarker), nDim);
          face = su2double(0.0);
          auto field = [&](unsigned long iPoint) { return flux.Eval(geometry, iPoint, iDim); };
          BoundaryClosure::AddMarkerFlux(geometry, iMarker, field, face);
          for (auto iVertex = 0ul; iVertex < geometry.GetnVertex(iMarker); ++iVertex) {
            R[geometry.vertex[iMarker][iVertex]->GetNode()] += face(iVertex, iDim);
          }
        }
      }
      su2double all = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        all = std::max(all, fabs(R[iPoint] / mass[iPoint] - div) / fabs(div));
      }
      CHECK(GlobalMax(interior) < 1e-9);
      CHECK(GlobalMax(all) < 1e-9);

      /*--- The diagonals carry no E part (M0) and exist on every mesh with non-simplex cells. ---*/
      su2double maxE = 0.0;
      for (auto iSplit = 0ul; iSplit < geometry.edges->GetSplitNodes().size(); ++iSplit)
        for (auto iDim = 0; iDim < nDim; ++iDim) maxE = std::max(maxE, fabs(geometry.edges->GetSplitE()(iSplit, iDim)));
      CHECK(maxE == 0.0);
      CHECK(GlobalSum(geometry.edges->GetSplitNodes().size()) > 0.0);
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED: moved viscous test vectors of tetrahedra next to prisms and pyramids", "[P1Flux]") {
  /*--- P1_MIXED.md 5.3: Y_T with xi_o = 0 on the faces a tetrahedron shares with a prism or a pyramid. Then the
   * assembled test vectors, (|T| I + Y_T^T) g_a on the tetrahedra and omega_t |t| g_a on the sub-simplices of the
   * split averages, sum to zero at interior nodes (constant fluxes are exact, MV1(e)). ---*/
  for (double stretch : {1.0, 1e-3}) {
    const std::string mesh = "p1_mixed_moved_3d.su2";
    WriteMixedMesh(mesh, 3, 5, 0.3, stretch);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    geometry.SetEdgeFormBlend(true, true);
    const auto& blendY = geometry.edges->GetBlendY();

    std::vector<std::array<su2double, 3>> S(geometry.GetnPoint(), {0.0, 0.0, 0.0});
    su2double scale = 0.0, maxY = 0.0;
    for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
      const auto* element = geometry.elem[iElem];
      const auto nNodes = element->GetnNodes();
      if (nNodes == 4) {
        su2double x[4][3], grad[4][3];
        for (int a = 0; a < 4; ++a)
          for (int i = 0; i < 3; ++i) x[a][i] = geometry.nodes->GetCoord(element->GetNode(a), i);
        const su2double size = fabs(P1Simplex::ShapeGradients(3, x, grad));
        for (int k = 0; k < 9; ++k) maxY = std::max(maxY, fabs(blendY(iElem, k)) / size);
        for (int a = 0; a < 4; ++a) {
          for (int j = 0; j < 3; ++j) {
            su2double nu = size * grad[a][j];
            for (int i = 0; i < 3; ++i) nu += blendY(iElem, 3 * i + j) * grad[a][i];
            S[element->GetNode(a)][j] += nu;
            scale = std::max(scale, fabs(size * grad[a][j]));
          }
        }
        continue;
      }
      for (const auto& t : geometry.GetMixedSimplices(element->GetVTK_Type())) {
        su2double x[4][3], grad[4][3];
        for (int a = 0; a < 4; ++a)
          for (int i = 0; i < 3; ++i) x[a][i] = geometry.nodes->GetCoord(element->GetNode(t.nodes[a]), i);
        const su2double size = fabs(P1Simplex::ShapeGradients(3, x, grad));
        for (int a = 0; a < 4; ++a)
          for (int j = 0; j < 3; ++j) S[element->GetNode(t.nodes[a])][j] += t.weight * size * grad[a][j];
      }
    }
    su2double local = 0.0;
    for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
      if (geometry.nodes->GetPhysicalBoundary(iPoint)) continue;
      for (int j = 0; j < 3; ++j) local = std::max(local, fabs(S[iPoint][j]));
    }
    INFO("stretch " << stretch);
    CHECK(GlobalMax(local) < 1e-10 * GlobalMax(scale));
    CHECK(GlobalMax(maxY) > 1e-3);
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED: central part and entropy production of the average are the means of the splits", "[P1Flux]") {
  /*--- Theorem X4: Ismail-Roe is linear in its normal, the E production is linear in E, so on one cell the averaged
   * operator gives the weighted mean of the split residuals and productions, for any W (here random delta). ---*/
  std::mt19937 gen(9753);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_mixed_x4_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 4 : 3, 0.0, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
    for (const int vtk : MixedTypes) {
      if ((vtk == QUADRILATERAL) != (nDim == 2)) continue;
      const auto cell = MakeCell(vtk);
      const auto& list = geometry.SetMixedSimplices(cell.get());
      const auto splits = KeptSplits(geometry, *cell, nDim);
      INFO("VTK type " << vtk);
      for (int draw = 0; draw < 40; ++draw) {
        const auto x = CellCoords(gen, vtk, 0.12, (draw % 2) ? 1e-2 : 1.0);
        std::vector<ale::State> state(x.size());
        for (auto& S : state) S = RandomAleState(gen, nDim);

        /*--- Random W = m_t + delta per distinct sub-simplex, sum_a delta_a = 0. ---*/
        std::map<std::array<unsigned short, 4>, std::array<su2double, 4>> delta;
        SubSimplices sub(nDim, list, x);
        for (size_t t = 0; t < list.size(); ++t) {
          std::array<su2double, 4> d = {0.0, 0.0, 0.0, 0.0};
          su2double mean = 0.0;
          for (int a = 0; a <= nDim; ++a) {
            d[a] = 0.3 * u(gen) * sub.size[t] / (nDim + 1);
            mean += d[a] / (nDim + 1);
          }
          for (int a = 0; a <= nDim; ++a) d[a] -= mean;
          delta[SimplexKey(list[t], nDim)] = d;
        }

        auto residual = [&](const PairMap& pairs, std::vector<std::array<su2double, 5>>& R) {
          for (const auto& pair : pairs) {
            su2double F[5];
            ale::IsmailRoeFlux(nDim, kGamma, state[pair.first.first], state[pair.first.second], pair.second.data(), F);
            for (int v = 0; v < nDim + 2; ++v) {
              R[pair.first.first][v] += F[v];
              R[pair.first.second][v] -= F[v];
            }
          }
        };
        auto production = [&](const PairMap& pieces) {
          su2double P = 0.0;
          for (const auto& pair : pieces) {
            su2double p = 0.0, d = 0.0;
            PairEntropy(nDim, state[pair.first.first], state[pair.first.second], pair.second.data(), p, d);
            P += p;
          }
          return P;
        };

        std::vector<std::array<su2double, 5>> Ravg(x.size(), {0, 0, 0, 0, 0}), Rmean(x.size(), {0, 0, 0, 0, 0});
        residual(MixedPairs(nDim, list, x), Ravg);
        const su2double Pavg = production(MixedPairs(nDim, list, x, nullptr, &delta));
        su2double Pmean = 0.0, Pscale = 0.0;
        for (const auto& split : splits) {
          std::vector<std::array<su2double, 5>> Rs(x.size(), {0, 0, 0, 0, 0});
          residual(MixedPairs(nDim, split, x), Rs);
          for (size_t i = 0; i < x.size(); ++i)
            for (int v = 0; v < nDim + 2; ++v) Rmean[i][v] += Rs[i][v] / splits.size();
          const su2double Ps = production(MixedPairs(nDim, split, x, nullptr, &delta));
          Pmean += Ps / splits.size();
          Pscale += fabs(Ps) / splits.size();
        }
        su2double err = 0.0, rScale = 0.0;
        for (size_t i = 0; i < x.size(); ++i) {
          for (int v = 0; v < nDim + 2; ++v) {
            err = std::max(err, fabs(Ravg[i][v] - Rmean[i][v]));
            rScale = std::max(rScale, fabs(Rmean[i][v]));
          }
        }
        CHECK(err < 1e-12 * rScale);
        CHECK(fabs(Pavg - Pmean) < 1e-12 * (Pscale + fabs(Pmean)));

        /*--- M0 (delta = 0): no E part, no production. ---*/
        for (auto& entry : delta) entry.second = {0.0, 0.0, 0.0, 0.0};
        CHECK(fabs(production(MixedPairs(nDim, list, x, nullptr, &delta))) == 0.0);
      }
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED: one theta per cell on the averaged pieces", "[P1Flux]") {
  /*--- Theorem X5 for any W: theta_C = P_C^+ / D_C in [0,1], cell production P_C - theta_C D_C = min(P_C, 0); the
   * averaged floor and the positive part are below the means of the split ones. With M0 the code has P_C = 0. ---*/
  std::mt19937 gen(8642);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_mixed_x5_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 4 : 3, 0.0, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
    for (const int vtk : MixedTypes) {
      if ((vtk == QUADRILATERAL) != (nDim == 2)) continue;
      const auto cell = MakeCell(vtk);
      const auto& list = geometry.SetMixedSimplices(cell.get());
      const auto splits = KeptSplits(geometry, *cell, nDim);
      INFO("VTK type " << vtk);
      int nActive = 0;
      for (int draw = 0; draw < 200; ++draw) {
        const auto x = CellCoords(gen, vtk, 0.12, (draw % 2) ? 1e-2 : 1.0);
        std::vector<ale::State> state(x.size());
        for (auto& S : state) S = RandomAleState(gen, nDim, 0.3);
        std::map<std::array<unsigned short, 4>, std::array<su2double, 4>> delta;
        SubSimplices sub(nDim, list, x);
        for (size_t t = 0; t < list.size(); ++t) {
          std::array<su2double, 4> d = {0.0, 0.0, 0.0, 0.0};
          su2double mean = 0.0;
          for (int a = 0; a <= nDim; ++a) {
            d[a] = 0.5 * u(gen) * sub.size[t] / (nDim + 1);
            mean += d[a] / (nDim + 1);
          }
          for (int a = 0; a <= nDim; ++a) d[a] -= mean;
          delta[SimplexKey(list[t], nDim)] = d;
        }
        auto budget = [&](const std::vector<P1Mixed::Simplex>& simplices, su2double& P, su2double& D) {
          P = 0.0;
          D = 0.0;
          for (const auto& pair : MixedPairs(nDim, simplices, x, nullptr, &delta)) {
            su2double p = 0.0, d = 0.0;
            PairEntropy(nDim, state[pair.first.first], state[pair.first.second], pair.second.data(), p, d);
            P += p;
            D += d;
          }
        };
        su2double P = 0.0, D = 0.0, meanD = 0.0, meanPplus = 0.0;
        budget(list, P, D);
        for (const auto& split : splits) {
          su2double Ps = 0.0, Ds = 0.0;
          budget(split, Ps, Ds);
          CHECK(Ps <= Ds * (1.0 + 1e-12));
          meanD += Ds / splits.size();
          meanPplus += std::max(Ps, su2double(0.0)) / splits.size();
        }
        CHECK(P <= D * (1.0 + 1e-12));
        const su2double theta = (P > 0.0 && D > 0.0) ? std::min(P / D, su2double(1.0)) : 0.0;
        nActive += (theta > 0.0);
        CHECK(theta >= 0.0);
        CHECK(theta <= 1.0);
        CHECK(fabs((P - theta * D) - std::min(P, su2double(0.0))) <= 1e-12 * (fabs(P) + D));
        CHECK(D <= meanD * (1.0 + 1e-12));
        CHECK(std::max(P, su2double(0.0)) <= meanPplus * (1.0 + 1e-12) + 1e-14 * D);
      }
      CHECK(nActive > 0);
    }
  }
}

TEST_CASE("EDGE_FORM_ES_BLEND_CV: vertex-star budgets, theta in [0,1], production sum_i min(E_i, 0)", "[P1Flux]") {
  /*--- Theorems CV2, CV2-MV and Lemma CV3 (P1_ES_BLEND_SWITCH.md) with the node logic of CEulerSolver::SetEdgeBlendLambda:
   * the element budgets go to the vertices with s = 1/(d+1), OneBudgetBlend on the star sums, thetabar_T the vertex mean.
   * Jittered structured simplex meshes (2D random diagonals, 3D Kuhn split), random admissible states, Lemma 3 pieces
   * E^T_ab of random delta (any E), so P_T <= D_T. Viscous parts synthetic: none (Euler), Y = 0 (P^v_T = 0, D^v_T =
   * D^gal_T - W_T) or moved (P^v_T of either sign), with W_T <= D^gal_T / c (MV13). ---*/
  std::mt19937 gen(97531);
  std::uniform_real_distribution<double> u(-1.0, 1.0), u01(0.0, 1.0);
  int nFiredC = 0, nFiredV = 0, nNegative = 0;

  for (int nDim : {2, 3}) {
    const int n = (nDim == 2) ? 8 : 4, np1 = n + 1;
    const unsigned long nPoint = (nDim == 2) ? np1 * np1 : np1 * np1 * np1;
    auto id = [&](int i, int j, int k) { return static_cast<unsigned long>((k * np1 + j) * np1 + i); };
    std::vector<std::array<su2double, 3>> x(nPoint);
    for (int k = 0; k < ((nDim == 2) ? 1 : np1); ++k)
      for (int j = 0; j < np1; ++j)
        for (int i = 0; i < np1; ++i) {
          const int ijk[3] = {i, j, k};
          for (int iDim = 0; iDim < 3; ++iDim)
            x[id(i, j, k)][iDim] = (iDim < nDim) ? (ijk[iDim] + 0.05 * u(gen)) / n : 0.0;
        }

    std::vector<std::array<unsigned long, 4>> elems;
    if (nDim == 2) {
      for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
          const auto n00 = id(i, j, 0), n10 = id(i + 1, j, 0), n11 = id(i + 1, j + 1, 0), n01 = id(i, j + 1, 0);
          if (u(gen) > 0.0) {
            elems.push_back({n00, n10, n11, 0});
            elems.push_back({n00, n11, n01, 0});
          } else {
            elems.push_back({n00, n10, n01, 0});
            elems.push_back({n10, n11, n01, 0});
          }
        }
    } else {
      const int perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
      for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
          for (int i = 0; i < n; ++i)
            for (const auto& perm : perms) {
              int c[3] = {i, j, k};
              std::array<unsigned long, 4> t;
              t[0] = id(c[0], c[1], c[2]);
              for (int m = 0; m < 3; ++m) {
                ++c[perm[m]];
                t[m + 1] = id(c[0], c[1], c[2]);
              }
              elems.push_back(t);
            }
    }

    const unsigned short nNodes = nDim + 1;
    const su2double share = 1.0 / nNodes;

    for (int draw = 0; draw < 6; ++draw) {
      std::vector<ale::State> state(nPoint);
      for (auto& S : state) S = RandomAleState(gen, nDim, (draw % 2) ? 0.05 : 0.3);

      /*--- Element budgets: P^c_T, D_T of the pair pieces, synthetic P^v_T and D^v_T = D^gal_T - W_T. ---*/
      const int visc = draw % 3;  // 0: Euler, 1: Y = 0, 2: moved
      std::vector<std::array<su2double, 4>> budget(elems.size());
      for (size_t t = 0; t < elems.size(); ++t) {
        std::array<const su2double*, 4> coord;
        for (unsigned short a = 0; a < nNodes; ++a) coord[a] = x[elems[t][a]].data();
        su2double grad[4][3] = {{0.0}};
        const su2double vol = fabs(P1Simplex::ShapeGradients(nDim, coord, grad));
        su2double delta[4] = {0.0}, mean = 0.0;
        for (unsigned short a = 0; a < nNodes; ++a) {
          delta[a] = 0.5 * u(gen) * vol / nNodes;
          mean += delta[a] / nNodes;
        }
        for (unsigned short a = 0; a < nNodes; ++a) delta[a] -= mean;

        su2double P = 0.0, D = 0.0;
        for (unsigned short a = 0; a < nNodes; ++a) {
          for (unsigned short b = a + 1; b < nNodes; ++b) {
            su2double E[3] = {0.0, 0.0, 0.0};
            for (int iDim = 0; iDim < nDim; ++iDim) E[iDim] = 0.5 * (delta[a] * grad[b][iDim] + delta[b] * grad[a][iDim]);
            su2double p = 0.0, d = 0.0;
            PairEntropy(nDim, state[elems[t][a]], state[elems[t][b]], E, p, d);
            CHECK(p <= d * (1.0 + 1e-12) + 1e-300);
            P += p;
            D += d;
          }
        }
        su2double Pv = 0.0, Dv = 0.0;
        if (visc > 0) {
          const su2double Dgal = D * pow(10.0, 2.0 * u(gen)) * u01(gen);
          const su2double W = (t % 3 == 0) ? (1.4 * u01(gen) - 1.0) * Dgal / pve::NOSLIP_PENALTY : 0.0;
          Dv = Dgal - W;
          if (visc == 2) Pv = 3.0 * u(gen) * Dgal;
        }
        budget[t] = {P, D, Pv, Dv};
      }

      /*--- First pass: star sums. Node factors as in the solver. Second pass: vertex means. ---*/
      std::vector<std::array<su2double, 4>> node(nPoint, {0.0, 0.0, 0.0, 0.0});
      for (size_t t = 0; t < elems.size(); ++t)
        for (unsigned short a = 0; a < nNodes; ++a)
          for (int q = 0; q < 4; ++q) node[elems[t][a]][q] += share * budget[t][q];

      std::vector<su2double> thetaC(nPoint, 0.0), thetaV(nPoint, 0.0);
      su2double sumMinE = 0.0, removedNodes = 0.0, sumPplus = 0.0, scale = 0.0;
      for (unsigned long i = 0; i < nPoint; ++i) {
        pve::OneBudgetBlend(node[i][0], node[i][1], node[i][2], node[i][3], thetaV[i], thetaC[i]);
        CHECK(thetaC[i] >= 0.0);
        CHECK(thetaC[i] <= 1.0);
        CHECK(thetaV[i] >= 0.0);
        CHECK(thetaV[i] <= 1.0);
        if (visc < 2) CHECK(thetaV[i] == 0.0);
        nFiredC += (thetaC[i] > 0.0);
        nFiredV += (thetaV[i] > 0.0);
        const su2double Ei = node[i][0] + node[i][2] - node[i][3];
        sumMinE += std::min(Ei, su2double(0.0));
        removedNodes += thetaC[i] * node[i][1];
        /*--- Node budget (CV2 step 2, CV2-MV step 2): E_i - theta_v P^v_i - theta_c D_i = min(E_i, 0). ---*/
        const su2double nodeScale = fabs(node[i][0]) + node[i][1] + fabs(node[i][2]) + fabs(node[i][3]) + 1e-300;
        CHECK(fabs(Ei - thetaV[i] * node[i][2] - thetaC[i] * node[i][1] - std::min(Ei, su2double(0.0))) <= 1e-12 * nodeScale);
      }

      su2double net = 0.0, removedElems = 0.0;
      for (size_t t = 0; t < elems.size(); ++t) {
        su2double barC = 0.0, barV = 0.0;
        for (unsigned short a = 0; a < nNodes; ++a) {
          barC += thetaC[elems[t][a]];
          barV += thetaV[elems[t][a]];
        }
        barC *= share;
        barV *= share;
        CHECK(barC >= 0.0);
        CHECK(barC <= 1.0);
        const auto& B = budget[t];
        net += B[0] - barC * B[1] + (1.0 - barV) * B[2] - B[3];
        removedElems += barC * B[1];
        sumPplus += std::max(B[0], su2double(0.0));
        scale += fabs(B[0]) + B[1] + fabs(B[2]) + fabs(B[3]);
      }

      /*--- Linearity (CV2 step 3): sum_T thetabar_T D_T = sum_i theta_i D_i, total production sum_i min(E_i, 0) <= 0. ---*/
      CHECK(fabs(removedElems - removedNodes) <= 1e-12 * scale);
      CHECK(fabs(net - sumMinE) <= 1e-12 * scale);
      CHECK(net <= 1e-12 * scale);
      nNegative += (sumMinE < 0.0);
      /*--- Lemma CV3: the total floor never exceeds the B2 one. ---*/
      CHECK(removedNodes <= sumPplus * (1.0 + 1e-12) + 1e-12 * scale);
    }
  }
  CHECK(nFiredC > 0);
  CHECK(nFiredV > 0);
  CHECK(nNegative > 0);
}

TEST_CASE("EDGE_FORM_P1_MIXED: closure C on quad faces, closed cells are entropy conservative", "[P1Flux]") {
  /*--- Theorem X10: interior Ismail-Roe on the averaged n_ik (E = 0), closure C with the pressure flux on every face,
   * quad faces on their four sub-triangles with A_tau/2 (P1Mixed::QuadSubNormals). The entropy rate is zero (to the
   * series error of the logarithmic mean), the rest state is exact, and the linear analog on a parallelogram has the
   * weights 9:1:1:1/48. ---*/
  std::mt19937 gen(3141);
  const std::string mesh = "p1_mixed_x10_3d.su2";
  WriteMixedMesh(mesh, 3, 3, 0.0, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
  for (const int vtk : {HEXAHEDRON, PRISM, PYRAMID}) {
    const auto cell = MakeCell(vtk);
    const auto& list = geometry.SetMixedSimplices(cell.get());
    INFO("VTK type " << vtk);
    for (int draw = 0; draw < 30; ++draw) {
      const auto x = CellCoords(gen, vtk, (draw < 3) ? 0.0 : 0.15, (draw % 2) ? 1e-2 : 1.0);
      const auto nv = x.size();
      const auto pairs = MixedPairs(3, list, x);
      su2double center[3] = {0.0, 0.0, 0.0};
      for (const auto& p : x)
        for (int i = 0; i < 3; ++i) center[i] += p[i] / nv;

      for (const bool rest : {false, true}) {
        std::vector<ale::State> state(nv);
        for (auto& S : state) {
          S = RandomAleState(gen, 3);
          if (rest) S = ale::State{1.2, {0.0, 0.0, 0.0}, 0.8};
        }
        std::vector<std::array<su2double, 5>> R(nv, {0, 0, 0, 0, 0});
        for (const auto& pair : pairs) {
          su2double F[5];
          ale::IsmailRoeFlux(3, kGamma, state[pair.first.first], state[pair.first.second], pair.second.data(), F);
          for (int v = 0; v < 5; ++v) {
            R[pair.first.first][v] += F[v];
            R[pair.first.second][v] -= F[v];
          }
        }
        const su2double zeroVel[3][3] = {{0.0}};
        for (unsigned short iFace = 0; iFace < cell->GetnFaces(); ++iFace) {
          const auto nf = cell->GetnNodesFace(iFace);
          unsigned short fn[4];
          su2double fc[3] = {0.0, 0.0, 0.0}, A[3];
          for (unsigned short k = 0; k < nf; ++k) {
            fn[k] = cell->GetFaces(iFace, k);
            for (int i = 0; i < 3; ++i) fc[i] += x[fn[k]][i] / nf;
          }
          const auto& x0 = x[fn[0]];
          const auto& x1 = x[fn[1]];
          const auto& x2 = x[fn[2]];
          const auto& x3 = x[fn[(nf == 4) ? 3 : 0]];
          su2double a[3], b[3];
          for (int i = 0; i < 3; ++i) {
            a[i] = (nf == 4) ? x2[i] - x0[i] : x1[i] - x0[i];
            b[i] = (nf == 4) ? x3[i] - x1[i] : x2[i] - x0[i];
          }
          A[0] = 0.5 * (a[1] * b[2] - a[2] * b[1]);
          A[1] = 0.5 * (a[2] * b[0] - a[0] * b[2]);
          A[2] = 0.5 * (a[0] * b[1] - a[1] * b[0]);
          su2double orient = 0.0;
          for (int i = 0; i < 3; ++i) orient += A[i] * (fc[i] - center[i]);
          if (orient < 0.0)
            for (auto& value : A) value = -value;

          if (nf == 3) {
            ale::State fs[3] = {state[fn[0]], state[fn[1]], state[fn[2]]};
            su2double res[3][ale::MAXNVAR];
            ale::FaceResidual(3, 3, kGamma, nullptr, A, fs, zeroVel, 0.0, res);
            for (int k = 0; k < 3; ++k)
              for (int v = 0; v < 5; ++v) R[fn[k]][v] += res[k][v];
            continue;
          }
          std::array<const su2double*, 4> X = {x[fn[0]].data(), x[fn[1]].data(), x[fn[2]].data(), x[fn[3]].data()};
          su2double sub[4][3];
          P1Mixed::QuadSubNormals(X, A, sub);

          /*--- The pairs of sub-normals sum to the face area vector; on a parallelogram the linear analog is 9:1:1:1/48. ---*/
          su2double weights[4][4] = {{0.0}}, area = 0.0;
          for (int i = 0; i < 3; ++i) area += A[i] * A[i];
          area = sqrt(area);
          for (int i = 0; i < 3; ++i) {
            CHECK(fabs(sub[0][i] + sub[1][i] - 0.5 * A[i]) < 1e-14 * area);
            CHECK(fabs(sub[2][i] + sub[3][i] - 0.5 * A[i]) < 1e-14 * area);
          }
          for (int tri = 0; tri < 4; ++tri) {
            ale::State fs[3];
            int nodes[3];
            su2double subArea = 0.0;
            for (int i = 0; i < 3; ++i) subArea += sub[tri][i] * sub[tri][i];
            for (int k = 0; k < 3; ++k) {
              nodes[k] = fn[P1Mixed::QuadTriangles[tri][k]];
              fs[k] = state[nodes[k]];
            }
            for (int k = 0; k < 3; ++k)
              for (int l = 0; l < 3; ++l)
                weights[P1Mixed::QuadTriangles[tri][k]][P1Mixed::QuadTriangles[tri][l]] += ((k == l) ? 6.0 : 1.0) / 24.0 * sqrt(subArea) / area;
            su2double res[3][ale::MAXNVAR];
            ale::FaceResidual(3, 3, kGamma, nullptr, sub[tri], fs, zeroVel, 0.0, res);
            for (int k = 0; k < 3; ++k)
              for (int v = 0; v < 5; ++v) R[nodes[k]][v] += res[k][v];
          }
          if (draw < 3) {
            for (int k = 0; k < 4; ++k)
              for (int l = 0; l < 4; ++l) CHECK(fabs(weights[k][l] - ((k == l) ? 9.0 : 1.0) / 48.0) < 1e-13);
          }
        }

        su2double rate = 0.0, rateScale = 0.0, maxR = 0.0, scale = 0.0;
        for (size_t i = 0; i < nv; ++i) {
          su2double w[5];
          ale::EntropyVariables(3, kGamma, state[i], w);
          for (int v = 0; v < 5; ++v) {
            rate += w[v] * R[i][v];
            rateScale += fabs(w[v] * R[i][v]);
            maxR = std::max(maxR, fabs(R[i][v]));
          }
          scale = std::max(scale, state[i].p);
        }
        if (rest) {
          su2double faceScale = 0.0;
          for (const auto& pair : pairs)
            for (int i = 0; i < 3; ++i) faceScale = std::max(faceScale, fabs(pair.second[i]));
          CHECK(maxR < 1e-13 * scale * faceScale);
        } else {
          CHECK(fabs(rate) < 1e-9 * rateScale);
        }
      }
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED: weak no-slip SIPG bound on quad wall faces", "[P1Flux]") {
  /*--- P1_MIXED.md 6.2: SIPG on each sub-simplex t over a wall sub-triangle, with omega_t, h = d|t|/|tau| and m_t the
   * wall faces of t. W_t <= D_t/c holds per sub-simplex (Theorem N6), so for the cell sum_t omega_t W_t <= D/c, D the
   * omega-weighted Galerkin dissipation of the cell. The wall sub-triangles carry total weight 1/2 per diagonal. ---*/
  std::mt19937 gen(2357);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const std::string mesh = "p1_mixed_wall_3d.su2";
  WriteMixedMesh(mesh, 3, 3, 0.0, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
  const su2double c = pve::NOSLIP_PENALTY;
  for (const int vtk : {HEXAHEDRON, PRISM}) {
    const auto cell = MakeCell(vtk);
    const auto& list = geometry.SetMixedSimplices(cell.get());
    /*--- A quad face of the cell as the wall: hexahedron bottom 0-3-2-1, prism side 3-4-1-0. ---*/
    const unsigned short wallFace = (vtk == HEXAHEDRON) ? 4 : 0;
    std::vector<unsigned short> wall;
    for (unsigned short k = 0; k < 4; ++k) wall.push_back(cell->GetFaces(wallFace, k));
    auto onWall = [&](unsigned short node) { return std::find(wall.begin(), wall.end(), node) != wall.end(); };
    INFO("VTK type " << vtk);

    su2double worst = -1e300;
    for (int trial = 0; trial < 300; ++trial) {
      const bool isothermal = (trial % 2 == 1);
      const auto x = CellCoords(gen, vtk, (trial % 3 == 0) ? 0.0 : 0.15, (trial % 3 == 2) ? 1e-3 : 1.0);
      std::vector<pve::NodeState> cellState(x.size());
      for (auto& S : cellState) {
        S.rho = exp(u(gen));
        S.p = S.rho * kGas * exp(u(gen));
        for (int i = 0; i < 3; ++i) S.vel[i] = 1.5 * u(gen);
        S.mu = exp(2.0 * u(gen) - 1.0);
        S.kappa = exp(2.0 * u(gen));
      }
      const su2double wallTheta = 1.0 / (kGas * exp(u(gen)));

      su2double W = 0.0, D = 0.0, wallWeight = 0.0;
      for (const auto& t : list) {
        const su2double* coord[4];
        pve::NodeState state[4];
        for (int a = 0; a < 4; ++a) {
          coord[a] = x[t.nodes[a]].data();
          state[a] = cellState[t.nodes[a]];
        }
        pve::Element E;
        REQUIRE(E.Set(3, coord, state, kGas) > 0.0);
        const su2double Dt = E.GalerkinDissipation();
        D += t.weight * Dt;

        unsigned short nWallFaces = 0;
        for (unsigned short opp = 0; opp < 4; ++opp) {
          bool all = true;
          for (unsigned short a = 0; a < 4; ++a)
            if (a != opp) all = all && onWall(t.nodes[a]);
          nWallFaces += all;
        }
        su2double Wt = 0.0;
        for (unsigned short opp = 0; opp < 4; ++opp) {
          unsigned short faceNodes[3], k = 0;
          bool all = true;
          for (unsigned short a = 0; a < 4; ++a) {
            if (a == opp) continue;
            all = all && onWall(t.nodes[a]);
            faceNodes[k++] = a;
          }
          if (!all) continue;
          if (trial == 0) wallWeight += t.weight;
          su2double N[3];
          pve::WallFaceNormal(3, coord, opp, faceNodes, N);
          Wt += pve::NoSlipWallProduction(E, 3, faceNodes, N, isothermal, wallTheta, nWallFaces, pve::NOSLIP_SIPG, c);
        }
        CHECK(Wt <= Dt / c * (1.0 + 1e-10) + 1e-14);
        W += t.weight * Wt;
      }
      if (trial == 0) CHECK(fabs(wallWeight - 2.0) < 1e-14);  /*--- four sub-triangles, 1/2 each. ---*/
      CHECK(W <= D / c * (1.0 + 1e-10));
      worst = std::max(worst, (W - D / c) / D);
    }
    CHECK(worst <= 0.0);
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED: the Kuhn subset of a brick has dihedral angles <= 90 degrees", "[P1Flux]") {
  /*--- Lemma X9(e): on bricks of any axis ratios the 24 sub-tetrahedra of the hexahedron list are orthoschemes. The
   * full pulling family holds slivers (Lemma X8). ---*/
  std::mt19937 gen(1729);
  std::uniform_real_distribution<double> u(-1.0, 1.0), logScale(-3.0, 3.0);
  const std::string mesh = "p1_mixed_kuhn_3d.su2";
  WriteMixedMesh(mesh, 3, 3, 0.0, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
  const auto cell = MakeCell(HEXAHEDRON);
  const auto& list = geometry.SetMixedSimplices(cell.get());

  auto maxDihedral = [](const su2double* const* p) {
    su2double n[4][3];
    for (int o = 0; o < 4; ++o) {
      int f[3], k = 0;
      for (int a = 0; a < 4; ++a)
        if (a != o) f[k++] = a;
      su2double a[3], b[3];
      for (int i = 0; i < 3; ++i) {
        a[i] = p[f[1]][i] - p[f[0]][i];
        b[i] = p[f[2]][i] - p[f[0]][i];
      }
      su2double cr[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
      su2double dir = 0.0;
      for (int i = 0; i < 3; ++i) dir += cr[i] * (p[f[0]][i] - p[o][i]);
      const su2double len = sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]) * ((dir < 0.0) ? -1.0 : 1.0);
      for (int i = 0; i < 3; ++i) n[o][i] = cr[i] / len;
    }
    su2double worst = 0.0;
    for (int a = 0; a < 4; ++a) {
      for (int b = a + 1; b < 4; ++b) {
        su2double dot = 0.0;
        for (int i = 0; i < 3; ++i) dot += n[a][i] * n[b][i];
        worst = std::max(worst, 180.0 - acos(std::max(su2double(-1.0), std::min(su2double(1.0), dot))) * 180.0 / M_PI);
      }
    }
    return worst;
  };

  su2double worstKuhn = 0.0, worstAll = 0.0;
  for (int trial = 0; trial < 2000; ++trial) {
    const su2double s[3] = {pow(10.0, logScale(gen)), pow(10.0, logScale(gen)), pow(10.0, logScale(gen))};
    const su2double angle[2] = {3.0 * u(gen), 3.0 * u(gen)};
    std::vector<std::array<su2double, 3>> x = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
                                                {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
    for (auto& p : x) {
      for (int i = 0; i < 3; ++i) p[i] *= s[i];
      su2double y = cos(angle[0]) * p[0] - sin(angle[0]) * p[1], z = sin(angle[0]) * p[0] + cos(angle[0]) * p[1];
      p[0] = y;
      p[1] = z;
      y = cos(angle[1]) * p[1] - sin(angle[1]) * p[2];
      z = sin(angle[1]) * p[1] + cos(angle[1]) * p[2];
      p[1] = y;
      p[2] = z;
    }
    for (const auto& t : list) {
      const su2double* p[4] = {x[t.nodes[0]].data(), x[t.nodes[1]].data(), x[t.nodes[2]].data(), x[t.nodes[3]].data()};
      worstKuhn = std::max(worstKuhn, maxDihedral(p));
    }
    for (const auto& pattern : geometry.GetSplitPatterns(cell.get())) {
      for (const auto& t : pattern.simplices) {
        const su2double* p[4] = {x[t[0]].data(), x[t[1]].data(), x[t[2]].data(), x[t[3]].data()};
        worstAll = std::max(worstAll, maxDihedral(p));
      }
    }
  }
  CHECK(worstKuhn <= 90.0 + 1e-6);
  CHECK(worstAll > 170.0);
}

/*--- EDGE_FORM_TECNO_ADJOINT and EDGE_FORM_EC_EXACT_JACOBIAN (P1_TECNO_CONVERGENCE.md, 3.2 and 5.1). The residual of
 * TeCNOAdjointChecks::Residual is the one of the edge loop (Delta part) plus the transpose loop of the solver, on all
 * nodes, so these cases run in serial only (no halo copies of G, Y and phi). ---*/

namespace {
template <size_t nDim>
void TeCNOAdjointEntropyCase() {
  const std::string mesh = "tecno_adj_entropy_" + std::to_string(nDim) + "d.su2";
  WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.4, 1.0);
  MeshCase test(mesh);
  const auto& geometry = *test.geometry;
  const auto r = TeCNOAdjointChecks::EntropyCheck<nDim>(geometry, geometry.GetnPoint(), 100, 5);
  INFO("nDim " << nDim << ": identity " << r.identity << ", production " << r.production << ", conservation "
               << r.conservation);
  CHECK(r.identity < 1e-12);
  CHECK(r.production < 0.0);
  CHECK(r.conservation < 1e-12);
}

template <size_t nDim>
void TeCNOAdjointLinearizationCase() {
  const std::string mesh = "tecno_adj_lin_" + std::to_string(nDim) + "d.su2";
  WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 3 : 2, 0.4, 1.0);
  MeshCase test(mesh);
  const auto& geometry = *test.geometry;
  const auto r = TeCNOAdjointChecks::LinearizationCheck<nDim>(geometry, geometry.GetnPoint(), 8, 9);
  INFO("nDim " << nDim << ": asymmetry " << r.asymmetry << ", negative " << r.negative << ", majorant " << r.majorant
               << ", first ring " << r.firstRing << " (edge part " << r.firstRingEdge << ", spread " << r.firstRingSpread
               << "), jumps " << r.jumps << " (ref " << r.jumpsRef << ", alpha " << r.jumpsAlpha << ", row sum "
               << r.jumpsRowSum << ", asym " << r.jumpsAsym << ", finite " << r.jumpsFinite << ")");
  CHECK(r.asymmetry < 1e-12);
  CHECK(r.negative < 1e-12);
  CHECK(r.majorant < 1e-12);
  CHECK(r.firstRing < 1e-12);
  CHECK(r.firstRingEdge < 1e-12);
  CHECK(r.jumpsFinite);
  CHECK(r.jumps < 1e-12);
  CHECK(r.jumpsRef < 1e-6);
  CHECK(r.jumpsAlpha < 1e-12);
  CHECK(r.jumpsRowSum < 1e-12);
  CHECK(r.jumpsAsym < 1e-12);
}

template <size_t nDim>
void TeCNOAdjointJumpCase() {
  /*--- Linear w: L_e = 0 between interior nodes of a jittered median dual (GG is linear exact there). ---*/
  {
    const std::string mesh = "tecno_adj_linear_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 4, 0.4, 1.0);
    MeshCase test(mesh);
    const auto& geometry = *test.geometry;
    su2activematrix w(geometry.GetnPoint(), nDim + 2);
    for (auto i = 0ul; i < geometry.GetnPoint(); ++i) {
      for (size_t v = 0; v < nDim + 2; ++v) {
        su2double val = 0.3 + v;
        for (size_t d = 0; d < nDim; ++d) val += (1.0 + v - 0.7 * d) * geometry.nodes->GetCoord(i, d);
        w(i, v) = val;
      }
    }
    auto interior = [&](unsigned long i) { return !geometry.nodes->GetBoundary(i); };
    const auto err = TeCNOAdjointChecks::MaxJump<nDim>(geometry, w, interior, true);
    INFO("nDim " << nDim << ": linear field, max |L|/|dw| " << err);
    CHECK(err < 1e-10);
  }
  /*--- Smooth w on lattice meshes (centrally symmetric stencils): L_e = O(h^3). ---*/
  std::vector<double> maxJump;
  for (unsigned long n : (nDim == 2) ? std::vector<unsigned long>{8, 16, 32} : std::vector<unsigned long>{4, 8}) {
    const std::string mesh = "tecno_adj_order_" + std::to_string(nDim) + "d_" + std::to_string(n) + ".su2";
    WriteSimplexMesh(mesh, nDim, n, 0.0, 1.0);
    MeshCase test(mesh);
    const auto& geometry = *test.geometry;
    su2activematrix w(geometry.GetnPoint(), nDim + 2);
    for (auto i = 0ul; i < geometry.GetnPoint(); ++i) {
      const auto* x = geometry.nodes->GetCoord(i);
      for (size_t v = 0; v < nDim + 2; ++v) {
        w(i, v) = sin(2.0 * x[0] + 0.5 * v) * cos(1.5 * x[1] - 0.3 * v) + 0.2 * v * x[0] * x[1] +
                  ((nDim == 3) ? sin(x[nDim - 1] + 0.2 * v) : 0.0);
      }
    }
    auto interior = [&](unsigned long i) { return !geometry.nodes->GetBoundary(i); };
    maxJump.push_back(TeCNOAdjointChecks::MaxJump<nDim>(geometry, w, interior, false));
  }
  const double order = log2(maxJump[maxJump.size() - 2] / maxJump.back());
  INFO("nDim " << nDim << ": order of the jump " << order);
  CHECK(order > 2.6);
}
}  // namespace

TEST_CASE("EDGE_FORM_TECNO_ADJOINT: entropy identity, sign and conservation for random states and weights", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  TeCNOAdjointEntropyCase<2>();
  TeCNOAdjointEntropyCase<3>();
}

TEST_CASE("EDGE_FORM_TECNO_ADJOINT: symmetric PSD linearization and the Lemma A4 majorant", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  TeCNOAdjointLinearizationCase<2>();
  TeCNOAdjointLinearizationCase<3>();
}

TEST_CASE("EDGE_FORM_TECNO_ADJOINT: the jump C_e w is linear exact and third order", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  TeCNOAdjointJumpCase<2>();
  TeCNOAdjointJumpCase<3>();
}

/*--- TECNO_ADJOINT_GRADIENT= P1_AVERAGE (P1_TECNO_ADJ_GRADIENT.md, G2/G3): weights and volumes, linear exactness at every
 * node of jittered, stretched and curved-wall meshes on both duals (1/2/4 ranks, owned nodes and the edges between
 * owned nodes), the median-dual identity with Green-Gauss, the transpose, Theorem A1 and Lemma A4 (serial). ---*/

namespace {
const char* const P1AverageMoved = "MOD_CENTROIDS= YES\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_P1= YES\n";

/*--- Bend the box: x -> angle, the bottom (y = 0 in 2D, z = 0 in 3D) becomes an arc of radius 2. ---*/
void BendMesh2D(double* p) {
  const double angle = 0.8 * (p[0] - 0.5), r = 2.0 + p[1];
  p[0] = r * sin(angle);
  p[1] = r * cos(angle) - 2.0;
}
void BendMesh3D(double* p) {
  const double angle = 0.8 * (p[0] - 0.5), r = 2.0 + p[2];
  p[0] = r * sin(angle);
  p[2] = r * cos(angle) - 2.0;
}

struct P1AverageErrors {
  double volume = 0.0;   /*!< \brief max |Vhat - V| / V. */
  double identity = 0.0; /*!< \brief max |sum_k a_ik (x) e_ik - Vhat I| / Vhat. */
  double linear = 0.0;   /*!< \brief max |G w - A| / max|A| for w = A x + b. */
  double constant = 0.0; /*!< \brief max |G 1|. */
  double jump = 0.0;     /*!< \brief max |L_e| / max |w_k - w_i| for the linear w, edges between owned nodes. */
  double minShare = 0.0; /*!< \brief min Vhat / V (positivity of the shares). */
};

template <size_t nDim>
P1AverageErrors P1AverageExactness(CGeometry& geometry) {
  constexpr size_t nVar = nDim + 2;
  const TeCNOAdjointChecks::P1Average p1(geometry);
  const auto nPoint = geometry.GetnPoint();
  P1AverageErrors local;
  local.minShare = 1e300;

  su2double A[nVar][nDim];
  for (size_t v = 0; v < nVar; ++v)
    for (size_t d = 0; d < nDim; ++d) A[v][d] = 1.0 + v - 0.7 * d + 0.3 * v * d;
  su2activematrix w(nPoint, nVar), one(nPoint, nVar);
  double maxA = 0.0;
  for (size_t v = 0; v < nVar; ++v)
    for (size_t d = 0; d < nDim; ++d) maxA = std::max(maxA, fabs(A[v][d]));
  for (auto i = 0ul; i < nPoint; ++i) {
    for (size_t v = 0; v < nVar; ++v) {
      su2double val = 0.3 + v;
      for (size_t d = 0; d < nDim; ++d) val += A[v][d] * geometry.nodes->GetCoord(i, d);
      w(i, v) = val;
      one(i, v) = 1.0;
    }
  }
  CVectorOfMatrix grad(nPoint, nVar, nDim, 0.0), gradOne(nPoint, nVar, nDim, 0.0);
  TeCNOAdjoint::GradientP1(geometry, nDim, nVar, p1.weights, p1.volume, w, grad);
  TeCNOAdjoint::GradientP1(geometry, nDim, nVar, p1.weights, p1.volume, one, gradOne);

  for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
    const su2double V = geometry.nodes->GetVolume(i), Vhat = p1.volume(i);
    local.volume = std::max(local.volume, fabs(Vhat - V) / V);
    local.minShare = std::min(local.minShare, Vhat / V);
    su2double M[3][3] = {{0.0}};
    for (auto iEdge : geometry.nodes->GetEdges(i)) {
      const bool first = (geometry.edges->GetNode(iEdge, 0) == i);
      const auto k = geometry.edges->GetNode(iEdge, first ? 1 : 0);
      for (size_t a = 0; a < nDim; ++a)
        for (size_t b = 0; b < nDim; ++b)
          M[a][b] += p1.weights(iEdge, (first ? 0 : nDim) + a) *
                     (geometry.nodes->GetCoord(k, b) - geometry.nodes->GetCoord(i, b));
    }
    for (size_t a = 0; a < nDim; ++a)
      for (size_t b = 0; b < nDim; ++b) local.identity = std::max(local.identity, fabs(M[b][a] - (a == b) * Vhat) / Vhat);
    for (size_t v = 0; v < nVar; ++v) {
      for (size_t d = 0; d < nDim; ++d) {
        local.linear = std::max(local.linear, fabs(grad(i, v, d) - A[v][d]) / maxA);
        local.constant = std::max(local.constant, fabs(gradOne(i, v, d)));
      }
    }
  }
  for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
    const auto i = geometry.edges->GetNode(e, 0), k = geometry.edges->GetNode(e, 1);
    if (!geometry.nodes->GetDomain(i) || !geometry.nodes->GetDomain(k)) continue;
    Vector<su2double, nVar> dw, L;
    Vector<su2double, nDim> edge;
    double maxDw = 0.0;
    for (size_t v = 0; v < nVar; ++v) {
      dw(v) = w(k, v) - w(i, v);
      maxDw = std::max(maxDw, fabs(dw(v)));
    }
    for (size_t d = 0; d < nDim; ++d) edge(d) = geometry.nodes->GetCoord(k)[d] - geometry.nodes->GetCoord(i)[d];
    TeCNOAdjoint::EdgeJump(nDim, nVar, dw, grad[i], grad[k], su2double(1.0), su2double(1.0), edge, 1.0, 0.0, L);
    for (size_t v = 0; v < nVar; ++v) local.jump = std::max(local.jump, fabs(L(v)) / maxDw);
  }
  P1AverageErrors global;
  SU2_MPI::Allreduce(&local.volume, &global.volume, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  SU2_MPI::Allreduce(&local.identity, &global.identity, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  SU2_MPI::Allreduce(&local.linear, &global.linear, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  SU2_MPI::Allreduce(&local.constant, &global.constant, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  SU2_MPI::Allreduce(&local.jump, &global.jump, 1, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  SU2_MPI::Allreduce(&local.minShare, &global.minShare, 1, MPI_DOUBLE, MPI_MIN, SU2_MPI::GetComm());
  return global;
}

template <size_t nDim>
void P1AverageExactnessCase() {
  struct Mesh {
    const char* tag;
    unsigned long n;
    double jitter, stretch;
    void (*map)(double*);
  };
  const std::vector<Mesh> meshes = {{"jitter", (nDim == 2) ? 8ul : 3ul, 0.4, 1.0, nullptr},
                                    {"stretch", (nDim == 2) ? 8ul : 3ul, 0.3, 1e-3, nullptr},
                                    {"curved", (nDim == 2) ? 8ul : 3ul, 0.3, 0.1, (nDim == 2) ? BendMesh2D : BendMesh3D}};
  for (const auto& m : meshes) {
    for (const bool moved : {false, true}) {
      const std::string mesh = "p1avg_" + std::string(m.tag) + "_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, m.n, m.jitter, m.stretch, m.map);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      const auto r = P1AverageExactness<nDim>(*test.geometry);
      INFO("nDim " << nDim << " mesh " << m.tag << " moved " << moved << ": volume " << r.volume << ", identity "
                   << r.identity << ", linear " << r.linear << ", constant " << r.constant << ", jump " << r.jump
                   << ", min share " << r.minShare);
      CHECK(r.volume < 1e-12);
      CHECK(r.identity < 1e-10);
      CHECK(r.linear < 1e-9);
      CHECK(r.constant == 0.0);
      CHECK(r.jump < 1e-9);
      CHECK(r.minShare > 0.5);
    }
  }
}

/*--- Median dual: G = Green-Gauss at interior nodes for any nodal data (G2 (d)); boundary nodes differ. ---*/
template <size_t nDim>
void P1AverageMedianIdentityCase() {
  constexpr size_t nVar = nDim + 2;
  const std::string mesh = "p1avg_median_" + std::to_string(nDim) + "d.su2";
  WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 4, 0.4, 1.0);
  MeshCase test(mesh);
  auto& geometry = *test.geometry;
  const TeCNOAdjointChecks::P1Average p1(geometry);
  const auto nPoint = geometry.GetnPoint();
  su2activematrix w(nPoint, nVar);
  for (auto i = 0ul; i < nPoint; ++i) {
    const auto* x = geometry.nodes->GetCoord(i);
    for (size_t v = 0; v < nVar; ++v) w(i, v) = sin(3.0 * x[0] + v) * cos(2.0 * x[1] - 0.5 * v) + x[nDim - 1] * x[0];
  }
  CVectorOfMatrix g1(nPoint, nVar, nDim, 0.0), g2(nPoint, nVar, nDim, 0.0);
  TeCNOAdjoint::GradientP1(geometry, nDim, nVar, p1.weights, p1.volume, w, g1);
  TeCNOAdjoint::Gradient(geometry, nDim, nVar, w, g2);
  double interior = 0.0, boundary = 0.0, scale = 0.0;
  for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
    for (size_t v = 0; v < nVar; ++v) {
      for (size_t d = 0; d < nDim; ++d) {
        scale = std::max(scale, fabs(g2(i, v, d)));
        auto& worst = geometry.nodes->GetBoundary(i) ? boundary : interior;
        worst = std::max(worst, fabs(g1(i, v, d) - g2(i, v, d)));
      }
    }
  }
  double global[3], local[3] = {interior, boundary, scale};
  SU2_MPI::Allreduce(local, global, 3, MPI_DOUBLE, MPI_MAX, SU2_MPI::GetComm());
  INFO("nDim " << nDim << ": interior " << global[0] / global[2] << ", boundary " << global[1] / global[2]);
  CHECK(global[0] / global[2] < 1e-12);
  CHECK(global[1] / global[2] > 1e-3);
}

/*--- <G w, Z> = <w, G^T Z> with G^T Z = AddTransposeP1(Y = Z / Vhat, gam = 1), serial. ---*/
template <size_t nDim>
void P1AverageTransposeCase() {
  constexpr size_t nVar = nDim + 2;
  for (const bool moved : {false, true}) {
    const std::string mesh = "p1avg_transpose_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.4, 0.2, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, moved ? P1AverageMoved : "");
    auto& geometry = *test.geometry;
    const TeCNOAdjointChecks::P1Average p1(geometry);
    const auto nPoint = geometry.GetnPoint();
    std::mt19937 gen(17);
    std::uniform_real_distribution<double> r(-1.0, 1.0);
    su2activematrix w(nPoint, nVar), R(nPoint, nVar);
    CVectorOfMatrix Z(nPoint, nVar, nDim, 0.0), Y(nPoint, nVar, nDim, 0.0), G(nPoint, nVar, nDim, 0.0);
    R = su2double(0.0);
    for (auto i = 0ul; i < nPoint; ++i) {
      for (size_t v = 0; v < nVar; ++v) {
        w(i, v) = r(gen);
        for (size_t d = 0; d < nDim; ++d) {
          Z(i, v, d) = r(gen);
          Y(i, v, d) = Z(i, v, d) / p1.volume(i);
        }
      }
    }
    TeCNOAdjoint::GradientP1(geometry, nDim, nVar, p1.weights, p1.volume, w, G);
    TeCNOAdjoint::AddTransposeP1(geometry, nDim, nVar, p1.weights, Y, 1.0, R);
    double lhs = 0.0, rhs = 0.0, absLhs = 0.0;
    for (auto i = 0ul; i < nPoint; ++i) {
      for (size_t v = 0; v < nVar; ++v) {
        rhs += w(i, v) * R(i, v);
        for (size_t d = 0; d < nDim; ++d) {
          lhs += G(i, v, d) * Z(i, v, d);
          absLhs += fabs(G(i, v, d) * Z(i, v, d));
        }
      }
    }
    INFO("nDim " << nDim << " moved " << moved << ": <Gw,Z> " << lhs << ", <w,G^T Z> " << rhs);
    CHECK(fabs(lhs - rhs) < 1e-12 * absLhs);
  }
}

template <size_t nDim>
void P1AverageEntropyCase() {
  for (const bool moved : {false, true}) {
    const std::string mesh = "p1avg_entropy_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.4, 0.2, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, moved ? P1AverageMoved : "");
    auto& geometry = *test.geometry;
    const TeCNOAdjointChecks::P1Average p1(geometry);
    const auto r = TeCNOAdjointChecks::EntropyCheck<nDim>(geometry, geometry.GetnPoint(), 60, 7, &p1);
    INFO("nDim " << nDim << " moved " << moved << ": identity " << r.identity << ", production " << r.production
                 << ", conservation " << r.conservation);
    CHECK(r.identity < 1e-12);
    CHECK(r.production < 0.0);
    CHECK(r.conservation < 1e-12);
  }
}

template <size_t nDim>
void P1AverageLinearizationCase() {
  for (const bool moved : {false, true}) {
    const std::string mesh = "p1avg_lin_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 3 : 2, 0.4, 0.2, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, moved ? P1AverageMoved : "");
    auto& geometry = *test.geometry;
    const TeCNOAdjointChecks::P1Average p1(geometry);
    const auto r = TeCNOAdjointChecks::LinearizationCheck<nDim>(geometry, geometry.GetnPoint(), 6, 11, &p1);
    INFO("nDim " << nDim << " moved " << moved << ": asymmetry " << r.asymmetry << ", negative " << r.negative
                 << ", majorant " << r.majorant << ", first ring " << r.firstRing << " (edge part " << r.firstRingEdge
                 << ", spread " << r.firstRingSpread << "), jumps " << r.jumps << " (ref " << r.jumpsRef << ", alpha "
                 << r.jumpsAlpha << ", row sum " << r.jumpsRowSum << ", asym " << r.jumpsAsym << ", finite "
                 << r.jumpsFinite << ")");
    CHECK(r.asymmetry < 1e-12);
    CHECK(r.negative < 1e-12);
    CHECK(r.majorant < 1e-12);
    CHECK(r.firstRing < 1e-12);
    CHECK(r.firstRingEdge < 1e-12);
    CHECK(r.jumpsFinite);
    CHECK(r.jumps < 1e-12);
    CHECK(r.jumpsRef < 1e-6);
    CHECK(r.jumpsAlpha < 1e-12);
    CHECK(r.jumpsRowSum < 1e-12);
    CHECK(r.jumpsAsym < 1e-12);
  }
}
}  // namespace

TEST_CASE("TECNO_ADJOINT_GRADIENT= P1_AVERAGE: volumes, weights and linear exactness at every node", "[P1Flux]") {
  P1AverageExactnessCase<2>();
  P1AverageExactnessCase<3>();
}

TEST_CASE("TECNO_ADJOINT_GRADIENT= P1_AVERAGE: equals Green-Gauss at interior nodes of the median dual", "[P1Flux]") {
  P1AverageMedianIdentityCase<2>();
  P1AverageMedianIdentityCase<3>();
}

TEST_CASE("TECNO_ADJOINT_GRADIENT= P1_AVERAGE: transpose, Theorem A1, conservation, Lemma A4 majorant", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  P1AverageTransposeCase<2>();
  P1AverageTransposeCase<3>();
  P1AverageEntropyCase<2>();
  P1AverageEntropyCase<3>();
  P1AverageLinearizationCase<2>();
  P1AverageLinearizationCase<3>();
}

/*--- TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_VA (P1_TECNO_ADJ_LIMITER.md): Theorem A1 with the per-edge-end limiter of the
 * kernel function, linear data and zero fields give phi = 1, Phi = I gives tecnoDissipation, the L4 range. ---*/
namespace {
template <size_t nDim>
void EdgeEntropyVAEntropyCase() {
  for (const bool moved : {false, true}) {
    for (const bool p1Average : {false, true}) {
      const std::string mesh = "tecno_va_entropy_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.4, 0.2, (nDim == 2) ? BendMesh2D : BendMesh3D);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      auto& geometry = *test.geometry;
      const TeCNOAdjointChecks::P1Average p1(geometry);
      const auto r = TeCNOAdjointChecks::EntropyCheckVA<nDim>(geometry, geometry.GetnPoint(), 40, 13,
                                                              p1Average ? &p1 : nullptr);
      INFO("nDim " << nDim << " moved " << moved << " P1 average " << p1Average << ": identity " << r.identity
                   << ", production " << r.production << ", conservation " << r.conservation << ", phi in ["
                   << r.phiMin << ", " << r.phiMax << "]");
      CHECK(r.identity < 1e-12);
      CHECK(r.production < 0.0);
      CHECK(r.conservation < 1e-12);
      CHECK(r.phiMax > 1.0);  /*--- Unclipped: values outside [0, 1] occur for random data. ---*/
      CHECK(r.phiMin < 0.0);
    }
  }
}

template <size_t nDim>
void EdgeEntropyVAPropertiesCase() {
  constexpr size_t nVar = nDim + 2;
  std::mt19937 gen(29);
  std::uniform_real_distribution<double> r(-1.0, 1.0);
  double worstLinear = 0.0, worstZero = 0.0, worstIdentity = 0.0;
  for (int t = 0; t < 200; ++t) {
    double u_i[3] = {0.0}, u_k[3] = {0.0};
    for (size_t d = 0; d < nDim; ++d) {
      u_i[d] = 0.5 * r(gen);
      u_k[d] = 0.5 * r(gen);
    }
    CPair<CCompressiblePrimitives<nDim, nDim + 4>> V;
    V.i = TeCNOAdjointChecks::Primitives<nDim>(exp(r(gen)), u_i, exp(r(gen)));
    V.j = TeCNOAdjointChecks::Primitives<nDim>(exp(r(gen)), u_k, exp(r(gen)));
    VectorDbl<nDim> unit;
    double norm = 0.0, n[3];
    for (size_t d = 0; d < nDim; ++d) {
      n[d] = r(gen);
      norm += n[d] * n[d];
    }
    for (size_t d = 0; d < nDim; ++d) unit(d) = n[d] / sqrt(norm);
    const auto avg = roeAveragedVariables(Double(TeCNOAdjointChecks::GAMMA), V, unit);
    const Double lamM = abs(avg.projVel - avg.speedSound) + 0.1, lam0 = abs(avg.projVel) + 0.1;
    const Double lamP = abs(avg.projVel + avg.speedSound) + 0.1, scale = 0.7;
    const double ramp = (t % 2) ? 1.0 : 0.6, kappa = (t % 3 == 0) ? 1.0 / 3.0 : 0.0;
    VectorDbl<nVar> dw, zero, q, q_i, q_k;
    for (size_t v = 0; v < nVar; ++v) {
      dw(v) = r(gen);
      zero(v) = 0.0;
    }
    Double phi[8];
    /*--- Linear data (ramp 1): the slopes of both ends equal the jump, so alpha = Delta and phi = 1. ---*/
    tecnoAdjointEdgeVA(Double(TeCNOAdjointChecks::GAMMA), avg, unit, lamM, lam0, lamP, scale, dw, dw, dw, V.i, V.j,
                       1.0, kappa, q, q_i, q_k, phi);
    for (int a = 0; a < 8; ++a) worstLinear = std::max(worstLinear, fabs(phi[a][0] - 1.0));
    /*--- Zero slopes, kappa = 0: alpha = 0, phi = 1 exactly, q_i = q_k = q = tecnoDissipation(dw). ---*/
    tecnoAdjointEdgeVA(Double(TeCNOAdjointChecks::GAMMA), avg, unit, lamM, lam0, lamP, scale, dw, zero, zero, V.i, V.j,
                       ramp, 0.0, q, q_i, q_k, phi);
    for (int a = 0; a < 8; ++a) worstZero = std::max(worstZero, fabs(phi[a][0] - 1.0));
    const auto ref = tecnoDissipation(Double(TeCNOAdjointChecks::GAMMA), avg, unit, lamM, lam0, lamP, scale, dw);
    double refMax = 1e-300;
    for (size_t v = 0; v < nVar; ++v) refMax = std::max(refMax, fabs(ref(v)[0]));
    for (size_t v = 0; v < nVar; ++v) {
      worstIdentity = std::max(worstIdentity, fabs(q(v)[0] - ref(v)[0]) / refMax);
      worstIdentity = std::max(worstIdentity, fabs(q_i(v)[0] - q(v)[0]) / refMax);
      worstIdentity = std::max(worstIdentity, fabs(q_k(v)[0] - q(v)[0]) / refMax);
    }
    /*--- Zero field: tau/tau = 1, q = 0. ---*/
    tecnoAdjointEdgeVA(Double(TeCNOAdjointChecks::GAMMA), avg, unit, lamM, lam0, lamP, scale, zero, zero, zero, V.i,
                       V.j, ramp, kappa, q, q_i, q_k, phi);
    for (int a = 0; a < 8; ++a) worstZero = std::max(worstZero, fabs(phi[a][0] - 1.0));
    for (size_t v = 0; v < nVar; ++v) worstZero = std::max(worstZero, fabs(q(v)[0]) + fabs(q_i(v)[0]));
  }
  INFO("nDim " << nDim << ": linear |phi - 1| " << worstLinear << ", zero field " << worstZero << ", Phi = I "
               << worstIdentity);
  CHECK(worstLinear < 1e-12);
  CHECK(worstZero == 0.0);
  CHECK(worstIdentity < 1e-12);

  /*--- The computed guard: positive at a uniform state at rest (w_m = u = 0), phi = 1 there for zero data, and
   * rotation invariant (tau and phi of rotated states, normal and momentum components). ---*/
  {
    const double rest[3] = {0.0, 0.0, 0.0};
    CPair<CCompressiblePrimitives<nDim, nDim + 4>> V;
    V.i = TeCNOAdjointChecks::Primitives<nDim>(1.3, rest, 0.8);
    V.j = V.i;
    VectorDbl<nDim> unit;
    for (size_t d = 0; d < nDim; ++d) unit(d) = (d == 0) ? 1.0 : 0.0;
    const auto avg = roeAveragedVariables(Double(TeCNOAdjointChecks::GAMMA), V, unit);
    VectorDbl<nVar> zero, q, q_i, q_k;
    for (size_t v = 0; v < nVar; ++v) zero(v) = 0.0;
    Double phi[8], tau[2];
    tecnoAdjointEdgeVA(Double(TeCNOAdjointChecks::GAMMA), avg, unit, Double(1.0), Double(1.0), Double(1.0), Double(0.5),
                       zero, zero, zero, V.i, V.j, 1.0, 0.0, q, q_i, q_k, phi, nullptr, tau);
    double worst = 0.0;
    for (int a = 0; a < 8; ++a) worst = std::max(worst, fabs(phi[a][0] - 1.0));
    INFO("nDim " << nDim << ": rest state tau " << tau[0][0] << " " << tau[1][0] << ", |phi - 1| " << worst);
    CHECK(tau[0][0] > 0.0);
    CHECK(tau[1][0] > 0.0);
    CHECK(worst == 0.0);
  }
  {
    double Qr[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    if (nDim == 2) {
      Qr[0][0] = cos(0.7); Qr[0][1] = -sin(0.7); Qr[1][0] = sin(0.7); Qr[1][1] = cos(0.7);
    } else {
      const double ax[3] = {1.0 / sqrt(14.0), 2.0 / sqrt(14.0), 3.0 / sqrt(14.0)}, c = cos(0.7), sn = sin(0.7);
      for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b) Qr[a][b] = c * (a == b) + (1.0 - c) * ax[a] * ax[b];
      Qr[0][1] -= sn * ax[2]; Qr[1][0] += sn * ax[2];
      Qr[0][2] += sn * ax[1]; Qr[2][0] -= sn * ax[1];
      Qr[1][2] -= sn * ax[0]; Qr[2][1] += sn * ax[0];
    }
    auto rotate = [&](const double* x, double* y) {
      for (size_t a = 0; a < nDim; ++a) {
        y[a] = 0.0;
        for (size_t b = 0; b < nDim; ++b) y[a] += Qr[a][b] * x[b];
      }
    };
    double worstPhi = 0.0, worstTau = 0.0;
    for (int t = 0; t < 50; ++t) {
      double u[2][3] = {{0.0}}, ur[2][3] = {{0.0}}, n[3] = {0.0}, nr[3] = {0.0}, norm = 0.0;
      for (size_t d = 0; d < nDim; ++d) {
        u[0][d] = 0.6 * r(gen);
        u[1][d] = 0.6 * r(gen);
        n[d] = r(gen);
        norm += n[d] * n[d];
      }
      for (size_t d = 0; d < nDim; ++d) n[d] /= sqrt(norm);
      rotate(u[0], ur[0]);
      rotate(u[1], ur[1]);
      rotate(n, nr);
      const double rho[2] = {exp(r(gen)), exp(r(gen))}, p[2] = {exp(r(gen)), exp(r(gen))};
      VectorDbl<nVar> dw[2], pa[2], pb[2];
      for (size_t v = 0; v < nVar; ++v) {
        dw[0](v) = r(gen);
        pa[0](v) = r(gen);
        pb[0](v) = r(gen);
      }
      double m[3][3], mr[3][3];
      for (size_t d = 0; d < nDim; ++d) {
        m[0][d] = dw[0](d + 1)[0];
        m[1][d] = pa[0](d + 1)[0];
        m[2][d] = pb[0](d + 1)[0];
      }
      for (int a = 0; a < 3; ++a) rotate(m[a], mr[a]);
      dw[1] = dw[0];
      pa[1] = pa[0];
      pb[1] = pb[0];
      for (size_t d = 0; d < nDim; ++d) {
        dw[1](d + 1) = mr[0][d];
        pa[1](d + 1) = mr[1][d];
        pb[1](d + 1) = mr[2][d];
      }
      Double phi[2][8], tau[2][2];
      for (int side = 0; side < 2; ++side) {
        CPair<CCompressiblePrimitives<nDim, nDim + 4>> V;
        V.i = TeCNOAdjointChecks::Primitives<nDim>(rho[0], side ? ur[0] : u[0], p[0]);
        V.j = TeCNOAdjointChecks::Primitives<nDim>(rho[1], side ? ur[1] : u[1], p[1]);
        VectorDbl<nDim> unit;
        for (size_t d = 0; d < nDim; ++d) unit(d) = side ? nr[d] : n[d];
        const auto avg = roeAveragedVariables(Double(TeCNOAdjointChecks::GAMMA), V, unit);
        VectorDbl<nVar> q, q_i, q_k;
        tecnoAdjointEdgeVA(Double(TeCNOAdjointChecks::GAMMA), avg, unit, Double(1.0), Double(1.0), Double(1.0),
                           Double(0.5), dw[side], pa[side], pb[side], V.i, V.j, 1.0, 0.0, q, q_i, q_k, phi[side],
                           nullptr, tau[side]);
      }
      for (int a = 0; a < 8; ++a) worstPhi = std::max(worstPhi, fabs(phi[1][a][0] - phi[0][a][0]));
      for (int a = 0; a < 2; ++a) worstTau = std::max(worstTau, fabs(tau[1][a][0] - tau[0][a][0]) / tau[0][a][0]);
    }
    INFO("nDim " << nDim << ": rotation, max |dphi| " << worstPhi << ", max |dtau|/tau " << worstTau);
    CHECK(worstPhi < 1e-10);
    CHECK(worstTau < 1e-12);
  }
}
}  // namespace

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_VA: Theorem A1 and conservation with the per-edge-end limiter", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyVAEntropyCase<2>();
  EdgeEntropyVAEntropyCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_VA: phi = 1 for linear data and zero fields, Phi = I, range of L4", "[P1Flux]") {
  EdgeEntropyVAPropertiesCase<2>();
  EdgeEntropyVAPropertiesCase<3>();
  /*--- L4: phi alpha = Delta g(t), t = alpha / Delta, g = t(1+t)/(1+t^2) in [(1-sqrt2)/2, (1+sqrt2)/2] (tau = 0). ---*/
  double gMin = 1e300, gMax = -1e300;
  for (int k = -40000; k <= 40000; ++k) {
    const double t = k / 1000.0;
    const double g = t * TeCNOAdjoint::EdgeVanAlbada(1.0, t, t * t, 0.0);
    gMin = std::min(gMin, g);
    gMax = std::max(gMax, g);
  }
  INFO("L4 range [" << gMin << ", " << gMax << "]");
  CHECK(fabs(gMin - 0.5 * (1.0 - sqrt(2.0))) < 1e-6);
  CHECK(fabs(gMax - 0.5 * (1.0 + sqrt(2.0))) < 1e-6);

  /*--- L3: smooth through Delta = alpha = 0 with tau > 0: phi(h d, h a) = 1 - h^2 (a^2 - a d)/tau + O(h^4), so the
   * deviation from 1 falls by 100 when h falls by 10, for any direction (d, a). ---*/
  const double tau = 1e-30;
  double worstRatio = 0.0;
  for (int k = 0; k < 16; ++k) {
    const double d = cos(0.4 * k), a = 1.7 * sin(0.4 * k + 0.3);
    if (fabs(a * a - a * d) < 1e-3) continue;
    auto dev = [&](double h) {
      const double D = h * d, A = h * a;
      return 1.0 - TeCNOAdjoint::EdgeVanAlbada(D * D, A * D, A * A, tau);
    };
    const double h1 = 1e-3 * sqrt(tau), h2 = 1e-4 * sqrt(tau);
    const double expected = h1 * h1 * (a * a - a * d) / tau;
    worstRatio = std::max(worstRatio, fabs(dev(h1) / expected - 1.0));
    worstRatio = std::max(worstRatio, fabs(dev(h1) / dev(h2) / 100.0 - 1.0));
  }
  INFO("L3 smoothness at the origin, worst relative deviation " << worstRatio);
  CHECK(worstRatio < 1e-3);
}

/*--- TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_TVD (ROE_TECNO_PLAN.md 6.6, P1_TECNO_ADJ_LIMITER.md fourth candidate + freeze):
 * the solver passes against an independent reference, the frozen-field box of the final values, Theorem A1 with the
 * stored Phi, own clip = 1 on linear data, uniform states and D = 0, the freeze rule, numbering invariance, the shear
 * block under rotation, the noise threshold, FIRST_RING_JUMPS with the stored Phi, and MPI (rho and Phi by global
 * index written for 1/2/4 ranks, compared by the check job). ---*/
namespace {

namespace tac = TeCNOAdjointChecks;

/*--- Nodal states as a function of the coordinates (a smoothed oblique shock with shear and a vortex-like swirl). ---*/
template <class Geometry>
tac::States CoordinateStates(const Geometry& geometry, unsigned short nDim) {
  tac::States S;
  const auto nPoint = geometry.GetnPoint();
  S.rho.resize(nPoint);
  S.p.resize(nPoint);
  S.u.resize(nPoint);
  for (auto i = 0ul; i < nPoint; ++i) {
    const auto* x = geometry.nodes->GetCoord(i);
    const double z = (nDim == 3) ? x[2] : 0.0;
    const double xi = (x[0] + 0.4 * x[1] - 0.25 * z - 0.55) / 0.07;
    const double step = tanh(xi);
    S.rho[i] = 1.0 + 0.35 * step + 0.04 * sin(9.0 * x[1] + 3.0 * z);
    S.p[i] = (1.0 + 0.6 * step) * (1.0 + 0.03 * cos(7.0 * x[0]));
    S.u[i] = {0.9 - 0.3 * step + 0.1 * sin(5.0 * x[1]), 0.2 * step + 0.15 * cos(6.0 * x[0] + z), 0.0};
    if (nDim == 3) S.u[i][2] = 0.1 * sin(4.0 * x[0] - 3.0 * x[1]) - 0.05 * step;
  }
  return S;
}

/*--- The same mesh file with the point numbers permuted (elements and markers renumbered). ---*/
void PermuteSimplexMesh(const std::string& in, const std::string& out, unsigned seed) {
  if (SU2_MPI::GetRank() != MASTER_NODE) return;
  std::ifstream f(in);
  std::vector<std::string> lines;
  for (std::string line; std::getline(f, line);) lines.push_back(line);
  unsigned long nPoint = 0;
  size_t pointStart = 0;
  for (size_t l = 0; l < lines.size(); ++l) {
    if (lines[l].rfind("NPOIN=", 0) == 0) {
      nPoint = std::stoul(lines[l].substr(6));
      pointStart = l + 1;
    }
  }
  std::vector<unsigned long> perm(nPoint);
  for (auto i = 0ul; i < nPoint; ++i) perm[i] = i;
  std::mt19937 gen(seed);
  std::shuffle(perm.begin(), perm.end(), gen);
  auto renumber = [&](const std::string& line) {
    std::istringstream is(line);
    std::ostringstream os;
    int type;
    is >> type;
    os << type;
    for (unsigned long node; is >> node;) os << " " << perm[node];
    return os.str();
  };
  std::ofstream o(out);
  o.precision(17);
  enum { HEADER, ELEMS, MARKS } mode = HEADER;
  std::vector<std::string> points(nPoint);
  for (auto i = 0ul; i < nPoint; ++i) points[perm[i]] = lines[pointStart + i];
  for (size_t l = 0; l < lines.size(); ++l) {
    const auto& line = lines[l];
    if (line.rfind("NELEM=", 0) == 0) { mode = ELEMS; o << line << "\n"; continue; }
    if (line.rfind("NPOIN=", 0) == 0) {
      o << line << "\n";
      for (const auto& pt : points) o << pt << "\n";
      l += nPoint;
      mode = HEADER;
      continue;
    }
    if (line.rfind("NMARK=", 0) == 0) { mode = MARKS; o << line << "\n"; continue; }
    if ((line.rfind("MARKER_", 0) == 0) || (line.rfind("NDIME=", 0) == 0) || (mode == HEADER)) { o << line << "\n"; continue; }
    o << renumber(line) << "\n";
  }
}

/*--- Run the passes on a serial geometry: GG (median or moved dual) or the P1 average. ---*/
template <size_t nDim, class Geometry>
tac::TVDData RunTVD(const Geometry& geometry, const tac::States& S, bool projected, const tac::P1Average* p1,
                    const su2activematrix* wOverride = nullptr) {
  tac::TVDData d;
  const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
  const auto w = wOverride ? *wOverride : tac::EntropyField(S, nDim);
  const auto grad = tac::TVDGradientOf<nDim>(geometry, w, p1);
  d.ing = tac::TVDIngredientsOf<nDim>(geometry, w, grad, es);
  auto noHalo = [](su2activematrix&) {};
  if (p1) {
    tac::TVDPasses(geometry, nDim, p1->weights, p1->volume, d, noHalo);
  } else {
    auto volume = [&](unsigned long i) { return geometry.nodes->GetVolume(i); };
    tac::TVDPasses(geometry, nDim, TeCNOAdjoint::GreenGaussWeights<Geometry>{geometry, nDim}, volume, d, noHalo);
  }
  return d;
}

template <size_t nDim>
void EdgeEntropyTVDCase() {
  constexpr size_t nVar = nDim + 2;
  for (const bool moved : {false, true}) {
    for (const bool p1Average : {false, true}) {
      const std::string mesh = "tecno_tvd_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 7 : 3, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
      const auto nPoint = geometry.GetnPoint();
      auto volumeV = [&](unsigned long i) { return geometry.nodes->GetVolume(i); };
      double refDiff = 0.0, box = 0.0, identity = 0.0, production = -1e300, conservation = 0.0, phiMin = 1e300,
             phiMax = -1e300, activity = 0.0;
      std::mt19937 gen(71);
      for (int t = 0; t < 8; ++t) {
        const auto S = (t < 2) ? CoordinateStates(geometry, nDim) : tac::RandomStates(nPoint, nDim, gen, (t % 2) ? 0.3 : 1.0);
        const bool projected = (t % 2);
        const auto d = RunTVD<nDim>(geometry, S, projected, p1p);
        double act = 0.0;
        const auto ref = p1p ? tac::TVDReference(geometry, nDim, d.ing, p1.weights, p1.volume, &act)
                             : tac::TVDReference(geometry, nDim, d.ing, TeCNOAdjoint::GreenGaussWeights<CGeometry>{geometry, nDim},
                                                 volumeV, &act);
        activity = std::max(activity, act);
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int c = 0; c < 8; ++c) {
            refDiff = std::max(refDiff, double(fabs(d.phi(e, c) - ref(e, c))));
            phiMin = std::min(phiMin, double(d.phi(e, c)));
            phiMax = std::max(phiMax, double(d.phi(e, c)));
          }
        }
        box = std::max(box, p1p ? tac::TVDBoxViolation(geometry, nDim, d.ing, d.phi, p1.weights, p1.volume)
                                : tac::TVDBoxViolation(geometry, nDim, d.ing, d.phi,
                                                       TeCNOAdjoint::GreenGaussWeights<CGeometry>{geometry, nDim}, volumeV));
        /*--- Theorem A1 with the stored Phi, L^T D L from the ingredient coefficients D. ---*/
        const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
        const auto w = tac::EntropyField(S, nDim);
        const double ramp = (t % 3 == 0) ? 0.6 : 1.0;
        double sumLDL = 0.0;
        const auto R = tac::TVDResidual<nDim>(geometry, es, d.phi, w, ramp, p1p, &d.ing, sumLDL);
        double wR = 0.0, absWR = 0.0, maxR = 0.0, cons[nVar] = {0.0};
        for (auto i = 0ul; i < nPoint; ++i) {
          for (size_t v = 0; v < nVar; ++v) {
            wR += w(i, v) * R(i, v);
            absWR += fabs(w(i, v) * R(i, v));
            maxR = std::max(maxR, double(fabs(R(i, v))));
            cons[v] += R(i, v);
          }
        }
        identity = std::max(identity, fabs(wR - sumLDL) / absWR);
        production = std::max(production, -sumLDL / absWR);
        for (size_t v = 0; v < nVar; ++v) conservation = std::max(conservation, fabs(cons[v]) / maxR);
      }
      INFO("nDim " << nDim << " moved " << moved << " P1 average " << p1Average << ": |Phi - Phi_ref| " << refDiff
                   << ", box " << box << ", A1 identity " << identity << ", production " << production
                   << ", conservation " << conservation << ", Phi in [" << phiMin << ", " << phiMax
                   << "], largest activity " << activity);
      CHECK(refDiff < 1e-10);
      CHECK(box < 1e-12);
      CHECK(identity < 1e-12);
      CHECK(production < 0.0);
      CHECK(conservation < 1e-12);
      CHECK(phiMin >= 0.0);
      CHECK(phiMax <= 1.0);
      CHECK(phiMin < 0.5);  /*--- The shock-like states activate the limiter. ---*/
      if (SU2_MPI::GetRank() == MASTER_NODE) WARN("EDGE_ENTROPY_TVD nDim " << nDim << " moved " << moved << " P1 "
                                                  << p1Average << ": largest fraction of limited edge-end fields " << activity);

      /*--- Linear w (P1 average, linear exact at every node): the own clip is 1 wherever the jump is above roundoff;
       * the node factor activity is reported (the envelope may exceed the box on linear data, model 4). ---*/
      if (p1Average) {
        su2activematrix wLin(nPoint, nVar);
        const double coef[5][3] = {{0.7, -0.4, 0.3}, {0.2, 0.9, -0.5}, {-0.6, 0.3, 0.8}, {0.4, 0.5, -0.7}, {-0.3, -0.8, 0.6}};
        for (auto i = 0ul; i < nPoint; ++i) {
          for (size_t v = 0; v < nVar; ++v) {
            wLin(i, v) = 0.5 * (v + 1);
            for (size_t dd = 0; dd < nDim; ++dd) wLin(i, v) += coef[v][dd] * geometry.nodes->GetCoord(i)[dd];
          }
        }
        const auto S = CoordinateStates(geometry, nDim);
        const auto d = RunTVD<nDim>(geometry, S, false, p1p, &wLin);
        double worstOwn = 0.0;
        unsigned long limited = 0;
        const auto ed = tac::TVDRefEdges(geometry, nDim, d.ing);
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int f = 0; f < 4; ++f) {
            if (!(fabs(ed[e].dy[f]) > 1e3 * ed[e].d[f])) continue;
            for (int x = 0; x < 2; ++x) worstOwn = std::max(worstOwn, double(fabs(d.clip(e, TeCNOAdjoint::TVD_CLIP_P1 + 4 * x + f) - 1.0)));
          }
          for (int c = 0; c < 8; ++c) limited += (d.phi(e, c) < 1.0 - 1e-12);
        }
        INFO("nDim " << nDim << " moved " << moved << ": linear w, |P1 - 1| " << worstOwn << ", limited fraction "
                     << double(limited) / (8.0 * geometry.GetnEdge()));
        CHECK(worstOwn < 1e-12);
      }

      /*--- Uniform state: Phi = 1 exactly; D_M = 0 on every edge: rho_M = 1. ---*/
      {
        tac::States U;
        U.rho.assign(nPoint, 1.3);
        U.p.assign(nPoint, 0.9);
        U.u.assign(nPoint, {0.4, -0.2, (nDim == 3) ? 0.1 : 0.0});
        const auto d = RunTVD<nDim>(geometry, U, false, p1p);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int c = 0; c < 8; ++c) dev = std::max(dev, double(fabs(d.phi(e, c) - 1.0)));
        CHECK(dev == 0.0);

        const auto Sx = CoordinateStates(geometry, nDim);
        auto dz = RunTVD<nDim>(geometry, Sx, false, p1p);
        /*--- Both acoustic columns (canonical M is the local P of a flipped edge). ---*/
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          dz.ing(e, TeCNOAdjoint::TVD_D + 0) = 0.0;
          dz.ing(e, TeCNOAdjoint::TVD_D + 2) = 0.0;
        }
        auto noHalo = [](su2activematrix&) {};
        if (p1p) {
          tac::TVDPasses(geometry, nDim, p1.weights, p1.volume, dz, noHalo);
        } else {
          tac::TVDPasses(geometry, nDim, TeCNOAdjoint::GreenGaussWeights<CGeometry>{geometry, nDim}, volumeV, dz, noHalo);
        }
        double devM = 0.0;
        for (auto i = 0ul; i < nPoint; ++i) devM = std::max(devM, double(fabs(dz.rho(i, 0) - 1.0) + fabs(dz.rho(i, 3) - 1.0)));
        CHECK(devM == 0.0);
      }
    }
  }
}

template <size_t nDim>
void EdgeEntropyTVDInvarianceCase() {
  constexpr size_t nVar = nDim + 2;
  /*--- Numbering: the same lattice mesh (ties of the leading coordinates) with permuted point numbers gives the same
   * canonical Phi on every edge, keyed by the coordinates of the canonical ends. ---*/
  for (const bool p1Average : {false, true}) {
    const std::string mesh = "tecno_tvd_num_" + std::to_string(nDim) + "d.su2";
    const std::string meshPerm = "tecno_tvd_perm_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.3, 0.5);
    PermuteSimplexMesh(mesh, meshPerm, 5);
    std::map<std::vector<double>, std::array<double, 8>> values[2];
    for (int m = 0; m < 2; ++m) {
      MeshCase test(m ? meshPerm : mesh, "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const auto S = CoordinateStates(geometry, nDim);
      const auto d = RunTVD<nDim>(geometry, S, true, p1Average ? &p1 : nullptr);
      const auto ed = tac::TVDRefEdges(geometry, nDim, d.ing);
      for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
        std::vector<double> key;
        for (int x = 0; x < 2; ++x)
          for (size_t dd = 0; dd < nDim; ++dd) key.push_back(geometry.nodes->GetCoord(ed[e].n[x])[dd]);
        std::array<double, 8> v;
        for (int x = 0; x < 2; ++x) {
          for (int f = 0; f < 4; ++f) {
            const int y = ed[e].flip ? 1 - x : x;
            const int fl = ed[e].flip ? ((f == 0) ? 3 : ((f == 3) ? 0 : f)) : f;
            v[4 * x + f] = d.phi(e, 4 * y + fl);
          }
        }
        values[m][key] = v;
      }
    }
    double worst = 0.0;
    size_t matched = 0;
    for (const auto& kv : values[0]) {
      const auto it = values[1].find(kv.first);
      if (it == values[1].end()) continue;
      ++matched;
      for (int c = 0; c < 8; ++c) worst = std::max(worst, fabs(kv.second[c] - it->second[c]));
    }
    INFO("nDim " << nDim << " P1 " << p1Average << ": renumbered mesh, " << matched << " of " << values[0].size()
                 << " edges matched, max |dPhi| " << worst);
    CHECK(matched == values[0].size());
    CHECK(worst < 1e-10);
  }

  /*--- Shear block under rotation, and the scalar ingredients, D and the guards (rotation invariant). ---*/
  std::mt19937 gen(83);
  std::uniform_real_distribution<double> r(-1.0, 1.0);
  double Qr[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  if (nDim == 2) {
    Qr[0][0] = cos(0.9); Qr[0][1] = -sin(0.9); Qr[1][0] = sin(0.9); Qr[1][1] = cos(0.9);
  } else {
    const double ax[3] = {2.0 / sqrt(29.0), -3.0 / sqrt(29.0), 4.0 / sqrt(29.0)}, c = cos(0.9), sn = sin(0.9);
    for (int a = 0; a < 3; ++a)
      for (int b = 0; b < 3; ++b) Qr[a][b] = c * (a == b) + (1.0 - c) * ax[a] * ax[b];
    Qr[0][1] -= sn * ax[2]; Qr[1][0] += sn * ax[2];
    Qr[0][2] += sn * ax[1]; Qr[2][0] -= sn * ax[1];
    Qr[1][2] -= sn * ax[0]; Qr[2][1] += sn * ax[0];
  }
  auto rotate = [&](const double* x, double* y) {
    for (size_t a = 0; a < nDim; ++a) {
      y[a] = 0.0;
      for (size_t b = 0; b < nDim; ++b) y[a] += Qr[a][b] * x[b];
    }
  };
  double worst = 0.0;
  for (int t = 0; t < 50; ++t) {
    double u[2][3] = {{0.0}}, ur[2][3] = {{0.0}}, n[3] = {0.0}, nr[3] = {0.0}, norm = 0.0;
    for (size_t dd = 0; dd < nDim; ++dd) {
      u[0][dd] = 0.6 * r(gen);
      u[1][dd] = 0.6 * r(gen);
      n[dd] = r(gen);
      norm += n[dd] * n[dd];
    }
    for (size_t dd = 0; dd < nDim; ++dd) n[dd] /= sqrt(norm);
    rotate(u[0], ur[0]);
    rotate(u[1], ur[1]);
    rotate(n, nr);
    const double rho[2] = {exp(r(gen)), exp(r(gen))}, p[2] = {exp(r(gen)), exp(r(gen))};
    VectorDbl<nVar> vec[2][3];
    for (int a = 0; a < 3; ++a)
      for (size_t v = 0; v < nVar; ++v) vec[0][a](v) = r(gen);
    for (int a = 0; a < 3; ++a) {
      vec[1][a] = vec[0][a];
      double m[3] = {0.0}, mr[3] = {0.0};
      for (size_t dd = 0; dd < nDim; ++dd) m[dd] = vec[0][a](dd + 1)[0];
      rotate(m, mr);
      for (size_t dd = 0; dd < nDim; ++dd) vec[1][a](dd + 1) = mr[dd];
    }
    Double out[2][TeCNOAdjoint::TVD_SHEAR + 9];
    for (int side = 0; side < 2; ++side) {
      CPair<CCompressiblePrimitives<nDim, nDim + 4>> V;
      V.i = tac::Primitives<nDim>(rho[0], side ? ur[0] : u[0], p[0]);
      V.j = tac::Primitives<nDim>(rho[1], side ? ur[1] : u[1], p[1]);
      VectorDbl<nDim> unit;
      for (size_t dd = 0; dd < nDim; ++dd) unit(dd) = side ? nr[dd] : n[dd];
      const auto avg = roeAveragedVariables(Double(tac::GAMMA), V, unit);
      tecnoAdjointTVDIngredients(Double(tac::GAMMA), avg, unit, Double(1.1), Double(0.7), Double(1.9), Double(0.5),
                                 vec[side][0], vec[side][1], vec[side][2], V.i, V.j, out[side]);
    }
    /*--- Columns 0..14 invariant; the shear vectors rotate (norms and mutual products invariant). ---*/
    for (unsigned short c = 0; c < TeCNOAdjoint::TVD_SHEAR; ++c)
      worst = std::max(worst, double(fabs(out[1][c][0] - out[0][c][0])) / (1.0 + fabs(out[0][c][0])));
    for (int a = 0; a < 3; ++a) {
      for (int b = 0; b < 3; ++b) {
        double dot0 = 0.0, dot1 = 0.0;
        for (size_t dd = 0; dd < nDim; ++dd) {
          dot0 += out[0][TeCNOAdjoint::TVD_SHEAR + a * nDim + dd][0] * out[0][TeCNOAdjoint::TVD_SHEAR + b * nDim + dd][0];
          dot1 += out[1][TeCNOAdjoint::TVD_SHEAR + a * nDim + dd][0] * out[1][TeCNOAdjoint::TVD_SHEAR + b * nDim + dd][0];
        }
        worst = std::max(worst, fabs(dot1 - dot0) / (1.0 + fabs(dot0)));
      }
    }
  }
  INFO("nDim " << nDim << ": rotation of the ingredients, worst relative deviation " << worst);
  CHECK(worst < 1e-12);

  /*--- tecnoAdjointEdgePhi with Phi = 1: q_i = q_k = q = tecnoDissipation(L), L = dw - 1/2 ramp (p_i + p_k). ---*/
  {
    double worstOnes = 0.0;
    for (int t = 0; t < 50; ++t) {
      double ui[3] = {0.0}, uk[3] = {0.0}, n[3] = {0.0}, norm = 0.0;
      for (size_t dd = 0; dd < nDim; ++dd) {
        ui[dd] = 0.5 * r(gen);
        uk[dd] = 0.5 * r(gen);
        n[dd] = r(gen);
        norm += n[dd] * n[dd];
      }
      CPair<CCompressiblePrimitives<nDim, nDim + 4>> V;
      V.i = tac::Primitives<nDim>(exp(r(gen)), ui, exp(r(gen)));
      V.j = tac::Primitives<nDim>(exp(r(gen)), uk, exp(r(gen)));
      VectorDbl<nDim> unit;
      for (size_t dd = 0; dd < nDim; ++dd) unit(dd) = n[dd] / sqrt(norm);
      const auto avg = roeAveragedVariables(Double(tac::GAMMA), V, unit);
      VectorDbl<nVar> dw, pi, pk, L, q, qi, qk;
      const double ramp = (t % 2) ? 1.0 : 0.6;
      for (size_t v = 0; v < nVar; ++v) {
        dw(v) = r(gen);
        pi(v) = r(gen);
        pk(v) = r(gen);
        L(v) = dw(v) - 0.5 * ramp * (pi(v) + pk(v));
      }
      Double ones[8];
      for (int c = 0; c < 8; ++c) ones[c] = 1.0;
      tecnoAdjointEdgePhi(Double(tac::GAMMA), avg, unit, Double(1.1), Double(0.7), Double(1.9), Double(0.5), dw, pi, pk,
                          ramp, 0.0, ones, q, qi, qk);
      const auto ref = tecnoDissipation(Double(tac::GAMMA), avg, unit, Double(1.1), Double(0.7), Double(1.9), Double(0.5), L);
      double refMax = 1e-300;
      for (size_t v = 0; v < nVar; ++v) refMax = std::max(refMax, double(fabs(ref(v)[0])));
      for (size_t v = 0; v < nVar; ++v) {
        worstOnes = std::max(worstOnes, double(fabs(q(v)[0] - ref(v)[0])) / refMax);
        worstOnes = std::max(worstOnes, double(fabs(qi(v)[0] - q(v)[0]) + fabs(qk(v)[0] - q(v)[0])) / refMax);
      }
    }
    INFO("nDim " << nDim << ": Phi = 1, |q - D L|, |q_a - q| " << worstOnes);
    CHECK(worstOnes < 1e-12);
  }

  /*--- Noise threshold of the shear block: |dy_S| just below / above (nDim + 2) d_S. ---*/
  {
    const std::string mesh = "tecno_tvd_noise_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, 2, 0.2, 1.0);
    MeshCase test(mesh, "");
    auto& geometry = *test.geometry;
    const auto S = CoordinateStates(geometry, nDim);
    auto d = RunTVD<nDim>(geometry, S, false, nullptr);
    bool ok = true;
    for (const double factor : {1.0 - 1e-6, 1.0 + 1e-6}) {
      const double dS = d.ing(0, TeCNOAdjoint::TVD_GUARD + 1);
      double n2 = 0.0;
      for (size_t dd = 0; dd < nDim; ++dd) n2 += pow(d.ing(0, TeCNOAdjoint::TVD_SHEAR + dd), 2);
      if (!(n2 > 0.0)) {
        d.ing(0, TeCNOAdjoint::TVD_SHEAR) = 1.0;
        n2 = 1.0;
      }
      const double scale = factor * (nDim + 2) * dS / sqrt(n2);
      for (size_t dd = 0; dd < nDim; ++dd) d.ing(0, TeCNOAdjoint::TVD_SHEAR + dd) *= scale;
      su2activematrix clip(geometry.GetnEdge(), TeCNOAdjoint::TVD_CLIP_WIDTH);
      TeCNOAdjoint::TVDEdgeClip(geometry, nDim, d.ing, clip);
      const bool noise = (clip(0, TeCNOAdjoint::TVD_CLIP_NOISE) != 0.0);
      ok = ok && (noise == (factor < 1.0));
      if (noise) ok = ok && (clip(0, TeCNOAdjoint::TVD_CLIP_B + 2) == 0.0);
    }
    CHECK(ok);
  }
}

template <size_t nDim>
void EdgeEntropyTVDJumpsCase() {
  for (const bool p1Average : {false, true}) {
    const std::string mesh = "tecno_tvd_jumps_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 4 : 2, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, P1AverageMoved);
    auto& geometry = *test.geometry;
    const tac::P1Average p1(geometry);
    const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
    std::mt19937 gen(19);
    std::uniform_real_distribution<double> r01(0.0, 1.0);
    tac::TVDJumpsResult worst;
    for (int t = 0; t < 6; ++t) {
      const auto S = (t == 0) ? CoordinateStates(geometry, nDim) : tac::RandomStates(geometry.GetnPoint(), nDim, gen, 1.0);
      const bool projected = (t % 2);
      const double ramp = (t == 5) ? 0.4 : 1.0;
      su2activematrix phi;
      if (t < 2) {
        phi = RunTVD<nDim>(geometry, S, projected, p1p).phi;  /*--- limiter values ---*/
      } else {
        /*--- Prescribed heterogeneous values: random per field in [0, 1], unequal M and P, some ends zero. ---*/
        phi.resize(geometry.GetnEdge(), 8);
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int c = 0; c < 8; ++c) phi(e, c) = ((e + c) % 7 == 0) ? 0.0 : r01(gen);
        for (auto e = 0ul; e < geometry.GetnEdge(); e += 5)
          for (int c = 0; c < 4; ++c) phi(e, c) = 0.0;
      }
      const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
      const auto res = tac::TVDJumpsCheck<nDim>(geometry, es, phi, ramp, p1p);
      worst.jumps = std::max(worst.jumps, res.jumps);
      worst.rowSum = std::max(worst.rowSum, res.rowSum);
      worst.asym = std::max(worst.asym, res.asym);
      worst.ones = std::max(worst.ones, res.ones);
      worst.finite = worst.finite && res.finite;
    }
    INFO("nDim " << nDim << " P1 " << p1Average << ": lambda_min(J - K) " << -worst.jumps << ", row sums " << worst.rowSum
                 << ", asymmetry " << worst.asym << ", Phi = 1 vs JumpEdge " << worst.ones);
    CHECK(worst.finite);
    CHECK(worst.jumps < 1e-12);
    CHECK(worst.rowSum < 1e-12);
    CHECK(worst.asym < 1e-12);
    CHECK(worst.ones < 1e-14);
  }
}

/*--- MPI: rho of the owned nodes and Phi of the edges of owned nodes by global index, the halo gradients and the halo
 * rho from an Allgatherv by global index; cut edges computed on both ranks must agree. Written to
 * tecno_tvd_mpi_<n>d_np<size>.dat (master), compared across 1/2/4 ranks by the check job. ---*/
template <size_t nDim>
void EdgeEntropyTVDMPICase() {
  constexpr size_t nVar = nDim + 2;
  const std::string mesh = "tecno_tvd_mpi_" + std::to_string(nDim) + "d.su2";
  WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 4, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
  MeshCase test(mesh, P1AverageMoved);
  auto& geometry = *test.geometry;
  const tac::P1Average p1(geometry);
  const auto S = CoordinateStates(geometry, nDim);
  const auto w = tac::EntropyField(S, nDim);
  auto grad = tac::TVDGradientOf<nDim>(geometry, w, &p1);
  su2activematrix flat(geometry.GetnPoint(), nVar * nDim);
  for (auto i = 0ul; i < geometry.GetnPoint(); ++i)
    for (size_t v = 0; v < nVar; ++v)
      for (size_t dd = 0; dd < nDim; ++dd) flat(i, v * nDim + dd) = grad(i, v, dd);
  tac::TVDHaloCopy(geometry, flat);
  for (auto i = 0ul; i < geometry.GetnPoint(); ++i)
    for (size_t v = 0; v < nVar; ++v)
      for (size_t dd = 0; dd < nDim; ++dd) grad(i, v, dd) = flat(i, v * nDim + dd);
  tac::TVDData d;
  const auto es = tac::TVDEdgeStates<nDim>(geometry, S, false);
  d.ing = tac::TVDIngredientsOf<nDim>(geometry, w, grad, es);
  tac::TVDPasses(geometry, nDim, p1.weights, p1.volume, d, [&](su2activematrix& rho) { tac::TVDHaloCopy(geometry, rho); });

  /*--- Rows: node (kind 0, global index, 4 rho) and edge (kind 1, canonical global ends, 8 canonical Phi). ---*/
  std::vector<double> rows;
  for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
    rows.insert(rows.end(), {0.0, double(geometry.nodes->GetGlobalIndex(i)), 0.0});
    for (int f = 0; f < 4; ++f) rows.push_back(d.rho(i, f));
    for (int f = 0; f < 4; ++f) rows.push_back(0.0);
  }
  const auto ed = tac::TVDRefEdges(geometry, nDim, d.ing);
  for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
    const bool owned = (ed[e].n[0] < geometry.GetnPointDomain()) || (ed[e].n[1] < geometry.GetnPointDomain());
    if (!owned) continue;
    rows.insert(rows.end(), {1.0, double(geometry.nodes->GetGlobalIndex(ed[e].n[0])),
                             double(geometry.nodes->GetGlobalIndex(ed[e].n[1]))});
    for (int x = 0; x < 2; ++x) {
      for (int f = 0; f < 4; ++f) {
        const int y = ed[e].flip ? 1 - x : x;
        const int fl = ed[e].flip ? ((f == 0) ? 3 : ((f == 3) ? 0 : f)) : f;
        rows.push_back(d.phi(e, 4 * y + fl));
      }
    }
  }
  const int size = SU2_MPI::GetSize();
  int count = static_cast<int>(rows.size());
  std::vector<int> counts(size), displs(size, 0);
  SU2_MPI::Allgather(&count, 1, MPI_INT, counts.data(), 1, MPI_INT, SU2_MPI::GetComm());
  for (int rk = 1; rk < size; ++rk) displs[rk] = displs[rk - 1] + counts[rk - 1];
  std::vector<double> all(displs[size - 1] + counts[size - 1]);
  SU2_MPI::Allgatherv(rows.data(), count, MPI_DOUBLE, all.data(), counts.data(), displs.data(), MPI_DOUBLE,
                      SU2_MPI::GetComm());
  std::map<std::array<double, 3>, std::array<double, 8>> table;
  double disagree = 0.0;
  for (size_t p = 0; p < all.size(); p += 11) {
    const std::array<double, 3> key = {all[p], all[p + 1], all[p + 2]};
    std::array<double, 8> v;
    for (int c = 0; c < 8; ++c) v[c] = all[p + 3 + c];
    const auto it = table.find(key);
    if (it != table.end()) {
      for (int c = 0; c < 8; ++c) disagree = std::max(disagree, fabs(it->second[c] - v[c]));
    } else {
      table[key] = v;
    }
  }
  if (SU2_MPI::GetRank() == MASTER_NODE) {
    std::ofstream f("tecno_tvd_mpi_" + std::to_string(nDim) + "d_np" + std::to_string(size) + ".dat");
    f.precision(17);
    for (const auto& kv : table) {
      f << kv.first[0] << " " << kv.first[1] << " " << kv.first[2];
      for (int c = 0; c < 8; ++c) f << " " << kv.second[c];
      f << "\n";
    }
  }
  INFO("nDim " << nDim << " ranks " << size << ": " << table.size() << " rows, cut-edge disagreement " << disagree);
  CHECK(disagree < 1e-13);
  CHECK(table.size() > 0);
}
}  // namespace

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_TVD: reference, frozen-field box, Theorem A1, linear data, uniform state", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyTVDCase<2>();
  EdgeEntropyTVDCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_TVD: freeze rule, numbering invariance, shear rotation, noise threshold", "[P1Flux]") {
  /*--- Freeze rule (TeCNOAdjoint::TVDRecompute): recompute while invalid (also after the limit) or up to LIMITER_ITER. ---*/
  CHECK(TeCNOAdjoint::TVDRecompute(false, 0, 500));
  CHECK(TeCNOAdjoint::TVDRecompute(false, 900, 500));
  CHECK(TeCNOAdjoint::TVDRecompute(true, 500, 500));
  CHECK(!TeCNOAdjoint::TVDRecompute(true, 501, 500));
  CHECK(TeCNOAdjoint::TVDRecompute(true, 0, 0));
  CHECK(!TeCNOAdjoint::TVDRecompute(true, 1, 0));
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyTVDInvarianceCase<2>();
  EdgeEntropyTVDInvarianceCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_TVD: FIRST_RING_JUMPS with the stored Phi, J >= K, J 1 = 0", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyTVDJumpsCase<2>();
  EdgeEntropyTVDJumpsCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_TVD: MPI, rho and Phi by global index, cut edges", "[P1Flux]") {
  EdgeEntropyTVDMPICase<2>();
  EdgeEntropyTVDMPICase<3>();
}

/*--- TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT (ROE_TECNO_PLAN.md 6.9, P1_TECNO_ADJ_LIMITER.md candidate 8 + freeze): the
 * passes against an independent reference, the frozen-field box of the final values at the ramps 0.25/0.5/1, Theorem
 * A1' with the stored values, bounds, linear w (phi_c = alpha = 1, gamma = 0), uniform state, zero D, zero speeds,
 * numbering invariance, FIRST_RING_JUMPS with the stored phi_c (J' >= K_r), MPI (values and residual by global index
 * written for 1/2/4 ranks) and the dump of fixed states for the model parity check (limiter8/su2_parity.py). ---*/
namespace {

template <size_t nDim, class Geometry>
tac::FCTData RunFCT(const Geometry& geometry, const tac::States& S, bool projected, const tac::P1Average* p1,
                    const su2activematrix* wOverride = nullptr, const su2activematrix* ingOverride = nullptr,
                    unsigned short nPasses = 1, bool nodeInput = false, bool lens = false) {
  tac::FCTData d;
  const auto w = wOverride ? *wOverride : tac::EntropyField(S, nDim);
  if (ingOverride) {
    d.ing = *ingOverride;
  } else {
    const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
    const auto grad = tac::TVDGradientOf<nDim>(geometry, w, p1);
    d.ing = tac::FCTIngredientsOf<nDim>(geometry, w, grad, es);
  }
  auto noHalo = [](su2activematrix&) {};
  if (p1) {
    tac::FCTRun(geometry, nDim, p1->weights, p1->volume, w, d, noHalo, nPasses, nodeInput, lens);
  } else {
    auto volume = [&](unsigned long i) { return geometry.nodes->GetVolume(i); };
    tac::FCTRun(geometry, nDim, TeCNOAdjoint::GreenGaussWeights<Geometry>{geometry, nDim}, volume, w, d, noHalo, nPasses,
                nodeInput, lens);
  }
  return d;
}

template <class Geometry>
tac::FCTRefResult RefFCT(const Geometry& geometry, unsigned short nDim, const su2activematrix& ing,
                         const su2activematrix& w, const tac::P1Average* p1, unsigned short nPasses = 1,
                         bool nodeInput = false, bool swapRows = false, bool lens = false, bool lensTau = true) {
  if (p1) return tac::FCTReference(geometry, nDim, ing, w, p1->weights, p1->volume, nPasses, nodeInput, swapRows, lens, lensTau);
  auto volume = [&](unsigned long i) { return geometry.nodes->GetVolume(i); };
  return tac::FCTReference(geometry, nDim, ing, w, TeCNOAdjoint::GreenGaussWeights<Geometry>{geometry, nDim}, volume,
                           nPasses, nodeInput, swapRows, lens, lensTau);
}

/*--- Largest |stored - reference| over (edge, canonical field, phi_c/alpha/gamma), and finiteness. ---*/
double FCTRefDiff(const tac::FCTRefResult& ref, const su2activematrix& store, bool& finite) {
  double worst = 0.0;
  for (unsigned long e = 0; e < ref.ed.size(); ++e) {
    const auto& r = ref.ed[e];
    for (int f = 0; f < 4; ++f) {
      const double v[3] = {tac::FCTStored(store, e, r.flip, 0, f), tac::FCTStored(store, e, r.flip, 1, f),
                           tac::FCTStored(store, e, r.flip, 2, f)};
      const double rv[3] = {r.phic[f], r.alpha[f], r.gam[f]};
      for (int k = 0; k < 3; ++k) {
        finite = finite && std::isfinite(v[k]);
        worst = std::max(worst, std::fabs(v[k] - rv[k]));
      }
    }
  }
  return worst;
}

template <size_t nDim>
void EdgeEntropyFCTCase() {
  constexpr size_t nVar = nDim + 2;
  namespace ta = TeCNOAdjoint;
  for (const bool moved : {false, true}) {
    for (const bool p1Average : {false, true}) {
      const std::string mesh = "tecno_fct_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 7 : 3, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
      const auto nPoint = geometry.GetnPoint();
      double refDiff = 0.0, box = 0.0, identity = 0.0, conservation = 0.0, minProd = 1e300, minPhi = 1e300,
             maxGam = 0.0, sumBound = 0.0, outside = 0.0, monotone = 0.0, gain = 0.0, meanDiff = 0.0;
      bool finite = true;
      std::mt19937 gen(73);
      for (int t = 0; t < 8; ++t) {
        const auto S = (t < 2) ? CoordinateStates(geometry, nDim) : tac::RandomStates(nPoint, nDim, gen, (t % 2) ? 0.3 : 1.0);
        const bool projected = (t % 2);
        const auto w = tac::EntropyField(S, nDim);
        const auto d1 = RunFCT<nDim>(geometry, S, projected, p1p);
        const auto ref1 = RefFCT(geometry, nDim, d1.ing, w, p1p);
        refDiff = std::max(refDiff, FCTRefDiff(ref1, d1.store, finite));
        for (const double r : {0.25, 0.5, 1.0}) box = std::max(box, tac::FCTBoxViolation(ref1, nDim, d1.store, r));
        /*--- S4e (ROE_TECNO_PLAN.md 6.11): 4 passes against the reference, the box with the final values, alpha
         * nondecreasing over the passes; the checks below use the 4-pass store. ---*/
        /*--- Passes > 1 amplify rounding-level differences of the summation order (the observer ratio Q/Pm' of two
         * small numbers, D5 class, limiter phase only; ROE_TECNO_PLAN.md 6.11): SU2 and the reference are compared by
         * the mean of alpha, the box and monotonicity are checked on each. ---*/
        auto meanAlphaDiff = [&](const tac::FCTRefResult& rf, const su2activematrix& st) {
          double sum = 0.0;
          size_t n = 0;
          for (unsigned long e = 0; e < rf.ed.size(); ++e)
            for (int f = 0; f < 4; ++f, ++n) sum += tac::FCTStored(st, e, rf.ed[e].flip, 1, f) - rf.ed[e].alpha[f];
          return std::fabs(sum) / std::max<size_t>(n, 1);
        };
        const auto d = RunFCT<nDim>(geometry, S, projected, p1p, nullptr, nullptr, 4);
        const auto ref = RefFCT(geometry, nDim, d.ing, w, p1p, 4);
        meanDiff = std::max(meanDiff, meanAlphaDiff(ref, d.store));
        box = std::max(box, tac::FCTBoxViolation(ref, nDim, d.store, 1.0));
        for (const double r : {0.25, 0.5, 1.0}) box = std::max(box, tac::FCTBoxViolation(ref, nDim, d.store, r));
        /*--- Passes 2 and 3: reference and box as well; alpha nondecreasing pass by pass (1 <= 2 <= 3 <= 4). ---*/
        const su2activematrix* prev = &d1.store;
        std::vector<tac::FCTData> mid;
        for (const unsigned short np : {2, 3}) {
          mid.push_back(RunFCT<nDim>(geometry, S, projected, p1p, nullptr, nullptr, np));
          const auto refn = RefFCT(geometry, nDim, mid.back().ing, w, p1p, np);
          meanDiff = std::max(meanDiff, meanAlphaDiff(refn, mid.back().store));
          box = std::max(box, tac::FCTBoxViolation(refn, nDim, mid.back().store, 1.0));
        }
        const su2activematrix* stores[] = {&mid[0].store, &mid[1].store, &d.store};
        for (const su2activematrix* next : stores) {
          for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
            for (int f = 0; f < 4; ++f)
              monotone = std::min(monotone, double((*next)(e, ta::FCT_ALPHA + f) - (*prev)(e, ta::FCT_ALPHA + f)));
          prev = next;
        }
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f) gain += double(d.store(e, ta::FCT_ALPHA + f) - d1.store(e, ta::FCT_ALPHA + f));
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int f = 0; f < 4; ++f) {
            const double pc = d.store(e, ta::FCT_PHIC + f), al = d.store(e, ta::FCT_ALPHA + f), ga = d.store(e, ta::FCT_GAMMA + f);
            outside = std::max(outside, std::max({-pc, pc - 1.0, -al, al - 1.0, -ga, ga - 1.0}));
            sumBound = std::max(sumBound, std::fabs(al + ga - 1.0));
            minPhi = std::min(minPhi, al * pc);
            maxGam = std::max(maxGam, ga);
          }
        }
        const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
        for (const double ramp : {0.25, 0.5, 1.0}) {
          double prod = 0.0;
          const auto R = tac::FCTResidual<nDim>(geometry, es, d.store, w, ramp, p1p, &d.ing, prod);
          double wR = 0.0, absWR = 0.0, maxR = 0.0, cons[nVar] = {0.0};
          for (auto i = 0ul; i < nPoint; ++i) {
            for (size_t v = 0; v < nVar; ++v) {
              wR += w(i, v) * R(i, v);
              absWR += fabs(w(i, v) * R(i, v));
              maxR = std::max(maxR, double(fabs(R(i, v))));
              cons[v] += R(i, v);
            }
          }
          identity = std::max(identity, fabs(wR - prod) / absWR);
          minProd = std::min(minProd, prod);
          for (size_t v = 0; v < nVar; ++v) conservation = std::max(conservation, fabs(cons[v]) / maxR);
        }
      }
      INFO("nDim " << nDim << " moved " << moved << " P1 average " << p1Average << ": |stored - reference| " << refDiff
                   << ", box " << box << ", A1' identity " << identity << ", min production " << minProd
                   << ", conservation " << conservation << ", outside [0,1] " << outside << ", |alpha + gamma - 1| "
                   << sumBound << ", min alpha phi_c " << minPhi << ", max gamma " << maxGam
                   << ", min alpha(4 passes) - alpha(1) " << monotone << ", sum of the gains " << gain
                   << ", |mean alpha - reference| (2-4 passes) " << meanDiff);
      CHECK(finite);
      CHECK(meanDiff < 1e-3);
      CHECK(monotone >= 0.0);
      CHECK(gain > 0.0);  /*--- The shock-like states have vetoed entries that the later passes partly recover. ---*/
      CHECK(refDiff < 1e-10);
      CHECK(box < 1e-12);
      CHECK(identity < 1e-12);
      CHECK(minProd >= 0.0);
      CHECK(conservation < 1e-12);
      CHECK(outside <= 0.0);
      CHECK(sumBound <= 1e-12);  /*--- alpha + gamma = 1 on every entry up to rounding (S4d, ROE_TECNO_PLAN.md 6.10). ---*/
      CHECK(minPhi < 0.5);  /*--- The shock-like states activate the limiter. ---*/
      if (SU2_MPI::GetRank() == MASTER_NODE) WARN("EDGE_ENTROPY_FCT nDim " << nDim << " moved " << moved << " P1 "
                                                  << p1Average << ": min alpha phi_c " << minPhi << ", max gamma " << maxGam);

      /*--- Linear w (P1 average, linear exact at every node): phi_c = alpha = 1, gamma = 0 everywhere. ---*/
      if (p1Average) {
        su2activematrix wLin(nPoint, nVar);
        const double coef[5][3] = {{0.7, -0.4, 0.3}, {0.2, 0.9, -0.5}, {-0.6, 0.3, 0.8}, {0.4, 0.5, -0.7}, {-0.3, -0.8, 0.6}};
        for (auto i = 0ul; i < nPoint; ++i) {
          for (size_t v = 0; v < nVar; ++v) {
            wLin(i, v) = 0.5 * (v + 1);
            for (size_t dd = 0; dd < nDim; ++dd) wLin(i, v) += coef[v][dd] * geometry.nodes->GetCoord(i)[dd];
          }
        }
        const auto S = CoordinateStates(geometry, nDim);
        const auto d = RunFCT<nDim>(geometry, S, false, p1p, &wLin);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int f = 0; f < 4; ++f) {
            dev = std::max(dev, double(fabs(d.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(d.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                       fabs(d.store(e, ta::FCT_GAMMA + f))));
          }
        }
        INFO("nDim " << nDim << " moved " << moved << ": linear w, max |phi_c - 1| + |alpha - 1| + |gamma| " << dev);
        CHECK(dev < 1e-12);
      }

      /*--- Uniform state: no valid field, (phi_c, alpha, gamma) = (1, 1, 0) exactly. ---*/
      {
        tac::States U;
        U.rho.assign(nPoint, 1.3);
        U.p.assign(nPoint, 0.9);
        U.u.assign(nPoint, {0.4, -0.2, (nDim == 3) ? 0.1 : 0.0});
        const auto d = RunFCT<nDim>(geometry, U, false, p1p);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f)
            dev = std::max(dev, double(fabs(d.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(d.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                       fabs(d.store(e, ta::FCT_GAMMA + f))));
        CHECK(dev == 0.0);
      }

      /*--- Zero D of both acoustic fields on every edge: those fields are invalid, contribute no moment, (1, 1, 0);
       * zero |lambda|_fix on every third edge (D unchanged): the attachment ratio is 0; zero D of the entropy field on
       * every second edge next to active observers: finite, reference and box. ---*/
      {
        const auto S = CoordinateStates(geometry, nDim);
        const auto w = tac::EntropyField(S, nDim);
        const auto d0 = RunFCT<nDim>(geometry, S, false, p1p);
        auto ingA = d0.ing;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          ingA(e, ta::TVD_D + 0) = 0.0;
          ingA(e, ta::TVD_D + 2) = 0.0;
        }
        const auto dA = RunFCT<nDim>(geometry, S, false, p1p, nullptr, &ingA);
        double devA = 0.0;
        bool finA = true;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (const int f : {0, 3}) {
            finA = finA && std::isfinite(double(dA.store(e, ta::FCT_ALPHA + f)));
            devA = std::max(devA, double(fabs(dA.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(dA.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                         fabs(dA.store(e, ta::FCT_GAMMA + f))));
          }
        }
        auto ingB = d0.ing;
        const unsigned short X = ta::TVDWidth(nDim);
        for (auto e = 0ul; e < geometry.GetnEdge(); e += 3)
          for (int c = 0; c < 3; ++c) ingB(e, X + ta::FCT_LAMFIX + c) = 0.0;
        for (auto e = 1ul; e < geometry.GetnEdge(); e += 2) ingB(e, ta::TVD_D + 1) = 0.0;
        const auto dB = RunFCT<nDim>(geometry, S, false, p1p, nullptr, &ingB);
        bool finB = true;
        const auto refA = RefFCT(geometry, nDim, ingA, w, p1p);
        const auto refB = RefFCT(geometry, nDim, ingB, w, p1p);
        const double diffA = FCTRefDiff(refA, dA.store, finA), diffB = FCTRefDiff(refB, dB.store, finB);
        const double boxB = tac::FCTBoxViolation(refB, nDim, dB.store, 1.0);
        INFO("nDim " << nDim << " moved " << moved << " P1 " << p1Average << ": zero acoustic D dev " << devA
                     << ", reference " << diffA << "; zero speeds / zero entropy D reference " << diffB << ", box " << boxB);
        CHECK(finA);
        CHECK(finB);
        CHECK(devA == 0.0);
        CHECK(diffA < 1e-10);
        CHECK(diffB < 1e-10);
        CHECK(boxB < 1e-12);
      }
    }
  }
}

/*--- TECNO_ADJOINT_FCT_BOUND= NODE_INPUT (S4f, ROE_TECNO_PLAN.md 6.13): the passes against the independent reference
 * (rows per edge end, bar-state capacity, entropy own bound), the row box with the final values at the ramps 0.25/0.5/1,
 * the node-input identity with independent contributor weights (unfiltered terms, moved dual: s_a != 0 also at interior
 * nodes), the row direction (the reference with near and far swapped differs), |l_c| <= |dy| on the valid entries, the
 * frozen production of the valid entries nonincreasing and alpha nondecreasing pass by pass, A1', bounds,
 * alpha + gamma = 1, linear w and uniform states. ---*/
template <size_t nDim>
void EdgeEntropyFCTNodeInputCase() {
  constexpr size_t nVar = nDim + 2;
  namespace ta = TeCNOAdjoint;
  for (const bool moved : {false, true}) {
    for (const bool p1Average : {false, true}) {
      const std::string mesh = "tecno_fct_ni_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 7 : 3, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
      const auto nPoint = geometry.GetnPoint();
      double refDiff = 0.0, meanDiff = 0.0, box = 0.0, identity = 0.0, swapDiff = 0.0, ellExcess = 0.0, prodIncrease = 0.0,
             monotone = 0.0, a1 = 0.0, minProd = 1e300, outside = 0.0, sumBound = 0.0, minPhi = 1e300;
      bool finite = true;
      std::mt19937 gen(91);
      for (int t = 0; t < 8; ++t) {
        const auto S = (t < 2) ? CoordinateStates(geometry, nDim) : tac::RandomStates(nPoint, nDim, gen, (t % 2) ? 0.3 : 1.0);
        const bool projected = (t % 2);
        const auto w = tac::EntropyField(S, nDim);
        std::vector<tac::FCTData> runs;
        for (const unsigned short np : {1, 2, 3, 4}) runs.push_back(RunFCT<nDim>(geometry, S, projected, p1p, nullptr, nullptr, np, true));
        const auto ref1 = RefFCT(geometry, nDim, runs[0].ing, w, p1p, 1, true);
        {
          const double dd = FCTRefDiff(ref1, runs[0].store, finite);
          if (dd > 1e-10) {  /*--- Diagnostic of the worst entry (pass 1). ---*/
            for (unsigned long e = 0; e < ref1.ed.size(); ++e)
              for (int f = 0; f < 4; ++f) {
                const auto& r = ref1.ed[e];
                const double al = tac::FCTStored(runs[0].store, e, r.flip, 1, f), pc = tac::FCTStored(runs[0].store, e, r.flip, 0, f);
                if (std::fabs(al - r.alpha[f]) + std::fabs(pc - r.phic[f]) >= 0.5 * dd)
                  WARN("NODE_INPUT pass-1 mismatch t " << t << " edge " << e << " f " << f << " valid " << r.valid[f] << " o "
                       << r.o[f] << " phic " << pc << "/" << r.phic[f] << " alpha " << al << "/" << r.alpha[f] << " rho "
                       << r.rho[f] << " cap " << r.rowCap[0][f] << " " << r.rowCap[1][f]);
              }
          }
          refDiff = std::max(refDiff, dd);
        }
        const auto refSwap = RefFCT(geometry, nDim, runs[0].ing, w, p1p, 1, true, true);
        swapDiff = std::max(swapDiff, FCTRefDiff(refSwap, runs[0].store, finite));
        for (size_t n = 0; n < runs.size(); ++n) {
          const auto ref = (n == 0) ? ref1 : RefFCT(geometry, nDim, runs[n].ing, w, p1p, static_cast<unsigned short>(n + 1), true);
          double sum = 0.0;
          size_t cnt = 0;
          for (unsigned long e = 0; e < ref.ed.size(); ++e)
            for (int f = 0; f < 4; ++f, ++cnt) sum += tac::FCTStored(runs[n].store, e, ref.ed[e].flip, 1, f) - ref.ed[e].alpha[f];
          meanDiff = std::max(meanDiff, std::fabs(sum) / std::max<size_t>(cnt, 1));
          for (const double r : {0.25, 0.5, 1.0}) tac::FCTNodeInputChecks(ref, nDim, runs[n].store, r, gen, box, identity);
        }
        /*--- Entropy own bound, production of the valid entries and alpha pass by pass (frozen state, fixed phi_c). ---*/
        std::vector<double> prev, first;
        for (size_t n = 0; n < runs.size(); ++n) {
          std::vector<double> prod;
          first.clear();
          for (unsigned long e = 0; e < ref1.ed.size(); ++e) {
            const auto& r = ref1.ed[e];
            for (int f = 0; f < 4; ++f) {
              const double pc = tac::FCTStored(runs[n].store, e, r.flip, 0, f), al = tac::FCTStored(runs[n].store, e, r.flip, 1, f);
              if (n > 0) monotone = std::min(monotone, al - tac::FCTStored(runs[n - 1].store, e, r.flip, 1, f));
              if (!r.valid[f]) continue;
              const double l = r.dy[f] - pc * r.sigma[f];
              ellExcess = std::max(ellExcess, (std::fabs(l) - std::fabs(r.dy[f])) / (std::fabs(r.dy[f]) + std::fabs(r.sigma[f])));
              prod.push_back(r.D[f] * (al * l * l + (1 - al) * r.dy[f] * r.dy[f]));
              first.push_back(r.D[f] * r.dy[f] * r.dy[f]);
            }
          }
          if (!prev.empty())
            for (size_t q = 0; q < prod.size(); ++q) prodIncrease = std::max(prodIncrease, (prod[q] - prev[q]) / first[q]);
          prev = prod;
        }
        const auto& d = runs.back();
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int f = 0; f < 4; ++f) {
            const double pc = d.store(e, ta::FCT_PHIC + f), al = d.store(e, ta::FCT_ALPHA + f), ga = d.store(e, ta::FCT_GAMMA + f);
            outside = std::max(outside, std::max({-pc, pc - 1.0, -al, al - 1.0, -ga, ga - 1.0}));
            sumBound = std::max(sumBound, std::fabs(al + ga - 1.0));
            minPhi = std::min(minPhi, al * pc);
          }
        }
        const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
        for (const double ramp : {0.25, 1.0}) {
          double prod = 0.0;
          const auto R = tac::FCTResidual<nDim>(geometry, es, d.store, w, ramp, p1p, &d.ing, prod);
          double wR = 0.0, absWR = 0.0;
          for (auto i = 0ul; i < nPoint; ++i)
            for (size_t v = 0; v < nVar; ++v) {
              wR += w(i, v) * R(i, v);
              absWR += fabs(w(i, v) * R(i, v));
            }
          a1 = std::max(a1, fabs(wR - prod) / absWR);
          minProd = std::min(minProd, prod);
        }
      }
      INFO("nDim " << nDim << " moved " << moved << " P1 " << p1Average << ": NODE_INPUT |stored - reference| " << refDiff
                   << ", mean alpha diff (1-4 passes) " << meanDiff << ", row box " << box << ", node-input identity "
                   << identity << ", swapped-rows reference diff " << swapDiff << ", |l_c| - |dy| " << ellExcess
                   << ", production increase pass to pass " << prodIncrease << ", min alpha increase " << monotone
                   << ", A1' " << a1 << ", outside " << outside << ", |alpha + gamma - 1| " << sumBound);
      CHECK(finite);
      CHECK(refDiff < 1e-10);
      CHECK(meanDiff < 1e-3);
      CHECK(box < 1e-12);
      CHECK(identity < 1e-12);
      CHECK(swapDiff > 1e-3);   /*--- The row direction matters on these states. ---*/
      CHECK(ellExcess <= 1e-14);
      CHECK(prodIncrease <= 1e-12);
      CHECK(monotone >= 0.0);
      CHECK(a1 < 1e-12);
      CHECK(minProd >= 0.0);
      CHECK(outside <= 0.0);
      CHECK(sumBound <= 1e-12);
      CHECK(minPhi < 0.5);
      if (SU2_MPI::GetRank() == MASTER_NODE) WARN("EDGE_ENTROPY_FCT NODE_INPUT nDim " << nDim << " moved " << moved << " P1 "
                                                  << p1Average << ": identity " << identity << ", swapped " << swapDiff);

      /*--- Linear w (P1 average): phi_c = alpha = 1, gamma = 0 (o = |dy|, the own bound 2|dy|/o = 2 is inactive). ---*/
      if (p1Average) {
        su2activematrix wLin(nPoint, nVar);
        const double coef[5][3] = {{0.7, -0.4, 0.3}, {0.2, 0.9, -0.5}, {-0.6, 0.3, 0.8}, {0.4, 0.5, -0.7}, {-0.3, -0.8, 0.6}};
        for (auto i = 0ul; i < nPoint; ++i)
          for (size_t v = 0; v < nVar; ++v) {
            wLin(i, v) = 0.5 * (v + 1);
            for (size_t dd = 0; dd < nDim; ++dd) wLin(i, v) += coef[v][dd] * geometry.nodes->GetCoord(i)[dd];
          }
        const auto S = CoordinateStates(geometry, nDim);
        const auto d = RunFCT<nDim>(geometry, S, false, p1p, &wLin, nullptr, 4, true);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f)
            dev = std::max(dev, double(fabs(d.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(d.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                       fabs(d.store(e, ta::FCT_GAMMA + f))));
        CHECK(dev < 1e-12);
      }
      /*--- Uniform state: (1, 1, 0) exactly. ---*/
      {
        tac::States U;
        U.rho.assign(nPoint, 1.3);
        U.p.assign(nPoint, 0.9);
        U.u.assign(nPoint, {0.4, -0.2, (nDim == 3) ? 0.1 : 0.0});
        const auto d = RunFCT<nDim>(geometry, U, false, p1p, nullptr, nullptr, 4, true);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f)
            dev = std::max(dev, double(fabs(d.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(d.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                       fabs(d.store(e, ta::FCT_GAMMA + f))));
        CHECK(dev == 0.0);
      }
    }
  }
}

/*--- TECNO_ADJOINT_FCT_BOUND= ENTROPY_LENS (P1_TECNO_LIMITER_MODEL.md rev 4, ROE_TECNO_PLAN.md 6.15): 10 passes (A5)
 * against the independent reference, the row box and the node-input identity (FCTNodeInputChecks), Theorem 1 (|l_c|^2 <=
 * dy^2 incl. the shear vector, 0 <= l_eff <= |dy|, observed moment >= 0, production of the valid entries nonincreasing
 * pass by pass), A1', bounds, alpha + gamma = 1, linear w (Theorem 4: alpha = 1, phi_c >= 1 - eta) and uniform states. ---*/
template <size_t nDim>
void EdgeEntropyFCTLensCase() {
  constexpr size_t nVar = nDim + 2;
  namespace ta = TeCNOAdjoint;
  for (const bool moved : {false, true}) {
    for (const bool p1Average : {false, true}) {
      const std::string mesh = "tecno_fct_lens_" + std::to_string(nDim) + "d.su2";
      WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 7 : 3, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
      MeshCase test(mesh, moved ? P1AverageMoved : "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
      const auto nPoint = geometry.GetnPoint();
      double maxDiffLater = 0.0, maxDiffDet = 0.0;
      unsigned long tauSensitive = 0, tauWrong = 0;
      double refDiff = 0.0, meanDiff = 0.0, box = 0.0, identity = 0.0, l2Excess = 0.0, leffLow = 0.0, leffHigh = 0.0,
             momNeg = 0.0, prodIncrease = 0.0, monotone = 0.0, a1 = 0.0, minProd = 1e300, outside = 0.0, sumBound = 0.0,
             minPhi = 1e300;
      bool finite = true;
      std::mt19937 gen(97);
      for (int t = 0; t < 8; ++t) {
        const auto S = (t < 2) ? CoordinateStates(geometry, nDim) : tac::RandomStates(nPoint, nDim, gen, (t % 2) ? 0.3 : 1.0);
        const bool projected = (t % 2);
        const auto w = tac::EntropyField(S, nDim);
        std::vector<tac::FCTData> runs;
        for (unsigned short np = 1; np <= 10; ++np) runs.push_back(RunFCT<nDim>(geometry, S, projected, p1p, nullptr, nullptr, np, true, true));
        const auto ref1 = RefFCT(geometry, nDim, runs[0].ing, w, p1p, 1, true, false, true);
        {
          const double dd = FCTRefDiff(ref1, runs[0].store, finite);
          if (dd > 1e-10) {  /*--- diagnostic of the worst entries (pass 1) ---*/
            int shown = 0;
            for (unsigned long e = 0; e < ref1.ed.size() && shown < 6; ++e)
              for (int f = 0; f < 4 && shown < 6; ++f) {
                const auto& r = ref1.ed[e];
                const double al = tac::FCTStored(runs[0].store, e, r.flip, 1, f), pc = tac::FCTStored(runs[0].store, e, r.flip, 0, f);
                if (std::fabs(al - r.alpha[f]) + std::fabs(pc - r.phic[f]) >= 0.5 * dd) {
                  ++shown;
                  WARN("LENS pass-1 mismatch t " << t << " edge " << e << " flip " << r.flip << " f " << f << " valid " << r.valid[f]
                       << " dy " << r.dy[f] << " sigma " << r.sigma[f] << " o " << r.o[f] << " phic " << pc << "/" << r.phic[f]
                       << " alpha " << al << "/" << r.alpha[f] << " cap " << r.rowCap[0][f] << " " << r.rowCap[1][f]
                       << " D " << r.D[f]);
                }
              }
          }
          refDiff = std::max(refDiff, dd);
        }
        const auto ref10 = RefFCT(geometry, nDim, runs[9].ing, w, p1p, 10, true, false, true);
        /*--- Passes 2-10, every entry: mean |alpha - alpha_ref| (passes after the first amplify the rounding of the
         * summation order, model document section 7); the largest entry difference is reported. ---*/
        for (unsigned short np = 2; np <= 10; ++np) {
          const auto refn = (np == 10) ? ref10 : RefFCT(geometry, nDim, runs[np - 1].ing, w, p1p, np, true, false, true);
          double sum = 0.0, mx = 0.0;
          size_t cnt = 0;
          for (unsigned long e = 0; e < refn.ed.size(); ++e)
            for (int f = 0; f < 4; ++f, ++cnt) {
              const double dv = std::fabs(tac::FCTStored(runs[np - 1].store, e, refn.ed[e].flip, 1, f) - refn.ed[e].alpha[f]);
              sum += dv;
              mx = std::max(mx, dv);
            }
          meanDiff = std::max(meanDiff, sum / std::max<size_t>(cnt, 1));
          maxDiffLater = std::max(maxDiffLater, mx);
          if (t < 2) maxDiffDet = std::max(maxDiffDet, mx);  /*--- deterministic coordinate states: every entry gated ---*/
        }
        /*--- The pass-1 rounding allowance of the model (Q = max(0, cap - tau)): on the entries where the reference with and
         * without it differ, the stored alpha must be the one with it. ---*/
        {
          const auto refNo = RefFCT(geometry, nDim, runs[0].ing, w, p1p, 1, true, false, true, false);
          for (unsigned long e = 0; e < ref1.ed.size(); ++e)
            for (int f = 0; f < 4; ++f) {
              const double aT = ref1.ed[e].alpha[f], aN = refNo.ed[e].alpha[f];
              if (!(std::fabs(aT - aN) > 1e-14 * std::fabs(aT))) continue;  /*--- above the rounding of the two codes ---*/
              ++tauSensitive;
              const double aS = tac::FCTStored(runs[0].store, e, ref1.ed[e].flip, 1, f);
              if (!(std::fabs(aS - aT) < std::fabs(aS - aN))) ++tauWrong;
            }
        }
        for (const double r : {0.25, 0.5, 1.0}) tac::FCTNodeInputChecks(ref10, nDim, runs[9].store, r, gen, box, identity);
        std::vector<double> prev, first;
        for (size_t n = 0; n < runs.size(); ++n) {
          std::vector<double> prod;
          first.clear();
          for (unsigned long e = 0; e < ref1.ed.size(); ++e) {
            const auto& r = ref1.ed[e];
            for (int f = 0; f < 4; ++f) {
              const double pc = tac::FCTStored(runs[n].store, e, r.flip, 0, f), al = tac::FCTStored(runs[n].store, e, r.flip, 1, f);
              if (n > 0) monotone = std::min(monotone, al - tac::FCTStored(runs[n - 1].store, e, r.flip, 1, f));
              if (!r.valid[f]) continue;
              const double ady = std::fabs(r.dy[f]), o = r.o[f];
              double l2 = (r.dy[f] - pc * r.sigma[f]) * (r.dy[f] - pc * r.sigma[f]);
              if (f == 2) {
                l2 = 0;
                for (unsigned short d = 0; d < nDim; ++d) {
                  const double ld = r.dyS[d] - pc * 0.5 * (r.sS[0][d] + r.sS[1][d]);
                  l2 += ld * ld;
                }
              }
              l2Excess = std::max(l2Excess, (l2 - ady * ady) / (ady * ady));
              const double leff = ady - al * pc * o;
              leffLow = std::max(leffLow, -leff / ady);
              leffHigh = std::max(leffHigh, leff / ady - 1.0);
              momNeg = std::max(momNeg, -pc * (ady - pc * o) / ady);
              prod.push_back(r.D[f] * (al * l2 + (1 - al) * ady * ady));
              first.push_back(r.D[f] * ady * ady);
            }
          }
          if (!prev.empty())
            for (size_t q = 0; q < prod.size(); ++q) prodIncrease = std::max(prodIncrease, (prod[q] - prev[q]) / first[q]);
          prev = prod;
        }
        const auto& d = runs.back();
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f) {
            const double pc = d.store(e, ta::FCT_PHIC + f), al = d.store(e, ta::FCT_ALPHA + f), ga = d.store(e, ta::FCT_GAMMA + f);
            outside = std::max(outside, std::max({-pc, pc - 1.0, -al, al - 1.0, -ga, ga - 1.0}));
            sumBound = std::max(sumBound, std::fabs(al + ga - 1.0));
            minPhi = std::min(minPhi, al * pc);
          }
        const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
        for (const double ramp : {0.25, 1.0}) {
          double prod = 0.0;
          const auto R = tac::FCTResidual<nDim>(geometry, es, d.store, w, ramp, p1p, &d.ing, prod);
          double wR = 0.0, absWR = 0.0;
          for (auto i = 0ul; i < nPoint; ++i)
            for (size_t v = 0; v < nVar; ++v) {
              wR += w(i, v) * R(i, v);
              absWR += fabs(w(i, v) * R(i, v));
            }
          a1 = std::max(a1, fabs(wR - prod) / absWR);
          minProd = std::min(minProd, prod);
        }
      }
      INFO("nDim " << nDim << " moved " << moved << " P1 " << p1Average << ": ENTROPY_LENS |stored - reference| (pass 1) "
                   << refDiff << ", mean |alpha diff| (passes 2-10) " << meanDiff << " (max " << maxDiffLater << ", coordinate states "
                   << maxDiffDet << "), pass-1 tau-sensitive entries " << tauSensitive << " (wrong " << tauWrong << ")"  << ", row box " << box << ", identity "
                   << identity << ", |l_c|^2/dy^2 - 1 " << l2Excess << ", l_eff low/high " << leffLow << " " << leffHigh
                   << ", moment < 0 " << momNeg << ", production increase " << prodIncrease << ", min alpha increase "
                   << monotone << ", A1' " << a1 << ", outside " << outside << ", |alpha + gamma - 1| " << sumBound);
      CHECK(finite);
      CHECK(refDiff < 1e-10);
      CHECK(meanDiff < 1e-3);
      CHECK(maxDiffDet < 1e-10);
      /*--- The pass-1 allowance tau = (n_0 + n_1 + 3) eps cap (model section 6) changes alpha only at the 1e-15 level, below
       * the code-to-code rounding of the comparison above (tauSensitive / tauWrong are reported only); it is asserted on a
       * controlled row: load between cap - tau and cap gives R = (cap - tau)/load < 1 with the lens path, R = 1 without. ---*/
      {
        const auto S0 = CoordinateStates(geometry, nDim);
        auto dc = RunFCT<nDim>(geometry, S0, false, p1p, nullptr, nullptr, 1, true, true);
        auto& wk = dc.work;
        const unsigned long e0 = 0;
        const int f0 = 1;
        const double nP = double(dc.setup.degree[geometry.edges->GetNode(e0, 0)] + dc.setup.degree[geometry.edges->GetNode(e0, 1)]);
        const double cap = 1.0, tau = (nP + 3.0) * std::numeric_limits<double>::epsilon() * cap, load = cap - 0.5 * tau;
        auto setRow = [&]() {
          wk.edge(e0, ta::FCT_E_VALID + f0) = 1.0;
          wk.rowCap(e0, f0) = cap;
          wk.rowCap(e0, 4 + f0) = cap;
          wk.PmN(e0, f0) = load;
          wk.Pm(e0, 4 + f0) = 0.0;
          wk.PmN(e0, 4 + f0) = 0.0;
          wk.Pm(e0, f0) = 0.0;
        };
        setRow();
        ta::FCTRowsNodeInput(geometry, dc.setup, true, wk, true);
        const double rLens = wk.Rrow(e0, f0);
        setRow();
        ta::FCTRowsNodeInput(geometry, dc.setup, true, wk, false);
        const double rNode = wk.Rrow(e0, f0);
        INFO("controlled row: R with the pass-1 tau " << rLens << " (expected " << (cap - tau) / load << "), without " << rNode);
        CHECK(rLens == (cap - tau) / load);
        CHECK(rLens < 1.0);
        CHECK(rNode == 1.0);
      }
      CHECK(box < 1e-12);
      CHECK(identity < 1e-12);
      CHECK(l2Excess <= 1e-14);
      CHECK(leffLow <= 1e-14);
      CHECK(leffHigh <= 1e-14);
      CHECK(momNeg <= 1e-14);
      CHECK(prodIncrease <= 1e-12);
      CHECK(monotone >= 0.0);
      CHECK(a1 < 1e-12);
      CHECK(minProd >= 0.0);
      CHECK(outside <= 0.0);
      CHECK(sumBound <= 1e-12);
      CHECK(minPhi < 0.5);
      if (SU2_MPI::GetRank() == MASTER_NODE) WARN("EDGE_ENTROPY_FCT ENTROPY_LENS nDim " << nDim << " moved " << moved << " P1 "
                                                  << p1Average << ": row box " << box << ", identity " << identity);
      /*--- Linear w (P1 average): Theorem 4, alpha = 1 and phi_c >= 1 - eta, eta = max |sigma - dy| / |dy| (vector for
       * the shear block) of the state (floating-point form of phi_c = 1). ---*/
      if (p1Average) {
        su2activematrix wLin(nPoint, nVar);
        const double coef[5][3] = {{0.7, -0.4, 0.3}, {0.2, 0.9, -0.5}, {-0.6, 0.3, 0.8}, {0.4, 0.5, -0.7}, {-0.3, -0.8, 0.6}};
        for (auto i = 0ul; i < nPoint; ++i)
          for (size_t v = 0; v < nVar; ++v) {
            wLin(i, v) = 0.5 * (v + 1);
            for (size_t dd = 0; dd < nDim; ++dd) wLin(i, v) += coef[v][dd] * geometry.nodes->GetCoord(i)[dd];
          }
        const auto S = CoordinateStates(geometry, nDim);
        const auto d = RunFCT<nDim>(geometry, S, false, p1p, &wLin, nullptr, 10, true, true);
        const auto ref = RefFCT(geometry, nDim, d.ing, wLin, p1p, 1, true, false, true);
        double eta = 0.0, alphaDev = 0.0, phiDef = 0.0, gamDev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          const auto& r = ref.ed[e];
          for (int f = 0; f < 4; ++f) {
            alphaDev = std::max(alphaDev, std::fabs(tac::FCTStored(d.store, e, r.flip, 1, f) - 1.0));
            gamDev = std::max(gamDev, std::fabs(tac::FCTStored(d.store, e, r.flip, 2, f)));
            if (!r.valid[f]) continue;
            double err = std::fabs(r.sigma[f] - r.dy[f]);
            if (f == 2) {
              err = 0;
              for (unsigned short dd = 0; dd < nDim; ++dd) {
                const double ed_ = 0.5 * (r.sS[0][dd] + r.sS[1][dd]) - r.dyS[dd];
                err += ed_ * ed_;
              }
              err = std::sqrt(err);
            }
            eta = std::max(eta, err / std::fabs(r.dy[f]));
            phiDef = std::max(phiDef, 1.0 - tac::FCTStored(d.store, e, r.flip, 0, f));
          }
        }
        double prodDef = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f)
            if (ref.ed[e].valid[f])
              prodDef = std::max(prodDef, 1.0 - tac::FCTStored(d.store, e, ref.ed[e].flip, 1, f) *
                                                    tac::FCTStored(d.store, e, ref.ed[e].flip, 0, f));
        INFO("nDim " << nDim << " moved " << moved << ": linear w, |alpha - 1| " << alphaDev << ", |gamma| " << gamDev
                     << ", 1 - phi_c " << phiDef << ", 1 - alpha phi_c " << prodDef << ", eta " << eta);
        CHECK(prodDef <= eta + 1e-14);  /*--- Theorem 4 in floating point: alpha phi_c >= 1 - eta. ---*/
        if (SU2_MPI::GetRank() == MASTER_NODE)  /*--- the model document's gate-1 threshold, reported (model gate). ---*/
          WARN("ENTROPY_LENS linear w nDim " << nDim << " moved " << moved << ": 1 - min alpha phi_c " << prodDef
               << " (model gate 1e-12: " << ((prodDef <= 1e-12) ? "met" : "not met") << "), eta " << eta);
      }
      /*--- Zero D of both acoustic fields (invalid, (1, 1, 0)), zero |lambda|_fix on every third edge and zero D of the
       * entropy field on every second edge: finite and equal to the reference after pass 1. ---*/
      {
        const auto S = CoordinateStates(geometry, nDim);
        const auto w = tac::EntropyField(S, nDim);
        const auto d0 = RunFCT<nDim>(geometry, S, false, p1p, nullptr, nullptr, 1, true, true);
        auto ingB = d0.ing;
        const unsigned short X = ta::TVDWidth(nDim);
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) { ingB(e, ta::TVD_D + 0) = 0.0; ingB(e, ta::TVD_D + 2) = 0.0; }
        for (auto e = 0ul; e < geometry.GetnEdge(); e += 3)
          for (int c = 0; c < 3; ++c) ingB(e, X + ta::FCT_LAMFIX + c) = 0.0;
        for (auto e = 1ul; e < geometry.GetnEdge(); e += 2) ingB(e, ta::TVD_D + 1) = 0.0;
        const auto dB = RunFCT<nDim>(geometry, S, false, p1p, nullptr, &ingB, 1, true, true);
        bool finB = true;
        const auto refB = RefFCT(geometry, nDim, ingB, w, p1p, 1, true, false, true);
        const double diffB = FCTRefDiff(refB, dB.store, finB);
        INFO("nDim " << nDim << " moved " << moved << " P1 " << p1Average << ": ENTROPY_LENS zero D / zero speeds reference " << diffB);
        CHECK(finB);
        CHECK(diffB < 1e-10);
      }
      /*--- Uniform state: (1, 1, 0) exactly. ---*/
      {
        tac::States U;
        U.rho.assign(nPoint, 1.3);
        U.p.assign(nPoint, 0.9);
        U.u.assign(nPoint, {0.4, -0.2, (nDim == 3) ? 0.1 : 0.0});
        const auto d = RunFCT<nDim>(geometry, U, false, p1p, nullptr, nullptr, 10, true, true);
        double dev = 0.0;
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
          for (int f = 0; f < 4; ++f)
            dev = std::max(dev, double(fabs(d.store(e, ta::FCT_PHIC + f) - 1.0) + fabs(d.store(e, ta::FCT_ALPHA + f) - 1.0) +
                                       fabs(d.store(e, ta::FCT_GAMMA + f))));
        CHECK(dev == 0.0);
      }
    }
  }
}

/*--- Gate 1 of P1_TECNO_LIMITER_MODEL.md section 10 (linear w: alpha phi_c >= 1 - 1e-12 on every valid entry), asserted
 * as written. Tagged [P1FluxModelGate], not [P1Flux]: run explicitly by the check job of ROE_TECNO_PLAN.md 6.15 (the model
 * gate is a validation item; its failure is reported, not hidden). ---*/
template <size_t nDim>
void EdgeEntropyFCTLensLinearGate() {
  constexpr size_t nVar = nDim + 2;
  for (const bool moved : {false, true}) {
    const std::string mesh = "tecno_fct_lensgate_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 7 : 3, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, moved ? P1AverageMoved : "");
    auto& geometry = *test.geometry;
    const tac::P1Average p1(geometry);
    const auto nPoint = geometry.GetnPoint();
    su2activematrix wLin(nPoint, nVar);
    const double coef[5][3] = {{0.7, -0.4, 0.3}, {0.2, 0.9, -0.5}, {-0.6, 0.3, 0.8}, {0.4, 0.5, -0.7}, {-0.3, -0.8, 0.6}};
    for (auto i = 0ul; i < nPoint; ++i)
      for (size_t v = 0; v < nVar; ++v) {
        wLin(i, v) = 0.5 * (v + 1);
        for (size_t dd = 0; dd < nDim; ++dd) wLin(i, v) += coef[v][dd] * geometry.nodes->GetCoord(i)[dd];
      }
    const auto S = CoordinateStates(geometry, nDim);
    const auto d = RunFCT<nDim>(geometry, S, false, &p1, &wLin, nullptr, 10, true, true);
    const auto ref = RefFCT(geometry, nDim, d.ing, wLin, &p1, 1, true, false, true);
    double prodDef = 0.0;
    for (auto e = 0ul; e < geometry.GetnEdge(); ++e)
      for (int f = 0; f < 4; ++f)
        if (ref.ed[e].valid[f])
          prodDef = std::max(prodDef, 1.0 - tac::FCTStored(d.store, e, ref.ed[e].flip, 1, f) *
                                                tac::FCTStored(d.store, e, ref.ed[e].flip, 0, f));
    INFO("nDim " << nDim << " moved " << moved << ": model gate 1, linear w, 1 - min alpha phi_c " << prodDef);
    CHECK(prodDef <= 1e-12);
  }
}

template <size_t nDim>
void EdgeEntropyFCTInvarianceCase() {
  /*--- Numbering: the same lattice mesh with permuted point numbers gives the same canonical values on every edge,
   * keyed by the coordinates of the canonical ends. ---*/
  for (const bool p1Average : {false, true}) {
    const std::string mesh = "tecno_fct_num_" + std::to_string(nDim) + "d.su2";
    const std::string meshPerm = "tecno_fct_perm_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.3, 0.5);
    PermuteSimplexMesh(mesh, meshPerm, 9);
    std::map<std::vector<double>, std::array<double, 12>> values[2];
    for (int m = 0; m < 2; ++m) {
      MeshCase test(m ? meshPerm : mesh, "");
      auto& geometry = *test.geometry;
      const tac::P1Average p1(geometry);
      const auto S = CoordinateStates(geometry, nDim);
      const auto d = RunFCT<nDim>(geometry, S, true, p1Average ? &p1 : nullptr);
      for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
        const bool flip = TeCNOAdjoint::TVDFlip(geometry, nDim, e);
        const unsigned long n[2] = {geometry.edges->GetNode(e, flip ? 1 : 0), geometry.edges->GetNode(e, flip ? 0 : 1)};
        std::vector<double> key;
        for (int x = 0; x < 2; ++x)
          for (size_t dd = 0; dd < nDim; ++dd) key.push_back(geometry.nodes->GetCoord(n[x])[dd]);
        std::array<double, 12> v;
        for (int which = 0; which < 3; ++which)
          for (int f = 0; f < 4; ++f) v[4 * which + f] = tac::FCTStored(d.store, e, flip, which, f);
        values[m][key] = v;
      }
    }
    double worst = 0.0;
    size_t matched = 0;
    for (const auto& kv : values[0]) {
      const auto it = values[1].find(kv.first);
      if (it == values[1].end()) continue;
      ++matched;
      for (int c = 0; c < 12; ++c) worst = std::max(worst, fabs(kv.second[c] - it->second[c]));
    }
    INFO("nDim " << nDim << " P1 " << p1Average << ": renumbered mesh, " << matched << " of " << values[0].size()
                 << " edges matched, max difference " << worst);
    CHECK(matched == values[0].size());
    CHECK(worst < 1e-10);
  }
}

template <size_t nDim>
void EdgeEntropyFCTJumpsCase() {
  namespace ta = TeCNOAdjoint;
  for (const bool p1Average : {false, true}) {
    const std::string mesh = "tecno_fct_jumps_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 4 : 2, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, P1AverageMoved);
    auto& geometry = *test.geometry;
    const tac::P1Average p1(geometry);
    const tac::P1Average* p1p = p1Average ? &p1 : nullptr;
    std::mt19937 gen(29);
    std::uniform_real_distribution<double> r01(0.0, 1.0);
    tac::TVDJumpsResult worst;
    for (int t = 0; t < 6; ++t) {
      const auto S = (t == 0) ? CoordinateStates(geometry, nDim) : tac::RandomStates(geometry.GetnPoint(), nDim, gen, 1.0);
      const bool projected = (t % 2);
      su2activematrix store;
      if (t < 2) {
        store = RunFCT<nDim>(geometry, S, projected, p1p).store;
        /*--- ENTROPY_LENS stores (10 passes): the majorant J' >= K_r of the limiter model (Theorem 3). ---*/
        const auto lensStore = RunFCT<nDim>(geometry, S, projected, p1p, nullptr, nullptr, 10, true, true).store;
        const auto esL = tac::TVDEdgeStates<nDim>(geometry, S, projected);
        for (const double ramp : {1.0, 0.5, 0.25}) {
          const auto res = tac::FCTJumpsCheck<nDim>(geometry, esL, lensStore, ramp, p1p);
          worst.jumps = std::max(worst.jumps, res.jumps);
          worst.rowSum = std::max(worst.rowSum, res.rowSum);
          worst.asym = std::max(worst.asym, res.asym);
          worst.finite = worst.finite && res.finite;
        }
      } else {
        /*--- Prescribed values: phi_c, alpha, gamma in [0, 1] with alpha + gamma <= 1, some zero. ---*/
        store.resize(geometry.GetnEdge(), ta::FCT_STORE_WIDTH);
        for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
          for (int f = 0; f < 4; ++f) {
            const double a = ((e + f) % 5 == 0) ? 0.0 : r01(gen);
            store(e, ta::FCT_PHIC + f) = ((e + f) % 7 == 0) ? 0.0 : r01(gen);
            store(e, ta::FCT_ALPHA + f) = a;
            store(e, ta::FCT_GAMMA + f) = (1.0 - a) * r01(gen);
          }
        }
      }
      const auto es = tac::TVDEdgeStates<nDim>(geometry, S, projected);
      for (const double ramp : {1.0, 0.5, 0.25}) {
        const auto res = tac::FCTJumpsCheck<nDim>(geometry, es, store, ramp, p1p);
        worst.jumps = std::max(worst.jumps, res.jumps);
        worst.rowSum = std::max(worst.rowSum, res.rowSum);
        worst.asym = std::max(worst.asym, res.asym);
        worst.finite = worst.finite && res.finite;
      }
    }
    INFO("nDim " << nDim << " P1 " << p1Average << ": lambda_min(J' - K_r) " << -worst.jumps << ", row sums "
                 << worst.rowSum << ", asymmetry " << worst.asym);
    CHECK(worst.finite);
    CHECK(worst.jumps < 1e-12);
    CHECK(worst.rowSum < 1e-12);
    CHECK(worst.asym < 1e-12);
  }
}

/*--- MPI: the stored values of the edges of owned nodes by canonical global ends and the FCT residual of the owned
 * nodes by global index (ramp 0.7), the halo gradients, the setup rows, the star exchanges and Y through TVDHaloCopy;
 * cut edges computed on two ranks must agree. Written to tecno_fct_mpi_<n>d_np<size>.dat (master), compared across
 * 1/2/4 ranks by the check job. ---*/
template <size_t nDim>
void EdgeEntropyFCTMPICase() {
  constexpr size_t nVar = nDim + 2;
  namespace ta = TeCNOAdjoint;
  const std::string mesh = "tecno_fct_mpi_" + std::to_string(nDim) + "d.su2";
  WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 12 : 4, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
  MeshCase test(mesh, P1AverageMoved);
  auto& geometry = *test.geometry;
  const tac::P1Average p1(geometry);
  const auto S = CoordinateStates(geometry, nDim);
  const auto w = tac::EntropyField(S, nDim);
  auto grad = tac::TVDGradientOf<nDim>(geometry, w, &p1);
  su2activematrix flat(geometry.GetnPoint(), nVar * nDim);
  auto toFlat = [&](const CVectorOfMatrix& g) {
    for (auto i = 0ul; i < geometry.GetnPoint(); ++i)
      for (size_t v = 0; v < nVar; ++v)
        for (size_t dd = 0; dd < nDim; ++dd) flat(i, v * nDim + dd) = g(i, v, dd);
  };
  auto fromFlat = [&](CVectorOfMatrix& g) {
    for (auto i = 0ul; i < geometry.GetnPoint(); ++i)
      for (size_t v = 0; v < nVar; ++v)
        for (size_t dd = 0; dd < nDim; ++dd) g(i, v, dd) = flat(i, v * nDim + dd);
  };
  toFlat(grad);
  tac::TVDHaloCopy(geometry, flat);
  fromFlat(grad);
  const auto es = tac::TVDEdgeStates<nDim>(geometry, S, false);
  tac::FCTData d;
  d.ing = tac::FCTIngredientsOf<nDim>(geometry, w, grad, es);
  auto halo = [&](su2activematrix& m) { tac::TVDHaloCopy(geometry, m); };
  tac::FCTRun(geometry, nDim, p1.weights, p1.volume, w, d, halo);
  /*--- S4e (ROE_TECNO_PLAN.md 6.11): the same with 4 passes (rows of kind 2), exchanges of S, Pm' and rho'. ---*/
  tac::FCTData d4;
  d4.ing = d.ing;
  tac::FCTRun(geometry, nDim, p1.weights, p1.volume, w, d4, halo, 4);
  /*--- S4f (ROE_TECNO_PLAN.md 6.13): NODE_INPUT with 4 passes (rows of kind 4 values, kind 5 residual). ---*/
  tac::FCTData dn;
  dn.ing = d.ing;
  tac::FCTRun(geometry, nDim, p1.weights, p1.volume, w, dn, halo, 4, true);
  /*--- ENTROPY_LENS with 10 passes (rows of kind 6 values, kind 7 residual). ---*/
  tac::FCTData dl;
  dl.ing = d.ing;
  tac::FCTRun(geometry, nDim, p1.weights, p1.volume, w, dl, halo, 10, true, true);

  /*--- Residual of the owned nodes with a store (1 pass: R, 4 passes: R4). ---*/
  const double ramp = 0.7;
  auto residualOf = [&](const su2activematrix& store) {
  su2activematrix R(geometry.GetnPoint(), nVar), Q(geometry.GetnEdge(), 2 * nVar);
  R = su2double(0.0);
  for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
    const auto i = geometry.edges->GetNode(e, 0), k = geometry.edges->GetNode(e, 1);
    VectorDbl<nVar> dw, p_i, p_k, q, q_m;
    for (size_t v = 0; v < nVar; ++v) {
      dw(v) = w(k, v) - w(i, v);
      p_i(v) = 0.0;
      p_k(v) = 0.0;
      for (size_t dd = 0; dd < nDim; ++dd) {
        const double ed = geometry.nodes->GetCoord(k)[dd] - geometry.nodes->GetCoord(i)[dd];
        p_i(v) += grad(i, v, dd) * ed;
        p_k(v) += grad(k, v, dd) * ed;
      }
    }
    Double fct[12];
    for (int c = 0; c < 12; ++c) fct[c] = store(e, c);
    const auto& st = es[e];
    tecnoAdjointEdgeFCT(Double(tac::GAMMA), st.avg, st.unit, st.lamM, st.lam0, st.lamP, st.scale, dw, p_i, p_k, ramp,
                        fct, q, q_m);
    for (size_t v = 0; v < nVar; ++v) {
      R(i, v) -= q(v)[0];
      R(k, v) += q(v)[0];
      Q(e, v) = q_m(v)[0];
      Q(e, nVar + v) = q_m(v)[0];
    }
  }
  CVectorOfMatrix Y(geometry.GetnPoint(), nVar, nDim, 0.0);
  ta::NodalMomentEnds(geometry, nDim, nVar, Q, p1.volume, Y);
  toFlat(Y);
  tac::TVDHaloCopy(geometry, flat);
  fromFlat(Y);
  ta::AddTransposeP1(geometry, nDim, nVar, p1.weights, Y, ta::GradientCoefficient(1.0, 0.0), R);
  return R;
  };
  const auto R = residualOf(d.store), R4 = residualOf(d4.store), RN = residualOf(dn.store), RL = residualOf(dl.store);

  /*--- Rows: node (kind 0, global index, 0, residual, zeros) and edge (kind 1, canonical global ends, 12 values). ---*/
  std::vector<double> rows;
  for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
    rows.insert(rows.end(), {0.0, double(geometry.nodes->GetGlobalIndex(i)), 0.0});
    for (int c = 0; c < 12; ++c) rows.push_back((c < int(nVar)) ? double(R(i, c)) : 0.0);
    rows.insert(rows.end(), {3.0, double(geometry.nodes->GetGlobalIndex(i)), 0.0});
    for (int c = 0; c < 12; ++c) rows.push_back((c < int(nVar)) ? double(R4(i, c)) : 0.0);
    rows.insert(rows.end(), {5.0, double(geometry.nodes->GetGlobalIndex(i)), 0.0});
    for (int c = 0; c < 12; ++c) rows.push_back((c < int(nVar)) ? double(RN(i, c)) : 0.0);
    rows.insert(rows.end(), {7.0, double(geometry.nodes->GetGlobalIndex(i)), 0.0});
    for (int c = 0; c < 12; ++c) rows.push_back((c < int(nVar)) ? double(RL(i, c)) : 0.0);
  }
  for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
    const bool flip = ta::TVDFlip(geometry, nDim, e);
    const unsigned long n[2] = {geometry.edges->GetNode(e, flip ? 1 : 0), geometry.edges->GetNode(e, flip ? 0 : 1)};
    if ((n[0] >= geometry.GetnPointDomain()) && (n[1] >= geometry.GetnPointDomain())) continue;
    rows.insert(rows.end(), {1.0, double(geometry.nodes->GetGlobalIndex(n[0])), double(geometry.nodes->GetGlobalIndex(n[1]))});
    for (int which = 0; which < 3; ++which)
      for (int f = 0; f < 4; ++f) rows.push_back(tac::FCTStored(d.store, e, flip, which, f));
    rows.insert(rows.end(), {2.0, double(geometry.nodes->GetGlobalIndex(n[0])), double(geometry.nodes->GetGlobalIndex(n[1]))});
    for (int which = 0; which < 3; ++which)
      for (int f = 0; f < 4; ++f) rows.push_back(tac::FCTStored(d4.store, e, flip, which, f));
    rows.insert(rows.end(), {4.0, double(geometry.nodes->GetGlobalIndex(n[0])), double(geometry.nodes->GetGlobalIndex(n[1]))});
    for (int which = 0; which < 3; ++which)
      for (int f = 0; f < 4; ++f) rows.push_back(tac::FCTStored(dn.store, e, flip, which, f));
    rows.insert(rows.end(), {6.0, double(geometry.nodes->GetGlobalIndex(n[0])), double(geometry.nodes->GetGlobalIndex(n[1]))});
    for (int which = 0; which < 3; ++which)
      for (int f = 0; f < 4; ++f) rows.push_back(tac::FCTStored(dl.store, e, flip, which, f));
  }
  const int size = SU2_MPI::GetSize();
  int count = static_cast<int>(rows.size());
  std::vector<int> counts(size), displs(size, 0);
  SU2_MPI::Allgather(&count, 1, MPI_INT, counts.data(), 1, MPI_INT, SU2_MPI::GetComm());
  for (int rk = 1; rk < size; ++rk) displs[rk] = displs[rk - 1] + counts[rk - 1];
  std::vector<double> all(displs[size - 1] + counts[size - 1]);
  SU2_MPI::Allgatherv(rows.data(), count, MPI_DOUBLE, all.data(), counts.data(), displs.data(), MPI_DOUBLE,
                      SU2_MPI::GetComm());
  std::map<std::array<double, 3>, std::array<double, 12>> table;
  double disagree = 0.0;
  bool finite = true;
  for (size_t p = 0; p < all.size(); p += 15) {
    const std::array<double, 3> key = {all[p], all[p + 1], all[p + 2]};
    std::array<double, 12> v;
    for (int c = 0; c < 12; ++c) {
      v[c] = all[p + 3 + c];
      finite = finite && std::isfinite(v[c]);
    }
    const auto it = table.find(key);
    if (it != table.end()) {
      for (int c = 0; c < 12; ++c) disagree = std::max(disagree, fabs(it->second[c] - v[c]));
    } else {
      table[key] = v;
    }
  }
  if (SU2_MPI::GetRank() == MASTER_NODE) {
    std::ofstream f("tecno_fct_mpi_" + std::to_string(nDim) + "d_np" + std::to_string(size) + ".dat");
    f.precision(17);
    for (const auto& kv : table) {
      f << kv.first[0] << " " << kv.first[1] << " " << kv.first[2];
      for (int c = 0; c < 12; ++c) f << " " << kv.second[c];
      f << "\n";
    }
  }
  INFO("nDim " << nDim << " ranks " << size << ": " << table.size() << " rows, cut-edge disagreement " << disagree);
  CHECK(finite);
  CHECK(disagree < 1e-13);
  CHECK(table.size() > 0);
}

/*--- Fixed states for the model parity check (serial; median dual, P1 average, dual normals, kernel floor 0.001):
 * nodes (index, coordinates, rho, u, p), simplices, and per edge the canonical ends, the 12 canonical values and the
 * guards d_A, d_S (the model takes the guards of SU2: P1_TECNO_ADJ_LIMITER.md, the model's S is a different bound). ---*/
template <size_t nDim>
void EdgeEntropyFCTParityDump() {
  for (int k = 0; k < 2; ++k) {
    const std::string mesh = "tecno_fct_par_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 4, 0.4, 0.3, (nDim == 2) ? BendMesh2D : BendMesh3D);
    MeshCase test(mesh, "");
    auto& geometry = *test.geometry;
    const tac::P1Average p1(geometry);
    std::mt19937 gen(91);
    const auto S = (k == 0) ? CoordinateStates(geometry, nDim) : tac::RandomStates(geometry.GetnPoint(), nDim, gen, 0.3);
    for (const unsigned short nPasses : {1, 4}) {
    const auto d = RunFCT<nDim>(geometry, S, false, &p1, nullptr, nullptr, nPasses);
    std::ofstream f("tecno_fct_parity_" + std::to_string(nDim) + "d_" + std::to_string(k) +
                    ((nPasses > 1) ? "_p" + std::to_string(nPasses) : std::string("")) + ".dat");
    f.precision(17);
    f << "# " << nDim << " " << geometry.GetnPoint() << " " << geometry.GetnElem() << " " << geometry.GetnEdge() << "\n";
    for (auto i = 0ul; i < geometry.GetnPoint(); ++i) {
      f << "P " << i;
      for (size_t dd = 0; dd < nDim; ++dd) f << " " << geometry.nodes->GetCoord(i)[dd];
      f << " " << S.rho[i];
      for (size_t dd = 0; dd < nDim; ++dd) f << " " << S.u[i][dd];
      f << " " << S.p[i] << "\n";
    }
    for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
      f << "E";
      for (unsigned short m = 0; m < geometry.elem[iElem]->GetnNodes(); ++m) f << " " << geometry.elem[iElem]->GetNode(m);
      f << "\n";
    }
    for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
      const bool flip = TeCNOAdjoint::TVDFlip(geometry, nDim, e);
      f << "F " << geometry.edges->GetNode(e, flip ? 1 : 0) << " " << geometry.edges->GetNode(e, flip ? 0 : 1);
      for (int which = 0; which < 3; ++which)
        for (int ff = 0; ff < 4; ++ff) f << " " << tac::FCTStored(d.store, e, flip, which, ff);
      f << " " << d.ing(e, TeCNOAdjoint::TVD_GUARD) << " " << d.ing(e, TeCNOAdjoint::TVD_GUARD + 1) << "\n";
    }
    CHECK(f.good());
    }
  }
}
}  // namespace

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: reference, box, Theorem A1', bounds, linear w, uniform, zero D and speeds", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTCase<2>();
  EdgeEntropyFCTCase<3>();
}

TEST_CASE("TECNO_ADJOINT_FCT_BOUND= NODE_INPUT: reference, row box, node-input identity, row direction, entropy own bound", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTNodeInputCase<2>();
  EdgeEntropyFCTNodeInputCase<3>();
}

TEST_CASE("TECNO_ADJOINT_FCT_BOUND= ENTROPY_LENS: model gate 1, linear w alpha phi_c >= 1 - 1e-12", "[P1FluxModelGate]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTLensLinearGate<2>();
  EdgeEntropyFCTLensLinearGate<3>();
}

TEST_CASE("TECNO_ADJOINT_FCT_BOUND= ENTROPY_LENS: the limiter model, reference, row box, identity, Theorems 1 and 4", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTLensCase<2>();
  EdgeEntropyFCTLensCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: numbering invariance", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTInvarianceCase<2>();
  EdgeEntropyFCTInvarianceCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: FIRST_RING_JUMPS with the stored phi_c, J' >= K_r, J 1 = 0", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTJumpsCase<2>();
  EdgeEntropyFCTJumpsCase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: MPI, values and residual by global index, cut edges", "[P1Flux]") {
  EdgeEntropyFCTMPICase<2>();
  EdgeEntropyFCTMPICase<3>();
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: rev 4 guard of analytically orthogonal pairs", "[P1Flux]") {
  /*--- pi = g . e' and t . M with an exact zero whose computed value is a rounding residue: FCTPair returns 0 (no veto,
   * no Pm); the same pairs perturbed by 1e-10 (well resolved) are kept with the sign of the exact value. ---*/
  namespace ta = TeCNOAdjoint;
  const double g[3] = {0.1, 0.2, 0.3}, eo[3] = {0.5, 0.5, -0.5};
  const double residue = g[0] * eo[0] + g[1] * eo[1] + g[2] * eo[2];
  for (const double pert : {0.0, 1e-10, -1e-10}) {
    for (const int f : {0, 2}) {
      ta::FCTNodeStar st;
      st.view.resize(2);
      st.edge = {0, 1};
      st.y = {0, 0};
      st.sigma = {1.0, 1.0};
      st.g.assign(2, {0.0, 0.0, 0.0});
      for (int d = 0; d < 3; ++d) st.g[0][d] = (f == 0) ? g[d] : 0.6 * (d + 1);
      for (int d = 0; d < 3; ++d) st.view[1].e[d] = (f == 0) ? eo[d] : 1.0;
      if (f == 0) st.view[1].e[2] = eo[2] * (1.0 - pert);
      st.view[0].D[f] = 1.0;
      st.view[0].dy[f] = 1.0;
      for (int d = 0; d < 3; ++d) st.view[0].t[d] = g[d];
      su2activematrix ed(2, ta::FCT_E_WIDTH);
      ed = su2double(0.0);
      ed(1, ta::FCT_E_MC + 0) = 2.0;
      for (int d = 0; d < 3; ++d) ed(1, ta::FCT_E_MVEC + d) = eo[d];
      if (f == 2) ed(1, ta::FCT_E_MVEC + 2) = eo[2] * (1.0 - pert);
      const double c = ta::FCTPair(3, st, 0, 1, f, ed);
      INFO("field " << f << " perturbation " << pert << ": rounding residue " << residue << ", c " << c);
      if (pert == 0.0) {
        CHECK(c == 0.0);
      } else {
        CHECK(c != 0.0);
        CHECK(((c > 0.0) == (pert > 0.0)));
      }
    }
  }
}

TEST_CASE("TECNO_ADJOINT_LIMITER= EDGE_ENTROPY_FCT: fixed states for the model parity check", "[P1Flux]") {
  if (SU2_MPI::GetSize() > 1) return;
  EdgeEntropyFCTParityDump<2>();
  EdgeEntropyFCTParityDump<3>();
}

TEST_CASE("EDGE_FORM_EC_EXACT_JACOBIAN: exact Ismail-Roe Jacobian and dw/dU against finite differences", "[P1Flux]") {
  std::mt19937 gen(3);
  double far2 = 0.0, near2 = 0.0, far3 = 0.0, near3 = 0.0, equal = 0.0, hessian = 0.0;
  for (int t = 0; t < 100; ++t) {
    far2 = std::max(far2, TeCNOAdjointChecks::IsmailRoeJacobianError<2>(gen, 1.0));
    near2 = std::max(near2, TeCNOAdjointChecks::IsmailRoeJacobianError<2>(gen, 0.01));
    far3 = std::max(far3, TeCNOAdjointChecks::IsmailRoeJacobianError<3>(gen, 1.0));
    near3 = std::max(near3, TeCNOAdjointChecks::IsmailRoeJacobianError<3>(gen, 0.01));
    equal = std::max(equal, TeCNOAdjointChecks::IsmailRoeJacobianEqualStates<2>(gen));
    equal = std::max(equal, TeCNOAdjointChecks::IsmailRoeJacobianEqualStates<3>(gen));
    hessian = std::max(hessian, TeCNOAdjointChecks::EntropyHessianError(gen, 2));
    hessian = std::max(hessian, TeCNOAdjointChecks::EntropyHessianError(gen, 3));
  }
  INFO("far " << far2 << " " << far3 << ", near " << near2 << " " << near3 << ", equal " << equal << ", dw/dU " << hessian);
  CHECK(std::max(std::max(far2, far3), std::max(near2, near3)) < 1e-6);
  CHECK(equal < 1e-12);
  CHECK(hessian < 1e-6);
}

/*--- POSITIVE_UPDATE_FLOW (P1_POSITIVITY.md): step lengths of P1PositiveUpdate, no solver needed. ---*/

namespace {

namespace ppu = P1PositiveUpdate;

/*--- Factor of CEulerSolver::ComputeUnderRelaxationFactor for one node (the formula of this branch). ---*/
double SU2UnderRelaxation(int nDim, const double* U, const double* dU, double allowableRatio) {
  const int nVar = nDim + 2;
  double ratio = std::fabs(dU[0]) / std::max(U[0], EPS);
  double e_old = U[nVar - 1], e_new = U[nVar - 1] + dU[nVar - 1];
  const double rho_old = std::max(U[0], EPS);
  const double rho_new = std::max(rho_old + dU[0], EPS);
  for (int j = 1; j <= nDim; ++j) {
    e_old -= 0.5 * std::pow(U[j], 2) / rho_old;
    e_new -= 0.5 * std::pow(U[j] + dU[j], 2) / rho_new;
  }
  ratio = std::fmax(ratio, std::fabs(e_new - e_old) / std::max(e_old, EPS));
  double factor = std::fmin(allowableRatio / std::fmax(ratio, EPS), 1.0);
  if (factor < 1e-10) factor = 0.0;
  return factor;
}

/*--- The margins hold up to rounding of the comparison form. ---*/
bool KeepsMargins(int nDim, const double* U0, const double* U, double k) {
  const double q0 = ppu::InternalEnergy(nDim, U0, k);
  const double q = ppu::InternalEnergy(nDim, U, k);
  return (U[0] > 0.0) && (q > 0.0) && (U[0] >= ppu::EPS_RHO * U0[0] * (1.0 - 1e-12)) &&
         (q >= ppu::EPS_Q * q0 * (1.0 - 1e-12));
}

/*--- Brute force: feasible(a) on the exact conditions, a* by bisection (the feasible set is [0, a*]). ---*/
double BruteForceStep(int nDim, const double* U0, const double* dU, double k, double alpha0) {
  const double rho0 = U0[0], q0 = ppu::InternalEnergy(nDim, U0, k);
  auto feasible = [&](double a) {
    double U[ppu::MAXNVAR];
    for (int i = 0; i < nDim + 2; ++i) U[i] = U0[i] + a * dU[i];
    return (U[0] >= ppu::EPS_RHO * rho0) && (ppu::InternalEnergy(nDim, U, k) >= ppu::EPS_Q * q0);
  };
  if (feasible(alpha0)) return alpha0;
  double lo = 0.0, hi = alpha0;
  for (int it = 0; it < 200; ++it) {
    const double mid = 0.5 * (lo + hi);
    if (feasible(mid)) lo = mid; else hi = mid;
  }
  return lo;
}

/*--- Random admissible state: rho, velocity, pressure (gamma = 1.4), k a fraction of q/rho (0 for no SST). ---*/
void RandomState(std::mt19937& gen, int nDim, bool sst, double* U, double& k) {
  std::uniform_real_distribution<double> logu(-3.0, 1.0), vel(-3.0, 3.0), frac(0.0, 0.9);
  const double rho = std::pow(10.0, logu(gen)), p = std::pow(10.0, logu(gen));
  double v2 = 0.0;
  U[0] = rho;
  for (int i = 0; i < nDim; ++i) {
    const double v = vel(gen);
    U[i + 1] = rho * v;
    v2 += v * v;
  }
  const double q = p / 0.4;
  k = sst ? frac(gen) * q / rho : 0.0;
  U[nDim + 1] = q + rho * k + 0.5 * rho * v2;
}

void RandomIncrement(std::mt19937& gen, int nDim, const double* U, double* dU) {
  std::uniform_real_distribution<double> logs(-3.0, 1.5), unit(-1.0, 1.0);
  const double scale = std::pow(10.0, logs(gen));
  for (int i = 0; i < nDim + 2; ++i) dU[i] = scale * unit(gen) * (std::fabs(U[i]) + U[0]);
}

}  // namespace

TEST_CASE("POSITIVE_UPDATE_FLOW: the counterexample of the SU2 factor gives an admissible state", "[P1Flux]") {
  const double U0[3] = {1.0, 1.0, 0.51}, dU[3] = {-2.0, -1.0, -0.5};
  const double zero = 0.0;

  /*--- SU2's factor: rho e < 0 at the accepted state. ---*/
  const double alphaSU2 = SU2UnderRelaxation(1, U0, dU, 0.2);
  CHECK(alphaSU2 == Approx(0.1));
  double U[3];
  for (int i = 0; i < 3; ++i) U[i] = U0[i] + alphaSU2 * dU[i];
  CHECK(ppu::InternalEnergy(1, U, zero) == Approx(-0.04625));
  CHECK_FALSE(ppu::Admissible(1, U, zero, zero, zero));

  /*--- The positive limit: the smallest root of P, 0.0176761..., or its half after the rounded check. ---*/
  const double alpha = ppu::FlowStepLimit(1, U0, dU, zero, alphaSU2);
  INFO("alpha " << alpha);
  CHECK(alpha <= 0.017676104908030614 * (1.0 + 1e-12));
  CHECK(alpha >= 0.5 * 0.017676104908030614 * (1.0 - 1e-12));
  for (int i = 0; i < 3; ++i) U[i] = U0[i] + alpha * dU[i];
  CHECK(ppu::Admissible(1, U, zero, ppu::EPS_RHO * U0[0], ppu::EPS_Q * ppu::InternalEnergy(1, U0, zero)));
}

TEST_CASE("POSITIVE_UPDATE_FLOW: linear and constant cases of P and the stable root formula", "[P1Flux]") {
  /*--- Roots of c0 + c1 a + c2 a^2, c0 > 0. ---*/
  CHECK(ppu::SmallestPositiveRoot(1.0, -2.0, 0.0) == Approx(0.5));
  CHECK(ppu::SmallestPositiveRoot(1.0, 2.0, 0.0) < 0.0);
  CHECK(ppu::SmallestPositiveRoot(1.0, 0.0, 0.0) < 0.0);
  CHECK(ppu::SmallestPositiveRoot(1.0, -3.0, 2.0) == Approx(0.5));
  CHECK(ppu::SmallestPositiveRoot(1.0, 0.0, -1.0) == Approx(1.0));
  CHECK(ppu::SmallestPositiveRoot(1.0, 5.0, -1.0) == Approx((5.0 + std::sqrt(29.0)) / 2.0));
  CHECK(ppu::SmallestPositiveRoot(1.0, 1.0, 1.0) < 0.0);
  CHECK(ppu::SmallestPositiveRoot(1.0, 3.0, 2.0) < 0.0);
  /*--- Tiny c2: the stable form keeps the root of the linear part. ---*/
  CHECK(ppu::SmallestPositiveRoot(1.0, -2.0, 1e-300) == Approx(0.5));

  const double zero = 0.0;

  /*--- Linear P (d rho = 0, d m = 0): q(a) = q0 + a dE >= 0.1 q0 gives a = 0.9 q0 / 2. ---*/
  const double U0[3] = {1.0, 0.5, 1.0};
  const double q0 = ppu::InternalEnergy(1, U0, zero);
  CHECK(q0 == Approx(0.875));
  const double dLin[3] = {0.0, 0.0, -2.0};
  const double aLin = ppu::FlowStepLimit(1, U0, dLin, zero, 1.0);
  CHECK(aLin <= 0.9 * q0 / 2.0 * (1.0 + 1e-12));
  CHECK(aLin >= 0.45 * q0 / 2.0 * (1.0 - 1e-12));

  /*--- Constant P (dU = 0) and increasing linear P (dE > 0): the factor stays alpha0. ---*/
  const double dZero[3] = {0.0, 0.0, 0.0}, dUp[3] = {0.0, 0.0, 3.0};
  CHECK(ppu::FlowStepLimit(1, U0, dZero, zero, 0.7) == 0.7);
  CHECK(ppu::FlowStepLimit(1, U0, dUp, zero, 0.7) == 0.7);

  /*--- Density only: the linear step 1, rho >= 0.1 rho0. ---*/
  const double U1[3] = {1.0, 0.0, 1.0}, dRho[3] = {-2.0, 0.0, 0.0};
  const double aRho = ppu::FlowStepLimit(1, U1, dRho, zero, 1.0);
  CHECK(aRho <= 0.45 * (1.0 + 1e-12));
  CHECK(aRho >= 0.225 * (1.0 - 1e-12));

  /*--- A zero factor stays zero. ---*/
  CHECK(ppu::FlowStepLimit(1, U0, dLin, zero, 0.0) == 0.0);
}

TEST_CASE("POSITIVE_UPDATE_FLOW: a nonfinite increment gives a zero factor", "[P1Flux]") {
  const double zero = 0.0;
  const double U0[4] = {1.0, 0.2, -0.1, 2.5};
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  const double dNan[4] = {0.0, nan, 0.0, 0.0}, dInf[4] = {0.0, 0.0, 0.0, -inf};
  CHECK(ppu::FlowStepLimit(2, U0, dNan, zero, 1.0) == 0.0);
  CHECK(ppu::FlowStepLimit(2, U0, dInf, zero, 1.0) == 0.0);
  CHECK(ppu::TkeStepLimit(1.0, 1.0, 1.0, 0.1, nan, 1.0, 1e-10, 1e10) == 0.0);
  CHECK(ppu::TkeStepLimit(1.0, 1.0, 1.0, 0.1, inf, 1.0, 1e-10, 1e10) == 0.0);
}

TEST_CASE("POSITIVE_UPDATE_FLOW: random states and increments never give an inadmissible accepted state", "[P1Flux]") {
  std::mt19937 gen(20261106);
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  int limited = 0, failed = 0, notMaximal = 0, zeroSteps = 0;
  for (int nDim = 1; nDim <= 3; ++nDim) {
    for (int sst = 0; sst < 2; ++sst) {
      for (int t = 0; t < 4000; ++t) {
        double U0[ppu::MAXNVAR], dU[ppu::MAXNVAR], U[ppu::MAXNVAR], k = 0.0;
        RandomState(gen, nDim, sst == 1, U0, k);
        RandomIncrement(gen, nDim, U0, dU);
        const double alpha0 = (t % 3 == 0) ? 1.0 : unit(gen);

        const double alpha = ppu::FlowStepLimit(nDim, U0, dU, k, alpha0);
        for (int i = 0; i < nDim + 2; ++i) U[i] = U0[i] + alpha * dU[i];

        if (alpha < alpha0) limited++;
        if (!(alpha >= 0.0 && alpha <= alpha0) || !KeepsMargins(nDim, U0, U, k)) failed++;
        if (alpha0 > 0.0 && !(alpha > 0.0)) zeroSteps++;

        /*--- Largest step up to the one halving of the rounded check. ---*/
        const double aStar = BruteForceStep(nDim, U0, dU, k, alpha0);
        if (alpha > aStar * (1.0 + 1e-9) + 1e-300 || alpha < 0.5 * aStar * (1.0 - 1e-9)) notMaximal++;
      }
    }
  }
  INFO("limited " << limited << ", failed " << failed << ", not maximal " << notMaximal << ", zero " << zeroSteps);
  CHECK(limited > 0);
  CHECK(failed == 0);
  CHECK(notMaximal == 0);
  CHECK(zeroSteps == 0);
}

TEST_CASE("POSITIVE_UPDATE_FLOW: SST flow step and k limit keep q - rho k positive", "[P1Flux]") {
  const double kLower = 1e-10, kUpper = 1e10;

  /*--- Deterministic k limit: rho = 1, q = 1, k0 = 0.1, d(rho k) = 2: room 0.9 - 0.1 gives beta = 0.4. ---*/
  const double beta = ppu::TkeStepLimit(1.0, 1.0, 1.0, 0.1, 2.0, 1.0, kLower, kUpper);
  CHECK(beta <= 0.4 * (1.0 + 1e-12));
  CHECK(beta >= 0.2 * (1.0 - 1e-12));
  CHECK(1.0 - ppu::ClippedTke(1.0, 0.1, 2.0, beta, kLower, kUpper) > 0.0);
  /*--- Without it the full step gives q - rho k = 1 - 2.1 < 0. ---*/
  CHECK(1.0 - ppu::ClippedTke(1.0, 0.1, 2.0, 1.0, kLower, kUpper) < 0.0);
  /*--- A decreasing k keeps the factor, no room for a growing k cancels it. ---*/
  CHECK(ppu::TkeStepLimit(1.0, 1.0, 1.0, 0.1, -0.05, 0.8, kLower, kUpper) == 0.8);
  CHECK(ppu::TkeStepLimit(1.0, 1.0, 1.0, 0.95, 0.1, 0.8, kLower, kUpper) == 0.0);

  /*--- Random flow step with k, then the k step on the accepted flow state. ---*/
  std::mt19937 gen(611);
  std::uniform_real_distribution<double> unit(0.0, 1.0), signedUnit(-1.0, 1.0), logs(-3.0, 1.5);
  int failed = 0, limitedK = 0;
  for (int nDim = 2; nDim <= 3; ++nDim) {
    for (int t = 0; t < 5000; ++t) {
      double U0[ppu::MAXNVAR], dU[ppu::MAXNVAR], U[ppu::MAXNVAR], k0 = 0.0;
      RandomState(gen, nDim, true, U0, k0);
      RandomIncrement(gen, nDim, U0, dU);

      const double alpha = ppu::FlowStepLimit(nDim, U0, dU, k0, unit(gen));
      for (int i = 0; i < nDim + 2; ++i) U[i] = U0[i] + alpha * dU[i];
      if (!KeepsMargins(nDim, U0, U, k0)) failed++;

      /*--- k step: q of the updated flow state without k, d(rho k) random of either sign. ---*/
      /*--- The k update uses the old (primitive) density rhoP, the pressure the new density rho. ---*/
      const double rho = U[0], rhoP = U0[0], zero = 0.0;
      const double q = ppu::InternalEnergy(nDim, U, zero);
      const double dK = std::pow(10.0, logs(gen)) * signedUnit(gen) * (rho * k0 + q);
      const double beta0 = unit(gen);
      const double b = ppu::TkeStepLimit(rho, rhoP, q, k0, dK, beta0, kLower, kUpper);
      const double kNew = ppu::ClippedTke(rhoP, k0, dK, b, kLower, kUpper);
      if (b < beta0) limitedK++;
      /*--- b = 0 cancels the k update (k0 up to rounding), q - rho k0 > 0 from the flow step. ---*/
      const bool bound = (b == 0.0) || (rho * kNew <= (1.0 - ppu::EPS_Q) * q * (1.0 + 1e-12)) || (kNew <= k0);
      if (!(b >= 0.0 && b <= beta0) || !bound || !(q - rho * kNew * (1.0 - 1e-12) > 0.0)) failed++;
    }
  }
  INFO("failed " << failed << ", k limited " << limitedK);
  CHECK(failed == 0);
  CHECK(limitedK > 0);
}

/*--- P1_WALL_FORCES: the wall forces of the weak no-slip wall (weighted -Fhat) and of closure C (pressure shares). ---*/

namespace {

/*--- Local index of the marker "tag", -1 if it is not on this rank. ---*/
int MarkerIndex(const CConfig& config, const CGeometry& geometry, const std::string& tag) {
  for (unsigned short iMarker = 0; iMarker < geometry.GetnMarker(); ++iMarker)
    if (config.GetMarker_All_TagBound(iMarker) == tag) return iMarker;
  return -1;
}

/*--- Volume simplex of a boundary face and the element-local index of its node opposite the face. ---*/
bool FaceElement(const CGeometry& geometry, const CPrimalGrid& face, unsigned long& iElem, unsigned short& opposite) {
  const auto p0 = face.GetNode(0);
  for (unsigned short i = 0; i < geometry.nodes->GetnElem(p0); ++i) {
    const auto jElem = geometry.nodes->GetElem(p0, i);
    const auto* elem = geometry.elem[jElem];
    unsigned short found = 0, other = 0;
    for (unsigned short c = 0; c < elem->GetnNodes(); ++c) {
      bool onFace = false;
      for (unsigned short k = 0; k < face.GetnNodes(); ++k) onFace = onFace || (elem->GetNode(c) == face.GetNode(k));
      if (onFace) ++found;
      else other = c;
    }
    if (found == face.GetnNodes()) {
      iElem = jElem;
      opposite = other;
      return true;
    }
  }
  return false;
}

/*--- Smooth nodal data from the coordinates (the same on every rank), with a nonzero wall velocity. ---*/
pve::NodeState WallTestState(const su2double* x, int nDim) {
  pve::NodeState S;
  S.rho = 1.0 + 0.3 * sin(2.0 * x[0] + x[1]);
  S.p = 0.8 + 0.2 * cos(x[0] - 3.0 * x[nDim - 1]);
  for (int i = 0; i < nDim; ++i) S.vel[i] = 0.4 * sin(1.0 + i + 3.0 * x[(i + 1) % nDim]) + 0.2 * x[nDim - 1];
  S.mu = 0.05 * (1.0 + 0.5 * x[0]);
  S.kappa = 0.07 * (1.0 + 0.3 * x[nDim - 1]);
  return S;
}

/*--- Wall element of a bottom face: nodes, coordinates, states of "field", face nodes and outward area vector. ---*/
template <class Field>
void WallTestElement(const CGeometry& geometry, const CPrimalGrid& face, int nDim, const Field& field,
                     const su2double* coord[4], pve::NodeState* state, unsigned short* faceNodes, su2double* N,
                     unsigned long* point) {
  unsigned long iElem = 0;
  unsigned short opposite = 0;
  REQUIRE(FaceElement(geometry, face, iElem, opposite));
  const auto* elem = geometry.elem[iElem];
  for (unsigned short c = 0, k = 0; c <= nDim; ++c) {
    point[c] = elem->GetNode(c);
    coord[c] = geometry.nodes->GetCoord(point[c]);
    state[c] = field(coord[c]);
    if (c != opposite) faceNodes[k++] = c;
  }
  pve::WallFaceNormal(nDim, coord, opposite, faceNodes, N);
}

}  // namespace

TEST_CASE("P1_WALL_FORCES: weak wall rows sum to the weighted traction without the adjoint term", "[P1Flux]") {
  /*--- Over all rows, R with the weak no-slip wall minus R without it is the sum of NoSlipWall over the wall faces. The
   * adjoint term sums to zero over each element (sum_c g_c = 0), so this equals the sum of the weighted -Fhat of the
   * face nodes that P1_WALL_FORCES reports (lumped and moved shares, adiabatic and isothermal). The output argument
   * leaves the residual unchanged. Faces counted on the rank owning their first node, sums MPI-reduced. ---*/
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    const std::string mesh = "p1_wall_forces_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 3, 0.4, 1.0);
    MeshCase test(mesh);
    const auto& geometry = *test.geometry;
    const int iMarker = MarkerIndex(*test.config, geometry, "bottom");
    const unsigned long nFace = (iMarker < 0) ? 0 : geometry.GetnElem_Bound(iMarker);
    auto field = [&](const su2double* x) { return WallTestState(x, nDim); };

    for (int variant = 0; variant < 4; ++variant) {
      const bool isothermal = (variant % 2 == 1);
      const bool moved = (variant >= 2) && (nDim == 3);
      const su2double wallTheta = 1.0 / (kGas * 1.1);
      const su2double shares[3] = {0.3, 0.45, 0.25};
      su2double rows[5] = {0.0}, fluxes[5] = {0.0}, scale = 0.0, changed = 0.0;

      for (unsigned long iFace = 0; iFace < nFace; ++iFace) {
        const auto& face = *geometry.bound[iMarker][iFace];
        if (!geometry.nodes->GetDomain(face.GetNode(0))) continue;
        const su2double* coord[4];
        pve::NodeState state[4];
        unsigned short faceNodes[3] = {0, 0, 0};
        unsigned long point[4];
        su2double N[3] = {0.0, 0.0, 0.0};
        WallTestElement(geometry, face, nDim, field, coord, state, faceNodes, N, point);
        pve::Element E;
        REQUIRE(E.Set(nDim, coord, state, kGas) > 0.0);

        su2double wall[4][5], plain[4][5], faceFlux[3][5];
        pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wall,
                        nullptr, nullptr, moved ? shares : nullptr, nullptr, faceFlux);
        pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, plain,
                        nullptr, nullptr, moved ? shares : nullptr);
        for (int c = 0; c <= nDim; ++c) {
          for (int v = 0; v < nVar; ++v) {
            rows[v] += wall[c][v];
            scale = std::max(scale, fabs(wall[c][v]));
            changed = std::max(changed, fabs(wall[c][v] - plain[c][v]));
          }
        }
        for (int k = 0; k < nDim; ++k)
          for (int v = 0; v < nVar; ++v) fluxes[v] += faceFlux[k][v];
      }

      const su2double scaleAll = GlobalMax(scale);
      const su2double changedAll = GlobalMax(changed);
      INFO("nDim " << nDim << " variant " << variant);
      CHECK(scaleAll > 0.0);
      CHECK(changedAll <= 1e-14 * scaleAll);
      for (int v = 0; v < nVar; ++v) {
        const su2double rowSum = GlobalSum(rows[v]), fluxSum = GlobalSum(fluxes[v]);
        CHECK(fabs(rowSum - fluxSum) < 1e-12 * scaleAll);
      }
    }
  }
}

TEST_CASE("P1_WALL_FORCES: weak wall traction of a linear shear flow is the exact friction force", "[P1Flux]") {
  /*--- u = (a x_d, 0, 0) with uniform rho, p and mu: the P1 element flux is exact and the wall values vanish (no
   * penalty), so the weighted -Fhat over the bottom wall (x_d = 0, unit area, fluid above, adiabatic) is the force
   * (mu a, 0, 0) on the body and no heat flow. ---*/
  const su2double a = 0.7, mu = 0.03;
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    const std::string mesh = "p1_wall_shear_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 3, 0.4, 1.0);
    MeshCase test(mesh);
    const auto& geometry = *test.geometry;
    const int iMarker = MarkerIndex(*test.config, geometry, "bottom");
    const unsigned long nFace = (iMarker < 0) ? 0 : geometry.GetnElem_Bound(iMarker);
    auto field = [&](const su2double* x) {
      pve::NodeState S;
      S.rho = 1.2;
      S.p = 1.0;
      S.vel[0] = a * x[nDim - 1];
      S.mu = mu;
      S.kappa = 0.05;
      return S;
    };

    su2double force[5] = {0.0};
    for (unsigned long iFace = 0; iFace < nFace; ++iFace) {
      const auto& face = *geometry.bound[iMarker][iFace];
      if (!geometry.nodes->GetDomain(face.GetNode(0))) continue;
      const su2double* coord[4];
      pve::NodeState state[4];
      unsigned short faceNodes[3] = {0, 0, 0};
      unsigned long point[4];
      su2double N[3] = {0.0, 0.0, 0.0};
      WallTestElement(geometry, face, nDim, field, coord, state, faceNodes, N, point);
      pve::Element E;
      REQUIRE(E.Set(nDim, coord, state, kGas) > 0.0);
      su2double wall[4][5], faceFlux[3][5];
      pve::NoSlipWall(E, nDim, faceNodes, N, false, 1.0, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, wall, nullptr,
                      nullptr, nullptr, nullptr, faceFlux);
      for (int k = 0; k < nDim; ++k)
        for (int v = 0; v < nVar; ++v) force[v] += faceFlux[k][v];
    }
    INFO("nDim " << nDim);
    CHECK(fabs(GlobalSum(force[1]) - mu * a) < 1e-12 * mu * a);
    for (int v = 2; v < nVar; ++v) CHECK(fabs(GlobalSum(force[v])) < 1e-12 * mu * a);
    CHECK(GlobalSum(force[0]) == 0.0);
  }
}

TEST_CASE("BC_ENTROPY_P1 with EDGE_DISS_PROJECTED (JST-PD): closure C closes the median-dual EC scheme", "[P1Flux]") {
  /*--- The median dual (no MOD_CENTROIDS) with the Ismail-Roe flux on the median normals n_ik and closure C (pressure flux,
   * all boundary faces as walls). (i) Free stream: the closure share of node i on a face, sum_q phi_i(x_q) a_q A_f nu_f =
   * A_f nu_f / d, is its median boundary normal, so with the far-field closure against the same state (ghost = state)
   * sum_k F(u).n_ik + sum_f b_i = 0 at every owned node. (ii) Entropy:
   * sum_i w_i.R_i = sum_f sum_q (w~_q.F*_q - psi~_q.N_q) = 0 for the pressure flux (entropy conservative), to the
   * truncated log mean. Faces and edges on the ranks of their owned rows, sums MPI-reduced. ---*/
  namespace pbcl = P1BoundaryClosure;
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    const std::string mesh = "p1_jstpd_closure_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 3, 0.4, 1.0);
    /*--- The configuration gate accepts the JST-PD + closure C combination (it stops the run otherwise). ---*/
    MeshCase test(mesh, "CONV_NUM_METHOD_FLOW= JST\nEDGE_DISS_PROJECTED= YES\nEDGE_FORM_EC_FLUX= YES\nBC_WEAK_P1= YES\n"
                        "BC_ENTROPY_P1= YES\n");
    REQUIRE(test.config->GetBC_Entropy_P1());
    const auto& geometry = *test.geometry;
    const unsigned long nPoint = geometry.GetnPoint();
    for (int uniform : {1, 0}) {
      auto field = [&](const su2double* x) {
        pve::NodeState S;
        if (uniform) {
          S.rho = 1.2; S.p = 0.8; S.vel[0] = 0.3; S.vel[1] = -0.2; S.vel[2] = (nDim == 3) ? 0.1 : 0.0;
        } else {
          const su2double z = (nDim == 3) ? x[2] : 0.0;
          S.rho = 1.0 + 0.3 * sin(7.1 * x[0] + 3.3 * x[1] + 5.7 * z);
          S.p = 0.9 + 0.2 * cos(4.3 * x[0] - 6.1 * x[1] + 2.9 * z);
          S.vel[0] = 0.4 * sin(5.3 * x[1] + 1.1 * z);
          S.vel[1] = 0.3 * cos(6.7 * x[0] - 2.3 * z);
          S.vel[2] = (nDim == 3) ? 0.2 * sin(3.9 * x[0] + 4.1 * x[1]) : 0.0;
        }
        return S;
      };
      auto esOf = [&](const pve::NodeState& N) {
        pbcl::EsState S;
        S.rho = N.rho; S.p = N.p;
        for (int i = 0; i < 3; ++i) S.vel[i] = N.vel[i];
        return S;
      };
      std::vector<std::array<su2double, 5>> R(nPoint, {0.0, 0.0, 0.0, 0.0, 0.0});
      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto i = geometry.edges->GetNode(iEdge, 0), k = geometry.edges->GetNode(iEdge, 1);
        su2double F[pbcl::ES_NVAR] = {0.0};
        pbcl::EsIsmailRoeFlux(nDim, kGamma, esOf(field(geometry.nodes->GetCoord(i))), esOf(field(geometry.nodes->GetCoord(k))),
                              geometry.edges->GetNormal(iEdge), F);
        for (int v = 0; v < nVar; ++v) {
          R[i][v] += F[v];
          R[k][v] -= F[v];
        }
      }
      for (const char* tag : {"bottom", "rest"}) {
        const int iMarker = MarkerIndex(*test.config, geometry, tag);
        if (iMarker < 0) continue;
        for (unsigned long iFace = 0; iFace < geometry.GetnElem_Bound(iMarker); ++iFace) {
          const auto& face = *geometry.bound[iMarker][iFace];
          const su2double* coord[4];
          pve::NodeState state[4];
          unsigned short faceNodes[3] = {0, 0, 0};
          unsigned long point[4];
          su2double N[3] = {0.0, 0.0, 0.0};
          WallTestElement(geometry, face, nDim, field, coord, state, faceNodes, N, point);
          pbcl::EsState fs[3];
          for (int a = 0; a < nDim; ++a) fs[a] = esOf(state[faceNodes[a]]);
          su2double res[3][pbcl::ES_NVAR] = {{0.0}};
          /*--- Free stream: far-field closure against the same state (ghost = state, F* = F(u).N_q); entropy: walls. ---*/
          pbcl::EsBoundaryData far;
          far.kind = FAR_FIELD;
          far.tag = "farfield";
          far.inf = fs[0];
          pbcl::EsFaceResidual(nDim, nDim, kGamma, uniform ? &far : nullptr, N, fs, res);
          for (int a = 0; a < nDim; ++a)
            for (int v = 0; v < nVar; ++v) R[point[faceNodes[a]]][v] += res[a][v];
        }
      }
      su2double maxR = 0.0, scale = 0.0, entropy = 0.0, entropyScale = 0.0;
      for (unsigned long iPoint = 0; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        const auto S = esOf(field(geometry.nodes->GetCoord(iPoint)));
        su2double w[pbcl::ES_NVAR] = {0.0};
        pbcl::EsEntropyVariables(nDim, kGamma, S, w);
        for (int v = 0; v < nVar; ++v) {
          maxR = std::max(maxR, su2double(fabs(R[iPoint][v])));
          entropy += w[v] * R[iPoint][v];
          entropyScale += fabs(w[v] * R[iPoint][v]);
        }
        scale = std::max(scale, S.p + S.rho);
      }
      INFO("nDim " << nDim << (uniform ? " uniform" : " random"));
      if (uniform) {
        CHECK(GlobalMax(maxR) <= 1e-13 * GlobalMax(scale));
      } else {
        CHECK(fabs(GlobalSum(entropy)) <= 1e-10 * GlobalSum(entropyScale));
      }
    }
  }
}

TEST_CASE("P1_WALL_FORCES AXISYMMETRIC: sum_i 2 pi y_i share_i is the face rule of int 2 pi y (p~ - pRef) n", "[P1Flux]") {
  /*--- 2D segments with random end points and states: y is linear on the face, the share of node i is
   * sum_q phi_i(x_q) a_q (p~_q - pRef), so sum_i y_i share_i = sum_q y(x_q) a_q (p~_q - pRef) exactly (the 2 pi y_i weight
   * of Pressure_Forces applied to the closure C shares is the face rule of the axisymmetric pressure force). Also the hoop
   * part of the production: Q_axi - Q_planar = 4/3 (v/y)(v/y - div_pl) for random velocity gradients. ---*/
  std::mt19937 gen(7314);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const int nDim = 2;
  for (int trial = 0; trial < 100; ++trial) {
    ale::State fs[2];
    for (int k = 0; k < 2; ++k) fs[k] = RandomAleState(gen, nDim, (trial % 2) ? 0.5 : 0.05);
    const su2double y[2] = {0.05 + exp(u(gen)), 0.05 + exp(u(gen))};
    const su2double pRef = exp(u(gen));
    su2double share[2];
    ale::WallPressureShares(nDim, 2, kGamma, fs, pRef, share);
    su2double phi[3][3] = {{0.0}};
    const su2double weight = ale::FaceRule(2, phi);
    su2double w[2][ale::MAXNVAR] = {{0.0}};
    for (int k = 0; k < 2; ++k) ale::EntropyVariables(nDim, kGamma, fs[k], w[k]);
    su2double lhs = y[0] * share[0] + y[1] * share[1], rhs = 0.0, scale = pRef;
    for (int q = 0; q < 2; ++q) {
      su2double wq[ale::MAXNVAR] = {0.0};
      for (int k = 0; k < 2; ++k)
        for (int v = 0; v < nDim + 2; ++v) wq[v] += phi[q][k] * w[k][v];
      ale::State sq;
      ale::StateFromEntropyVariables(nDim, kGamma, wq, sq);
      rhs += (phi[q][0] * y[0] + phi[q][1] * y[1]) * weight * (sq.p - pRef);
      scale = std::max(scale, sq.p);
    }
    CHECK(fabs(lhs - rhs) <= 1e-13 * scale * (y[0] + y[1]));

    /*--- Hoop production: 2 S:S - 2/3 div^2 with the hoop strain v/y. ---*/
    su2double G[2][2] = {{u(gen), u(gen)}, {u(gen), u(gen)}};
    const su2double vy = u(gen);
    const su2double s01 = 0.5 * (G[0][1] + G[1][0]), divPl = G[0][0] + G[1][1];
    const su2double qPl = 2.0 * (G[0][0] * G[0][0] + G[1][1] * G[1][1] + 2.0 * s01 * s01) - 2.0 / 3.0 * divPl * divPl;
    const su2double qAxi = 2.0 * (G[0][0] * G[0][0] + G[1][1] * G[1][1] + vy * vy + 2.0 * s01 * s01) -
                           2.0 / 3.0 * (divPl + vy) * (divPl + vy);
    const su2double divAxi = divPl + vy;
    CHECK(fabs((qAxi - qPl) - 4.0 / 3.0 * vy * (2.0 * vy - divAxi)) <= 1e-14 * (1.0 + fabs(qAxi)));
  }
}

TEST_CASE("P1_WALL_FORCES: closure C pressure shares are its wall force and the nodal force for a uniform state", "[P1Flux]") {
  /*--- (i) Random faces: sum_i share_i A_f nu + pRef A_f nu is the momentum part of sum_i b_i of closure C at a wall
   * (FaceResidual with v = 0 and kappa = 0 is the static closure). (ii) Uniform state on the mesh: at every owned vertex
   * of the bottom wall the shares of its faces give -(p - pRef) n_v, the nodal force of Pressure_Forces (n_v points
   * into the domain), so the closure C force equals the nodal one. ---*/
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const su2double zeroVel[3][3] = {{0.0}};
  for (int nDim : {2, 3}) {
    for (int trial = 0; trial < 100; ++trial) {
      ale::State fs[3];
      for (int k = 0; k < nDim; ++k) fs[k] = RandomAleState(gen, nDim, (trial % 2) ? 0.5 : 0.05);
      su2double N[3] = {0.0, 0.0, 0.0}, normN = 0.0;
      for (int i = 0; i < nDim; ++i) {
        N[i] = u(gen);
        normN += N[i] * N[i];
      }
      normN = sqrt(normN);
      const su2double pRef = exp(u(gen));
      su2double res[3][ale::MAXNVAR], share[3];
      ale::FaceResidual(nDim, nDim, kGamma, nullptr, N, fs, zeroVel, 0.0, res);
      ale::WallPressureShares(nDim, nDim, kGamma, fs, pRef, share);
      su2double scale = pRef;
      for (int k = 0; k < nDim; ++k) {
        su2double vel2 = 0.0;
        for (int i = 0; i < nDim; ++i) vel2 += fs[k].vel[i] * fs[k].vel[i];
        scale = std::max(scale, fs[k].p + fs[k].rho * vel2);
      }
      for (int i = 0; i < nDim; ++i) {
        su2double sumRes = 0.0, sumShare = pRef * N[i];
        for (int k = 0; k < nDim; ++k) {
          sumRes += res[k][i + 1];
          sumShare += share[k] * N[i];
        }
        CHECK(fabs(sumRes - sumShare) < 1e-12 * scale * normN);
      }
    }

    const std::string mesh = "p1_wall_pressure_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 3, 0.4, 1.0);
    MeshCase test(mesh);
    auto& geometry = *test.geometry;
    const int iMarker = MarkerIndex(*test.config, geometry, "bottom");
    const su2double pRef = 0.7;
    ale::State uniform;
    uniform.rho = 1.3;
    uniform.p = 0.9;
    uniform.vel[0] = 0.2;
    uniform.vel[1] = -0.1;
    uniform.vel[2] = (nDim == 3) ? 0.05 : 0.0;
    auto field = [&](const su2double*) {
      pve::NodeState S;
      S.rho = uniform.rho;
      S.p = uniform.p;
      for (int i = 0; i < 3; ++i) S.vel[i] = uniform.vel[i];
      return S;
    };

    su2double err = 0.0, scale = 0.0;
    if (iMarker >= 0) {
      std::vector<std::array<su2double, 3>> force(geometry.GetnVertex(iMarker), {0.0, 0.0, 0.0});
      for (unsigned long iFace = 0; iFace < geometry.GetnElem_Bound(iMarker); ++iFace) {
        const auto& face = *geometry.bound[iMarker][iFace];
        const su2double* coord[4];
        pve::NodeState state[4];
        unsigned short faceNodes[3] = {0, 0, 0};
        unsigned long point[4];
        su2double N[3] = {0.0, 0.0, 0.0};
        WallTestElement(geometry, face, nDim, field, coord, state, faceNodes, N, point);
        ale::State fs[3];
        for (int k = 0; k < nDim; ++k) fs[k] = uniform;
        su2double share[3];
        ale::WallPressureShares(nDim, nDim, kGamma, fs, pRef, share);
        for (int k = 0; k < nDim; ++k) {
          const long iVertex = geometry.nodes->GetVertex(point[faceNodes[k]], iMarker);
          REQUIRE(iVertex >= 0);
          for (int i = 0; i < nDim; ++i) force[iVertex][i] += share[k] * N[i];
        }
      }
      for (unsigned long iVertex = 0; iVertex < geometry.GetnVertex(iMarker); ++iVertex) {
        if (!geometry.nodes->GetDomain(geometry.vertex[iMarker][iVertex]->GetNode())) continue;
        const su2double* normal = geometry.vertex[iMarker][iVertex]->GetNormal();
        for (int i = 0; i < nDim; ++i) {
          const su2double nodal = -(uniform.p - pRef) * normal[i];
          err = std::max(err, fabs(force[iVertex][i] - nodal));
          scale = std::max(scale, fabs(nodal));
        }
      }
    }
    const su2double scaleAll = GlobalMax(scale);
    INFO("nDim " << nDim);
    CHECK(scaleAll > 0.0);
    CHECK(GlobalMax(err) < 1e-12 * scaleAll);
  }
}

namespace {

/*--- VISC_P1_TIME_STEP checks (P1_TIME_STEP.md). Full dw/du with the w_0 row by central differences of the entropy
 * variables: the inner product x.W y of the nodal entropy Hessians (EntropyVariableJacobian has no w_0 row). ---*/
void FullEntropyJacobian(int nDim, const pve::NodeState& S, su2double W[5][5]) {
  const int nVar = nDim + 2;
  const su2double h = 1e-6;
  for (int j = 0; j < nVar; ++j) {
    pve::NodeState plus = S, minus = S;
    Perturb(nDim, plus, j, h);
    Perturb(nDim, minus, j, -h);
    su2double wp[5], wm[5];
    FullEntropyVariables(nDim, plus, wp);
    FullEntropyVariables(nDim, minus, wm);
    for (int i = 0; i < nVar; ++i) W[i][j] = (wp[i] - wm[i]) / (2 * h);
  }
  for (int i = 0; i < nVar; ++i) {
    for (int j = 0; j < i; ++j) {
      const su2double mean = 0.5 * (W[i][j] + W[j][i]);
      W[i][j] = mean;
      W[j][i] = mean;
    }
  }
}

/*--- x.K(t,t)x of the frozen K of E, K(t,t)x = F(x (x) t) t. ---*/
su2double NormalForm(const pve::Element& E, const su2double* x, const su2double* t) {
  su2double F[5][3] = {};
  E.FluxOuter(x, t, F);
  su2double form = 0.0;
  for (int v = 0; v < E.nVar; ++v)
    for (int j = 0; j < E.nDim; ++j) form += x[v] * F[v][j] * t[j];
  return form;
}

void RandomNodeState(std::mt19937& gen, int nDim, pve::NodeState& S) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  S.rho = exp(u(gen));
  S.p = S.rho * kGas * exp(u(gen));
  for (int i = 0; i < 3; ++i) S.vel[i] = (i < nDim) ? 1.5 * u(gen) : 0.0;
  S.mu = exp(2.0 * u(gen) - 1.0);
  S.kappa = exp(2.0 * u(gen));
}

/*--- Small graded simplex mesh with a wall at the lowest level: 2D 4 x 3 squares split by parity, 3D 2 x 2 x 2 Kuhn
 * cubes, first heights 0.01 and 0.02, jittered off the wall. walls = (cell, node opposite the wall face). ---*/
struct TimeStepMesh {
  int nDim = 2;
  std::vector<std::array<su2double, 3>> x;
  std::vector<std::array<unsigned long, 4>> cells;
  std::vector<std::pair<unsigned long, unsigned short>> walls;
};

TimeStepMesh GradedWallMesh(int nDim, std::mt19937& gen) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  TimeStepMesh m;
  m.nDim = nDim;
  if (nDim == 2) {
    const int nx = 4, ny = 3;
    const double level[4] = {0.0, 0.01, 0.06, 0.3};
    auto id = [&](int i, int j) { return static_cast<unsigned long>(j * (nx + 1) + i); };
    for (int j = 0; j <= ny; ++j)
      for (int i = 0; i <= nx; ++i) m.x.push_back({(i + ((j > 0) ? 0.2 * u(gen) : 0.0)) / nx, level[j], 0.0});
    for (int j = 0; j < ny; ++j) {
      for (int i = 0; i < nx; ++i) {
        const auto a = id(i, j), b = id(i + 1, j), c = id(i, j + 1), d = id(i + 1, j + 1);
        if ((i + j) % 2 == 0) {
          m.cells.push_back({a, b, d, 0});
          m.cells.push_back({a, d, c, 0});
        } else {
          m.cells.push_back({a, b, c, 0});
          m.cells.push_back({b, d, c, 0});
        }
      }
    }
  } else {
    const unsigned long n = 2;
    const double level[3] = {0.0, 0.02, 0.2};
    for (unsigned long i = 0; i <= n; ++i)
      for (unsigned long j = 0; j <= n; ++j)
        for (unsigned long k = 0; k <= n; ++k) {
          const double jx = (k > 0) ? 0.15 * u(gen) : 0.0, jy = (k > 0) ? 0.15 * u(gen) : 0.0;
          m.x.push_back({(i + jx) / n, (j + jy) / n, level[k]});
        }
    static const int kuhn[6][4] = {{0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}, {0, 5, 1, 6}};
    for (unsigned long i = 0; i < n; ++i)
      for (unsigned long j = 0; j < n; ++j)
        for (unsigned long k = 0; k < n; ++k) {
          const unsigned long h[] = {Lattice(i, j, k, n),         Lattice(i + 1, j, k, n),
                                     Lattice(i + 1, j + 1, k, n), Lattice(i, j + 1, k, n),
                                     Lattice(i, j, k + 1, n),     Lattice(i + 1, j, k + 1, n),
                                     Lattice(i + 1, j + 1, k + 1, n), Lattice(i, j + 1, k + 1, n)};
          for (const auto& t : kuhn) m.cells.push_back({h[t[0]], h[t[1]], h[t[2]], h[t[3]]});
        }
  }
  for (unsigned long e = 0; e < m.cells.size(); ++e) {
    for (unsigned short opp = 0; opp <= nDim; ++opp) {
      bool wall = true;
      for (unsigned short c = 0; c <= nDim; ++c)
        if (c != opp) wall = wall && (m.x[m.cells[e][c]][nDim - 1] == 0.0);
      if (wall) m.walls.emplace_back(e, opp);
    }
  }
  return m;
}

/*--- Dense Picard Jacobian (conservative variables) of VISC_P1_ENTROPY and of the weak walls on the mesh, and the
 * row bounds B_i of VISC_P1_TIME_STEP, assembled as Viscous_Residual_P1Entropy and WeakNoSlipWallResidual do. ---*/
void AssembleViscousOperator(const TimeStepMesh& m, const std::vector<pve::NodeState>& states, bool isothermal,
                             const su2double& wallTheta, std::vector<su2double>& J, std::vector<su2double>& rows,
                             std::vector<su2double>& lumped) {
  const int nDim = m.nDim, nVar = nDim + 2, nNodes = nDim + 1;
  const unsigned long nPoint = m.x.size(), n = nPoint * nVar;
  J.assign(n * n, 0.0);
  rows.assign(nPoint, 0.0);
  lumped.assign(nPoint, 0.0);
  std::vector<unsigned short> nWall(m.cells.size(), 0);
  for (const auto& w : m.walls) ++nWall[w.first];

  auto setElement = [&](unsigned long e, pve::Element& E, pve::NodeState* st, su2double (*dwdu)[5][5]) {
    const su2double* coord[4];
    for (int a = 0; a < nNodes; ++a) {
      coord[a] = m.x[m.cells[e][a]].data();
      st[a] = states[m.cells[e][a]];
      pve::EntropyVariableJacobian(nDim, kGamma, st[a], dwdu[a]);
    }
    REQUIRE(E.Set(nDim, coord, st, kGas) > 0.0);
  };
  auto addBlocks = [&](unsigned long e, su2double (*jac)[4][5][5]) {
    for (int a = 0; a < nNodes; ++a)
      for (int b = 0; b < nNodes; ++b)
        for (int v = 0; v < nVar; ++v)
          for (int w = 0; w < nVar; ++w)
            J[(m.cells[e][a] * nVar + v) * n + m.cells[e][b] * nVar + w] += jac[a][b][v][w];
  };

  for (unsigned long e = 0; e < m.cells.size(); ++e) {
    pve::Element E;
    pve::NodeState st[4];
    su2double dwdu[4][5][5], jac[4][4][5][5], r[4] = {};
    setElement(e, E, st, dwdu);
    E.Jacobian(dwdu, jac);
    addBlocks(e, jac);
    E.RowBound(st, kGamma, r);
    for (int a = 0; a < nNodes; ++a) {
      rows[m.cells[e][a]] += r[a];
      lumped[m.cells[e][a]] += E.size / nNodes;
    }
  }
  for (const auto& w : m.walls) {
    const auto e = w.first;
    pve::Element E;
    pve::NodeState st[4];
    su2double dwdu[4][5][5], jac[4][4][5][5], res[4][5], r[4] = {}, N[3] = {};
    setElement(e, E, st, dwdu);
    const su2double* coord[4];
    for (int a = 0; a < nNodes; ++a) coord[a] = m.x[m.cells[e][a]].data();
    unsigned short faceNodes[3] = {0, 0, 0};
    for (unsigned short c = 0, k = 0; c < nNodes; ++c)
      if (c != w.second) faceNodes[k++] = c;
    pve::WallFaceNormal(nDim, coord, w.second, faceNodes, N);
    pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, nWall[e], pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, res,
                    dwdu, jac);
    addBlocks(e, jac);
    pve::NoSlipWallRowBound(E, st, kGamma, nDim, faceNodes, N, isothermal, nWall[e], pve::NOSLIP_SIPG,
                            pve::NOSLIP_PENALTY, r);
    for (int a = 0; a < nNodes; ++a) rows[m.cells[e][a]] += r[a];
  }
}

}  // namespace

TEST_CASE("VISC_P1_TIME_STEP: Lambda bounds the normal form of K against the entropy Hessian and is attained", "[P1Flux]") {
  std::mt19937 gen(97531);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    su2double worst = 0.0, worstWall = 0.0, worstMoving = 0.0;
    for (int trial = 0; trial < 300; ++trial) {
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 2) ? 1.0 : 1e-3, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      const int b = trial % (nDim + 1);
      su2double W[5][5];
      FullEntropyJacobian(nDim, state[b], W);
      su2double t[3] = {}, nu[3] = {}, t2 = 0.0, vw[3] = {};
      for (int i = 0; i < nDim; ++i) {
        t[i] = u(gen);
        t2 += t[i] * t[i];
        vw[i] = u(gen);
      }
      for (int i = 0; i < nDim; ++i) nu[i] = t[i] / sqrt(t2);
      const su2double lambda = E.SpectralFactor(state[b], kGamma);
      const su2double piAdiabatic = E.SpectralFactor(state[b], kGamma, false);
      const su2double piMoving = pve::MovingWallSpectralFactor(E, state[b], kGamma, vw);
      for (int sample = 0; sample < 20; ++sample) {
        /*--- x = W du, so x.H x = x.du. ---*/
        su2double du[5] = {}, dw[5] = {}, hx = 0.0;
        for (int v = 0; v < nVar; ++v) du[v] = u(gen);
        for (int v = 0; v < nVar; ++v)
          for (int k = 0; k < nVar; ++k) dw[v] += W[v][k] * du[k];
        for (int v = 0; v < nVar; ++v) hx += dw[v] * du[v];
        REQUIRE(hx > 0.0);
        const su2double q = NormalForm(E, dw, t) / (t2 * lambda * hx);
        worst = std::max(worst, q);

        su2double pAdi[5] = {}, pMov[5] = {};
        for (int i = 0; i < nDim; ++i) pAdi[i + 1] = dw[i + 1];
        pve::MovingWallProjector(nDim, vw, dw, pMov);
        const su2double qa = NormalForm(E, pAdi, nu) / (piAdiabatic * hx);
        const su2double qm = NormalForm(E, pMov, nu) / (piMoving * hx);
        worstWall = std::max(worstWall, qa);
        worstMoving = std::max(worstMoving, qm);
      }
    }
    INFO("nDim " << nDim);
    CHECK(worst <= 1.0 + 1e-8);
    CHECK(worstWall <= 1.0 + 1e-8);
    CHECK(worstMoving <= 1.0 + 1e-8);

    /*--- Attained (Lemma T1 is sharp): uniform state, viscous part larger than the thermal one, du = (0, rho dv,
     * rho v.dv) with dv || t gives the ratio 1. ---*/
    pve::NodeState uniform[4];
    su2double x[4][3] = {};
    for (int a = 0; a <= nDim; ++a) {
      uniform[a].rho = 1.3;
      uniform[a].p = 0.8;
      for (int i = 0; i < nDim; ++i) uniform[a].vel[i] = 0.4 - 0.3 * i;
      uniform[a].mu = 2.0;
      uniform[a].kappa = 0.1;
      if (a > 0) x[a][a - 1] = 1.0 + 0.2 * a;
    }
    pve::Element E;
    REQUIRE(E.Set(nDim, x, uniform, kGas) > 0.0);
    su2double W[5][5], t[3] = {0.3, -0.7, 0.5}, t2 = 0.0, du[5] = {}, dw[5] = {}, hx = 0.0;
    FullEntropyJacobian(nDim, uniform[0], W);
    for (int i = 0; i < nDim; ++i) {
      t2 += t[i] * t[i];
      du[i + 1] = uniform[0].rho * t[i];
      du[nDim + 1] += uniform[0].rho * uniform[0].vel[i] * t[i];
    }
    for (int v = 0; v < nVar; ++v)
      for (int k = 0; k < nVar; ++k) dw[v] += W[v][k] * du[k];
    for (int v = 0; v < nVar; ++v) hx += dw[v] * du[v];
    const su2double lambda = E.SpectralFactor(uniform[0], kGamma);
    CHECK(fabs(lambda - 4.0 * 2.0 / (3.0 * 1.3)) < 1e-12 * lambda);
    CHECK(fabs(NormalForm(E, dw, t) / (t2 * lambda * hx) - 1.0) < 1e-6);
  }
}

TEST_CASE("VISC_P1_TIME_STEP: the row bound dominates the spectral radius of the assembled viscous operator", "[P1Flux]") {
  std::mt19937 gen(24680);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    const auto mesh = GradedWallMesh(nDim, gen);
    REQUIRE(!mesh.walls.empty());
    const unsigned long nPoint = mesh.x.size(), n = nPoint * nVar;
    for (int trial = 0; trial < 8; ++trial) {
      const bool isothermal = (trial % 2 == 1);
      std::vector<pve::NodeState> states(nPoint);
      for (auto& S : states) RandomNodeState(gen, nDim, S);
      const su2double wallTheta = 1.0 / (kGas * exp(u(gen)));
      std::vector<su2double> J, rows, lumped;
      AssembleViscousOperator(mesh, states, isothermal, wallTheta, J, rows, lumped);

      /*--- Lumped and random volumes: the bound max_i B_i/V_i holds for any V > 0. ---*/
      std::vector<su2double> V(nPoint);
      for (unsigned long i = 0; i < nPoint; ++i) V[i] = (trial < 4) ? lumped[i] : su2double(exp(2.0 * u(gen)));
      su2double bound = 0.0;
      for (unsigned long i = 0; i < nPoint; ++i) bound = std::max(bound, su2double(rows[i] / V[i]));

      /*--- Power iteration on V^-1 J, self-adjoint in <x,y> = sum_i V_i x_i.W_i y_i (W_i = dw/du, SIPG), positive
       * semidefinite (Theorem N6), so the Rayleigh quotient rises to the largest eigenvalue from below. ---*/
      std::vector<std::array<std::array<su2double, 5>, 5>> W(nPoint);
      for (unsigned long i = 0; i < nPoint; ++i) {
        su2double Wi[5][5];
        FullEntropyJacobian(nDim, states[i], Wi);
        for (int a = 0; a < 5; ++a)
          for (int b = 0; b < 5; ++b) W[i][a][b] = Wi[a][b];
      }
      auto inner = [&](const std::vector<su2double>& a, const std::vector<su2double>& b) {
        su2double sum = 0.0;
        for (unsigned long i = 0; i < nPoint; ++i)
          for (int v = 0; v < nVar; ++v)
            for (int w = 0; w < nVar; ++w) sum += V[i] * a[i * nVar + v] * W[i][v][w] * b[i * nVar + w];
        return sum;
      };
      std::vector<su2double> x(n), y(n);
      for (auto& xi : x) xi = u(gen);
      su2double rayleigh = 0.0;
      for (int it = 0; it < 3000; ++it) {
        for (unsigned long r = 0; r < n; ++r) {
          su2double sum = 0.0;
          for (unsigned long c = 0; c < n; ++c) sum += J[r * n + c] * x[c];
          y[r] = sum / V[r / nVar];
        }
        const su2double xx = inner(x, x);
        rayleigh = inner(x, y) / xx;
        const su2double scale = 1.0 / sqrt(inner(y, y));
        for (unsigned long r = 0; r < n; ++r) x[r] = y[r] * scale;
      }
      INFO("nDim " << nDim << " trial " << trial << " rayleigh " << rayleigh << " bound " << bound);
      CHECK(rayleigh <= bound * (1.0 + 1e-8));
      if (trial < 4) CHECK(rayleigh >= 0.1 * bound);  /*--- Not vacuous (lumped volumes; Python: 0.26-0.88). ---*/
    }
  }
}

TEST_CASE("VISC_P1_TIME_STEP: uniform simplex meshes against the SU2 edge formula", "[P1Flux]") {
  /*--- Uniform state: Lambda_b = max(4/3 mu, gamma kappa/cp)/rho, SU2's edge factor (4/3 mu + gamma kappa/cp)/rho.
   * Interior node: V_i B_i / Lambda_v(SU2) = geometric factor x max/sum (median dual, P1_TIME_STEP.md, section 4);
   * geometric factors 9/2 (equilateral), 9/4 + 3 sqrt(2)/2 (right triangles, one diagonal), 9.3254834 (Kuhn). ---*/
  const su2double cp = kGamma * kGas / (kGamma - 1.0), mu = 0.8, kappa = cp * mu / 0.72;
  pve::NodeState S;
  S.rho = 1.2;
  S.p = 0.9;
  S.vel[0] = 0.3;
  S.vel[1] = -0.2;
  S.vel[2] = 0.1;
  S.mu = mu;
  S.kappa = kappa;
  const su2double viscous = 4.0 * mu / 3.0, thermal = kGamma * kappa / cp;
  const su2double physical = std::max(viscous, thermal) / (viscous + thermal);

  struct Patch {
    int nDim;
    std::vector<std::array<su2double, 3>> x;
    std::vector<std::array<unsigned long, 4>> cells;
    unsigned long centre;
    su2double geometric;
  };
  std::vector<Patch> patches;
  {
    Patch p{2, {}, {}, 0, 4.5};
    p.x.push_back({0.0, 0.0, 0.0});
    for (int k = 0; k < 6; ++k) p.x.push_back({cos(k * M_PI / 3.0), sin(k * M_PI / 3.0), 0.0});
    for (unsigned long k = 1; k <= 6; ++k) p.cells.push_back({0, k, k % 6 + 1, 0});
    patches.push_back(p);
  }
  {
    Patch p{2, {}, {}, 4, 2.25 + 1.5 * sqrt(2.0)};
    for (int j = 0; j <= 2; ++j)
      for (int i = 0; i <= 2; ++i) p.x.push_back({0.5 * i, 0.5 * j, 0.0});
    for (unsigned long j = 0; j < 2; ++j)
      for (unsigned long i = 0; i < 2; ++i) {
        const unsigned long a = 3 * j + i;
        p.cells.push_back({a, a + 1, a + 4, 0});
        p.cells.push_back({a, a + 4, a + 3, 0});
      }
    patches.push_back(p);
  }
  {
    const unsigned long n = 2;
    Patch p{3, {}, {}, Lattice(1, 1, 1, n), 9.32548339959391};
    for (unsigned long i = 0; i <= n; ++i)
      for (unsigned long j = 0; j <= n; ++j)
        for (unsigned long k = 0; k <= n; ++k) p.x.push_back({0.7 * i, 0.7 * j, 0.7 * k});
    static const int kuhn[6][4] = {{0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}, {0, 5, 1, 6}};
    for (unsigned long i = 0; i < n; ++i)
      for (unsigned long j = 0; j < n; ++j)
        for (unsigned long k = 0; k < n; ++k) {
          const unsigned long h[] = {Lattice(i, j, k, n),         Lattice(i + 1, j, k, n),
                                     Lattice(i + 1, j + 1, k, n), Lattice(i, j + 1, k, n),
                                     Lattice(i, j, k + 1, n),     Lattice(i + 1, j, k + 1, n),
                                     Lattice(i + 1, j + 1, k + 1, n), Lattice(i, j + 1, k + 1, n)};
          for (const auto& t : kuhn) p.cells.push_back({h[t[0]], h[t[1]], h[t[2]], h[t[3]]});
        }
    patches.push_back(p);
  }

  for (const auto& p : patches) {
    const int nDim = p.nDim, nNodes = nDim + 1;
    su2double rowBound = 0.0, volume = 0.0;
    std::map<unsigned long, std::array<su2double, 3>> normals;
    for (const auto& t : p.cells) {
      int local = -1;
      for (int a = 0; a < nNodes; ++a)
        if (t[a] == p.centre) local = a;
      if (local < 0) continue;
      const su2double* coord[4];
      pve::NodeState st[4];
      for (int a = 0; a < nNodes; ++a) {
        coord[a] = p.x[t[a]].data();
        st[a] = S;
      }
      pve::Element E;
      REQUIRE(E.Set(nDim, coord, st, kGas) > 0.0);
      CHECK(fabs(E.SpectralFactor(S, kGamma) - std::max(viscous, thermal) / S.rho) < 1e-12 * thermal);
      su2double r[4] = {};
      E.RowBound(st, kGamma, r);
      rowBound += r[local];
      volume += E.size / nNodes;
      /*--- Median dual normal of edge (centre, b) in E: |T|/(d+1) (g_b - g_centre). ---*/
      for (int b = 0; b < nNodes; ++b) {
        if (b == local) continue;
        auto& nb = normals[t[b]];
        for (int i = 0; i < nDim; ++i) nb[i] += E.size / nNodes * (E.grad[b][i] - E.grad[local][i]);
      }
    }
    su2double lambdaSU2 = 0.0;
    for (const auto& entry : normals)
      for (int i = 0; i < nDim; ++i) lambdaSU2 += (viscous + thermal) / S.rho * entry.second[i] * entry.second[i];
    const su2double ratio = volume * rowBound / lambdaSU2;
    INFO("nDim " << nDim << " ratio " << ratio << " expected " << p.geometric * physical);
    CHECK(fabs(ratio - p.geometric * physical) < 1e-10 * ratio);
  }
}

namespace {

namespace pbg = P1BoundaryGhost;

/*--- The ghosts of the weak boundary residuals of CEulerSolver as they were before P1BoundaryGhost (transcribed from
 * BC_Far_Field_Residual, BC_Inlet_Residual and BC_Outlet_Residual at c922d6d5a4). Output: rho, v, p. ---*/
void OldFarField(int nDim, const ale::State& B, const ale::State& Inf, const su2double* n, const su2double* gridVel,
                 ale::State& G) {
  const su2double Gamma = kGamma, Gamma_Minus_One = kGamma - 1.0;
  su2double Vn_Bound = 0.0, Vn_Infty = 0.0, Velocity[3] = {0.0, 0.0, 0.0};
  for (int i = 0; i < nDim; i++) Vn_Bound += B.vel[i] * n[i];
  const su2double SoundSpeed_Bound = sqrt(Gamma * B.p / B.rho);
  const su2double Entropy_Bound = pow(B.rho, Gamma) / B.p;
  for (int i = 0; i < nDim; i++) Vn_Infty += Inf.vel[i] * n[i];
  const su2double SoundSpeed_Infty = sqrt(Gamma * Inf.p / Inf.rho);
  const su2double Entropy_Infty = pow(Inf.rho, Gamma) / Inf.p;
  su2double Qn_Infty = Vn_Infty;
  if (gridVel != nullptr)
    for (int i = 0; i < nDim; i++) Qn_Infty -= gridVel[i] * n[i];
  su2double RiemannPlus, RiemannMinus, Entropy;
  if (Qn_Infty > -SoundSpeed_Infty) RiemannPlus = Vn_Bound + 2.0 * SoundSpeed_Bound / Gamma_Minus_One;
  else RiemannPlus = Vn_Infty + 2.0 * SoundSpeed_Infty / Gamma_Minus_One;
  if (Qn_Infty > SoundSpeed_Infty) RiemannMinus = Vn_Bound - 2.0 * SoundSpeed_Bound / Gamma_Minus_One;
  else RiemannMinus = Vn_Infty - 2.0 * SoundSpeed_Infty / Gamma_Minus_One;
  const su2double Vn = 0.5 * (RiemannPlus + RiemannMinus);
  const su2double SoundSpeed = 0.25 * (RiemannPlus - RiemannMinus) * Gamma_Minus_One;
  if (Qn_Infty > 0.0) {
    for (int i = 0; i < nDim; i++) Velocity[i] = B.vel[i] + (Vn - Vn_Bound) * n[i];
    Entropy = Entropy_Bound;
  } else {
    for (int i = 0; i < nDim; i++) Velocity[i] = Inf.vel[i] + (Vn - Vn_Infty) * n[i];
    Entropy = Entropy_Infty;
  }
  G.rho = pow(Entropy * SoundSpeed * SoundSpeed / Gamma, 1.0 / Gamma_Minus_One);
  G.p = G.rho * SoundSpeed * SoundSpeed / Gamma;
  for (int i = 0; i < 3; i++) G.vel[i] = (i < nDim) ? Velocity[i] : 0.0;
}

void OldInlet(int nDim, bool massFlow, const ale::State& B, const su2double& dataT, const su2double& dataP,
              const su2double* dir, bool useNormal, const su2double* n, const su2double& refT, const su2double& refP,
              ale::State& G) {
  const su2double Gamma = kGamma, Gamma_Minus_One = kGamma - 1.0, Gas_Constant = kGas;
  const su2double Two_Gamma_M1 = 2.0 / Gamma_Minus_One;
  su2double vel2 = 0.0;
  for (int i = 0; i < nDim; i++) vel2 += B.vel[i] * B.vel[i];
  const su2double enthalpy = Gamma * B.p / (Gamma_Minus_One * B.rho) + 0.5 * vel2;
  su2double mag = 0.0, Flow_Dir[3] = {0.0, 0.0, 0.0}, Velocity[3] = {0.0, 0.0, 0.0};
  for (int i = 0; i < nDim; i++) mag += dir[i] * dir[i];
  mag = sqrt(mag);
  for (int i = 0; i < nDim; i++) Flow_Dir[i] = useNormal ? -n[i] : dir[i] / mag;
  if (!massFlow) {
    const su2double P_Total = dataP / refP, T_Total = dataT / refT;
    su2double Density = B.rho, Velocity2 = 0.0;
    for (int i = 0; i < nDim; i++) {
      Velocity[i] = B.vel[i];
      Velocity2 += Velocity[i] * Velocity[i];
    }
    const su2double Energy = enthalpy - B.p / B.rho;
    su2double Pressure = B.p;
    const su2double H_Total = (Gamma * Gas_Constant / Gamma_Minus_One) * T_Total;
    su2double SoundSpeed2 = Gamma * Pressure / Density;
    su2double Riemann = 2.0 * sqrt(SoundSpeed2) / Gamma_Minus_One;
    for (int i = 0; i < nDim; i++) Riemann += Velocity[i] * n[i];
    const su2double SoundSpeed_Total2 =
        Gamma_Minus_One * (H_Total - (Energy + Pressure / Density) + 0.5 * Velocity2) + SoundSpeed2;
    su2double alpha = 0.0;
    for (int i = 0; i < nDim; i++) alpha += n[i] * Flow_Dir[i];
    const su2double aa = 1.0 + 0.5 * Gamma_Minus_One * alpha * alpha;
    const su2double bb = -1.0 * Gamma_Minus_One * alpha * Riemann;
    const su2double cc = 0.5 * Gamma_Minus_One * Riemann * Riemann - 2.0 * SoundSpeed_Total2 / Gamma_Minus_One;
    su2double dd = bb * bb - 4.0 * aa * cc;
    dd = sqrt(std::max(su2double(0.0), dd));
    su2double Vel_Mag = (-bb + dd) / (2.0 * aa);
    Vel_Mag = std::max(su2double(0.0), Vel_Mag);
    Velocity2 = Vel_Mag * Vel_Mag;
    SoundSpeed2 = SoundSpeed_Total2 - 0.5 * Gamma_Minus_One * Velocity2;
    su2double Mach2 = Velocity2 / SoundSpeed2;
    Mach2 = std::min(su2double(1.0), Mach2);
    Velocity2 = Mach2 * SoundSpeed2;
    Vel_Mag = sqrt(Velocity2);
    SoundSpeed2 = SoundSpeed_Total2 - 0.5 * Gamma_Minus_One * Velocity2;
    for (int i = 0; i < nDim; i++) Velocity[i] = Vel_Mag * Flow_Dir[i];
    const su2double Temperature = SoundSpeed2 / (Gamma * Gas_Constant);
    Pressure = P_Total * pow((Temperature / T_Total), Gamma / Gamma_Minus_One);
    Density = Pressure / (Gas_Constant * Temperature);
    G.rho = Density;
    G.p = Pressure;
  } else {
    const su2double Density = dataT / refT, Vel_Mag = dataP / refP;
    su2double SoundSpeed2 = Gamma * B.p / B.rho;
    su2double Riemann = Two_Gamma_M1 * sqrt(SoundSpeed2);
    for (int i = 0; i < nDim; i++) Riemann += B.vel[i] * n[i];
    SoundSpeed2 = Riemann;
    for (int i = 0; i < nDim; i++) SoundSpeed2 -= Vel_Mag * Flow_Dir[i] * n[i];
    SoundSpeed2 = std::max(su2double(0.0), su2double(0.5 * Gamma_Minus_One * SoundSpeed2));
    SoundSpeed2 = SoundSpeed2 * SoundSpeed2;
    G.p = SoundSpeed2 * Density / Gamma;
    G.rho = Density;
    for (int i = 0; i < nDim; i++) Velocity[i] = Vel_Mag * Flow_Dir[i];
  }
  for (int i = 0; i < 3; i++) G.vel[i] = (i < nDim) ? Velocity[i] : 0.0;
}

void OldOutlet(int nDim, const ale::State& B, const su2double& P_Exit, const su2double* n, ale::State& G) {
  const su2double Gamma = kGamma, Gamma_Minus_One = kGamma - 1.0;
  su2double Density = B.rho, Velocity2 = 0.0, Vn = 0.0, Velocity[3] = {0.0, 0.0, 0.0};
  for (int i = 0; i < nDim; i++) {
    Velocity[i] = B.vel[i];
    Velocity2 += Velocity[i] * Velocity[i];
    Vn += Velocity[i] * n[i];
  }
  su2double Pressure = B.p;
  su2double SoundSpeed = sqrt(Gamma * Pressure / Density);
  const su2double Mach_Exit = sqrt(Velocity2) / SoundSpeed;
  if (Mach_Exit >= 1.0) {
    G = B;
    return;
  }
  const su2double Entropy = Pressure * pow(1.0 / Density, Gamma);
  const su2double Riemann = Vn + 2.0 * SoundSpeed / Gamma_Minus_One;
  Density = pow(P_Exit / Entropy, 1.0 / Gamma);
  Pressure = P_Exit;
  SoundSpeed = sqrt(Gamma * P_Exit / Density);
  const su2double Vn_Exit = Riemann - 2.0 * SoundSpeed / Gamma_Minus_One;
  for (int i = 0; i < nDim; i++) Velocity[i] = Velocity[i] + (Vn_Exit - Vn) * n[i];
  G.rho = Density;
  G.p = Pressure;
  for (int i = 0; i < 3; i++) G.vel[i] = (i < nDim) ? Velocity[i] : 0.0;
}

/*--- Random unit normal. ---*/
void RandomUnitNormal(std::mt19937& gen, int nDim, su2double* n) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  su2double norm = 0.0;
  while (norm < 1e-2) {
    norm = 0.0;
    for (int i = 0; i < 3; ++i) {
      n[i] = (i < nDim) ? u(gen) : 0.0;
      norm += n[i] * n[i];
    }
  }
  norm = sqrt(norm);
  for (int i = 0; i < nDim; ++i) n[i] /= norm;
}

/*--- Inlet data and builder calls on the state B. ---*/
struct InletCase {
  bool massFlow = false, useNormal = false;
  su2double dataT = 1.0, dataP = 1.0, dir[3] = {0.0, 0.0, 0.0}, refT = 1.0, refP = 1.0;
};

InletCase RandomInlet(std::mt19937& gen, int nDim, const ale::State& B, const su2double* n, int variant) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  InletCase c;
  c.massFlow = (variant % 2 == 1);
  c.useNormal = (variant % 4 >= 2);
  c.refT = exp(0.3 * u(gen));
  c.refP = exp(0.3 * u(gen));
  /*--- Flow direction into the domain (dir.n < 0), not normalized. ---*/
  su2double dn = 0.0;
  for (int i = 0; i < nDim; ++i) {
    c.dir[i] = u(gen) - 1.5 * n[i];
    dn += c.dir[i] * n[i];
  }
  if (dn > -0.1) for (int i = 0; i < nDim; ++i) c.dir[i] -= (dn + 0.5) * n[i];
  for (int i = 0; i < nDim; ++i) c.dir[i] *= exp(0.5 * u(gen));
  const su2double T = B.p / (kGas * B.rho);
  if (!c.massFlow) {
    c.dataT = c.refT * T * (1.0 + 0.3 * (1.0 + u(gen)));
    c.dataP = c.refP * B.p * exp(0.5 + 0.3 * u(gen));
  } else {
    c.dataT = c.refT * B.rho * exp(0.3 * u(gen));
    c.dataP = c.refP * sqrt(kGamma * B.p / B.rho) * 0.3 * (1.0 + u(gen));
  }
  return c;
}

ale::State InletGhost(int nDim, const ale::State& B, const InletCase& c, const su2double* n) {
  su2double vel2 = 0.0;
  for (int i = 0; i < nDim; ++i) vel2 += B.vel[i] * B.vel[i];
  const su2double enthalpy = kGamma * B.p / ((kGamma - 1.0) * B.rho) + 0.5 * vel2;
  pbg::InletState g;
  pbg::Inlet(nDim, c.massFlow, kGamma, kGas, B.rho, B.vel, B.p, enthalpy, c.dataT, c.dataP, c.dir, c.useNormal, n,
             c.refT, c.refP, g);
  ale::State G;
  G.rho = g.Density;
  G.p = g.Pressure;
  for (int i = 0; i < 3; ++i) G.vel[i] = (i < nDim) ? g.Velocity[i] : 0.0;
  return G;
}

ale::State FarFieldGhost(int nDim, const ale::State& B, const ale::State& Inf, const su2double* n,
                         const su2double* gridVel) {
  pbg::FarFieldState g;
  pbg::FarField(nDim, kGamma, B.rho, B.vel, B.p, Inf.rho, Inf.vel, Inf.p, n, gridVel, g);
  ale::State G;
  G.rho = g.Density;
  G.p = g.Pressure;
  for (int i = 0; i < 3; ++i) G.vel[i] = (i < nDim) ? g.Velocity[i] : 0.0;
  return G;
}

ale::State OutletGhost(int nDim, const ale::State& B, const su2double& pExit, const su2double* n) {
  pbg::OutletState g;
  pbg::Outlet(nDim, kGamma, B.rho, B.vel, B.p, pExit, n, g);
  ale::State G;
  G.rho = g.Density;
  G.p = g.Pressure;
  for (int i = 0; i < 3; ++i) G.vel[i] = (i < nDim) ? g.Velocity[i] : 0.0;
  return G;
}

/*--- Relative difference of two states. ---*/
su2double StateDiff(int nDim, const ale::State& A, const ale::State& B) {
  su2double vScale = sqrt(A.p / A.rho) + sqrt(fabs(B.p / B.rho));
  su2double d = std::max(fabs(A.rho - B.rho) / fabs(A.rho), fabs(A.p - B.p) / fabs(A.p));
  for (int i = 0; i < nDim; ++i) d = std::max(d, fabs(A.vel[i] - B.vel[i]) / vScale);
  return d;
}

/*--- Point flux of closure C at the far field, inlet and outlet: F* = F_IR(u, g; N) - lam/2 |N| (U(g) - U(u)). ---*/
void TadmorPointFlux(int nDim, const ale::State& S, const ale::State& G, const su2double* N, su2double* Fstar) {
  su2double area = 0.0;
  for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
  area = sqrt(area);
  ale::IsmailRoeFlux(nDim, kGamma, S, G, N, Fstar);
  su2double vnS = 0.0, vnG = 0.0;
  for (int i = 0; i < nDim; ++i) {
    vnS += S.vel[i] * N[i] / area;
    vnG += G.vel[i] * N[i] / area;
  }
  const su2double lam = std::max(fabs(vnS) + sqrt(kGamma * S.p / S.rho), fabs(vnG) + sqrt(kGamma * G.p / G.rho));
  su2double US[5], UG[5];
  ale::Conservative(nDim, kGamma, S, US);
  ale::Conservative(nDim, kGamma, G, UG);
  for (int v = 0; v < nDim + 2; ++v) Fstar[v] -= 0.5 * lam * area * (UG[v] - US[v]);
}

}  // namespace

TEST_CASE("BC_ENTROPY_P1 viscous: ghost builders equal the old weak boundary states", "[P1Flux]") {
  /*--- P1BoundaryGhost against the transcribed ghosts of BC_Far_Field_Residual (static and moving grid),
   * BC_Inlet_Residual (total conditions, mass flow, flow direction or normal) and BC_Outlet_Residual (subsonic and
   * supersonic), on random states and normals. The operations are the same, so the states agree to round-off. ---*/
  std::mt19937 gen(5150);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    for (int trial = 0; trial < 400; ++trial) {
      su2double n[3];
      RandomUnitNormal(gen, nDim, n);
      ale::State B = RandomAleState(gen, nDim), Inf = RandomAleState(gen, nDim);
      if (trial % 5 == 0) for (int i = 0; i < nDim; ++i) Inf.vel[i] *= 4.0;  /*--- supersonic free streams ---*/
      su2double gridVel[3] = {0.0, 0.0, 0.0};
      for (int i = 0; i < nDim; ++i) gridVel[i] = 0.3 * u(gen);
      const su2double* gv = (trial % 2) ? gridVel : nullptr;

      ale::State Gnew = FarFieldGhost(nDim, B, Inf, n, gv), Gold;
      OldFarField(nDim, B, Inf, n, gv, Gold);
      INFO("far field nDim " << nDim << " trial " << trial);
      CHECK(StateDiff(nDim, Gnew, Gold) < 1e-13);

      const InletCase c = RandomInlet(gen, nDim, B, n, trial % 4);
      const ale::State Inew = InletGhost(nDim, B, c, n);
      ale::State Iold;
      OldInlet(nDim, c.massFlow, B, c.dataT, c.dataP, c.dir, c.useNormal, n, c.refT, c.refP, Iold);
      INFO("inlet variant " << trial % 4);
      CHECK(StateDiff(nDim, Inew, Iold) < 1e-13);

      ale::State Bout = B;
      if (trial % 3 == 0) for (int i = 0; i < nDim; ++i) Bout.vel[i] *= 5.0;  /*--- supersonic exits ---*/
      const su2double pExit = B.p * exp(0.5 * u(gen));
      const ale::State Onew = OutletGhost(nDim, Bout, pExit, n);
      ale::State Oold;
      OldOutlet(nDim, Bout, pExit, n, Oold);
      CHECK(StateDiff(nDim, Onew, Oold) < 1e-13);
    }
  }
}

TEST_CASE("BC_ENTROPY_P1 viscous: inlet outlet and far field points satisfy the Tadmor inequality of Lemma B7", "[P1Flux]") {
  /*--- At a face point with the projected state u and the ghost g of each kind: (w_g - w).F* <= (psi_g - psi).N with
   * psi = rho u, i.e. psi.N - w.F* <= psi_g.N - w_g.F* (Lemma B7), for F* = F_IR - lam/2 |N| (U_g - U). Inadmissible
   * ghosts are what the code refuses; for physical data they do not occur here. ---*/
  std::mt19937 gen(6061);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    int admissible = 0, total = 0;
    for (int trial = 0; trial < 600; ++trial) {
      su2double n[3], N[3] = {0.0, 0.0, 0.0};
      RandomUnitNormal(gen, nDim, n);
      const su2double area = exp(u(gen));
      for (int i = 0; i < nDim; ++i) N[i] = area * n[i];
      const ale::State S = RandomAleState(gen, nDim);
      ale::State G;
      const int kind = trial % 3;
      if (kind == 0) G = FarFieldGhost(nDim, S, RandomAleState(gen, nDim), n, nullptr);
      if (kind == 1) G = InletGhost(nDim, S, RandomInlet(gen, nDim, S, n, trial % 4), n);
      if (kind == 2) G = OutletGhost(nDim, S, S.p * exp(0.5 * u(gen)), n);
      ++total;
      if (!pbg::Admissible(G.rho, G.p)) continue;
      ++admissible;

      su2double Fstar[5], w[5], wg[5];
      TadmorPointFlux(nDim, S, G, N, Fstar);
      ale::EntropyVariables(nDim, kGamma, S, w);
      ale::EntropyVariables(nDim, kGamma, G, wg);
      su2double lhs = 0.0, psiN = 0.0, psiGN = 0.0, scale = 0.0;
      for (int v = 0; v < nDim + 2; ++v) {
        lhs += (wg[v] - w[v]) * Fstar[v];
        scale += fabs(wg[v] * Fstar[v]) + fabs(w[v] * Fstar[v]);
      }
      for (int i = 0; i < nDim; ++i) {
        psiN += S.rho * S.vel[i] * N[i];
        psiGN += G.rho * G.vel[i] * N[i];
      }
      scale += fabs(psiN) + fabs(psiGN);
      INFO("nDim " << nDim << " kind " << kind << " trial " << trial);
      CHECK(lhs <= (psiGN - psiN) + 1e-12 * scale);

      su2double wF = 0.0, wgF = 0.0;
      for (int v = 0; v < nDim + 2; ++v) {
        wF += w[v] * Fstar[v];
        wgF += wg[v] * Fstar[v];
      }
      CHECK(psiN - wF <= psiGN - wgF + 1e-12 * scale);
    }
    INFO("nDim " << nDim);
    CHECK(admissible >= 0.95 * total);
  }
}

TEST_CASE("BC_ENTROPY_P1 viscous: symmetry SAT entropy sign, normal force only, corner with a wall, Jacobian", "[P1Flux]") {
  /*--- Theorem S1 (P1_NOSLIP.md, 11.3): with P_s = nu nu^T on the momentum rows and g = 0, sum_a w_a.(R_a + b_a) >= 0 on
   * one element (m_T = 1), and with a wall face and a symmetry face on the same element (m_T = 2, 11.4). The SAT has no
   * mass and energy total and its momentum total is along nu. NoSlipWallProduction is -sum_c w_c.b_c. Picard Jacobian
   * against central differences. ---*/
  std::mt19937 gen(7377);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    const unsigned short faceSym[3] = {1, 2, 3};   /*--- face opposite node 0 ---*/
    const unsigned short faceWall[3] = {0, 2, 3};  /*--- face opposite node 1 ---*/
    for (int trial = 0; trial < 200; ++trial) {
      const su2double sipg = (trial % 4 < 2) ? 1.0 : 0.0;
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 3) ? 1.0 : 1e-3, x, state);
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      su2double Ns[3] = {0.0, 0.0, 0.0}, Nw[3] = {0.0, 0.0, 0.0};
      pve::WallFaceNormal(nDim, x, 0, faceSym, Ns);
      pve::WallFaceNormal(nDim, x, 1, faceWall, Nw);
      su2double area = 0.0, nu[3] = {0.0, 0.0, 0.0};
      for (int i = 0; i < nDim; ++i) area += Ns[i] * Ns[i];
      area = sqrt(area);
      for (int i = 0; i < nDim; ++i) nu[i] = Ns[i] / area;

      su2double res[4][5], sym[4][5], sym2[4][5], wall2[4][5];
      E.Residual(res);
      pve::NoSlipWall(E, nDim, faceSym, Ns, false, 1.0, 1, sipg, 2.5, sym, nullptr, nullptr, nullptr, nullptr, nullptr,
                      true);
      pve::NoSlipWall(E, nDim, faceSym, Ns, false, 1.0, 2, sipg, 2.5, sym2, nullptr, nullptr, nullptr, nullptr, nullptr,
                      true);
      pve::NoSlipWall(E, nDim, faceWall, Nw, false, 1.0, 2, sipg, 2.5, wall2);

      su2double rate = 0.0, rate2 = 0.0, scale = 0.0, wSym = 0.0, total[5] = {0.0}, totScale = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        su2double w[5];
        FullEntropyVariables(nDim, state[a], w);
        for (int v = 0; v < nVar; ++v) {
          rate += w[v] * (res[a][v] + sym[a][v]);
          rate2 += w[v] * (res[a][v] + sym2[a][v] + wall2[a][v]);
          scale += fabs(w[v] * res[a][v]) + fabs(w[v] * sym[a][v]) + fabs(w[v] * sym2[a][v]) + fabs(w[v] * wall2[a][v]);
          wSym += w[v] * sym[a][v];
          total[v] += sym[a][v];
          totScale = std::max(totScale, fabs(sym[a][v]));
        }
      }
      INFO("nDim " << nDim << " trial " << trial);
      CHECK(rate >= -1e-12 * scale);
      CHECK(rate2 >= -1e-12 * scale);
      CHECK(fabs(pve::NoSlipWallProduction(E, nDim, faceSym, Ns, false, 1.0, 1, sipg, 2.5, nullptr, nullptr, true) + wSym)
            <= 1e-12 * scale);

      /*--- Totals: no mass, no energy, momentum along nu. ---*/
      CHECK(fabs(total[0]) <= 1e-12 * totScale);
      CHECK(fabs(total[nDim + 1]) <= 1e-12 * totScale);
      su2double tn = 0.0;
      for (int i = 0; i < nDim; ++i) tn += total[i + 1] * nu[i];
      for (int i = 0; i < nDim; ++i) CHECK(fabs(total[i + 1] - tn * nu[i]) <= 1e-12 * totScale);

      /*--- Picard Jacobian. ---*/
      su2double dwdu[4][5][5], jac[4][4][5][5], jacMax = 0.0, jacErr = 0.0;
      for (int a = 0; a < nNodes; ++a) pve::EntropyVariableJacobian(nDim, kGamma, state[a], dwdu[a]);
      pve::NoSlipWall(E, nDim, faceSym, Ns, false, 1.0, 1, sipg, 2.5, sym, dwdu, jac, nullptr, nullptr, nullptr, true);
      for (int b = 0; b < nNodes; ++b) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          pve::NodeState plus[4], minus[4];
          for (int a = 0; a < nNodes; ++a) plus[a] = minus[a] = state[a];
          Perturb(nDim, plus[b], j, h);
          Perturb(nDim, minus[b], j, -h);
          su2double rp[4][5], rm[4][5];
          pve::NoSlipWall(FrozenElement(E, plus), nDim, faceSym, Ns, false, 1.0, 1, sipg, 2.5, rp, nullptr, nullptr, nullptr,
                          nullptr, nullptr, true);
          pve::NoSlipWall(FrozenElement(E, minus), nDim, faceSym, Ns, false, 1.0, 1, sipg, 2.5, rm, nullptr, nullptr, nullptr,
                          nullptr, nullptr, true);
          for (int a = 0; a < nNodes; ++a) {
            for (int v = 0; v < nVar; ++v) {
              jacErr = std::max(jacErr, fabs((rp[a][v] - rm[a][v]) / (2 * h) - jac[a][b][v][j]));
              jacMax = std::max(jacMax, fabs(jac[a][b][v][j]));
            }
          }
        }
      }
      CHECK(jacErr <= 1e-6 * jacMax);
    }
  }
}

TEST_CASE("BC_ENTROPY_P1 viscous: free stream preservation of the ghosts and the symmetry SAT", "[P1Flux]") {
  /*--- A uniform state with consistent marker data is its own ghost: far field with the state as free stream, outlet
   * with p_e = p (subsonic) or any p_e (supersonic), inlet with the total conditions or the mass flow of the state.
   * With F* = F(u).N closure C keeps the free stream (Thm B9 iii). A uniform flow tangent to a symmetry face gives a
   * zero SAT (no gradient, u.n = 0). ---*/
  std::mt19937 gen(8181);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    for (int trial = 0; trial < 200; ++trial) {
      su2double n[3];
      RandomUnitNormal(gen, nDim, n);
      ale::State S = RandomAleState(gen, nDim);
      const su2double c = sqrt(kGamma * S.p / S.rho);
      INFO("nDim " << nDim << " trial " << trial);

      /*--- Far field, any Mach number. ---*/
      ale::State Sfast = S;
      if (trial % 4 == 0) for (int i = 0; i < nDim; ++i) Sfast.vel[i] *= 4.0;
      CHECK(StateDiff(nDim, FarFieldGhost(nDim, Sfast, Sfast, n, nullptr), Sfast) < 1e-12);

      /*--- Outlet: subsonic with p_e = p, supersonic with any p_e. ---*/
      su2double vel2 = 0.0;
      for (int i = 0; i < nDim; ++i) vel2 += S.vel[i] * S.vel[i];
      if (vel2 < c * c) CHECK(StateDiff(nDim, OutletGhost(nDim, S, S.p, n), S) < 1e-12);
      ale::State Ssup = S;
      const su2double factor = 1.5 * c / sqrt(vel2 + 1e-30);
      for (int i = 0; i < nDim; ++i) Ssup.vel[i] *= factor;
      CHECK(StateDiff(nDim, OutletGhost(nDim, Ssup, 0.3 * S.p, n), Ssup) < 1e-12);

      /*--- Inlet: subsonic inflow (v.n < 0) along the flow direction of the state. ---*/
      ale::State Sin = S;
      su2double vn = 0.0;
      for (int i = 0; i < nDim; ++i) vn += Sin.vel[i] * n[i];
      for (int i = 0; i < nDim; ++i) Sin.vel[i] -= (vn + 0.3 * c) * n[i];
      su2double v2 = 0.0;
      for (int i = 0; i < nDim; ++i) v2 += Sin.vel[i] * Sin.vel[i];
      if (v2 >= 0.81 * c * c) {
        for (int i = 0; i < nDim; ++i) Sin.vel[i] *= 0.9 * c / sqrt(v2);
        v2 = 0.81 * c * c;
      }
      InletCase total, mass;
      const su2double T = Sin.p / (kGas * Sin.rho), mach2 = v2 / (c * c);
      total.dataT = T * (1.0 + 0.5 * (kGamma - 1.0) * mach2);
      total.dataP = Sin.p * pow(total.dataT / T, kGamma / (kGamma - 1.0));
      mass.massFlow = true;
      mass.dataT = Sin.rho;
      mass.dataP = sqrt(v2);
      for (int i = 0; i < nDim; ++i) total.dir[i] = mass.dir[i] = Sin.vel[i];
      CHECK(StateDiff(nDim, InletGhost(nDim, Sin, total, n), Sin) < 1e-10);
      CHECK(StateDiff(nDim, InletGhost(nDim, Sin, mass, n), Sin) < 1e-10);

      /*--- Symmetry SAT of a uniform flow along the face. ---*/
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, 1.0, x, state);
      const unsigned short faceSym[3] = {1, 2, 3};
      su2double Ns[3] = {0.0, 0.0, 0.0}, area = 0.0;
      pve::WallFaceNormal(nDim, x, 0, faceSym, Ns);
      for (int i = 0; i < nDim; ++i) area += Ns[i] * Ns[i];
      area = sqrt(area);
      su2double tangent[3] = {0.0, 0.0, 0.0}, tn = 0.0;
      for (int i = 0; i < nDim; ++i) tangent[i] = S.vel[i];
      for (int i = 0; i < nDim; ++i) tn += tangent[i] * Ns[i] / area;
      for (int i = 0; i < nDim; ++i) tangent[i] -= tn * Ns[i] / area;
      for (int a = 0; a <= nDim; ++a) {
        state[a].rho = S.rho;
        state[a].p = S.p;
        for (int i = 0; i < 3; ++i) state[a].vel[i] = (i < nDim) ? tangent[i] : 0.0;
      }
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      su2double res[4][5], sym[4][5], scale = S.p * area;
      E.Residual(res);
      pve::NoSlipWall(E, nDim, faceSym, Ns, false, 1.0, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY, sym, nullptr, nullptr,
                      nullptr, nullptr, nullptr, true);
      for (int a = 0; a <= nDim; ++a)
        for (int v = 0; v < nDim + 2; ++v) CHECK(fabs(res[a][v] + sym[a][v]) <= 1e-12 * scale);
    }
  }
}

namespace {

/*--- VISC_P1_JACOBIAN: Sutherland viscosity and constant Prandtl conductivity (non-dimensional), mu_t frozen (SA). ---*/
constexpr double kMuRef = 0.8, kTRef = 1.2, kSuth = 0.38, kPrLam = 0.72, kPrTurb = 0.9;

pve::TransportLaw SutherlandLaw() {
  pve::TransportLaw law;
  law.sutherland = true;
  law.sutherlandS = kSuth;
  law.constantPrandtl = true;
  law.prandtlLam = kPrLam;
  return law;
}

/*--- mu and kappa of a node recomputed from its temperature (as CNSVariable and GatherNode, mu_t given), and the
 * temperature derivatives of the code (TransportDerivatives). ---*/
void RecomputeTransport(pve::NodeState& S, const su2double& muTurb) {
  const su2double T = S.p / (S.rho * kGas), cp = kGamma * kGas / (kGamma - 1.0);
  const su2double muLam = kMuRef * pow(T / kTRef, 1.5) * (kTRef + kSuth) / (T + kSuth);
  S.mu = muLam + muTurb;
  S.kappa = cp * muLam / kPrLam + cp * muTurb / kPrTurb;
  pve::TransportDerivatives(muLam, cp, kGas, SutherlandLaw(), S);
}

/*--- Squared Frobenius norms per block type of a finite-difference Jacobian and of its part missing from an analytic
 * one, summed over the draws, and the largest relative missing part of one draw. ---*/
struct BlockNorms {
  su2double fd[3] = {0.0, 0.0, 0.0}, missing[3] = {0.0, 0.0, 0.0}, worst[3] = {0.0, 0.0, 0.0};
  su2double drawFd[3] = {0.0, 0.0, 0.0}, drawMissing[3] = {0.0, 0.0, 0.0};
  void Add(int type, const su2double& exact, const su2double& approx) {
    drawFd[type] += exact * exact;
    drawMissing[type] += (exact - approx) * (exact - approx);
  }
  void EndDraw() {
    for (int t = 0; t < 3; ++t) {
      fd[t] += drawFd[t];
      missing[t] += drawMissing[t];
      if (drawFd[t] > 0.0) worst[t] = std::max(worst[t], su2double(sqrt(drawMissing[t] / drawFd[t])));
      drawFd[t] = drawMissing[t] = 0.0;
    }
  }
  su2double Relative(int t) const { return (fd[t] > 0.0) ? su2double(sqrt(missing[t] / fd[t])) : su2double(0.0); }
  su2double Total() const {
    const su2double f = fd[0] + fd[1] + fd[2], m = missing[0] + missing[1] + missing[2];
    return (f > 0.0) ? su2double(sqrt(m / f)) : su2double(0.0);
  }
};

/*--- Report ||J_fd - J||/||J_fd|| per block type (INFO, and WARN on the master rank so that it is always printed). ---*/
void ReportMissing(const std::string& what, const BlockNorms& norms, const std::vector<std::string>& names) {
  std::ostringstream msg;
  msg.precision(3);
  msg << "VISC_P1_JACOBIAN " << what << ", ||J_fd - J||/||J_fd|| per block type:";
  for (size_t t = 0; t < names.size(); ++t)
    msg << " " << names[t] << " " << norms.Relative(static_cast<int>(t)) << " (largest draw " << norms.worst[t] << ");";
  msg << " all blocks " << norms.Total();
  INFO(msg.str());
  CHECK(std::isfinite(SU2_TYPE::GetValue(norms.Total())));
  if (SU2_MPI::GetRank() == MASTER_NODE) {
    WARN(msg.str());
  }
}

}  // namespace

TEST_CASE("VISC_P1_JACOBIAN: simplex element and weak wall Jacobians against finite differences with recomputed mu and kappa", "[P1Flux]") {
  /*--- The finite differences recompute every coefficient from the state: the frozen state theta*, v* and mu(T),
   * kappa(T) (Sutherland, constant Prandtl), mu_t frozen. The Picard Jacobian (K frozen) must match the differences
   * of the frozen-K residual; FULL (Picard + dK/du) must match the full differences. The missing part of Picard is
   * reported per block type. ---*/
  std::mt19937 gen(97531);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const unsigned short faceNodes[3] = {1, 2, 3};
  const std::vector<std::string> wallNames = {"adiabatic wall", "isothermal wall", "symmetry SAT"};
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1, nVar = nDim + 2;
    BlockNorms elemNorms, wallNorms[3];
    for (int trial = 0; trial < 120; ++trial) {
      const double stretch = (trial % 2) ? 1.0 : 1e-3;
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, stretch, x, state);
      su2double muTurb[4] = {0.0, 0.0, 0.0, 0.0};
      for (int a = 0; a < nNodes; ++a) {
        if (trial % 3 != 0) muTurb[a] = exp(3.0 * u(gen));
        RecomputeTransport(state[a], muTurb[a]);
      }

      /*--- 3D: moved test vectors on every fourth element (theta_v frozen). ---*/
      const bool moved = (nDim == 3) && (trial % 4 == 3);
      su2double Y[9] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      if (moved) {
        for (auto& y : Y) y = 0.3 * E.size * u(gen);
        E.SetMovedTest(Y, 0.6);
      }
      auto recomputed = [&](const pve::NodeState* S) {
        pve::NodeState R[4];
        for (int a = 0; a < nNodes; ++a) {
          R[a] = S[a];
          RecomputeTransport(R[a], muTurb[a]);
        }
        pve::Element F;
        F.Set(nDim, x, R, kGas);
        if (moved) F.SetMovedTest(Y, 0.6);
        return F;
      };

      /*--- Wall face opposite node 0: adiabatic, isothermal or symmetry plane, SIPG or IIPG. ---*/
      const int kind = (trial / 2) % 3;
      const bool isothermal = (kind == 1), symmetry = (kind == 2);
      const su2double sipg = (trial % 4 < 2) ? 1.0 : 0.0, wallTheta = 1.0 / (kGas * exp(u(gen)));
      su2double N[3] = {0.0, 0.0, 0.0};
      pve::WallFaceNormal(nDim, x, 0, faceNodes, N);
      auto wall = [&](const pve::Element& F, su2double res[][5]) {
        pve::NoSlipWall(F, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, pve::NOSLIP_PENALTY, res, nullptr, nullptr,
                        nullptr, nullptr, nullptr, symmetry);
      };

      /*--- Analytic Jacobians: Picard and FULL. ---*/
      su2double dwdu[4][5][5], elemP[4][4][5][5], elemF[4][4][5][5], wallP[4][4][5][5], wallF[4][4][5][5], res[4][5];
      for (int a = 0; a < nNodes; ++a) pve::EntropyVariableJacobian(nDim, kGamma, state[a], dwdu[a]);
      E.Jacobian(dwdu, elemP);
      pve::NoSlipWall(E, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg, pve::NOSLIP_PENALTY, res, dwdu, wallP,
                      nullptr, nullptr, nullptr, symmetry);
      for (int a = 0; a < nNodes; ++a)
        for (int b = 0; b < nNodes; ++b)
          for (int v = 0; v < nVar; ++v)
            for (int j = 0; j < nVar; ++j) {
              elemF[a][b][v][j] = elemP[a][b][v][j];
              wallF[a][b][v][j] = wallP[a][b][v][j];
            }
      E.AddStateJacobian(state, dwdu, elemF);
      pve::NoSlipWallStateJacobian(E, state, dwdu, nDim, faceNodes, N, isothermal, wallTheta, 1, sipg,
                                   pve::NOSLIP_PENALTY, wallF, nullptr, nullptr, symmetry);

      su2double errP = 0.0, maxP = 0.0, errF = 0.0, maxF = 0.0, wErrP = 0.0, wMaxP = 0.0, wErrF = 0.0, wMaxF = 0.0;
      for (int b = 0; b < nNodes; ++b) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          pve::NodeState plus[4], minus[4];
          for (int a = 0; a < nNodes; ++a) plus[a] = minus[a] = state[a];
          Perturb(nDim, plus[b], j, h);
          Perturb(nDim, minus[b], j, -h);

          /*--- K frozen: the Picard part. ---*/
          su2double rp[4][5], rm[4][5], wp[4][5], wm[4][5];
          const auto frozenPlus = FrozenElement(E, plus), frozenMinus = FrozenElement(E, minus);
          frozenPlus.Residual(rp);
          frozenMinus.Residual(rm);
          wall(frozenPlus, wp);
          wall(frozenMinus, wm);
          for (int a = 0; a < nNodes; ++a) {
            for (int v = 0; v < nVar; ++v) {
              errP = std::max(errP, su2double(fabs((rp[a][v] - rm[a][v]) / (2 * h) - elemP[a][b][v][j])));
              maxP = std::max(maxP, su2double(fabs(elemP[a][b][v][j])));
              wErrP = std::max(wErrP, su2double(fabs((wp[a][v] - wm[a][v]) / (2 * h) - wallP[a][b][v][j])));
              wMaxP = std::max(wMaxP, su2double(fabs(wallP[a][b][v][j])));
            }
          }

          /*--- Coefficients recomputed from the state: the exact Jacobian. ---*/
          const auto fullPlus = recomputed(plus), fullMinus = recomputed(minus);
          fullPlus.Residual(rp);
          fullMinus.Residual(rm);
          wall(fullPlus, wp);
          wall(fullMinus, wm);
          for (int a = 0; a < nNodes; ++a) {
            const int type = (a == b) ? 0 : 1;
            for (int v = 0; v < nVar; ++v) {
              const su2double fdElem = (rp[a][v] - rm[a][v]) / (2 * h), fdWall = (wp[a][v] - wm[a][v]) / (2 * h);
              errF = std::max(errF, su2double(fabs(fdElem - elemF[a][b][v][j])));
              maxF = std::max(maxF, su2double(fabs(elemF[a][b][v][j])));
              wErrF = std::max(wErrF, su2double(fabs(fdWall - wallF[a][b][v][j])));
              wMaxF = std::max(wMaxF, su2double(fabs(wallF[a][b][v][j])));
              elemNorms.Add(type, fdElem, elemP[a][b][v][j]);
              wallNorms[kind].Add(type, fdWall, wallP[a][b][v][j]);
            }
          }
        }
      }
      elemNorms.EndDraw();
      wallNorms[kind].EndDraw();
      INFO("nDim " << nDim << ", trial " << trial << ", wall kind " << kind << ", moved " << moved);
      CHECK(errP <= 1e-6 * maxP);
      CHECK(wErrP <= 1e-6 * wMaxP);
      CHECK(errF <= 1e-6 * maxF);
      CHECK(wErrF <= 1e-6 * wMaxF);
    }
    const std::vector<std::string> names = {"diagonal", "edge"};
    ReportMissing(std::to_string(nDim) + "D simplex element, Picard", elemNorms, names);
    for (int kind = 0; kind < 3; ++kind)
      ReportMissing(std::to_string(nDim) + "D " + wallNames[kind] + ", Picard", wallNorms[kind], names);
  }
}

TEST_CASE("VISC_P1_ENTROPY: mixed-cell Picard blocks match summed sub-simplex Jacobians", "[P1Flux]") {
  std::mt19937 gen(50893);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_picard_cell_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, 3, 0.0, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
    for (const int vtk : MixedTypes) {
      if ((vtk == QUADRILATERAL) != (nDim == 2)) continue;
      const auto cell = MakeCell(vtk);
      const auto nCell = cell->GetnNodes();
      const auto& splits = geometry.SetMixedSimplices(cell.get());
      for (int trial = 0; trial < 12; ++trial) {
        const bool sparse = (trial % 2 == 0);
        CAPTURE(vtk, trial);
        const auto x = CellCoords(gen, vtk, 0.12, (trial % 4 < 2) ? 1e-2 : 1.0);
        pve::PointState points[N_POINTS_MAXIMUM];
        for (unsigned short b = 0; b < nCell; ++b) {
          auto& S = points[b].node;
          S.rho = exp(u(gen));
          S.p = S.rho * kGas * exp(u(gen));
          S.k = (trial % 3) ? 0.25 * (1.0 + u(gen)) : 0.0;
          for (int i = 0; i < nDim; ++i) S.vel[i] = 1.5 * u(gen);
          RecomputeTransport(S, exp(u(gen)));
          pve::EntropyVariableJacobian(nDim, kGamma, S, points[b].dwdu);
        }
        const auto hasBlock = [&](unsigned short a, unsigned short b) {
          if (!sparse) return true;
          if (a == 0) return false;  // Simulate an unowned row with an available halo state.
          if (a == b) return true;
          for (unsigned short k = 0; k < cell->GetnNeighbor_Nodes(a); ++k)
            if (cell->GetNeighbor_Nodes(a, k) == b) return true;
          return false;
        };
        pve::MixedPicardBlocks actual;
        su2double ref[N_POINTS_MAXIMUM][N_POINTS_MAXIMUM][5][5] = {};
        for (const auto& entry : splits) {
          const su2double* coord[4];
          pve::NodeState state[4];
          const pve::EntropyJacobianRow* dwdu[4];
          for (int a = 0; a <= nDim; ++a) {
            const auto node = entry.nodes[a];
            coord[a] = x[node].data();
            state[a] = points[node].node;
            dwdu[a] = points[node].dwdu;
          }
          pve::Element simplex;
          REQUIRE(simplex.Set(nDim, coord, state, kGas) > 0.0);
          actual.Accumulate(simplex, entry.nodes.data(), entry.weight, hasBlock);
          su2double jac[4][4][5][5];
          simplex.PicardJacobian(dwdu, jac);
          for (int a = 0; a <= nDim; ++a)
            for (int b = 0; b <= nDim; ++b)
              for (int i = 0; i < nDim + 2; ++i)
                for (int j = 0; j < nDim + 2; ++j)
                  ref[entry.nodes[a]][entry.nodes[b]][i][j] += entry.weight * jac[a][b][i][j];
        }
        for (unsigned short a = 0; a < nCell; ++a) {
          for (unsigned short b = 0; b < nCell; ++b) {
            if (!hasBlock(a, b)) {
              CHECK_FALSE(actual.used[a][b]);
              continue;
            }
            su2double J[5][5] = {};
            if (actual.used[a][b]) pve::MultiplyPicardBlock(nDim + 2, actual.blocks[a][b], points[b].dwdu, J);
            CheckPicardBlock(nDim + 2, ref[a][b], J);
          }
        }
      }
    }
  }
}

TEST_CASE("VISC_P1_JACOBIAN: split averages of prisms and hexahedra and the dropped non-edge blocks", "[P1Flux]") {
  /*--- One cell, V-A on the sub-simplices of its split average with weights omega_t (CNSSolver::MixedViscousResidual).
   * The cell Jacobian has blocks between nodes that are not edges of the cell (face and body diagonals); they are not
   * in the edge sparsity pattern of the matrix, so the solver drops them with Picard and with FULL. Reported: the part
   * of the full finite-difference Jacobian missing from the assembled Picard and FULL Jacobians, per block type. ---*/
  std::mt19937 gen(24680);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const int nDim = 3, nVar = 5;
  const std::string mesh = "p1_visc_jacobian_mixed_3d.su2";
  WriteMixedMesh(mesh, nDim, 3, 0.0, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
  const std::vector<std::string> names = {"diagonal", "edge", "non-edge"};

  for (const int vtk : {PRISM, HEXAHEDRON}) {
    const auto cell = MakeCell(vtk);
    const auto& list = geometry.SetMixedSimplices(cell.get());
    const int nCell = cell->GetnNodes();
    INFO("VTK type " << vtk);

    /*--- 0 diagonal, 1 edge of the cell, 2 any other pair (not in the sparsity pattern). ---*/
    auto blockType = [&](int i, int k) {
      if (i == k) return 0;
      for (unsigned short n = 0; n < cell->GetnNeighbor_Nodes(i); ++n)
        if (cell->GetNeighbor_Nodes(i, n) == k) return 1;
      return 2;
    };
    auto at = [&](int i, int k, int v, int j) { return ((i * nCell + k) * nVar + v) * nVar + j; };

    BlockNorms picardNorms, fullNorms;
    for (int draw = 0; draw < 12; ++draw) {
      const auto x = CellCoords(gen, vtk, 0.12, (draw % 2) ? 1e-2 : 1.0);
      std::vector<pve::NodeState> state(nCell);
      std::vector<su2double> muTurb(nCell, 0.0);
      for (int i = 0; i < nCell; ++i) {
        auto& S = state[i];
        S.rho = exp(u(gen));
        S.p = S.rho * kGas * exp(u(gen));
        for (int d = 0; d < 3; ++d) S.vel[d] = 1.5 * u(gen);
        if (draw % 3 != 0) muTurb[i] = exp(3.0 * u(gen));
        RecomputeTransport(S, muTurb[i]);
      }

      /*--- Sub-simplices at the base state and the omega-weighted Picard and FULL cell Jacobians (all blocks). ---*/
      std::vector<pve::Element> base(list.size());
      std::vector<su2double> JP(nCell * nCell * nVar * nVar, 0.0), JF(nCell * nCell * nVar * nVar, 0.0);
      for (size_t t = 0; t < list.size(); ++t) {
        const su2double* X[4] = {nullptr, nullptr, nullptr, nullptr};
        pve::NodeState sub[4];
        for (int a = 0; a <= nDim; ++a) {
          X[a] = x[list[t].nodes[a]].data();
          sub[a] = state[list[t].nodes[a]];
        }
        REQUIRE(base[t].Set(nDim, X, sub, kGas) > 0.0);
        su2double dwdu[4][5][5], jacP[4][4][5][5], jacF[4][4][5][5];
        for (int a = 0; a <= nDim; ++a) pve::EntropyVariableJacobian(nDim, kGamma, sub[a], dwdu[a]);
        base[t].Jacobian(dwdu, jacP);
        for (int a = 0; a < 4; ++a)
          for (int b = 0; b < 4; ++b)
            for (int v = 0; v < 5; ++v)
              for (int j = 0; j < 5; ++j) jacF[a][b][v][j] = jacP[a][b][v][j];
        base[t].AddStateJacobian(sub, dwdu, jacF);
        for (int a = 0; a <= nDim; ++a)
          for (int b = 0; b <= nDim; ++b)
            for (int v = 0; v < nVar; ++v)
              for (int j = 0; j < nVar; ++j) {
                JP[at(list[t].nodes[a], list[t].nodes[b], v, j)] += list[t].weight * jacP[a][b][v][j];
                JF[at(list[t].nodes[a], list[t].nodes[b], v, j)] += list[t].weight * jacF[a][b][v][j];
              }
      }

      /*--- Cell residual, K of each sub-simplex frozen at the base state or recomputed from the state. ---*/
      auto residual = [&](const std::vector<pve::NodeState>& S, bool recompute) {
        std::vector<std::array<su2double, 5>> R(nCell, {0, 0, 0, 0, 0});
        for (size_t t = 0; t < list.size(); ++t) {
          const su2double* X[4] = {nullptr, nullptr, nullptr, nullptr};
          pve::NodeState sub[4];
          for (int a = 0; a <= nDim; ++a) {
            X[a] = x[list[t].nodes[a]].data();
            sub[a] = S[list[t].nodes[a]];
            if (recompute) RecomputeTransport(sub[a], muTurb[list[t].nodes[a]]);
          }
          pve::Element Et;
          if (recompute) Et.Set(nDim, X, sub, kGas);
          else Et = FrozenElement(base[t], sub);
          su2double r[4][5];
          Et.Residual(r);
          for (int a = 0; a <= nDim; ++a)
            for (int v = 0; v < nVar; ++v) R[list[t].nodes[a]][v] += list[t].weight * r[a][v];
        }
        return R;
      };

      su2double errP = 0.0, maxP = 0.0, errF = 0.0, maxF = 0.0;
      for (int k = 0; k < nCell; ++k) {
        for (int j = 0; j < nVar; ++j) {
          const su2double h = 1e-6;
          auto plus = state, minus = state;
          Perturb(nDim, plus[k], j, h);
          Perturb(nDim, minus[k], j, -h);
          const auto Rp = residual(plus, false), Rm = residual(minus, false);
          const auto Qp = residual(plus, true), Qm = residual(minus, true);
          for (int i = 0; i < nCell; ++i) {
            const int type = blockType(i, k);
            for (int v = 0; v < nVar; ++v) {
              const su2double fdFrozen = (Rp[i][v] - Rm[i][v]) / (2 * h), fdFull = (Qp[i][v] - Qm[i][v]) / (2 * h);
              const su2double picard = JP[at(i, k, v, j)], full = JF[at(i, k, v, j)];
              errP = std::max(errP, su2double(fabs(fdFrozen - picard)));
              maxP = std::max(maxP, su2double(fabs(picard)));
              errF = std::max(errF, su2double(fabs(fdFull - full)));
              maxF = std::max(maxF, su2double(fabs(full)));
              /*--- What the solver assembles: no blocks between non-edge pairs. ---*/
              picardNorms.Add(type, fdFull, (type == 2) ? su2double(0.0) : picard);
              fullNorms.Add(type, fdFull, (type == 2) ? su2double(0.0) : full);
            }
          }
        }
      }
      picardNorms.EndDraw();
      fullNorms.EndDraw();
      INFO("draw " << draw);
      CHECK(errP <= 1e-6 * maxP);
      CHECK(errF <= 1e-6 * maxF);
    }
    const std::string cellName = (vtk == PRISM) ? "prism" : "hexahedron";
    ReportMissing(cellName + " split average, assembled Picard", picardNorms, names);
    ReportMissing(cellName + " split average, assembled FULL (non-edge blocks dropped)", fullNorms, names);
  }
}

/*--- BC_ENTROPY_P1 Jacobian (P1_BOUNDARY.md, 11): EsFaceJacobian of closure C against central differences of
 * EsFaceResidual in the conservative variables of the face nodes, segments (2D) and triangles (3D). ---*/

namespace {

namespace pbc = P1BoundaryClosure;

/*--- Random admissible state with rho, p in exp(+-2 spread) and |u_i| <= vmax. ---*/
pbc::EsState JacRandomState(std::mt19937& gen, int nDim, double spread, double vmax) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  pbc::EsState S;
  S.rho = exp(2.0 * spread * u(gen));
  S.p = exp(2.0 * spread * u(gen));
  for (int i = 0; i < 3; ++i) S.vel[i] = (i < nDim) ? vmax * u(gen) : 0.0;
  return S;
}

/*--- Face node state near S: relative changes of rho and p, absolute of u, all of size eps. ---*/
pbc::EsState JacPerturb(std::mt19937& gen, int nDim, const pbc::EsState& S, double eps) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  pbc::EsState P = S;
  P.rho = S.rho * exp(eps * u(gen));
  P.p = S.p * exp(eps * u(gen));
  for (int i = 0; i < nDim; ++i) P.vel[i] = S.vel[i] + eps * u(gen);
  return P;
}

pbc::EsState JacStateOf(int nDim, const su2double* U) {
  pbc::EsState S;
  su2double vel2 = 0.0;
  S.rho = U[0];
  for (int i = 0; i < nDim; ++i) {
    S.vel[i] = U[i + 1] / U[0];
    vel2 += S.vel[i] * S.vel[i];
  }
  S.p = (kGamma - 1.0) * (U[nDim + 1] - 0.5 * U[0] * vel2);
  return S;
}

/*--- Random unit normal n, tangent t (t.n = 0) and face area vector N = A n. ---*/
void JacRandomNormal(std::mt19937& gen, int nDim, su2double* n, su2double* t, su2double* N) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  RandomUnitNormal(gen, nDim, n);
  su2double r[3] = {u(gen), u(gen), u(gen)}, rn = 0.0, norm = 0.0;
  if (nDim == 2) r[2] = 0.0;
  for (int i = 0; i < nDim; ++i) rn += r[i] * n[i];
  for (int i = 0; i < 3; ++i) {
    t[i] = (i < nDim) ? r[i] - rn * n[i] : 0.0;
    norm += t[i] * t[i];
  }
  norm = sqrt(norm);
  for (int i = 0; i < nDim; ++i) t[i] /= norm;
  const su2double area = exp(u(gen));
  for (int i = 0; i < 3; ++i) N[i] = (i < nDim) ? area * n[i] : 0.0;
}

/*--- State with density, pressure from JacRandomState and velocity (Mn n + Mt t) c. ---*/
pbc::EsState JacStateWithMach(std::mt19937& gen, int nDim, const su2double* n, const su2double* t, double Mn,
                              double Mt) {
  pbc::EsState S = JacRandomState(gen, nDim, 0.5, 0.0);
  const su2double c = sqrt(kGamma * S.p / S.rho);
  for (int i = 0; i < nDim; ++i) S.vel[i] = (Mn * n[i] + Mt * t[i]) * c;
  return S;
}

/*--- max |J - J_fd| / max |J_fd| over all blocks of one face (nNodes = nDim). ---*/
su2double FaceJacobianError(int nDim, const pbc::EsBoundaryData* data, const su2double* N, const pbc::EsState* states) {
  const int nNodes = nDim, nVar = nDim + 2;
  su2double jac[3][3][pbc::ES_NVAR][pbc::ES_NVAR];
  pbc::EsFaceJacobian(nDim, nNodes, kGamma, data, N, states, jac);
  su2double err = 0.0, ref = 0.0;
  for (int j = 0; j < nNodes; ++j) {
    su2double U[pbc::ES_NVAR] = {0.0};
    pbc::EsConservative(nDim, kGamma, states[j], U);
    for (int c = 0; c < nVar; ++c) {
      const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U[c])));
      su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR];
      for (int v = 0; v < nVar; ++v) Up[v] = Um[v] = U[v];
      Up[c] += h;
      Um[c] -= h;
      pbc::EsState sp[3], sm[3];
      for (int k = 0; k < nNodes; ++k) sp[k] = sm[k] = states[k];
      sp[j] = JacStateOf(nDim, Up);
      sm[j] = JacStateOf(nDim, Um);
      su2double rp[3][pbc::ES_NVAR] = {{0.0}}, rm[3][pbc::ES_NVAR] = {{0.0}};
      pbc::EsFaceResidual(nDim, nNodes, kGamma, data, N, sp, rp);
      pbc::EsFaceResidual(nDim, nNodes, kGamma, data, N, sm, rm);
      for (int i = 0; i < nNodes; ++i) {
        for (int a = 0; a < nVar; ++a) {
          const su2double fd = (rp[i][a] - rm[i][a]) / (2.0 * h);
          err = std::max(err, su2double(fabs(fd - jac[i][j][a][c])));
          ref = std::max(ref, su2double(fabs(fd)));
        }
      }
    }
  }
  return err / ref;
}

/*--- Scalar EsIsmailRoeJacobian against ismailRoeProjJac of EDGE_FORM_EC_EXACT_JACOBIAN. ---*/
template <size_t nDim>
su2double IsmailRoeScalarVersusVectorized(std::mt19937& gen) {
  constexpr size_t nVar = nDim + 2;
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const pbc::EsState L = JacRandomState(gen, nDim, 0.5, 0.8), R = JacRandomState(gen, nDim, 0.5, 0.8);
  su2double n[3] = {0.0, 0.0, 0.0};
  VectorDbl<nDim> normal;
  for (size_t d = 0; d < nDim; ++d) {
    n[d] = u(gen);
    normal(d) = n[d];
  }
  su2double jL[pbc::ES_NVAR][pbc::ES_NVAR], jR[pbc::ES_NVAR][pbc::ES_NVAR];
  pbc::EsIsmailRoeJacobian(nDim, kGamma, L, R, n, jL, jR);
  const auto VL = TeCNOAdjointChecks::Primitives<nDim>(L.rho, L.vel, L.p);
  const auto VR = TeCNOAdjointChecks::Primitives<nDim>(R.rho, R.vel, R.p);
  MatrixDbl<nVar> jac_i, jac_k;
  ismailRoeProjJac(Double(TeCNOAdjointChecks::GAMMA), VL, VR, normal, jac_i, jac_k);
  su2double err = 0.0, ref = 0.0;
  for (size_t a = 0; a < nVar; ++a) {
    for (size_t b = 0; b < nVar; ++b) {
      err = std::max(err, su2double(fabs(jL[a][b] - jac_i(a, b)[0])));
      err = std::max(err, su2double(fabs(jR[a][b] - jac_k(a, b)[0])));
      ref = std::max(ref, su2double(fabs(jac_i(a, b)[0])));
      ref = std::max(ref, su2double(fabs(jac_k(a, b)[0])));
    }
  }
  return err / ref;
}

/*--- JST_P1ES_JACOBIAN_DIAG.md 8.2: the centered kernel's Jacobian of the P1 edge form, inviscidProjJac on n_ik -+ 2E_ik with
 * the factor 0.5 (the call of CCenteredBase::ComputeFlux), equals the derivative of 0.5 (F_i + F_k).n_ik + (F_k - F_i).E_ik
 * with respect to U_i and U_k. Relative error of the worst entry. ---*/
template <size_t nDim>
su2double EdgeFormJacobianError(std::mt19937& gen) {
  constexpr size_t nVar = nDim + 2;
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const pbc::EsState S[2] = {JacRandomState(gen, nDim, 0.5, 0.8), JacRandomState(gen, nDim, 0.5, 0.8)};
  su2double n[3] = {0.0, 0.0, 0.0}, E[3] = {0.0, 0.0, 0.0};
  for (size_t d = 0; d < nDim; ++d) {
    n[d] = u(gen);
    E[d] = 0.5 * u(gen);
  }
  auto flux = [&](const pbc::EsState& s, const su2double* a, su2double* f) {
    su2double un = 0.0, v2 = 0.0;
    for (size_t d = 0; d < nDim; ++d) {
      un += s.vel[d] * a[d];
      v2 += s.vel[d] * s.vel[d];
    }
    const su2double H = kGamma * s.p / ((kGamma - 1.0) * s.rho) + 0.5 * v2;
    f[0] = s.rho * un;
    for (size_t d = 0; d < nDim; ++d) f[d + 1] = s.rho * s.vel[d] * un + s.p * a[d];
    f[nDim + 1] = s.rho * H * un;
  };
  auto edge = [&](const pbc::EsState& si, const pbc::EsState& sk, su2double* out) {
    su2double fi[pbc::ES_NVAR], fk[pbc::ES_NVAR], ei[pbc::ES_NVAR], ek[pbc::ES_NVAR];
    flux(si, n, fi);
    flux(sk, n, fk);
    flux(si, E, ei);
    flux(sk, E, ek);
    for (size_t v = 0; v < nVar; ++v) out[v] = 0.5 * (fi[v] + fk[v]) + ek[v] - ei[v];
  };
  su2double err = 0.0, ref = 0.0;
  for (int side = 0; side < 2; ++side) {
    VectorDbl<nDim> normal;
    for (size_t d = 0; d < nDim; ++d) normal(d) = n[d] + ((side == 0) ? -2.0 : 2.0) * E[d];
    const auto V = TeCNOAdjointChecks::Primitives<nDim>(S[side].rho, S[side].vel, S[side].p);
    const auto U = compressibleConservatives(V);
    const auto jac = inviscidProjJac(Double(kGamma), V.velocity(), U.energy(), normal, Double(0.5));
    su2double U0[pbc::ES_NVAR] = {0.0};
    pbc::EsConservative(nDim, kGamma, S[side], U0);
    for (size_t c = 0; c < nVar; ++c) {
      const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U0[c])));
      su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR];
      for (size_t v = 0; v < nVar; ++v) Up[v] = Um[v] = U0[v];
      Up[c] += h;
      Um[c] -= h;
      pbc::EsState a[2] = {S[0], S[1]}, b[2] = {S[0], S[1]};
      a[side] = JacStateOf(nDim, Up);
      b[side] = JacStateOf(nDim, Um);
      su2double rp[pbc::ES_NVAR], rm[pbc::ES_NVAR];
      edge(a[0], a[1], rp);
      edge(b[0], b[1], rm);
      for (size_t v = 0; v < nVar; ++v) {
        const su2double fd = (rp[v] - rm[v]) / (2.0 * h);
        err = std::max(err, su2double(fabs(fd - jac(v, c)[0])));
        ref = std::max(ref, su2double(fabs(fd)));
      }
    }
  }
  return err / ref;
}

}  // namespace

TEST_CASE("EDGE_FORM_P1 centered Jacobian: form coefficients 0.5 A (n_ik -+ 2E_ik) against finite differences", "[P1Flux]") {
  std::mt19937 gen(9505);
  su2double worst = 0.0;
  for (int trial = 0; trial < 100; ++trial) {
    worst = std::max(worst, EdgeFormJacobianError<2>(gen));
    worst = std::max(worst, EdgeFormJacobianError<3>(gen));
  }
  INFO("worst relative error " << worst);
  CHECK(worst < 1e-6);
}

TEST_CASE("BC_ENTROPY_P1 Jacobian: far field faces in the four characteristic regimes against finite differences", "[P1Flux]") {
  /*--- Free stream normal Mach number -1.6 (supersonic inflow), -0.5 (subsonic inflow), 0.5 (subsonic outflow), 1.6
   * (supersonic outflow), each with a tangential component; face states near a random interior state. ---*/
  std::mt19937 gen(9101);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const double regimes[4] = {-1.6, -0.5, 0.5, 1.6};
  for (int nDim : {2, 3}) {
    for (int regime = 0; regime < 4; ++regime) {
      su2double worst = 0.0;
      for (int trial = 0; trial < 40; ++trial) {
        su2double n[3], t[3], N[3];
        JacRandomNormal(gen, nDim, n, t, N);
        pbc::EsBoundaryData data;
        data.kind = FAR_FIELD;
        data.tag = "farfield";
        data.inf = JacStateWithMach(gen, nDim, n, t, regimes[regime] + 0.1 * u(gen), 0.5 * u(gen));
        const pbc::EsState base = JacRandomState(gen, nDim, 0.5, 0.8);
        const double eps = (trial % 2) ? 0.2 : 0.02;
        pbc::EsState states[3];
        for (int k = 0; k < nDim; ++k) states[k] = JacPerturb(gen, nDim, base, eps);
        worst = std::max(worst, FaceJacobianError(nDim, &data, N, states));
      }
      INFO("nDim " << nDim << " regime " << regimes[regime] << " worst relative error " << worst);
      CHECK(worst < 1e-6);
    }
  }
}

/*--- BC_ENTROPY_P1_FARFIELD_CHARACTERISTIC (CLOSURE_C_FARFIELD_MEDIAN.md, 2): the wave matrices of EsWaveMatrix, the
 * point flux F* = F_IR(u, g; N) - EsCharacteristicDissipation, and the far-field faces of EsFaceResidual and
 * EsFaceJacobian with the option. ---*/

namespace {

/*--- Physical flux F(S).n. ---*/
void CharPhysicalFlux(int nDim, const pbc::EsState& S, const su2double* n, su2double* F) {
  su2double U[pbc::ES_NVAR] = {0.0}, velN = 0.0;
  pbc::EsConservative(nDim, kGamma, S, U);
  for (int i = 0; i < nDim; ++i) velN += S.vel[i] * n[i];
  F[0] = S.rho * velN;
  for (int i = 0; i < nDim; ++i) F[i + 1] = U[i + 1] * velN + S.p * n[i];
  F[nDim + 1] = (U[nDim + 1] + S.p) * velN;
}

/*--- A_n = d(F.n)/dU at S by central differences in the conservative variables. ---*/
void CharFluxJacobianFD(int nDim, const pbc::EsState& S, const su2double* n, su2double (*A)[pbc::ES_NVAR]) {
  const int nVar = nDim + 2;
  su2double U[pbc::ES_NVAR] = {0.0};
  pbc::EsConservative(nDim, kGamma, S, U);
  for (int c = 0; c < nVar; ++c) {
    const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U[c])));
    su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR], Fp[pbc::ES_NVAR], Fm[pbc::ES_NVAR];
    for (int v = 0; v < nVar; ++v) Up[v] = Um[v] = U[v];
    Up[c] += h;
    Um[c] -= h;
    CharPhysicalFlux(nDim, JacStateOf(nDim, Up), n, Fp);
    CharPhysicalFlux(nDim, JacStateOf(nDim, Um), n, Fm);
    for (int a = 0; a < nVar; ++a) A[a][c] = (Fp[a] - Fm[a]) / (2.0 * h);
  }
}

/*--- dw/dU at S (TeCNOAdjoint::EntropyHessian, the Hessian of the entropy of closure C). ---*/
void CharEntropyHessian(int nDim, const pbc::EsState& S, su2double (*W)[pbc::ES_NVAR]) {
  TeCNOAdjoint::Block H;
  TeCNOAdjoint::EntropyHessian(nDim, kGamma, S.rho, S.vel, S.p, H);
  for (int a = 0; a < pbc::ES_NVAR; ++a)
    for (int b = 0; b < pbc::ES_NVAR; ++b) W[a][b] = H.v[a][b];
}

/*--- Point flux of the option: F* = F_IR(S, G; N) - 1/2 |N| K(|lambda|) (w(G) - w(S)), N = area n. ---*/
void CharPointFlux(int nDim, const pbc::EsState& S, const pbc::EsState& G, const su2double* n, su2double area,
                   su2double* Fstar) {
  su2double N[3] = {0.0, 0.0, 0.0}, diss[pbc::ES_NVAR] = {0.0}, K[pbc::ES_NVAR][pbc::ES_NVAR];
  for (int i = 0; i < nDim; ++i) N[i] = area * n[i];
  pbc::EsIsmailRoeFlux(nDim, kGamma, S, G, N, Fstar);
  pbc::EsCharacteristicDissipation(nDim, kGamma, S, G, n, area, diss, K);
  for (int v = 0; v < nDim + 2; ++v) Fstar[v] -= diss[v];
}

/*--- Closure C on one face with the Rusanov far field, written out from the pieces in the order of EsFaceResidual
 * (degree 2 rule, entropy projection, Ismail-Roe coupling, F* = F_IR - lam/2 |N_q| (U(g) - U(u~))). ---*/
void CharRusanovFace(int nDim, const pbc::EsBoundaryData& data, const su2double* faceNormal, const pbc::EsState* states,
                     su2double (*res)[pbc::ES_NVAR]) {
  const int nNodes = nDim, nVar = nDim + 2;
  su2double phi[3][3] = {{0.0}}, weight = 0.0;
  if (nNodes == 2) {
    const su2double g = 0.5 / sqrt(3.0);
    phi[0][0] = 0.5 + g; phi[0][1] = 0.5 - g;
    phi[1][0] = 0.5 - g; phi[1][1] = 0.5 + g;
    weight = 0.5;
  } else {
    for (int q = 0; q < 3; ++q)
      for (int k = 0; k < 3; ++k) phi[q][k] = (q == k) ? 2.0 / 3.0 : 1.0 / 6.0;
    weight = 1.0 / 3.0;
  }
  su2double area = 0.0, unit[3] = {0.0, 0.0, 0.0}, Nq[3] = {0.0, 0.0, 0.0};
  for (int i = 0; i < nDim; ++i) area += faceNormal[i] * faceNormal[i];
  area = sqrt(area);
  for (int i = 0; i < nDim; ++i) {
    unit[i] = faceNormal[i] / area;
    Nq[i] = weight * faceNormal[i];
  }
  su2double w[3][pbc::ES_NVAR] = {{0.0}};
  for (int k = 0; k < nNodes; ++k) pbc::EsEntropyVariables(nDim, kGamma, states[k], w[k]);
  for (int i = 0; i < nNodes; ++i)
    for (int v = 0; v < nVar; ++v) res[i][v] = 0.0;
  for (int q = 0; q < nNodes; ++q) {
    su2double wq[pbc::ES_NVAR] = {0.0};
    for (int k = 0; k < nNodes; ++k)
      for (int v = 0; v < nVar; ++v) wq[v] += phi[q][k] * w[k][v];
    pbc::EsState sq, gq;
    pbc::EsStateFromEntropyVariables(nDim, kGamma, wq, sq);
    su2double G[3][pbc::ES_NVAR] = {{0.0}}, Gbar[pbc::ES_NVAR] = {0.0}, Fstar[pbc::ES_NVAR] = {0.0};
    for (int k = 0; k < nNodes; ++k) {
      pbc::EsIsmailRoeFlux(nDim, kGamma, sq, states[k], Nq, G[k]);
      for (int v = 0; v < nVar; ++v) Gbar[v] += phi[q][k] * G[k][v];
    }
    pbc::EsFarFieldGhost(nDim, kGamma, sq, data.inf, unit, gq);
    pbc::EsIsmailRoeFlux(nDim, kGamma, sq, gq, Nq, Fstar);
    su2double velNq = 0.0, velNg = 0.0;
    for (int i = 0; i < nDim; ++i) {
      velNq += sq.vel[i] * unit[i];
      velNg += gq.vel[i] * unit[i];
    }
    const su2double lam = std::max(su2double(fabs(velNq) + sqrt(kGamma * sq.p / sq.rho)),
                                   su2double(fabs(velNg) + sqrt(kGamma * gq.p / gq.rho)));
    su2double Uq[pbc::ES_NVAR] = {0.0}, Ug[pbc::ES_NVAR] = {0.0};
    pbc::EsConservative(nDim, kGamma, sq, Uq);
    pbc::EsConservative(nDim, kGamma, gq, Ug);
    for (int v = 0; v < nVar; ++v) Fstar[v] -= 0.5 * lam * weight * area * (Ug[v] - Uq[v]);
    for (int i = 0; i < nNodes; ++i)
      for (int v = 0; v < nVar; ++v) res[i][v] += phi[q][i] * (G[i][v] - Gbar[v] + Fstar[v]);
  }
}

}  // namespace

TEST_CASE("BC_ENTROPY_P1_FARFIELD_CHARACTERISTIC: wave matrices are the Barth-scaled eigen-structure of A_n", "[P1Flux]") {
  /*--- With Q_k = K(e_k) (one wave) and W = dw/dU: sum_k Q_k = R R^T = W^-1, Q_k W Q_l = delta_kl Q_k (the Q_k W are
   * the spectral projectors of A_n), K(lambda) W = A_n (central differences of the physical flux), K(|lambda|) is
   * symmetric positive semi-definite. 2D and 3D, subsonic and supersonic normal velocities. ---*/
  std::mt19937 gen(9311);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    su2double errInv = 0.0, errProj = 0.0, errA = 0.0, errSym = 0.0, minQuad = 0.0;
    for (int trial = 0; trial < 200; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState S = JacRandomState(gen, nDim, 0.5, (trial % 2) ? 0.8 : 2.5);
      su2double W[pbc::ES_NVAR][pbc::ES_NVAR], A[pbc::ES_NVAR][pbc::ES_NVAR];
      CharEntropyHessian(nDim, S, W);
      CharFluxJacobianFD(nDim, S, n, A);

      su2double Q[pbc::ES_NWAVE][pbc::ES_NVAR][pbc::ES_NVAR];
      for (int k = 0; k < pbc::ES_NWAVE; ++k) {
        su2double theta[pbc::ES_NWAVE] = {0.0, 0.0, 0.0, 0.0};
        theta[k] = 1.0;
        pbc::EsWaveMatrix(nDim, kGamma, S, n, theta, Q[k]);
      }
      su2double lambda[pbc::ES_NWAVE], absLambda[pbc::ES_NWAVE], ones[pbc::ES_NWAVE] = {1.0, 1.0, 1.0, 1.0};
      pbc::EsWaveSpeeds(nDim, kGamma, S, n, lambda);
      for (int k = 0; k < pbc::ES_NWAVE; ++k) absLambda[k] = fabs(lambda[k]);
      su2double K1[pbc::ES_NVAR][pbc::ES_NVAR], KL[pbc::ES_NVAR][pbc::ES_NVAR], KA[pbc::ES_NVAR][pbc::ES_NVAR];
      pbc::EsWaveMatrix(nDim, kGamma, S, n, ones, K1);
      pbc::EsWaveMatrix(nDim, kGamma, S, n, lambda, KL);
      pbc::EsWaveMatrix(nDim, kGamma, S, n, absLambda, KA);

      su2double K1W[pbc::ES_NVAR][pbc::ES_NVAR], KLW[pbc::ES_NVAR][pbc::ES_NVAR];
      pbc::EsMatMul(nVar, K1, W, K1W);
      pbc::EsMatMul(nVar, KL, W, KLW);
      su2double scaleA = 0.0, scaleK = 0.0;
      for (int a = 0; a < nVar; ++a) {
        for (int b = 0; b < nVar; ++b) {
          scaleA = std::max(scaleA, su2double(fabs(A[a][b])));
          scaleK = std::max(scaleK, su2double(fabs(KA[a][b])));
        }
      }
      for (int a = 0; a < nVar; ++a) {
        for (int b = 0; b < nVar; ++b) {
          errInv = std::max(errInv, su2double(fabs(K1W[a][b] - ((a == b) ? 1.0 : 0.0))));
          errA = std::max(errA, su2double(fabs(KLW[a][b] - A[a][b]) / scaleA));
          errSym = std::max(errSym, su2double(fabs(KA[a][b] - KA[b][a]) / scaleK));
        }
      }

      /*--- Projector identities Q_k W Q_l = delta_kl Q_k. ---*/
      for (int k = 0; k < pbc::ES_NWAVE; ++k) {
        for (int l = 0; l < pbc::ES_NWAVE; ++l) {
          su2double QW[pbc::ES_NVAR][pbc::ES_NVAR], QWQ[pbc::ES_NVAR][pbc::ES_NVAR], scale = 0.0;
          pbc::EsMatMul(nVar, Q[k], W, QW);
          pbc::EsMatMul(nVar, QW, Q[l], QWQ);
          for (int a = 0; a < nVar; ++a)
            for (int b = 0; b < nVar; ++b) scale = std::max(scale, su2double(fabs(Q[k][a][b]) + fabs(Q[l][a][b])));
          for (int a = 0; a < nVar; ++a) {
            for (int b = 0; b < nVar; ++b) {
              const su2double expected = (k == l) ? Q[k][a][b] : 0.0;
              errProj = std::max(errProj, su2double(fabs(QWQ[a][b] - expected) / scale));
            }
          }
        }
      }

      /*--- x^T K(|lambda|) x >= 0 on random x. ---*/
      for (int draw = 0; draw < 10; ++draw) {
        su2double x[pbc::ES_NVAR] = {0.0}, quad = 0.0, norm = 0.0;
        for (int a = 0; a < nVar; ++a) {
          x[a] = u(gen);
          norm += x[a] * x[a];
        }
        for (int a = 0; a < nVar; ++a)
          for (int b = 0; b < nVar; ++b) quad += x[a] * KA[a][b] * x[b];
        minQuad = std::min(minQuad, su2double(quad / (norm * scaleK)));
      }
    }
    INFO("nDim " << nDim << " K(1) W - I " << errInv << " projectors " << errProj << " K(lambda) W - A_n " << errA
                 << " asymmetry " << errSym << " min x^T K x " << minQuad);
    CHECK(errInv < 1e-10);
    CHECK(errProj < 1e-10);
    CHECK(errA < 1e-6);
    CHECK(errSym < 1e-14);
    CHECK(minQuad > -1e-12);
  }
}

TEST_CASE("BC_ENTROPY_P1_FARFIELD_CHARACTERISTIC: the point flux satisfies the Tadmor inequality of Lemma B7", "[P1Flux]") {
  /*--- (w_g - w).F* <= (psi_g - psi).N, psi = rho u, for random admissible pairs (any ghost) and for the far-field ghost
   * of the projected state, 2D and 3D, with strong jumps. Equality up to round-off when g = u. ---*/
  std::mt19937 gen(9322);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (int trial = 0; trial < 600; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      su2double area = 0.0;
      for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
      area = sqrt(area);
      const pbc::EsState S = JacRandomState(gen, nDim, 0.5, 1.5);
      pbc::EsState G;
      if (trial % 2) {
        G = JacRandomState(gen, nDim, 0.5, 1.5);
      } else {
        pbc::EsFarFieldGhost(nDim, kGamma, S, JacRandomState(gen, nDim, 0.3, 1.5), n, G);
        if (!pbg::Admissible(G.rho, G.p)) continue;
      }
      su2double Fstar[pbc::ES_NVAR], w[pbc::ES_NVAR], wg[pbc::ES_NVAR];
      CharPointFlux(nDim, S, G, n, area, Fstar);
      pbc::EsEntropyVariables(nDim, kGamma, S, w);
      pbc::EsEntropyVariables(nDim, kGamma, G, wg);
      su2double lhs = 0.0, psiN = 0.0, psiGN = 0.0, scale = 0.0;
      for (int v = 0; v < nVar; ++v) {
        lhs += (wg[v] - w[v]) * Fstar[v];
        scale += fabs(wg[v] * Fstar[v]) + fabs(w[v] * Fstar[v]);
      }
      for (int i = 0; i < nDim; ++i) {
        psiN += S.rho * S.vel[i] * N[i];
        psiGN += G.rho * G.vel[i] * N[i];
      }
      scale += fabs(psiN) + fabs(psiGN);
      INFO("nDim " << nDim << " trial " << trial);
      CHECK(lhs <= (psiGN - psiN) + 1e-12 * scale);
    }
  }
}

TEST_CASE("BC_ENTROPY_P1_FARFIELD_CHARACTERISTIC: linear limit is the Roe (upwind) flux F(u) + A^-(U_g - U)", "[P1Flux]") {
  /*--- g = u + delta d: F* - [F(u) + A^-(u)(U_g - U)] = O(delta^2), A^- = (A_n - |A_n|)/2 with A_n from central
   * differences and |A_n| = K(|lambda(u)|) W(u) (whose eigen-structure the first test checks). Halving delta divides
   * the defect by about 4. Wave speeds kept away from zero so that |lambda| is smooth. ---*/
  std::mt19937 gen(9333);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    su2double worstRatio = 0.0;
    for (int trial = 0; trial < 100; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      su2double area = 0.0;
      for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
      area = sqrt(area);
      const double machN = (trial % 2 ? 1.0 : -1.0) * (0.3 + 0.4 * (0.5 + 0.5 * u(gen)));
      const pbc::EsState S = JacStateWithMach(gen, nDim, n, t, machN, 0.5 * u(gen));
      su2double dir[pbc::ES_NVAR] = {0.0};
      for (int v = 0; v < nVar; ++v) dir[v] = u(gen);

      su2double W[pbc::ES_NVAR][pbc::ES_NVAR], A[pbc::ES_NVAR][pbc::ES_NVAR], KA[pbc::ES_NVAR][pbc::ES_NVAR];
      su2double absA[pbc::ES_NVAR][pbc::ES_NVAR], lambda[pbc::ES_NWAVE], absLambda[pbc::ES_NWAVE];
      CharEntropyHessian(nDim, S, W);
      CharFluxJacobianFD(nDim, S, n, A);
      pbc::EsWaveSpeeds(nDim, kGamma, S, n, lambda);
      for (int k = 0; k < pbc::ES_NWAVE; ++k) absLambda[k] = fabs(lambda[k]);
      pbc::EsWaveMatrix(nDim, kGamma, S, n, absLambda, KA);
      pbc::EsMatMul(nVar, KA, W, absA);

      su2double U[pbc::ES_NVAR] = {0.0}, F[pbc::ES_NVAR] = {0.0}, defect[2] = {0.0, 0.0};
      pbc::EsConservative(nDim, kGamma, S, U);
      CharPhysicalFlux(nDim, S, n, F);
      for (int level = 0; level < 2; ++level) {
        const su2double delta = (level == 0) ? 1e-3 : 5e-4;
        su2double Ug[pbc::ES_NVAR] = {0.0}, Fstar[pbc::ES_NVAR] = {0.0};
        for (int v = 0; v < nVar; ++v) Ug[v] = U[v] + delta * dir[v] * U[nVar - 1];  /*--- scale of the energy ---*/
        const pbc::EsState G = JacStateOf(nDim, Ug);
        CharPointFlux(nDim, S, G, n, area, Fstar);
        for (int a = 0; a < nVar; ++a) {
          su2double upwind = 0.0;
          for (int b = 0; b < nVar; ++b) upwind += 0.5 * (A[a][b] - absA[a][b]) * (Ug[b] - U[b]);
          defect[level] = std::max(defect[level], su2double(fabs(Fstar[a] - area * (F[a] + upwind))));
        }
      }
      worstRatio = std::max(worstRatio, su2double(defect[1] / defect[0]));
    }
    INFO("nDim " << nDim << " worst defect(delta/2)/defect(delta) " << worstRatio);
    CHECK(worstRatio < 0.3);
  }
}

TEST_CASE("BC_ENTROPY_P1_FARFIELD_CHARACTERISTIC: option off unchanged, other markers ignore it, Jacobian at the free stream", "[P1Flux]") {
  /*--- (i) The option is off by default and the far-field face with it off is the Rusanov closure C written out from
   * its pieces. (ii) Inlet, outlet and Euler-wall faces give the same residual and Jacobian bit for bit with the flag
   * set. (iii) Far-field faces with the flag: free stream gives the physical flux shares (zero dissipation), and the
   * frozen-K Jacobian equals central differences there (the dK term multiplies w(g) - w(u~) = 0), in the four
   * characteristic regimes. ---*/
  std::mt19937 gen(9344);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const double regimes[4] = {-1.6, -0.5, 0.5, 1.6};
  pbc::EsBoundaryData defaults;
  CHECK_FALSE(defaults.characteristicDiss);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim, nVar = nDim + 2;
    su2double worstOff = 0.0, worstFree = 0.0, worstJac = 0.0;
    for (int trial = 0; trial < 80; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState base = JacRandomState(gen, nDim, 0.5, 0.8);
      pbc::EsState states[3];
      for (int k = 0; k < nNodes; ++k) states[k] = JacPerturb(gen, nDim, base, (trial % 2) ? 0.2 : 0.02);

      /*--- (i) far field, option off. ---*/
      pbc::EsBoundaryData far;
      far.kind = FAR_FIELD;
      far.tag = "farfield";
      far.inf = JacStateWithMach(gen, nDim, n, t, regimes[trial % 4] + 0.1 * u(gen), 0.5 * u(gen));
      su2double res[3][pbc::ES_NVAR] = {{0.0}}, ref[3][pbc::ES_NVAR] = {{0.0}};
      pbc::EsFaceResidual(nDim, nNodes, kGamma, &far, N, states, res);
      CharRusanovFace(nDim, far, N, states, ref);
      su2double scale = 0.0, diff = 0.0;
      for (int i = 0; i < nNodes; ++i) {
        for (int v = 0; v < nVar; ++v) {
          scale = std::max(scale, su2double(fabs(ref[i][v])));
          diff = std::max(diff, su2double(fabs(res[i][v] - ref[i][v])));
        }
      }
      worstOff = std::max(worstOff, su2double(diff / scale));

      /*--- (ii) other markers with the flag set: identical residual and Jacobian. ---*/
      pbc::EsBoundaryData other;
      other.tag = "other";
      const unsigned short kinds[2] = {OUTLET_FLOW, EULER_WALL};
      for (unsigned short kind : kinds) {
        other.kind = kind;
        for (int k = 0; k < nNodes; ++k) other.pExit[k] = base.p * exp(0.3 * u(gen));
        su2double resOff[3][pbc::ES_NVAR], resOn[3][pbc::ES_NVAR];
        su2double jacOff[3][3][pbc::ES_NVAR][pbc::ES_NVAR], jacOn[3][3][pbc::ES_NVAR][pbc::ES_NVAR];
        other.characteristicDiss = false;
        pbc::EsFaceResidual(nDim, nNodes, kGamma, &other, N, states, resOff);
        pbc::EsFaceJacobian(nDim, nNodes, kGamma, &other, N, states, jacOff);
        other.characteristicDiss = true;
        pbc::EsFaceResidual(nDim, nNodes, kGamma, &other, N, states, resOn);
        pbc::EsFaceJacobian(nDim, nNodes, kGamma, &other, N, states, jacOn);
        bool same = true;
        for (int i = 0; i < nNodes; ++i) {
          for (int a = 0; a < nVar; ++a) {
            same = same && (resOff[i][a] == resOn[i][a]);
            for (int j = 0; j < nNodes; ++j)
              for (int b = 0; b < nVar; ++b) same = same && (jacOff[i][j][a][b] == jacOn[i][j][a][b]);
          }
        }
        INFO("nDim " << nDim << " kind " << kind << " trial " << trial);
        CHECK(same);
      }

      /*--- (iii) far field with the flag at the free stream: all face states equal to the data. ---*/
      far.characteristicDiss = true;
      pbc::EsState freeStream[3];
      for (int k = 0; k < nNodes; ++k) freeStream[k] = far.inf;
      su2double resFree[3][pbc::ES_NVAR] = {{0.0}}, F[pbc::ES_NVAR] = {0.0}, area = 0.0;
      for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
      area = sqrt(area);
      CharPhysicalFlux(nDim, far.inf, n, F);
      pbc::EsFaceResidual(nDim, nNodes, kGamma, &far, N, freeStream, resFree);
      su2double fScale = 0.0, fDiff = 0.0;
      for (int i = 0; i < nNodes; ++i) {
        for (int v = 0; v < nVar; ++v) {
          fScale = std::max(fScale, su2double(fabs(area * F[v] / nDim)));
          fDiff = std::max(fDiff, su2double(fabs(resFree[i][v] - area * F[v] / nDim)));
        }
      }
      worstFree = std::max(worstFree, su2double(fDiff / fScale));
      worstJac = std::max(worstJac, FaceJacobianError(nDim, &far, N, freeStream));
    }
    INFO("nDim " << nDim << " option off vs written-out closure " << worstOff << " free stream " << worstFree
                 << " Jacobian at the free stream " << worstJac);
    CHECK(worstOff < 1e-13);
    CHECK(worstFree < 1e-13);
    CHECK(worstJac < 1e-5);
  }
}

TEST_CASE("BC_ENTROPY_P1 Jacobian: inlet faces with total conditions and mass flow against finite differences", "[P1Flux]") {
  /*--- Subsonic inflow interior states (u.n about -0.4 c), nodal marker data as for the inlet ghost test: total
   * conditions above the static state, or density and velocity magnitude; flow direction or the face normal. ---*/
  std::mt19937 gen(9202);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    for (int variant = 0; variant < 4; ++variant) {
      su2double worst = 0.0;
      for (int trial = 0; trial < 40; ++trial) {
        su2double n[3], t[3], N[3];
        JacRandomNormal(gen, nDim, n, t, N);
        const pbc::EsState base = JacStateWithMach(gen, nDim, n, t, -0.4 + 0.2 * u(gen), 0.3 * u(gen));
        const double eps = (trial % 2) ? 0.2 : 0.02;
        pbc::EsState states[3];
        for (int k = 0; k < nDim; ++k) states[k] = JacPerturb(gen, nDim, base, eps);

        pbc::EsBoundaryData data;
        data.kind = INLET_FLOW;
        data.tag = "inlet";
        data.massFlow = (variant % 2 == 1);
        data.useNormal = (variant >= 2);
        data.gasConst = kGas;
        data.refT = exp(0.3 * u(gen));
        data.refP = exp(0.3 * u(gen));
        const su2double T = base.p / (kGas * base.rho), c = sqrt(kGamma * base.p / base.rho);
        for (int k = 0; k < nDim; ++k) {
          su2double dn = 0.0;
          for (int i = 0; i < nDim; ++i) {
            data.flowDir[k][i] = u(gen) - 1.5 * n[i];
            dn += data.flowDir[k][i] * n[i];
          }
          if (dn > -0.1) for (int i = 0; i < nDim; ++i) data.flowDir[k][i] -= (dn + 0.5) * n[i];
          if (!data.massFlow) {
            data.dataT[k] = data.refT * T * (1.0 + 0.3 * (1.0 + u(gen)));
            data.dataP[k] = data.refP * base.p * exp(0.5 + 0.3 * u(gen));
          } else {
            data.dataT[k] = data.refT * base.rho * exp(0.3 * u(gen));
            data.dataP[k] = data.refP * c * 0.3 * (1.0 + u(gen));
          }
        }
        worst = std::max(worst, FaceJacobianError(nDim, &data, N, states));
      }
      INFO("nDim " << nDim << " mass flow " << (variant % 2) << " normal " << (variant >= 2) << " worst " << worst);
      CHECK(worst < 1e-6);
    }
  }
}

TEST_CASE("P1 SST matched exact Jacobians: inlet k_bc(U) and the d mu/dT part of the element k diffusion, against FD", "[P1Flux]") {
  /*--- (a) k_bc = 3/2 I^2 |v_g|^2 of the nodal inlet ghost (EsInletKineGradient) as a function of the conservative U of
   * the node with k frozen: gradient against central differences, total conditions and mass flow, flow direction or
   * normal. (b) R_a = |T| D grad k . g_a with D the vertex mean of mu(T) + sigma mu_t, Sutherland mu: the state Jacobian
   * of KineDiffusionStateJacobian against central differences in U_b (k, mu_t, F1 frozen), strong rows skipped. ---*/
  std::mt19937 gen(7316);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    su2double worstA = 0.0, worstB = 0.0;
    for (int trial = 0; trial < 40; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState base = JacStateWithMach(gen, nDim, n, t, -0.4 + 0.2 * u(gen), 0.3 * u(gen));
      pbc::EsBoundaryData data;
      data.kind = INLET_FLOW;
      data.tag = "inlet";
      data.massFlow = (trial % 2 == 1);
      data.useNormal = ((trial / 2) % 2 == 1);
      data.gasConst = kGas;
      data.refT = exp(0.3 * u(gen));
      data.refP = exp(0.3 * u(gen));
      const su2double T = base.p / (kGas * base.rho), c = sqrt(kGamma * base.p / base.rho);
      su2double dn = 0.0;
      for (int i = 0; i < nDim; ++i) {
        data.flowDir[0][i] = u(gen) - 1.5 * n[i];
        dn += data.flowDir[0][i] * n[i];
      }
      if (dn > -0.1) for (int i = 0; i < nDim; ++i) data.flowDir[0][i] -= (dn + 0.5) * n[i];
      if (!data.massFlow) {
        data.dataT[0] = data.refT * T * (1.0 + 0.3 * (1.0 + u(gen)));
        data.dataP[0] = data.refP * base.p * exp(0.5 + 0.3 * u(gen));
      } else {
        data.dataT[0] = data.refT * base.rho * exp(0.3 * u(gen));
        data.dataP[0] = data.refP * c * 0.3 * (1.0 + u(gen));
      }
      const su2double kNode = 0.02 * exp(u(gen)), intensity = 0.05 * exp(0.5 * u(gen));
      su2double U[pbc::ES_NVAR] = {0.0};
      pbc::EsConservative(nDim, kGamma, base, U);
      U[nVar - 1] += base.rho * kNode;
      auto kbc = [&](const su2double* Ux, su2double* dk) {
        su2double Uh[pbc::ES_NVAR];
        for (int v = 0; v < nVar; ++v) Uh[v] = Ux[v];
        Uh[nVar - 1] -= Ux[0] * kNode;
        const pbc::EsState S = JacStateOf(nDim, Uh);
        su2double vel2 = 0.0;
        for (int i = 0; i < nDim; ++i) vel2 += S.vel[i] * S.vel[i];
        const su2double h = kGamma * S.p / ((kGamma - 1.0) * S.rho) + 0.5 * vel2;
        return pbc::EsInletKineGradient(nDim, kGamma, data, 0, S, kNode, h, n, intensity, dk);
      };
      su2double dk[pbc::ES_NVAR] = {0.0}, dummy[pbc::ES_NVAR];
      kbc(U, dk);
      su2double err = 0.0, ref = 0.0;
      for (int cIdx = 0; cIdx < nVar; ++cIdx) {
        const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U[cIdx])));
        su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR];
        for (int v = 0; v < nVar; ++v) Up[v] = Um[v] = U[v];
        Up[cIdx] += h;
        Um[cIdx] -= h;
        const su2double fd = (kbc(Up, dummy) - kbc(Um, dummy)) / (2.0 * h);
        err = std::max(err, su2double(fabs(fd - dk[cIdx])));
        ref = std::max(ref, su2double(fabs(fd)));
      }
      /*--- Mass flow: the ghost velocity is data, dk_bc/dU = 0 (absolute check). ---*/
      if (ref > 1e-12) worstA = std::max(worstA, err / ref);
      else CHECK(err <= 1e-12);

      /*--- (b) element k diffusion, Sutherland mu. ---*/
      const int nNodes = nDim + 1;
      su2double xyz[4][3] = {{0.0}};
      for (int a = 1; a < nNodes; ++a) xyz[a][a - 1] = 1.0;
      for (int a = 0; a < nNodes; ++a)
        for (int i = 0; i < nDim; ++i) xyz[a][i] += 0.15 * u(gen);
      const su2double* coord[pve::MAXNODE];
      pve::NodeState S[pve::MAXNODE];
      su2double muT[pve::MAXNODE], F1[pve::MAXNODE];
      for (int a = 0; a < nNodes; ++a) {
        coord[a] = xyz[a];
        const pbc::EsState P = JacRandomState(gen, nDim, 0.3, 0.5);
        S[a].rho = P.rho;
        S[a].p = P.p;
        for (int i = 0; i < 3; ++i) S[a].vel[i] = P.vel[i];
        S[a].k = 0.03 * exp(u(gen));
        muT[a] = 0.5 * exp(u(gen));
        F1[a] = 0.5 * (1.0 + u(gen));
        RecomputeTransport(S[a], muT[a]);
        S[a].mut = muT[a];
      }
      pve::Element simplex;
      REQUIRE(simplex.Set(nDim, coord, S, kGas) != 0.0);
      const bool addRow[4] = {true, (trial % 3) != 0, true, true};
      su2double jac[pve::MAXNODE][pve::MAXNODE][pve::MAXNVAR][pve::MAXNVAR] = {};
      P1SSTMatched::KineDiffusionStateJacobian(nDim, kGamma, kGas, simplex.size, simplex.grad, S, addRow, jac);
      auto energyRows = [&](const pve::NodeState* St, su2double* res) {
        su2double mu[pve::MAXNODE], k[pve::MAXNODE];
        for (int a = 0; a < nNodes; ++a) {
          const su2double Tn = St[a].p / (St[a].rho * kGas);
          mu[a] = kMuRef * pow(Tn / kTRef, 1.5) * (kTRef + kSuth) / (Tn + kSuth);
          k[a] = St[a].k;
        }
        const su2double D = P1SSTMatched::ElementKineDiffusivity(nNodes, mu, muT, F1);
        P1SSTMatched::KineDiffusion(nDim, simplex.size, simplex.grad, k, D, res);
      };
      su2double errB = 0.0, refB = 0.0;
      for (int b = 0; b < nNodes; ++b) {
        pbc::EsState Pb;
        Pb.rho = S[b].rho;
        Pb.p = S[b].p;
        for (int i = 0; i < 3; ++i) Pb.vel[i] = S[b].vel[i];
        su2double Ub[pbc::ES_NVAR] = {0.0};
        pbc::EsConservative(nDim, kGamma, Pb, Ub);
        Ub[nVar - 1] += S[b].rho * S[b].k;
        for (int cIdx = 0; cIdx < nVar; ++cIdx) {
          const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(Ub[cIdx])));
          su2double rp[pve::MAXNODE], rm[pve::MAXNODE];
          for (int sgn : {1, -1}) {
            su2double Ux[pbc::ES_NVAR];
            for (int v = 0; v < nVar; ++v) Ux[v] = Ub[v];
            Ux[cIdx] += sgn * h;
            Ux[nVar - 1] -= Ux[0] * S[b].k;
            const pbc::EsState Q = JacStateOf(nDim, Ux);
            pve::NodeState St[pve::MAXNODE];
            for (int a = 0; a < nNodes; ++a) St[a] = S[a];
            St[b].rho = Q.rho;
            St[b].p = Q.p;
            for (int i = 0; i < 3; ++i) St[b].vel[i] = Q.vel[i];
            energyRows(St, sgn > 0 ? rp : rm);
          }
          for (int a = 0; a < nNodes; ++a) {
            const su2double fd = addRow[a] ? (rp[a] - rm[a]) / (2.0 * h) : 0.0;
            errB = std::max(errB, su2double(fabs(fd - jac[a][b][nVar - 1][cIdx])));
            refB = std::max(refB, su2double(fabs(fd)));
          }
        }
      }
      worstB = std::max(worstB, errB / refB);
    }
    INFO("nDim " << nDim << " inlet k_bc gradient worst " << worstA << " k diffusion state Jacobian worst " << worstB);
    CHECK(worstA < 1e-6);
    CHECK(worstB < 1e-6);
  }
}

TEST_CASE("BC_ENTROPY_P1 Jacobian: outlet faces with subsonic and supersonic exits and backflow against finite differences", "[P1Flux]") {
  /*--- Interior normal Mach number 0.5 (subsonic exit), 2.2 (supersonic, ghost = state), -0.3 (subsonic backflow);
   * back pressure per face node. ---*/
  std::mt19937 gen(9303);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const double regimes[3] = {0.5, 2.2, -0.3};
  for (int nDim : {2, 3}) {
    for (int regime = 0; regime < 3; ++regime) {
      su2double worst = 0.0;
      for (int trial = 0; trial < 40; ++trial) {
        su2double n[3], t[3], N[3];
        JacRandomNormal(gen, nDim, n, t, N);
        const pbc::EsState base = JacStateWithMach(gen, nDim, n, t, regimes[regime] + 0.1 * u(gen), 0.3 * u(gen));
        const double eps = (trial % 2) ? 0.1 : 0.02;
        pbc::EsState states[3];
        for (int k = 0; k < nDim; ++k) states[k] = JacPerturb(gen, nDim, base, eps * sqrt(kGamma * base.p / base.rho));
        pbc::EsBoundaryData data;
        data.kind = OUTLET_FLOW;
        data.tag = "outlet";
        for (int k = 0; k < nDim; ++k) data.pExit[k] = base.p * exp(0.3 * u(gen));
        worst = std::max(worst, FaceJacobianError(nDim, &data, N, states));
      }
      INFO("nDim " << nDim << " regime " << regimes[regime] << " worst " << worst);
      CHECK(worst < 1e-6);
    }
  }
}

namespace {
/*--- Smooth Dirichlet field of the custom-marker tests: rho, u, p of order 1 with gradients of order 1. ---*/
pbc::EsState DirichletField(int nDim, const su2double* x, su2double un) {
  pbc::EsState S;
  S.rho = 1.0 + 0.2 * sin(1.3 * x[0] + 0.7 * x[1] + 0.3 * x[2]);
  S.p = 0.8 + 0.15 * cos(0.9 * x[0] - 1.1 * x[1] + 0.5 * x[2]);
  for (int i = 0; i < 3; ++i) S.vel[i] = 0.0;
  for (int i = 0; i < nDim; ++i) S.vel[i] = 0.3 * sin(x[i] + 0.4 * i) + un;
  return S;
}

/*--- Face rule of EsFaceResidual: phi[q][k] and the weight a_q. ---*/
su2double EsFaceRule(int nNodes, su2double (*phi)[3]) {
  if (nNodes == 2) {
    const su2double g = 0.5 / sqrt(3.0);
    phi[0][0] = 0.5 + g; phi[0][1] = 0.5 - g;
    phi[1][0] = 0.5 - g; phi[1][1] = 0.5 + g;
    return 0.5;
  }
  for (int q = 0; q < 3; ++q)
    for (int k = 0; k < 3; ++k) phi[q][k] = (q == k) ? 2.0 / 3.0 : 1.0 / 6.0;
  return 1.0 / 3.0;
}
}  // namespace

TEST_CASE("BC_ENTROPY_P1 custom Dirichlet: free stream, conservation and face entropy bound of the Dirichlet ghost", "[P1Flux]") {
  /*--- (a) Node states equal to a uniform Dirichlet state D: the residual is the far-field closure with inf = D and
   * sum_i b_i = F(D).A_f (free stream). (b) Random node states, x-dependent Dirichlet data: sum_i b_i = sum_q F*_q
   * (the G - Gbar terms cancel) with F*_q the Tadmor flux against g_q = u_D(x_q). (c) Face entropy bound (Lemma B7 at
   * each point plus the EC identity of the Ismail-Roe coupling):
   *   sum_i w_i.b_i >= sum_q [ sum_i phi_i(x_q) psi_i.N_q - psi(g_q).N_q + w(g_q).F*_q ],  psi = rho u. ---*/
  std::mt19937 gen(7311);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim, nVar = nDim + 2;
    for (int trial = 0; trial < 60; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const su2double un = 0.4 * u(gen);
      pbc::EsBoundaryData data;
      data.kind = CUSTOM_BOUNDARY;
      data.tag = "custom";
      for (int k = 0; k < nNodes; ++k)
        for (int i = 0; i < 3; ++i) data.coord[k][i] = (i < nDim) ? u(gen) : 0.0;

      /*--- (a) uniform data. ---*/
      const pbc::EsState D = JacRandomState(gen, nDim, 0.4, 0.6);
      data.dirichlet = [D](const su2double*, pbc::EsState& S) { S = D; };
      pbc::EsState states[3] = {D, D, D};
      su2double res[3][pbc::ES_NVAR] = {{0.0}}, resFar[3][pbc::ES_NVAR] = {{0.0}};
      pbc::EsFaceResidual(nDim, nNodes, kGamma, &data, N, states, res);
      pbc::EsBoundaryData far;
      far.kind = FAR_FIELD;
      far.tag = "farfield";
      far.inf = D;
      pbc::EsFaceResidual(nDim, nNodes, kGamma, &far, N, states, resFar);
      su2double U[pbc::ES_NVAR] = {0.0}, flux[pbc::ES_NVAR] = {0.0};
      pbc::EsConservative(nDim, kGamma, D, U);
      su2double vn = 0.0;
      for (int i = 0; i < nDim; ++i) vn += D.vel[i] * N[i];
      for (int v = 0; v < nVar; ++v) flux[v] = U[v] * vn;
      for (int i = 0; i < nDim; ++i) flux[i + 1] += D.p * N[i];
      flux[nVar - 1] += D.p * vn;
      for (int v = 0; v < nVar; ++v) {
        su2double sum = 0.0;
        for (int a = 0; a < nNodes; ++a) {
          CHECK(fabs(res[a][v] - resFar[a][v]) <= 1e-13 * (1.0 + fabs(resFar[a][v])));
          sum += res[a][v];
        }
        CHECK(fabs(sum - flux[v]) <= 1e-12 * (1.0 + fabs(flux[v])));
      }

      /*--- (b), (c) x-dependent data, node states near it. ---*/
      data.dirichlet = [nDim, un](const su2double* x, pbc::EsState& S) { S = DirichletField(nDim, x, un); };
      for (int k = 0; k < nNodes; ++k) states[k] = JacPerturb(gen, nDim, DirichletField(nDim, data.coord[k], un), 0.3);
      pbc::EsFaceResidual(nDim, nNodes, kGamma, &data, N, states, res);

      su2double phi[3][3] = {{0.0}};
      const su2double weight = EsFaceRule(nNodes, phi);
      su2double area = 0.0, unit[3] = {0.0, 0.0, 0.0}, Nq[3] = {0.0, 0.0, 0.0};
      for (int i = 0; i < nDim; ++i) area += N[i] * N[i];
      area = sqrt(area);
      for (int i = 0; i < nDim; ++i) {
        unit[i] = N[i] / area;
        Nq[i] = weight * N[i];
      }
      su2double w[3][pbc::ES_NVAR] = {{0.0}};
      for (int k = 0; k < nNodes; ++k) pbc::EsEntropyVariables(nDim, kGamma, states[k], w[k]);
      su2double sumF[pbc::ES_NVAR] = {0.0}, bound = 0.0, scale = 0.0;
      for (int q = 0; q < nNodes; ++q) {
        su2double wq[pbc::ES_NVAR] = {0.0}, xq[3] = {0.0, 0.0, 0.0};
        for (int k = 0; k < nNodes; ++k) {
          for (int v = 0; v < nVar; ++v) wq[v] += phi[q][k] * w[k][v];
          for (int i = 0; i < nDim; ++i) xq[i] += phi[q][k] * data.coord[k][i];
        }
        pbc::EsState sq, gq = DirichletField(nDim, xq, un);
        pbc::EsStateFromEntropyVariables(nDim, kGamma, wq, sq);
        su2double Fs[pbc::ES_NVAR] = {0.0}, Uq[pbc::ES_NVAR] = {0.0}, Ug[pbc::ES_NVAR] = {0.0}, wg[pbc::ES_NVAR] = {0.0};
        pbc::EsIsmailRoeFlux(nDim, kGamma, sq, gq, Nq, Fs);
        su2double vq = 0.0, vg = 0.0;
        for (int i = 0; i < nDim; ++i) {
          vq += sq.vel[i] * unit[i];
          vg += gq.vel[i] * unit[i];
        }
        const su2double lam = std::max(su2double(fabs(vq) + sqrt(kGamma * sq.p / sq.rho)),
                                       su2double(fabs(vg) + sqrt(kGamma * gq.p / gq.rho)));
        pbc::EsConservative(nDim, kGamma, sq, Uq);
        pbc::EsConservative(nDim, kGamma, gq, Ug);
        for (int v = 0; v < nVar; ++v) {
          Fs[v] -= 0.5 * lam * weight * area * (Ug[v] - Uq[v]);
          sumF[v] += Fs[v];
        }
        pbc::EsEntropyVariables(nDim, kGamma, gq, wg);
        for (int k = 0; k < nNodes; ++k)
          for (int i = 0; i < nDim; ++i) bound += phi[q][k] * states[k].rho * states[k].vel[i] * Nq[i];
        for (int i = 0; i < nDim; ++i) bound -= gq.rho * gq.vel[i] * Nq[i];
        for (int v = 0; v < nVar; ++v) {
          bound += wg[v] * Fs[v];
          scale += fabs(wg[v] * Fs[v]);
        }
      }
      su2double wb = 0.0;
      for (int v = 0; v < nVar; ++v) {
        su2double sum = 0.0;
        for (int a = 0; a < nNodes; ++a) {
          sum += res[a][v];
          wb += w[a][v] * res[a][v];
          scale += fabs(w[a][v] * res[a][v]);
        }
        INFO("nDim " << nDim << " trial " << trial << " var " << v);
        CHECK(fabs(sum - sumF[v]) <= 1e-12 * (1.0 + fabs(sumF[v])));
      }
      INFO("nDim " << nDim << " trial " << trial << " w.b " << wb << " bound " << bound);
      /*--- The truncated logarithmic mean makes the Ismail-Roe EC identity exact only to about 1e-11. ---*/
      CHECK(wb >= bound - 1e-9 * (1.0 + scale));
    }
  }
}

TEST_CASE("BC_ENTROPY_P1 Jacobian: custom Dirichlet faces against finite differences", "[P1Flux]") {
  /*--- The Dirichlet ghost does not depend on the face states (dG = 0); inflow and outflow, sub- and supersonic. ---*/
  std::mt19937 gen(7312);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    su2double worst = 0.0;
    for (int trial = 0; trial < 80; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const su2double un = 1.5 * u(gen);
      pbc::EsBoundaryData data;
      data.kind = CUSTOM_BOUNDARY;
      data.tag = "custom";
      for (int k = 0; k < nDim; ++k)
        for (int i = 0; i < 3; ++i) data.coord[k][i] = (i < nDim) ? u(gen) : 0.0;
      data.dirichlet = [nDim, un](const su2double* x, pbc::EsState& S) { S = DirichletField(nDim, x, un); };
      const double eps = (trial % 2) ? 0.2 : 0.02;
      pbc::EsState states[3];
      for (int k = 0; k < nDim; ++k) states[k] = JacPerturb(gen, nDim, DirichletField(nDim, data.coord[k], un), eps);
      worst = std::max(worst, FaceJacobianError(nDim, &data, N, states));
    }
    INFO("nDim " << nDim << " worst relative error " << worst);
    CHECK(worst < 1e-6);
  }
}

TEST_CASE("P1 SST matched rough wall: k_D m_a on the weak-wall closure rows, hat rows, uniform k, M5 identity", "[P1Flux]") {
  /*--- Pressure-flux closure of a weak no-slip wall face (EsFaceResidual without data) and the strong wall k k_D,a of a
   * rough wall. (a) rho and momentum rows unchanged, E - k_D m = Ehat, the k-row number is k_D,a m_a; (b) the nodal
   * masses sum to zero, so a uniform k_D adds no energy over the face; (c) free stream with a k jump: a uniform state
   * tangent to the face has m_a = 0, nothing is added for any k_D; (d) M5 at the Dirichlet nodes: sum_a theta_a (X_a -
   * k_D,a R_rho,a) = 0 exactly. ---*/
  std::mt19937 gen(7313);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim, nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState base = JacRandomState(gen, nDim, 0.4, 0.5);
      pbc::EsState states[3];
      for (int k = 0; k < nNodes; ++k) states[k] = JacPerturb(gen, nDim, base, 0.3);
      su2double res0[3][pbc::ES_NVAR] = {{0.0}}, res[3][pbc::ES_NVAR] = {{0.0}};
      pbc::EsFaceResidual(nDim, nNodes, kGamma, nullptr, N, states, res0);
      su2double kD[3] = {0.0, 0.0, 0.0}, kRow[3] = {0.0, 0.0, 0.0};
      for (int k = 0; k < nNodes; ++k) kD[k] = 0.01 * exp(u(gen));
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) res[a][v] = res0[a][v];
      P1SSTMatched::WallNodeKine(nNodes, nVar, kD, res, kRow);
      su2double massSum = 0.0, scale = 0.0, m5 = 0.0;
      for (int a = 0; a < nNodes; ++a) {
        for (int v = 0; v < nVar - 1; ++v) CHECK(res[a][v] == res0[a][v]);
        CHECK(kRow[a] == kD[a] * res0[a][0]);
        CHECK(fabs((res[a][nVar - 1] - kRow[a]) - res0[a][nVar - 1]) <= 1e-15 * (1.0 + fabs(res0[a][nVar - 1])));
        massSum += res0[a][0];
        scale += fabs(res0[a][0]);
        m5 += (states[a].rho / states[a].p) * (kRow[a] - kD[a] * res[a][0]);
      }
      CHECK(fabs(massSum) <= 1e-13 * (1.0 + scale));
      /*--- Zero to roundoff: the compiler may contract kRow - kD m into a fused multiply-add. ---*/
      CHECK(fabs(m5) <= 1e-15 * (1.0 + scale));

      /*--- (b) uniform k_D. ---*/
      su2double kU[3] = {0.02, 0.02, 0.02}, kRowU[3] = {0.0, 0.0, 0.0};
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) res[a][v] = res0[a][v];
      P1SSTMatched::WallNodeKine(nNodes, nVar, kU, res, kRowU);
      CHECK(fabs(kRowU[0] + kRowU[1] + (nNodes == 3 ? kRowU[2] : 0.0)) <= 1e-13 * (1.0 + 0.02 * scale));

      /*--- (c) uniform state tangent to the face, k jump. ---*/
      pbc::EsState T = base;
      su2double vn = 0.0;
      for (int i = 0; i < nDim; ++i) vn += T.vel[i] * n[i];
      for (int i = 0; i < nDim; ++i) T.vel[i] -= vn * n[i];
      pbc::EsState flat[3] = {T, T, T};
      pbc::EsFaceResidual(nDim, nNodes, kGamma, nullptr, N, flat, res0);
      for (int a = 0; a < nNodes; ++a)
        for (int v = 0; v < nVar; ++v) res[a][v] = res0[a][v];
      P1SSTMatched::WallNodeKine(nNodes, nVar, kD, res, kRow);
      for (int a = 0; a < nNodes; ++a) {
        CHECK(fabs(kRow[a]) <= 1e-14 * (1.0 + kD[a]));
        CHECK(fabs(res[a][nVar - 1] - res0[a][nVar - 1]) <= 1e-14 * (1.0 + fabs(res0[a][nVar - 1])));
      }
    }
  }
}

TEST_CASE("P1 SST matched SPLIT boundary: hat nodal flux + k_b m, k jump, uniform k, L(k_b) Jhat T(k_i) against FD", "[P1Flux]") {
  /*--- Model of the nodal boundary flux of BC_Far_Field / BC_Inlet / BC_Outlet with SPLIT_EDGE_FLUX: a hat flux of the
   * node state against a fixed hat ghost (Ismail-Roe here), U = Uhat + rho k e_E with the node's k frozen, plus the closure
   * C k rule (BoundaryNodeKine). (a) k jump: the rho and momentum rows and E - k_b m do not depend on k_i; (b) uniform k
   * (k_i = kBc): the k-row number is k m; (c) outflow takes k_i, inflow kBc; (d) the transformed Jacobian is the derivative
   * of the matched flux with respect to the conservative U_i (central differences). ---*/
  std::mt19937 gen(7315);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    su2double worst = 0.0;
    for (int trial = 0; trial < 60; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState ghost = JacRandomState(gen, nDim, 0.3, 0.6);
      const pbc::EsState hatState = JacPerturb(gen, nDim, ghost, 0.3);
      const su2double kNode = 0.05 * exp(u(gen)), kBc = 0.05 * exp(u(gen));
      su2double Uhat[pbc::ES_NVAR] = {0.0}, U[pbc::ES_NVAR] = {0.0};
      pbc::EsConservative(nDim, kGamma, hatState, Uhat);
      for (int v = 0; v < nVar; ++v) U[v] = Uhat[v];
      U[nVar - 1] += Uhat[0] * kNode;

      /*--- Matched flux of the conservative state with the frozen k. ---*/
      auto matched = [&](const su2double* Ux, su2double k, su2double* res) {
        su2double Uh[pbc::ES_NVAR];
        for (int v = 0; v < nVar; ++v) Uh[v] = Ux[v];
        Uh[nVar - 1] -= Ux[0] * k;
        const pbc::EsState S = JacStateOf(nDim, Uh);
        pbc::EsIsmailRoeFlux(nDim, kGamma, S, ghost, N, res);
        return P1SSTMatched::BoundaryNodeKine<su2double[pbc::ES_NVAR]>(nVar, k, kBc, res, nullptr);
      };
      su2double res[pbc::ES_NVAR] = {0.0}, resHat[pbc::ES_NVAR] = {0.0};
      const su2double kRow = matched(U, kNode, res);
      pbc::EsIsmailRoeFlux(nDim, kGamma, hatState, ghost, N, resHat);
      const su2double m = resHat[0], kB = (m >= 0.0) ? kNode : kBc;
      for (int v = 0; v < nVar - 1; ++v) CHECK(fabs(res[v] - resHat[v]) <= 1e-13 * (1.0 + fabs(resHat[v])));
      CHECK(fabs(kRow - kB * m) <= 1e-13 * (1.0 + fabs(m)));
      CHECK(fabs((res[nVar - 1] - kRow) - resHat[nVar - 1]) <= 1e-13 * (1.0 + fabs(resHat[nVar - 1])));

      /*--- (a) another k with the same hat state: hat rows unchanged. ---*/
      su2double U2[pbc::ES_NVAR], res2[pbc::ES_NVAR] = {0.0};
      const su2double k2 = 3.0 * kNode;
      for (int v = 0; v < nVar; ++v) U2[v] = Uhat[v];
      U2[nVar - 1] += Uhat[0] * k2;
      const su2double kRow2 = matched(U2, k2, res2);
      for (int v = 0; v < nVar - 1; ++v) CHECK(fabs(res2[v] - res[v]) <= 1e-13 * (1.0 + fabs(res[v])));
      CHECK(fabs((res2[nVar - 1] - kRow2) - (res[nVar - 1] - kRow)) <= 1e-13 * (1.0 + fabs(res[nVar - 1])));

      /*--- (b) uniform k. ---*/
      su2double res3[pbc::ES_NVAR];
      for (int v = 0; v < nVar; ++v) res3[v] = resHat[v];
      const su2double kRow3 = P1SSTMatched::BoundaryNodeKine<su2double[pbc::ES_NVAR]>(nVar, kNode, kNode, res3, nullptr);
      CHECK(kRow3 == kNode * m);

      /*--- (d) Jacobian. ---*/
      su2double jL[pbc::ES_NVAR][pbc::ES_NVAR], jR[pbc::ES_NVAR][pbc::ES_NVAR], jac[pbc::ES_NVAR][pbc::ES_NVAR];
      pbc::EsIsmailRoeJacobian(nDim, kGamma, hatState, ghost, N, jL, jR);
      for (int a = 0; a < nVar; ++a)
        for (int b = 0; b < nVar; ++b) jac[a][b] = jL[a][b];
      su2double resJ[pbc::ES_NVAR];
      for (int v = 0; v < nVar; ++v) resJ[v] = resHat[v];
      P1SSTMatched::BoundaryNodeKine(nVar, kNode, kBc, resJ, jac);
      if (fabs(m) < 1e-3 * (1.0 + fabs(resHat[1]))) continue;  // k_b switches at m = 0
      su2double err = 0.0, ref = 0.0;
      for (int c = 0; c < nVar; ++c) {
        const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U[c])));
        su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR], rp[pbc::ES_NVAR] = {0.0}, rm[pbc::ES_NVAR] = {0.0};
        for (int v = 0; v < nVar; ++v) Up[v] = Um[v] = U[v];
        Up[c] += h;
        Um[c] -= h;
        matched(Up, kNode, rp);
        matched(Um, kNode, rm);
        for (int a = 0; a < nVar; ++a) {
          const su2double fd = (rp[a] - rm[a]) / (2.0 * h);
          err = std::max(err, su2double(fabs(fd - jac[a][c])));
          ref = std::max(ref, su2double(fabs(fd)));
        }
      }
      worst = std::max(worst, err / ref);
    }
    INFO("nDim " << nDim << " worst relative Jacobian error " << worst);
    CHECK(worst < 1e-6);
  }
}

TEST_CASE("BC_ENTROPY_P1 Jacobian: pressure flux faces and the scalar Ismail-Roe Jacobian", "[P1Flux]") {
  /*--- The pressure-flux branch of EsFaceJacobian (Euler walls and symmetry planes, used by the solver since
   * JST_P1ES_JACOBIAN_DIAG.md 8.1) and the port of ismailRoeProjJac, which must equal the vectorized one to round-off. ---*/
  std::mt19937 gen(9404);
  su2double worstWall = 0.0, worstPort = 0.0;
  for (int nDim : {2, 3}) {
    for (int trial = 0; trial < 40; ++trial) {
      su2double n[3], t[3], N[3];
      JacRandomNormal(gen, nDim, n, t, N);
      const pbc::EsState base = JacRandomState(gen, nDim, 0.5, 0.8);
      pbc::EsState states[3];
      for (int k = 0; k < nDim; ++k) states[k] = JacPerturb(gen, nDim, base, (trial % 2) ? 0.2 : 0.02);
      pbc::EsBoundaryData data;
      data.kind = EULER_WALL;
      worstWall = std::max(worstWall, FaceJacobianError(nDim, &data, N, states));
      data.kind = SYMMETRY_PLANE;
      worstWall = std::max(worstWall, FaceJacobianError(nDim, &data, N, states));
      worstWall = std::max(worstWall, FaceJacobianError(nDim, nullptr, N, states));
    }
  }
  for (int trial = 0; trial < 100; ++trial) {
    worstPort = std::max(worstPort, IsmailRoeScalarVersusVectorized<2>(gen));
    worstPort = std::max(worstPort, IsmailRoeScalarVersusVectorized<3>(gen));
  }
  INFO("wall " << worstWall << " port " << worstPort);
  CHECK(worstWall < 1e-6);
  CHECK(worstPort < 1e-12);
}

namespace {

/*--- JST_WEAK_WALL_DISSIPATION (P1_WALL_DISSIPATION.md). Copy of the dissipation of CJSTScheme::finalizeFlux (the
 * kernel needs a solver to run): coefficients, the factor of jstWallFactor when the option is on, flux increment
 * (eps2 (Ut_i - Ut_j) - eps4 (L_i - L_j)) lambda and the Jacobian factors fixFactor (eps2 + eps4 (n+1)) lambda. ---*/
template <size_t nVar>
void JSTEdgeDissipation(su2double kappa2, su2double kappa4, su2double fixFactor, const Double& ni, const Double& nj,
                        const Double& si, const Double& sj, const Double& lambda, bool weakWall, su2double wall_i,
                        su2double wall_j, const VectorDbl<nVar>& diffU, const VectorDbl<nVar>& lapl_i,
                        const VectorDbl<nVar>& lapl_j, VectorDbl<nVar>& flux, Double& dissip_i, Double& dissip_j) {
  const Double sc2 = 3 * (ni+nj) / (ni*nj);
  const Double sc4 = 0.25*pow(sc2, 2);
  Double eps2 = kappa2 * 0.5*(si+sj) * sc2;
  Double eps4 = fmax(0.0, kappa4-eps2) * sc4;
  const Double eps2Jac = eps2;
  if (weakWall) {
    const Double keep = jstWallFactor(Double(wall_i), Double(wall_j));
    eps4 *= keep;
    eps2 *= keep;
  }
  for (size_t iVar = 0; iVar < nVar; ++iVar) {
    flux(iVar) += (eps2*diffU(iVar) - eps4*(lapl_i(iVar)-lapl_j(iVar))) * lambda;
  }
  dissip_i = fixFactor * (eps2Jac + eps4*(ni+1)) * lambda;
  dissip_j = -fixFactor * (eps2Jac + eps4*(nj+1)) * lambda;
}

/*--- A small graph: wall nodes 0..3 on a line, two interior layers (4..7, 8..11) of triangles. Undivided Laplacian as
 * in CEulerSolver::SetUndivided_Laplacian: a wall node uses only its wall neighbours. ---*/
struct JSTGraph {
  static constexpr int nNode = 12;
  std::vector<std::array<int, 2>> edges;
  std::vector<std::vector<int>> nbr;
  bool wall[nNode];

  JSTGraph() : nbr(nNode) {
    for (int i = 0; i < nNode; ++i) wall[i] = (i < 4);
    for (int layer = 0; layer < 3; ++layer) {
      for (int i = 0; i < 3; ++i) Add(4 * layer + i, 4 * layer + i + 1);
      if (layer == 2) break;
      for (int i = 0; i < 4; ++i) Add(4 * layer + i, 4 * (layer + 1) + i);
      for (int i = 0; i < 3; ++i) Add(4 * layer + i, 4 * (layer + 1) + i + 1);
    }
  }
  void Add(int a, int b) {
    edges.push_back({a, b});
    nbr[a].push_back(b);
    nbr[b].push_back(a);
  }
  /*--- L of one variable for the nodal values u. ---*/
  void Laplacian(const su2double* u, su2double* L) const {
    for (int i = 0; i < nNode; ++i) {
      L[i] = 0.0;
      for (int k : nbr[i]) {
        if (wall[i] && !wall[k]) continue;
        L[i] += u[k] - u[i];
      }
    }
  }
  /*--- Flux increment of edge e for one variable (kappa2 0.5, fixed sensors and lambda, so eps2, eps4 and lambda are
   * frozen as in the SU2 Jacobian); the Jacobian factors of both ends in dissip. ---*/
  su2double EdgeTerm(int e, const su2double* u, su2double kappa4, bool weakWall, su2double* dissip) const {
    const int i = edges[e][0], j = edges[e][1];
    su2double L[nNode];
    Laplacian(u, L);
    VectorDbl<1> diffU, lapl_i, lapl_j, flux;
    diffU(0) = u[i] - u[j];
    lapl_i(0) = L[i];
    lapl_j(0) = L[j];
    flux(0) = 0.0;
    Double di, dj;
    const Double ni = su2double(nbr[i].size()), nj = su2double(nbr[j].size());
    JSTEdgeDissipation<1>(0.5, kappa4, 1.0, ni, nj, Double(0.004), Double(0.006), Double(1.7), weakWall,
                          wall[i] ? 1.0 : 0.0, wall[j] ? 1.0 : 0.0, diffU, lapl_i, lapl_j, flux, di, dj);
    dissip[0] = di[0];
    dissip[1] = dj[0];
    return flux(0)[0];
  }
};

}  // namespace

TEST_CASE("JST weak wall: the eps4 factor is zero only on edges with one end on the wall", "[P1Flux]") {
  const su2double flag[2] = {0.0, 1.0};
  for (int a = 0; a < 2; ++a) {
    for (int b = 0; b < 2; ++b) {
      const Double f = jstWallFactor(Double(flag[a]), Double(flag[b]));
      INFO("flags " << a << " " << b);
      CHECK(f[0] == ((a == b) ? 1.0 : 0.0));
    }
  }
}

TEST_CASE("JST weak wall: option off and edges off the wall are unchanged and wall-crossing edges carry no JST dissipation", "[P1Flux]") {
  /*--- The option multiplies eps2 and eps4 by exactly 1 on edges with both ends off the wall or both on it, so their
   * flux and Jacobian factors are those of the option off, bit for bit. With one end on the wall both terms are gone
   * from the flux, and the Jacobian factors keep only the eps2 shift +-fixFactor eps2 lambda. ---*/
  constexpr size_t nVar = 5;
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const su2double kappa2 = 0.5, kappa4 = 0.02, fixFactor = 4.0;
  int mismatches = 0, compared = 0;
  for (int trial = 0; trial < 200; ++trial) {
    const Double ni = su2double(3 + trial % 6), nj = su2double(3 + (trial / 6) % 7);
    const Double si = su2double(0.002 * (1.0 + u(gen))), sj = su2double(0.002 * (1.0 + u(gen)));
    const Double lambda = su2double(exp(u(gen)));
    VectorDbl<nVar> diffU, lapl_i, lapl_j, start;
    for (size_t v = 0; v < nVar; ++v) {
      diffU(v) = su2double(u(gen));
      lapl_i(v) = su2double(u(gen));
      lapl_j(v) = su2double(u(gen));
      start(v) = su2double(0.1 * v);
    }
    const su2double sc2 = 3 * (ni[0] + nj[0]) / (ni[0] * nj[0]);
    const su2double eps2 = kappa2 * 0.5 * (si[0] + sj[0]) * sc2;
    REQUIRE(kappa4 > eps2);

    VectorDbl<nVar> fluxOff = start, fluxOne = start, fluxZero = start;
    Double offI, offJ, oneI, oneJ, zeroI, zeroJ;
    const su2double same = trial % 2;
    JSTEdgeDissipation<nVar>(kappa2, kappa4, fixFactor, ni, nj, si, sj, lambda, false, 1.0, 0.0, diffU, lapl_i, lapl_j,
                             fluxOff, offI, offJ);
    JSTEdgeDissipation<nVar>(kappa2, kappa4, fixFactor, ni, nj, si, sj, lambda, true, same, same, diffU, lapl_i,
                             lapl_j, fluxOne, oneI, oneJ);
    JSTEdgeDissipation<nVar>(kappa2, kappa4, fixFactor, ni, nj, si, sj, lambda, true, same, 1.0 - same, diffU, lapl_i,
                             lapl_j, fluxZero, zeroI, zeroJ);
    mismatches += (oneI[0] != offI[0]) + (oneJ[0] != offJ[0]);
    const su2double eps2Lam = eps2 * lambda[0];
    mismatches += (fabs(zeroI[0] - fixFactor * eps2Lam) > 1e-15 * fixFactor * eps2Lam);
    mismatches += (fabs(zeroJ[0] + fixFactor * eps2Lam) > 1e-15 * fixFactor * eps2Lam);
    for (size_t v = 0; v < nVar; ++v) {
      mismatches += (fluxOne(v)[0] != fluxOff(v)[0]);
      mismatches += (fluxZero(v)[0] != start(v)[0]);
      ++compared;
    }
    /*--- The option off really carries the fourth-order term on that edge. ---*/
    mismatches += (offI[0] <= fixFactor * eps2Lam * (1.0 + 1e-12));
  }
  INFO("compared " << compared << " flux components");
  CHECK(mismatches == 0);
}

TEST_CASE("JST weak wall: Jacobian factors equal finite differences of the edge flux on the changed edges", "[P1Flux]") {
  /*--- SU2's JST Jacobian is fixFactor (eps2 + eps4 (n+1)) lambda dUt/dU with eps2, eps4 and lambda frozen. In Ut it
   * is exact when both Laplacians contain all neighbours of the node (interior edges). With one end on the wall the
   * wall Laplacian lacks the interior neighbours, so its eps4 part is approximate; with the option the crossing flux has
   * no JST term (zero central differences) and the factor keeps only the eps2 shift. Central differences in Ut of each
   * end, fixFactor 1. ---*/
  const JSTGraph graph;
  std::mt19937 gen(777);
  std::uniform_real_distribution<double> rnd(-1.0, 1.0);
  su2double u[JSTGraph::nNode];
  for (auto& x : u) x = rnd(gen);
  const su2double kappa4 = 0.02, h = 1e-6;

  int crossing = 0, interior = 0;
  su2double errCrossingOn = 0.0, errInterior = 0.0, errCrossingOffMin = 1e30, scale = 0.0;
  for (int weak = 0; weak < 2; ++weak) {
    for (int e = 0; e < static_cast<int>(graph.edges.size()); ++e) {
      const int i = graph.edges[e][0], j = graph.edges[e][1];
      const bool isCrossing = (graph.wall[i] != graph.wall[j]);
      const bool isInterior = !graph.wall[i] && !graph.wall[j];
      if (!isCrossing && !isInterior) continue;
      su2double dissip[2], dummy[2];
      graph.EdgeTerm(e, u, kappa4, weak, dissip);
      for (int side = 0; side < 2; ++side) {
        su2double up[JSTGraph::nNode], um[JSTGraph::nNode];
        for (int k = 0; k < JSTGraph::nNode; ++k) up[k] = um[k] = u[k];
        up[graph.edges[e][side]] += h;
        um[graph.edges[e][side]] -= h;
        const su2double fd = (graph.EdgeTerm(e, up, kappa4, weak, dummy) - graph.EdgeTerm(e, um, kappa4, weak, dummy)) / (2 * h);
        const su2double err = fabs(fd - dissip[side]);
        scale = std::max(scale, fabs(dissip[side]));
        if (isInterior) errInterior = std::max(errInterior, err);
        /*--- With the option the crossing flux has no JST term (fd = 0) and the factor is the eps2 shift. ---*/
        if (isCrossing && weak) errCrossingOn = std::max(errCrossingOn, fabs(fd));
        if (isCrossing && !weak) errCrossingOffMin = std::min(errCrossingOffMin, err);
      }
      crossing += isCrossing;
      interior += isInterior;
    }
  }
  INFO("crossing edges " << crossing / 2 << " interior edges " << interior / 2 << " scale " << scale
       << " smallest off-mode error on crossing edges " << errCrossingOffMin);
  CHECK(crossing > 0);
  CHECK(interior > 0);
  CHECK(errInterior < 1e-8 * scale);
  CHECK(errCrossingOn < 1e-8 * scale);
  /*--- Without the option the factor of a crossing edge is off by eps4 lambda times a neighbour count (>= 1). ---*/
  CHECK(errCrossingOffMin > 1e-3 * scale);
}

TEST_CASE("JST weak wall: node flags are exact on owned and halo nodes and select the edges that leave the wall", "[P1Flux]") {
  /*--- The bottom marker plays the weak no-slip wall (x_d = 0). After WallNodeFlags every point of every rank, halo
   * points included, carries the flag of its position; the factor is 0 exactly on the edges with one end at x_d = 0. ---*/
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_jst_weak_wall_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(mesh, nDim, (nDim == 2) ? 8 : 3, 0.4, 0.5);
    MeshCase test(mesh);
    auto& geometry = *test.geometry;
    geometry.PreprocessP2PComms(test.geometry.get(), test.config.get());
    CHECK_FALSE(test.config->GetJST_Weak_Wall_Diss());

    const auto& config = *test.config;
    auto isBottom = [&](unsigned short iMarker) { return config.GetMarker_All_TagBound(iMarker) == "bottom"; };
    su2activevector flags;
    JSTWeakWall::WallNodeFlags(geometry, config, isBottom, flags);
    REQUIRE(flags.size() == geometry.GetnPoint());

    auto onWall = [&](unsigned long iPoint) { return geometry.nodes->GetCoord(iPoint, nDim - 1) == 0.0; };
    su2double wrongFlags = 0.0, wrongEdges = 0.0, crossing = 0.0, along = 0.0;
    for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
      wrongFlags += (flags(iPoint) != (onWall(iPoint) ? 1.0 : 0.0));
    }
    for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
      const auto iPoint = geometry.edges->GetNode(iEdge, 0);
      const auto jPoint = geometry.edges->GetNode(iEdge, 1);
      if (!geometry.nodes->GetDomain(iPoint) && !geometry.nodes->GetDomain(jPoint)) continue;
      const su2double factor = jstWallFactor(Double(flags(iPoint)), Double(flags(jPoint)))[0];
      const bool leaves = (onWall(iPoint) != onWall(jPoint));
      wrongEdges += (factor != (leaves ? 0.0 : 1.0));
      /*--- Count each edge once, on the rank that owns its first node. ---*/
      if (geometry.nodes->GetDomain(iPoint)) {
        crossing += leaves;
        along += (onWall(iPoint) && onWall(jPoint));
      }
    }
    INFO("nDim " << nDim);
    CHECK(GlobalSum(wrongFlags) == 0.0);
    CHECK(GlobalSum(wrongEdges) == 0.0);
    CHECK(GlobalSum(crossing) > 0.0);
    CHECK(GlobalSum(along) > 0.0);
  }
}

/*--- SST with the P1 options: the matched k form (P1_SST_COUPLED.md, sections 5, 7, D1-D4, E1). ---*/
namespace {
/*--- Euler flux of the conservative state Uc (rho, m, rhoE) along n, with p = (g-1)(rhoE - |m|^2/(2 rho) - rho k). ---*/
void EulerFluxK(int nDim, const su2double* Uc, su2double k, const su2double* n, su2double* F) {
  su2double m2 = 0.0, mn = 0.0;
  for (int i = 0; i < nDim; ++i) { m2 += Uc[i + 1] * Uc[i + 1]; mn += Uc[i + 1] * n[i]; }
  const su2double p = (kGamma - 1.0) * (Uc[nDim + 1] - 0.5 * m2 / Uc[0] - Uc[0] * k);
  F[0] = mn;
  for (int i = 0; i < nDim; ++i) F[i + 1] = Uc[i + 1] * mn / Uc[0] + p * n[i];
  F[nDim + 1] = (Uc[nDim + 1] + p) * mn / Uc[0];
}
/*--- A hat edge flux: central Euler flux of the hat states plus a scalar dissipation on the hat jump. ---*/
void HatEdgeFlux(int nDim, const su2double* Ui, const su2double* Uj, const su2double* n, su2double lam, su2double* F) {
  su2double Fi[5], Fj[5];
  EulerFluxK(nDim, Ui, 0.0, n, Fi);
  EulerFluxK(nDim, Uj, 0.0, n, Fj);
  for (int v = 0; v < nDim + 2; ++v) F[v] = 0.5 * (Fi[v] + Fj[v]) - lam * (Uj[v] - Ui[v]);
}
/*--- The matched flux of U_i, U_j with node k: Fhat(T(k_i) U_i, T(k_j) U_j) + k_up Fhat_rho e_E. ---*/
void MatchedEdgeFlux(int nDim, const su2double* Ui, const su2double* Uj, su2double ki, su2double kj, const su2double* n,
                     su2double lam, su2double* F) {
  su2double Hi[5], Hj[5];
  for (int v = 0; v < nDim + 2; ++v) { Hi[v] = Ui[v]; Hj[v] = Uj[v]; }
  Hi[nDim + 1] -= Ui[0] * ki;
  Hj[nDim + 1] -= Uj[0] * kj;
  HatEdgeFlux(nDim, Hi, Hj, n, lam, F);
  F[nDim + 1] += P1SSTMatched::KUpwind(F[0], ki, kj) * F[0];
}
}  // namespace

TEST_CASE("P1 SST matched: L(k_up) Jhat T(k) is the Jacobian of the matched edge flux (D1)", "[P1Flux]") {
  std::mt19937 gen(9137);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      su2double U[2][5], k[2], n[3] = {u(gen), u(gen), u(gen)};
      for (int s = 0; s < 2; ++s) {
        const su2double rho = exp(u(gen)), p = exp(u(gen));
        k[s] = 0.3 * exp(u(gen));
        su2double vel2 = 0.0;
        U[s][0] = rho;
        for (int i = 0; i < nDim; ++i) { const su2double v = u(gen); U[s][i + 1] = rho * v; vel2 += v * v; }
        U[s][nDim + 1] = p / (kGamma - 1.0) + 0.5 * rho * vel2 + rho * k[s];
      }
      const su2double lam = 0.7;
      su2double F0[5];
      MatchedEdgeFlux(nDim, U[0], U[1], k[0], k[1], n, lam, F0);
      const su2double kUp = P1SSTMatched::KUpwind(F0[0], k[0], k[1]);
      if (fabs(F0[0]) < 1e-3) continue;  // k_up is piecewise smooth at mdot = 0
      for (int side = 0; side < 2; ++side) {
        /*--- Jhat by central differences of the hat flux w.r.t. the hat state of this side. ---*/
        su2double H[2][5];
        for (int s = 0; s < 2; ++s) {
          for (int v = 0; v < nVar; ++v) H[s][v] = U[s][v];
          H[s][nVar - 1] -= U[s][0] * k[s];
        }
        su2activematrix J(nVar, nVar), Jfd(nVar, nVar);
        const su2double h = 1e-6;
        for (int jv = 0; jv < nVar; ++jv) {
          su2double Hp[2][5], Hm[2][5], Fp[5], Fm[5];
          for (int s = 0; s < 2; ++s) for (int v = 0; v < nVar; ++v) { Hp[s][v] = H[s][v]; Hm[s][v] = H[s][v]; }
          Hp[side][jv] += h; Hm[side][jv] -= h;
          HatEdgeFlux(nDim, Hp[0], Hp[1], n, lam, Fp);
          HatEdgeFlux(nDim, Hm[0], Hm[1], n, lam, Fm);
          for (int iv = 0; iv < nVar; ++iv) J(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
          /*--- The full matched flux w.r.t. U of this side (k frozen). ---*/
          su2double Up[2][5], Um[2][5];
          for (int s = 0; s < 2; ++s) for (int v = 0; v < nVar; ++v) { Up[s][v] = U[s][v]; Um[s][v] = U[s][v]; }
          Up[side][jv] += h; Um[side][jv] -= h;
          MatchedEdgeFlux(nDim, Up[0], Up[1], k[0], k[1], n, lam, Fp);
          MatchedEdgeFlux(nDim, Um[0], Um[1], k[0], k[1], n, lam, Fm);
          for (int iv = 0; iv < nVar; ++iv) Jfd(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
        }
        P1SSTMatched::TransformJacobian(nVar, J, kUp, k[side]);
        for (int iv = 0; iv < nVar; ++iv)
          for (int jv = 0; jv < nVar; ++jv) CHECK(J(iv, jv) == Approx(Jfd(iv, jv)).margin(1e-6 * (1.0 + fabs(Jfd(iv, jv)))));
      }
    }
  }
}

TEST_CASE("P1 SST matched: uniform (rho, u, p) with a k jump keeps the hat rows, a uniform k gives X = k R_rho", "[P1Flux]") {
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      const su2double rho = exp(u(gen)), p = exp(u(gen));
      su2double vel[3] = {u(gen), u(gen), u(gen)}, vel2 = 0.0, n[3] = {u(gen), u(gen), u(gen)};
      for (int i = 0; i < nDim; ++i) vel2 += vel[i] * vel[i];
      su2double U[2][5], k[2] = {0.2 * exp(u(gen)), 0.2 * exp(u(gen))};
      for (int s = 0; s < 2; ++s) {
        U[s][0] = rho;
        for (int i = 0; i < nDim; ++i) U[s][i + 1] = rho * vel[i];
        U[s][nDim + 1] = p / (kGamma - 1.0) + 0.5 * rho * vel2 + rho * k[s];
      }
      su2double F[5], Fhat[5], Hs[5];
      MatchedEdgeFlux(nDim, U[0], U[1], k[0], k[1], n, 0.7, F);
      for (int v = 0; v < nVar; ++v) Hs[v] = U[0][v];
      Hs[nVar - 1] -= rho * k[0];
      HatEdgeFlux(nDim, Hs, Hs, n, 0.7, Fhat);
      /*--- The k jump changes only the energy row, by the k flux of the k row, mdot k_up. ---*/
      for (int v = 0; v < nVar - 1; ++v) CHECK(F[v] == Approx(Fhat[v]).margin(1e-12 * (1.0 + fabs(Fhat[v]))));
      const su2double kFlux = P1SSTMatched::KUpwind(F[0], k[0], k[1]) * F[0];
      CHECK(F[nVar - 1] - kFlux == Approx(Fhat[nVar - 1]).margin(1e-12 * (1.0 + fabs(Fhat[nVar - 1]))));
      /*--- Closure C rule: k_b m = k_a max(m,0) + min(m,0) k_bc for both signs of m; uniform k = k_bc gives k m. ---*/
      for (su2double m : {0.37 * F[0], -0.37 * F[0]}) {
        su2double massPlus = 0.0, inflow = 0.0;
        const su2double kb = P1SSTMatched::FaceKine(m, k[0], k[1], massPlus, inflow);
        CHECK(kb * m == Approx(k[0] * massPlus + inflow).margin(1e-15));
        su2double mp = 0.0, in = 0.0;
        CHECK(P1SSTMatched::FaceKine(m, k[0], k[0], mp, in) * m == Approx(k[0] * m).margin(1e-15));
      }
    }
  }
}

TEST_CASE("P1 SST matched: EntropyVariableJacobian with k against finite differences (D3)", "[P1Flux]") {
  std::mt19937 gen(5511);
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, 1.0, x, state);
      auto S = state[0];
      S.k = 0.4 * S.p / S.rho;
      su2double vel2 = 0.0;
      for (int i = 0; i < nDim; ++i) vel2 += S.vel[i] * S.vel[i];
      su2double U[5];
      U[0] = S.rho;
      for (int i = 0; i < nDim; ++i) U[i + 1] = S.rho * S.vel[i];
      U[nDim + 1] = S.p / (kGamma - 1.0) + 0.5 * S.rho * vel2 + S.rho * S.k;
      /*--- w = (0, m/p, -rho/p) of the viscous operator, p with the fixed k. ---*/
      auto wOf = [&](const su2double* Uc, su2double* w) {
        su2double m2 = 0.0;
        for (int i = 0; i < nDim; ++i) m2 += Uc[i + 1] * Uc[i + 1];
        const su2double p = (kGamma - 1.0) * (Uc[nDim + 1] - 0.5 * m2 / Uc[0] - Uc[0] * S.k);
        w[0] = 0.0;
        for (int i = 0; i < nDim; ++i) w[i + 1] = Uc[i + 1] / p;
        w[nDim + 1] = -Uc[0] / p;
      };
      su2double W[pve::MAXNVAR][pve::MAXNVAR];
      pve::EntropyVariableJacobian(nDim, kGamma, S, W);
      const su2double h = 1e-6;
      for (int jv = 0; jv < nVar; ++jv) {
        su2double Up[5], Um[5], wp[5], wm[5];
        for (int v = 0; v < nVar; ++v) { Up[v] = U[v]; Um[v] = U[v]; }
        Up[jv] += h; Um[jv] -= h;
        wOf(Up, wp);
        wOf(Um, wm);
        for (int iv = 0; iv < nVar; ++iv) {
          const su2double fd = (wp[iv] - wm[iv]) / (2 * h);
          CHECK(W[iv][jv] == Approx(fd).margin(1e-6 * (1.0 + fabs(fd))));
        }
      }
    }
  }
}

TEST_CASE("P1 SST matched: element k diffusion conserves, is exact for a linear k, and its Jacobian; D_t,T (M3, E1)", "[P1Flux]") {
  std::mt19937 gen(7788);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1;
    for (int trial = 0; trial < 100; ++trial) {
      su2double x[4][3];
      pve::NodeState state[4];
      RandomElement(gen, nDim, (trial % 2) ? 1.0 : 1e-3, x, state);
      su2double g[4][3];
      const su2double size = fabs(P1Simplex::ShapeGradients(nDim, x, g));
      su2double k[4], mu[4], muT[4], F1[4], res[4];
      for (int a = 0; a < nNodes; ++a) {
        k[a] = exp(u(gen));
        mu[a] = exp(u(gen));
        muT[a] = exp(u(gen));
        F1[a] = 0.5 * (1.0 + u(gen));
      }
      const su2double D = P1SSTMatched::ElementKineDiffusivity(nNodes, mu, muT, F1);
      CHECK(D > 0.0);
      P1SSTMatched::KineDiffusion(nDim, size, g, k, D, res);
      su2double sum = 0.0, scale = 0.0;
      for (int a = 0; a < nNodes; ++a) { sum += res[a]; scale += fabs(res[a]); }
      CHECK(fabs(sum) <= 1e-12 * scale);
      /*--- Linear k = c + b.x: R_a = |T| D b.g_a, and the Jacobian is exact for this linear operator. ---*/
      su2double b[3] = {u(gen), u(gen), u(gen)}, kl[4];
      for (int a = 0; a < nNodes; ++a) {
        kl[a] = 0.3;
        for (int i = 0; i < nDim; ++i) kl[a] += b[i] * x[a][i];
      }
      P1SSTMatched::KineDiffusion(nDim, size, g, kl, D, res);
      for (int a = 0; a < nNodes; ++a) {
        su2double bg = 0.0, jsum = 0.0;
        for (int i = 0; i < nDim; ++i) bg += b[i] * g[a][i];
        for (int c = 0; c < nNodes; ++c) jsum += P1SSTMatched::KineDiffusionJacobian(nDim, size, g, D, a, c) * kl[c];
        CHECK(res[a] == Approx(size * D * bg).margin(1e-12 * (1.0 + fabs(res[a]))));
        CHECK(jsum == Approx(res[a]).margin(1e-12 * (1.0 + fabs(res[a]))));
      }
      /*--- E1: with mu = mu_t and kappa = 0, the Galerkin dissipation is D_t,T = |T| theta* mubar_t Q >= 0. ---*/
      for (int a = 0; a < nNodes; ++a) {
        state[a].mut = state[a].mu;
        state[a].kappa = 0.0;
      }
      pve::Element E;
      REQUIRE(E.Set(nDim, x, state, kGas) > 0.0);
      const su2double Dt = E.TurbulentDissipation(), Dgal = E.GalerkinDissipation();
      CHECK(Dt >= -1e-14 * fabs(Dgal));
      CHECK(Dt == Approx(Dgal).epsilon(1e-10));
    }
  }
}

/*--- SST matched k on the pairs that are not edges (SSTPATHS_PLAN.md 1, 4): the diagonals of EDGE_FORM_P1_MIXED and the
 * pairs and 3D boundary nodal terms of SPLIT_EDGE_FLUX. Model hat scheme on the pair data of a real geometry: the mean of
 * the nodal hat Euler fluxes along n, the E part (F_k - F_i).E, a scalar dissipation on the hat jump of the true edges
 * only (split pairs and diagonals have none, as CEulerSolver::SplitEdgeResidual), and the matched k of
 * P1SSTMatched::PairKine in the energy row and in the k row. ---*/
namespace {
using State5 = std::array<su2double, 5>;

struct PairResidual {
  std::vector<State5> R;     /*!< \brief Flow rows (rho, m, rhoE). */
  std::vector<su2double> Rk; /*!< \brief SST k row. */
  std::vector<su2double> Dk; /*!< \brief Diagonal of the k-row Jacobian (P1KNodalJac of the pairs). */
};

su2double NormOf(int nDim, const su2double* n) {
  su2double a = 0.0;
  for (int d = 0; d < nDim; ++d) a += n[d] * n[d];
  return sqrt(a);
}

/*--- U: conservative states with k in the energy; with k = 0 and U = Uhat this is the hat scheme. ---*/
PairResidual MatchedPairResidual(const CGeometry& g, bool mixed, const std::vector<State5>& U,
                                 const std::vector<su2double>& k) {
  const int nDim = g.GetnDim(), nVar = nDim + 2;
  PairResidual out;
  out.R.assign(g.GetnPoint(), State5{});
  out.Rk.assign(g.GetnPoint(), 0.0);
  out.Dk.assign(g.GetnPoint(), 0.0);
  auto hat = [&](unsigned long i) {
    State5 H = U[i];
    H[nDim + 1] -= U[i][0] * k[i];
    return H;
  };
  auto add = [&](unsigned long i, unsigned long j, const su2double* n, const su2double* E, su2double lam) {
    const State5 Hi = hat(i), Hj = hat(j);
    su2double Fi[5], Fj[5], flux[5];
    EulerFluxK(nDim, Hi.data(), 0.0, n, Fi);
    EulerFluxK(nDim, Hj.data(), 0.0, n, Fj);
    for (int v = 0; v < nVar; ++v) flux[v] = 0.5 * (Fi[v] + Fj[v]) - lam * (Hj[v] - Hi[v]);
    if (E != nullptr) {
      EulerFluxK(nDim, Hi.data(), 0.0, E, Fi);
      EulerFluxK(nDim, Hj.data(), 0.0, E, Fj);
      for (int v = 0; v < nVar; ++v) flux[v] += Fj[v] - Fi[v];
    }
    const su2double kFlux = P1SSTMatched::PairKine(flux[0], k[i], k[j]);
    su2double di = 0.0, dj = 0.0;
    P1SSTMatched::PairKineDiag(flux[0], U[i][0], U[j][0], di, dj);
    flux[nVar - 1] += kFlux;
    for (int v = 0; v < nVar; ++v) {
      out.R[i][v] += flux[v];
      out.R[j][v] -= flux[v];
    }
    out.Rk[i] += kFlux;
    out.Rk[j] -= kFlux;
    out.Dk[i] += di;
    out.Dk[j] += dj;
  };
  for (auto iEdge = 0ul; iEdge < g.GetnEdge(); ++iEdge) {
    const su2double* n = g.edges->GetFormNormal()[iEdge];
    add(g.edges->GetNode(iEdge, 0), g.edges->GetNode(iEdge, 1), n, g.edges->GetFormE()[iEdge], 0.3 * NormOf(nDim, n));
  }
  const auto& pairs = g.edges->GetSplitNodes();
  for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
    add(pairs[iSplit][0], pairs[iSplit][1], g.edges->GetSplitNormal()[iSplit],
        mixed ? nullptr : g.edges->GetSplitE()[iSplit], 0.0);
  }
  /*--- SPLIT_EDGE_FLUX in 3D: the nodal boundary term F_i . n_b, its k part k_i m_b (the node's own k). ---*/
  if (!mixed && (nDim == 3)) {
    for (auto i = 0ul; i < g.GetnPointDomain(); ++i) {
      const State5 Hi = hat(i);
      su2double F[5];
      EulerFluxK(nDim, Hi.data(), 0.0, g.edges->GetSplitBoundNormal()[i], F);
      const su2double kFlux = k[i] * F[0];
      F[nVar - 1] += kFlux;
      for (int v = 0; v < nVar; ++v) out.R[i][v] += F[v];
      out.Rk[i] += kFlux;
      out.Dk[i] += fmax(F[0], 0.0) / U[i][0];
    }
  }
  return out;
}

/*--- Entropy variables w of the hat state: the coupled v has v_K = -v_E, so v.(R, R_k) = w.(R_rho, R_m, R_E - R_k). ---*/
void HatEntropyVariables(int nDim, const State5& U, su2double k, su2double* w) {
  su2double m2 = 0.0;
  for (int i = 0; i < nDim; ++i) m2 += U[i + 1] * U[i + 1];
  const su2double rho = U[0];
  const su2double p = (kGamma - 1.0) * (U[nDim + 1] - 0.5 * m2 / rho - rho * k);
  const su2double s = log(p) - kGamma * log(rho), beta = 0.5 * rho / p;
  w[0] = (kGamma - s) / (kGamma - 1.0) - beta * m2 / (rho * rho);
  for (int i = 0; i < nDim; ++i) w[i + 1] = 2.0 * beta * U[i + 1] / rho;
  w[nDim + 1] = -2.0 * beta;
}

/*--- Random or uniform (rho, u, p) and k, conservative states with k in the energy. ---*/
void FillMatchedStates(std::mt19937& gen, int nDim, const CGeometry& g, bool uniformFlow, bool uniformK,
                       std::vector<State5>& U, std::vector<su2double>& k) {
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const auto nPoint = g.GetnPoint();
  U.assign(nPoint, State5{});
  k.assign(nPoint, 0.0);
  const su2double vel0[3] = {0.6, -0.2, 0.3};
  for (auto i = 0ul; i < nPoint; ++i) {
    /*--- From the coordinates, so that halo copies on other ranks hold the same state. ---*/
    const su2double* x = g.nodes->GetCoord(i);
    su2double phase = 0.0;
    for (int d = 0; d < nDim; ++d) phase += (d + 1.3) * x[d];
    const su2double rho = uniformFlow ? 1.1 : 1.1 * exp(0.3 * sin(3.1 * phase));
    const su2double p = uniformFlow ? 0.9 : 0.9 * exp(0.3 * cos(2.3 * phase));
    k[i] = uniformK ? 0.05 : 0.05 * exp(sin(5.7 * phase + 0.4));
    su2double vel2 = 0.0;
    U[i][0] = rho;
    for (int d = 0; d < nDim; ++d) {
      const su2double v = uniformFlow ? vel0[d] : vel0[d] + 0.3 * sin(1.7 * phase + d);
      U[i][d + 1] = rho * v;
      vel2 += v * v;
    }
    U[i][nDim + 1] = p / (kGamma - 1.0) + 0.5 * rho * vel2 + rho * k[i];
  }
  (void)gen;
}

std::vector<State5> HatStates(int nDim, const std::vector<State5>& U, const std::vector<su2double>& k) {
  auto H = U;
  for (auto i = 0ul; i < U.size(); ++i) H[i][nDim + 1] -= U[i][0] * k[i];
  return H;
}

/*--- (a) free stream with a k jump, (b) uniform k, (c) conservation, (d) entropy identity, (e) k-row diagonal by FD. ---*/
void CheckMatchedPairs(const CGeometry& g, bool mixed) {
  const int nDim = g.GetnDim(), nVar = nDim + 2;
  const auto nPoint = g.GetnPoint();
  std::mt19937 gen(2468 + nDim);
  std::vector<State5> U;
  std::vector<su2double> k;
  const std::vector<su2double> zero(nPoint, 0.0);
  su2double worst[6] = {0.0};

  /*--- (a) uniform (rho, u, p) with a k jump: the k changes only the energy row, by the k row; interior hat rows = 0. ---*/
  FillMatchedStates(gen, nDim, g, true, false, U, k);
  const auto res = MatchedPairResidual(g, mixed, U, k);
  const auto hatRes = MatchedPairResidual(g, mixed, HatStates(nDim, U, k), zero);
  for (auto i = 0ul; i < g.GetnPointDomain(); ++i) {
    for (int v = 0; v < nVar - 1; ++v) worst[0] = fmax(worst[0], fabs(res.R[i][v] - hatRes.R[i][v]));
    worst[0] = fmax(worst[0], fabs(res.R[i][nVar - 1] - res.Rk[i] - hatRes.R[i][nVar - 1]));
    if (!g.nodes->GetPhysicalBoundary(i)) {
      for (int v = 0; v < nVar; ++v) worst[1] = fmax(worst[1], fabs(hatRes.R[i][v]));
      worst[1] = fmax(worst[1], fabs(res.R[i][nVar - 1] - res.Rk[i]));
    }
  }

  /*--- (b) uniform k with a random flow: R_k = k R_rho at every node (every mass term carries k). ---*/
  FillMatchedStates(gen, nDim, g, false, true, U, k);
  const auto resU = MatchedPairResidual(g, mixed, U, k);
  for (auto i = 0ul; i < g.GetnPointDomain(); ++i)
    worst[2] = fmax(worst[2], fabs(resU.Rk[i] - k[i] * resU.R[i][0]) / (1.0 + fabs(resU.R[i][0])));

  /*--- (c) conservation: the pairs give sum_i R_k,i = 0, the 3D split nodal terms add their own k_i m_b. ---*/
  FillMatchedStates(gen, nDim, g, false, false, U, k);
  const auto resC = MatchedPairResidual(g, mixed, U, k);
  su2double sumK = 0.0, nodal = 0.0, scale = 0.0;
  for (auto i = 0ul; i < g.GetnPointDomain(); ++i) {
    sumK += resC.Rk[i];
    scale += fabs(resC.Rk[i]);
    if (!mixed && (nDim == 3)) {
      State5 Hi = U[i];
      Hi[nVar - 1] -= U[i][0] * k[i];
      su2double F[5];
      EulerFluxK(nDim, Hi.data(), 0.0, g.edges->GetSplitBoundNormal()[i], F);
      nodal += k[i] * F[0];
    }
  }
  worst[3] = fabs(GlobalSum(sumK) - GlobalSum(nodal)) / (1.0 + GlobalSum(scale));

  /*--- (d) -sum v.(R, R_k) of the coupled scheme = -sum w.Rhat of the hat scheme (Theorem C1 with M1). ---*/
  const auto resH = MatchedPairResidual(g, mixed, HatStates(nDim, U, k), zero);
  su2double coupled = 0.0, hatRate = 0.0, mag = 0.0;
  for (auto i = 0ul; i < g.GetnPointDomain(); ++i) {
    su2double w[5];
    HatEntropyVariables(nDim, U[i], k[i], w);
    for (int v = 0; v < nVar - 1; ++v) {
      coupled -= w[v] * resC.R[i][v];
      hatRate -= w[v] * resH.R[i][v];
    }
    coupled -= w[nVar - 1] * (resC.R[i][nVar - 1] - resC.Rk[i]);
    hatRate -= w[nVar - 1] * resH.R[i][nVar - 1];
    for (int v = 0; v < nVar; ++v) mag += fabs(w[v] * resH.R[i][v]);
  }
  worst[4] = fabs(GlobalSum(coupled) - GlobalSum(hatRate)) / (1.0 + GlobalSum(mag));

  /*--- (e) the k-row diagonal of a pair against central differences in rho k at a frozen mass flux. ---*/
  const auto& pairs = g.edges->GetSplitNodes();
  for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
    const auto i = pairs[iSplit][0], j = pairs[iSplit][1];
    for (const su2double m : {0.37, -0.53}) {
      su2double di = 0.0, dj = 0.0;
      P1SSTMatched::PairKineDiag(m, U[i][0], U[j][0], di, dj);
      const su2double h = 1e-7;
      const su2double fdi = (P1SSTMatched::PairKine(m, k[i] + h / U[i][0], k[j]) -
                             P1SSTMatched::PairKine(m, k[i] - h / U[i][0], k[j])) / (2 * h);
      const su2double fdj = -(P1SSTMatched::PairKine(m, k[i], k[j] + h / U[j][0]) -
                              P1SSTMatched::PairKine(m, k[i], k[j] - h / U[j][0])) / (2 * h);
      worst[5] = fmax(worst[5], fabs(di - fdi) + fabs(dj - fdj));
    }
  }

  INFO("nDim " << nDim << (mixed ? " mixed diagonals" : " split pairs"));
  CHECK(GlobalMax(worst[0]) < 1e-12);
  CHECK(GlobalMax(worst[1]) < 1e-11);
  CHECK(GlobalMax(worst[2]) < 1e-13);
  CHECK(worst[3] < 1e-13);
  CHECK(worst[4] < 1e-13);
  CHECK(GlobalMax(worst[5]) < 1e-7);
}
}  // namespace

TEST_CASE("P1 SST matched: mixed-cell diagonals, free stream with a k jump, uniform k, conservation, entropy identity", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_sst_mixed_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.2, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    REQUIRE(GlobalSum(su2double(geometry.edges->GetSplitNodes().size())) > 0.0);
    CheckMatchedPairs(geometry, true);
  }
}

TEST_CASE("P1 SST matched: SPLIT_EDGE_FLUX pairs and boundary nodal terms, the same identities", "[P1Flux]") {
  struct Kind { int nDim, kind; unsigned long n; };
  for (const auto& m : {Kind{2, 0, 6}, Kind{3, 0, 3}, Kind{3, 1, 3}}) {
    const std::string name = "p1_sst_split_" + std::to_string(m.nDim) + "_" + std::to_string(m.kind) + ".su2";
    WriteGeneralMesh(name, m.nDim, m.kind, m.n, 0.2, 1.0);
    MeshCase test(name, "CONV_NUM_METHOD_FLOW= JST\nSPLIT_EDGE_FLUX= YES\n");
    auto& geometry = *test.geometry;
    geometry.SetSplitEdges();
    INFO("kind " << m.kind);
    CheckMatchedPairs(geometry, false);
  }
}

TEST_CASE("P1 SST matched: weighted sub-simplex k diffusion of a mixed cell, conservation, linear k, D_t shares (M3, M4)", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_sst_mixedk_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.2, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);
    geometry.SetEdgeFormP1(true);
    const unsigned short nNodes = nDim + 1;
    std::vector<su2double> R(geometry.GetnPoint(), 0.0);
    su2double cellWorst = 0.0, shareWorst = 0.0;
    const su2double D = 0.7;
    for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
      const auto* element = geometry.elem[iElem];
      /*--- A simplex is its own list with weight 1, as in CTurbSSTSolver::P1KineDiffusion. ---*/
      std::vector<P1Mixed::Simplex> own(1);
      for (unsigned short a = 0; a < nNodes; ++a) own[0].nodes[a] = a;
      own[0].weight = 1.0;
      const auto& list = (element->GetnNodes() == nNodes) ? own : geometry.GetMixedSimplices(element->GetVTK_Type());
      su2double cellSum = 0.0;
      for (const auto& entry : list) {
        const su2double* coord[4];
        unsigned long point[4];
        su2double kNode[4], res[4], grad[4][3];
        for (unsigned short a = 0; a < nNodes; ++a) {
          point[a] = element->GetNode(entry.nodes[a]);
          coord[a] = geometry.nodes->GetCoord(point[a]);
          kNode[a] = 0.3 + 0.7 * coord[a][0] - 0.2 * coord[a][1] + ((nDim == 3) ? 0.4 * coord[a][2] : 0.0);
        }
        const su2double size = fabs(P1Simplex::ShapeGradients(nDim, coord, grad));
        P1SSTMatched::KineDiffusion(nDim, size, grad, kNode, D, res);
        for (unsigned short a = 0; a < nNodes; ++a) {
          R[point[a]] += entry.weight * res[a];
          cellSum += entry.weight * res[a];
        }
        /*--- Shares Dt/((d+1) theta_a) summed with theta_a give Dt for any Dt and theta (E1). ---*/
        const su2double Dt = 0.37 * size, theta[4] = {1.3, 0.8, 1.1, 0.9};
        su2double back = 0.0;
        for (unsigned short a = 0; a < nNodes; ++a) back += theta[a] * Dt / (nNodes * theta[a]);
        shareWorst = fmax(shareWorst, fabs(back - Dt));
      }
      cellWorst = fmax(cellWorst, fabs(cellSum));
    }
    /*--- Interior nodes: a linear k with constant D gives zero (the split averages are consistent with the simplices
     * and with each other across the quad faces, P1_MIXED.md X2). ---*/
    su2double interiorWorst = 0.0;
    for (auto i = 0ul; i < geometry.GetnPointDomain(); ++i) {
      if (geometry.nodes->GetPhysicalBoundary(i)) continue;
      interiorWorst = fmax(interiorWorst, fabs(R[i]));
    }
    INFO("nDim " << nDim);
    CHECK(GlobalMax(cellWorst) < 1e-13);
    CHECK(GlobalMax(shareWorst) < 1e-15);
    CHECK(GlobalMax(interiorWorst) < 1e-12);
  }
}

/*--- SST matched k with MUSCL_TURB (SSTPATHS_PLAN.md 2): the face k is the U-MUSCL value of the k row (reconstruct with
 * EDGE_SCALAR as CScalarFlux_SST) on the upwind side, with the bounds and strong-node fallbacks of MusclFaceKine. ---*/
namespace {
/*--- The matched flux with a given face k: Fhat(T(k_i) U_i, T(k_j) U_j) + kFace Fhat_rho e_E. ---*/
void MatchedEdgeFluxFace(int nDim, const su2double* Ui, const su2double* Uj, su2double ki, su2double kj, const su2double* n,
                         su2double lam, su2double kFace, su2double* F) {
  su2double Hi[5], Hj[5];
  for (int v = 0; v < nDim + 2; ++v) { Hi[v] = Ui[v]; Hj[v] = Uj[v]; }
  Hi[nDim + 1] -= Ui[0] * ki;
  Hj[nDim + 1] -= Uj[0] * kj;
  HatEdgeFlux(nDim, Hi, Hj, n, lam, F);
  F[nDim + 1] += kFace * F[0];
}

/*--- One reconstructed scalar with the all(iVar) accessor of the MUSCL helpers. ---*/
struct KineValue {
  static constexpr size_t nVar = 1;
  Vector<su2double, 1> all;
};

/*--- U-MUSCL face values of k on the edge from 0 to 1 (vector x_1 - x_0), as the k row reconstructs them. ---*/
void MusclKine(int nDim, const su2double* x01, const su2double (*gradK)[3], su2double k0, su2double k1, LIMITER limiter,
               const su2double* pointLim, su2double kappa, su2double& kL, su2double& kR) {
  C3DDoubleMatrix gradient(2, 1, nDim);
  su2activematrix lim(2, 1);
  Vector<su2double, 3> edge3;
  for (int s = 0; s < 2; ++s) {
    for (int d = 0; d < nDim; ++d) gradient(s, 0, d) = gradK[s][d];
    lim(s, 0) = pointLim[s];
  }
  CPair<KineValue> face;
  face.i.all(0) = k0;
  face.j.all(0) = k1;
  if (nDim == 2) {
    Vector<su2double, 2> edge;
    for (int d = 0; d < 2; ++d) edge(d) = x01[d];
    reconstruct<1, MusclLimiter::EDGE_SCALAR>(0ul, 1ul, edge, gradient, lim, limiter, 0, face, kappa, su2double(1.0));
  } else {
    for (int d = 0; d < 3; ++d) edge3(d) = x01[d];
    reconstruct<1, MusclLimiter::EDGE_SCALAR>(0ul, 1ul, edge3, gradient, lim, limiter, 0, face, kappa, su2double(1.0));
  }
  kL = face.i.all(0);
  kR = face.j.all(0);
}
}  // namespace

TEST_CASE("P1 SST matched MUSCL_TURB: face k, free stream with a k jump, uniform k, fallbacks, entropy identity, L Jhat T", "[P1Flux]") {
  std::mt19937 gen(31337);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const su2double lo = 1e-10, hi = 1e10;
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (const LIMITER limiter : {LIMITER::NONE, LIMITER::VAN_ALBADA_EDGE, LIMITER::VENKATAKRISHNAN}) {
      for (int trial = 0; trial < 40; ++trial) {
        su2double x01[3] = {u(gen), u(gen), u(gen)}, n[3] = {u(gen), u(gen), u(gen)}, gradK[2][3], pointLim[2];
        for (int s = 0; s < 2; ++s) {
          for (int d = 0; d < 3; ++d) gradK[s][d] = 0.2 * u(gen);
          pointLim[s] = 0.5 * (1.0 + u(gen));
        }
        su2double k[2] = {0.2 * exp(u(gen)), 0.2 * exp(u(gen))};
        const su2double kappa = 0.3 * u(gen);
        su2double kL, kR;
        MusclKine(nDim, x01, gradK, k[0], k[1], limiter, pointLim, kappa, kL, kR);

        /*--- (b) uniform k with zero gradient: the face value is k exactly. ---*/
        {
          const su2double zeroGrad[2][3] = {{0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
          su2double uL, uR;
          MusclKine(nDim, x01, zeroGrad, k[0], k[0], limiter, pointLim, kappa, uL, uR);
          for (const su2double m : {0.4, -0.6}) {
            CHECK(P1SSTMatched::MusclFaceKine(m, uL, uR, k[0], k[0], su2double(0.0), su2double(0.0), lo, hi) == k[0]);
          }
        }
        /*--- (c) fallbacks: a strong-k upwind node and a face value out of the bounds give the node value. ---*/
        CHECK(P1SSTMatched::MusclFaceKine(su2double(0.5), kL, kR, k[0], k[1], su2double(1.0), su2double(0.0), lo, hi) == k[0]);
        CHECK(P1SSTMatched::MusclFaceKine(su2double(-0.5), kL, kR, k[0], k[1], su2double(0.0), su2double(1.0), lo, hi) == k[1]);
        CHECK(P1SSTMatched::MusclFaceKine(su2double(0.5), su2double(-1.0), kR, k[0], k[1], su2double(0.0), su2double(0.0), lo, hi) == k[0]);
        CHECK(P1SSTMatched::MusclFaceKine(su2double(0.5), kL, kR, k[0], k[1], su2double(0.0), su2double(0.0), lo, hi) ==
              ((kL < lo) ? k[0] : kL));

        /*--- (a) uniform (rho, u, p) with a k jump: the hat rows do not see k, the energy row differs by kFace m. ---*/
        const su2double rho = exp(u(gen)), p = exp(u(gen));
        su2double vel[3] = {u(gen), u(gen), u(gen)}, vel2 = 0.0;
        for (int d = 0; d < nDim; ++d) vel2 += vel[d] * vel[d];
        su2double U[2][5];
        for (int s = 0; s < 2; ++s) {
          U[s][0] = rho;
          for (int d = 0; d < nDim; ++d) U[s][d + 1] = rho * vel[d];
          U[s][nDim + 1] = p / (kGamma - 1.0) + 0.5 * rho * vel2 + rho * k[s];
        }
        su2double F[5], Fhat[5], H[5];
        for (int v = 0; v < nVar; ++v) H[v] = U[0][v];
        H[nVar - 1] -= rho * k[0];
        HatEdgeFlux(nDim, H, H, n, 0.7, Fhat);
        const su2double kFace0 = P1SSTMatched::MusclFaceKine(Fhat[0], kL, kR, k[0], k[1], su2double(0.0), su2double(0.0), lo, hi);
        MatchedEdgeFluxFace(nDim, U[0], U[1], k[0], k[1], n, 0.7, kFace0, F);
        for (int v = 0; v < nVar - 1; ++v) CHECK(F[v] == Approx(Fhat[v]).margin(1e-12 * (1.0 + fabs(Fhat[v]))));
        CHECK(F[nVar - 1] - kFace0 * F[0] == Approx(Fhat[nVar - 1]).margin(1e-12 * (1.0 + fabs(Fhat[nVar - 1]))));

        /*--- Random states for (d) and (e). ---*/
        for (int s = 0; s < 2; ++s) {
          const su2double r = exp(u(gen)), q = exp(u(gen));
          su2double w2 = 0.0;
          U[s][0] = r;
          for (int d = 0; d < nDim; ++d) { const su2double v = u(gen); U[s][d + 1] = r * v; w2 += v * v; }
          U[s][nDim + 1] = q / (kGamma - 1.0) + 0.5 * r * w2 + r * k[s];
        }
        MatchedEdgeFluxFace(nDim, U[0], U[1], k[0], k[1], n, 0.7, 0.0, F);
        const su2double m = F[0];
        if (fabs(m) < 1e-3) continue;
        const su2double kFace = P1SSTMatched::MusclFaceKine(m, kL, kR, k[0], k[1], su2double(0.0), su2double(0.0), lo, hi);
        MatchedEdgeFluxFace(nDim, U[0], U[1], k[0], k[1], n, 0.7, kFace, F);

        /*--- (d) the edge production of the coupled scheme (v_K = -v_E) is that of the hat flux. ---*/
        {
          su2double w0[5], w1[5], Hh[2][5];
          State5 S0, S1;
          for (int v = 0; v < nVar; ++v) { S0[v] = U[0][v]; S1[v] = U[1][v]; }
          HatEntropyVariables(nDim, S0, k[0], w0);
          HatEntropyVariables(nDim, S1, k[1], w1);
          for (int s = 0; s < 2; ++s) {
            for (int v = 0; v < nVar; ++v) Hh[s][v] = U[s][v];
            Hh[s][nVar - 1] -= U[s][0] * k[s];
          }
          HatEdgeFlux(nDim, Hh[0], Hh[1], n, 0.7, Fhat);
          su2double coupled = 0.0, hat = 0.0;
          const su2double Fk = kFace * F[0];
          for (int v = 0; v < nVar - 1; ++v) { coupled += (w1[v] - w0[v]) * F[v]; hat += (w1[v] - w0[v]) * Fhat[v]; }
          coupled += (w1[nVar - 1] - w0[nVar - 1]) * (F[nVar - 1] - Fk);
          hat += (w1[nVar - 1] - w0[nVar - 1]) * Fhat[nVar - 1];
          CHECK(coupled == Approx(hat).margin(1e-12 * (1.0 + fabs(hat))));
        }

        /*--- (e) FD of the matched flux with the face k frozen = L(kFace) Jhat T(k_side) (D1). ---*/
        for (int side = 0; side < 2; ++side) {
          su2double Hs[2][5];
          for (int s = 0; s < 2; ++s) {
            for (int v = 0; v < nVar; ++v) Hs[s][v] = U[s][v];
            Hs[s][nVar - 1] -= U[s][0] * k[s];
          }
          su2activematrix J(nVar, nVar), Jfd(nVar, nVar);
          const su2double h = 1e-6;
          for (int jv = 0; jv < nVar; ++jv) {
            su2double Hp[2][5], Hm[2][5], Up[2][5], Um[2][5], Fp[5], Fm[5];
            for (int s = 0; s < 2; ++s)
              for (int v = 0; v < nVar; ++v) { Hp[s][v] = Hm[s][v] = Hs[s][v]; Up[s][v] = Um[s][v] = U[s][v]; }
            Hp[side][jv] += h; Hm[side][jv] -= h;
            HatEdgeFlux(nDim, Hp[0], Hp[1], n, 0.7, Fp);
            HatEdgeFlux(nDim, Hm[0], Hm[1], n, 0.7, Fm);
            for (int iv = 0; iv < nVar; ++iv) J(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
            Up[side][jv] += h; Um[side][jv] -= h;
            MatchedEdgeFluxFace(nDim, Up[0], Up[1], k[0], k[1], n, 0.7, kFace, Fp);
            MatchedEdgeFluxFace(nDim, Um[0], Um[1], k[0], k[1], n, 0.7, kFace, Fm);
            for (int iv = 0; iv < nVar; ++iv) Jfd(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
          }
          P1SSTMatched::TransformJacobian(nVar, J, kFace, k[side]);
          for (int iv = 0; iv < nVar; ++iv)
            for (int jv = 0; jv < nVar; ++jv) CHECK(J(iv, jv) == Approx(Jfd(iv, jv)).margin(1e-6 * (1.0 + fabs(Jfd(iv, jv)))));
        }
      }
    }
  }
}

/*--- SST matched k on moving meshes (SSTPATHS_PLAN.md 3): GRID_ENTROPY_P1 + GCL_EXACT_P1 on the moved dual, the
 * entropy conservative central part with its grid term -ubar g_ik (AleFlux) on the hat states, closure C-ALE at every
 * boundary face, the dual-time GCL terms U G_i (flow) and (rho k) G_i (k row, the P1 grid flux), at a common state. ---*/
namespace {
ale::State StateFromConservative(int nDim, const su2double* U) {
  ale::State S;
  S.rho = U[0];
  su2double m2 = 0.0;
  for (int d = 0; d < nDim; ++d) { S.vel[d] = U[d + 1] / U[0]; m2 += U[d + 1] * U[d + 1]; }
  S.p = (kGamma - 1.0) * (U[nDim + 1] - 0.5 * m2 / U[0]);
  return S;
}
}  // namespace

TEST_CASE("P1 SST matched on moving meshes: free stream with a k jump, uniform k, entropy balance, ALE Jacobian", "[P1Flux]") {
  const std::string options = "TIME_DOMAIN= YES\nTIME_MARCHING= DUAL_TIME_STEPPING-2ND_ORDER\nTIME_STEP= 0.01\n"
                              "GRID_MOVEMENT= RIGID_MOTION\nCONV_NUM_METHOD_FLOW= JST\nEDGE_FORM_EC_FLUX= YES\n"
                              "BC_WEAK_P1= YES\nGCL_EXACT_P1= YES\nGRID_ENTROPY_P1= YES\nMOD_CENTROIDS= YES\nEDGE_FORM_P1= YES\n";
  for (int nDim : {2, 3}) {
    const std::string name = "p1_sst_moving_" + std::to_string(nDim) + "d.su2";
    WriteSimplexMesh(name, nDim, (nDim == 2) ? 8 : 3, 0.4, 1.0);
    MeshCase test(name, options);
    auto& geometry = *test.geometry;
    const auto config = test.config.get();
    const unsigned short nVar = nDim + 2;
    const su2double dt = 0.01, step = 0.1;
    config->SetDelta_UnstTimeND(dt);
    const auto X0 = StoreCoord(geometry);
    auto move = [&](su2double s) {
      const su2double c = cos(0.8 * s), sn = sin(0.8 * s);
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        su2double d[3] = {}, y[3] = {};
        Displacement(nDim, X0[iPoint].data(), d);
        for (int iDim = 0; iDim < nDim; ++iDim) y[iDim] = X0[iPoint][iDim] + s * d[iDim] - 0.5;
        geometry.nodes->SetCoord(iPoint, 0, 0.5 + c * y[0] - sn * y[1]);
        geometry.nodes->SetCoord(iPoint, 1, 0.5 + sn * y[0] + c * y[1]);
        if (nDim == 3) geometry.nodes->SetCoord(iPoint, 2, 0.5 + y[2]);
      }
      geometry.SetControlVolume(config, UPDATE);
      geometry.SetBoundControlVolume(config, UPDATE);
      geometry.SetBoundCVCoeffs(config, UPDATE);
      geometry.UpdateP1FluxCoefficients(config);
    };
    move(0.5 - 2 * step);
    geometry.nodes->SetVolume_n();
    geometry.nodes->SetCoord_n();
    move(0.5 - step);
    geometry.nodes->SetVolume_nM1();
    geometry.nodes->SetVolume_n();
    geometry.nodes->SetCoord_n1();
    geometry.nodes->SetCoord_n();
    move(0.5);
    for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
      const auto* x = geometry.nodes->GetCoord(iPoint);
      const auto* x_n = geometry.nodes->GetCoord_n(iPoint);
      const auto* x_n1 = geometry.nodes->GetCoord_n1(iPoint);
      for (int iDim = 0; iDim < nDim; ++iDim)
        geometry.nodes->SetGridVel(iPoint, iDim, (1.5 * x[iDim] - 2.0 * x_n[iDim] + 0.5 * x_n1[iDim]) / dt);
    }
    geometry.UpdateSweptFluxP1(config);
    su2activevector G;
    geometry.SetGridFluxP1(config, G);
    const su2double kInf = 0.04;

    /*--- Coupled residual (flow rows R incl. U G, k row Rk incl. rho k G) of states with k, and the hat residual. ---*/
    auto residual = [&](const std::vector<ale::State>& state, const std::vector<su2double>& k, bool farField,
                        std::vector<State5>& R, std::vector<su2double>& Rk, su2double& pairSum) {
      R.assign(geometry.GetnPoint(), State5{});
      Rk.assign(geometry.GetnPoint(), 0.0);
      pairSum = 0.0;
      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto iPoint = geometry.edges->GetNode(iEdge, 0), kPoint = geometry.edges->GetNode(iEdge, 1);
        const su2double* normal = geometry.edges->GetFormNormal()[iEdge];
        const su2double* formE = geometry.edges->GetFormE()[iEdge];
        const auto* v_i = geometry.nodes->GetGridVel(iPoint);
        const auto* v_k = geometry.nodes->GetGridVel(kPoint);
        su2double gridFlux = geometry.edges->GetFormSwept()[iEdge];
        for (int iDim = 0; iDim < nDim; ++iDim)
          gridFlux += 0.5 * (v_i[iDim] + v_k[iDim]) * normal[iDim] + (v_k[iDim] - v_i[iDim]) * formE[iDim];
        su2double flux[5];
        ale::AleFlux(nDim, kGamma, state[iPoint], state[kPoint], normal, gridFlux, flux);
        const su2double kFlux = P1SSTMatched::PairKine(flux[0], k[iPoint], k[kPoint]);
        flux[nVar - 1] += kFlux;
        for (unsigned short v = 0; v < nVar; ++v) { R[iPoint][v] += flux[v]; R[kPoint][v] -= flux[v]; }
        Rk[iPoint] += kFlux;
        Rk[kPoint] -= kFlux;
      }
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) pairSum += Rk[iPoint];
      const auto inf = GlobalState(12345, nDim);
      for (auto iMarker = 0u; iMarker < geometry.GetnMarker(); ++iMarker) {
        if (config->GetMarker_All_KindBC(iMarker) == SEND_RECEIVE) continue;
        for (auto iElem = 0ul; iElem < geometry.GetnElem_Bound(iMarker); ++iElem) {
          const auto* face = geometry.bound[iMarker][iElem];
          const auto nFaceNodes = face->GetnNodes();
          unsigned long points[3] = {};
          ale::State faceState[3];
          su2double faceVel[3][3] = {}, faceRes[3][5];
          for (unsigned short a = 0; a < nFaceNodes; ++a) {
            points[a] = face->GetNode(a);
            faceState[a] = state[points[a]];
            for (int iDim = 0; iDim < nDim; ++iDim) faceVel[a][iDim] = geometry.nodes->GetGridVel(points[a])[iDim];
          }
          const su2double kappa = geometry.BoundaryFaceKappa(config, nFaceNodes, points, face->getNormal());
          ale::FaceResidual(nDim, nFaceNodes, kGamma, farField ? &inf : nullptr, face->getNormal(), faceState, faceVel,
                            kappa, faceRes);
          for (unsigned short a = 0; a < nFaceNodes; ++a) {
            /*--- Closure C rule of Weak_BC_Residual: k_b = k_a out, k_inf in (far field), k_a at walls. ---*/
            su2double mp = 0.0, in = 0.0;
            const su2double m = faceRes[a][0];
            const su2double kb = P1SSTMatched::FaceKine(m, k[points[a]], farField ? kInf : k[points[a]], mp, in);
            faceRes[a][nVar - 1] += kb * m;
            for (unsigned short v = 0; v < nVar; ++v) R[points[a]][v] += faceRes[a][v];
            Rk[points[a]] += k[points[a]] * mp + in;
          }
        }
      }
      /*--- Dual-time GCL terms at the common state: U G_i (U with k in the energy) and (rho k) G_i. ---*/
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        su2double U[5];
        ale::Conservative(nDim, kGamma, state[iPoint], U);
        U[nVar - 1] += state[iPoint].rho * k[iPoint];
        for (unsigned short v = 0; v < nVar; ++v) R[iPoint][v] += U[v] * G[iPoint];
        Rk[iPoint] += state[iPoint].rho * k[iPoint] * G[iPoint];
      }
    };

    for (int farField = 0; farField < 2; ++farField) {
      std::vector<ale::State> state(geometry.GetnPoint());
      const auto uniform = GlobalState(12345, nDim);
      std::vector<su2double> kJump(geometry.GetnPoint()), kUniform(geometry.GetnPoint(), kInf);
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        const auto gi = geometry.nodes->GetGlobalIndex(iPoint);
        state[iPoint] = farField ? uniform : GlobalState(gi, nDim);
        kJump[iPoint] = kInf * (1.0 + 0.9 * sin(1.3 * gi));
      }
      const std::vector<su2double> zero(geometry.GetnPoint(), 0.0);
      std::vector<State5> R, Rh, Ru;
      std::vector<su2double> Rk, Rkh, Rku;
      su2double pairSum = 0.0, dummy = 0.0;
      residual(state, kJump, farField, R, Rk, pairSum);
      residual(state, zero, farField, Rh, Rkh, dummy);
      residual(state, kUniform, farField, Ru, Rku, dummy);
      su2double worstHat = 0.0, worstFree = 0.0, worstUniform = 0.0, scale = 1e-30, coupled = 0.0, hatRate = 0.0, mag = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
        /*--- The k changes only the energy row, by the k row: R_E - R_k = Rhat_E, the other rows equal. ---*/
        for (unsigned short v = 0; v + 1 < nVar; ++v) worstHat = std::max(worstHat, fabs(R[iPoint][v] - Rh[iPoint][v]));
        /*--- (The k = 0 run has k_b = k_inf on far-field inflow, so its own k row is taken out as well.) ---*/
        worstHat = std::max(worstHat, fabs(R[iPoint][nVar - 1] - Rk[iPoint] - (Rh[iPoint][nVar - 1] - Rkh[iPoint])));
        for (unsigned short v = 0; v < nVar; ++v) scale = std::max(scale, fabs(Rh[iPoint][v]) + fabs(R[iPoint][v]));
        scale = std::max(scale, fabs(Rk[iPoint]));
        /*--- Uniform k: R_k = k R_rho with every boundary and GCL term (far field: k = k_inf). ---*/
        worstUniform = std::max(worstUniform, fabs(Rku[iPoint] - kInf * Ru[iPoint][0]));
        /*--- Free stream: the coupled rows vanish (hat free stream, X = R_k). ---*/
        if (farField) {
          for (unsigned short v = 0; v + 1 < nVar; ++v) worstFree = std::max(worstFree, fabs(R[iPoint][v]));
          worstFree = std::max(worstFree, fabs(R[iPoint][nVar - 1] - Rk[iPoint]));
        }
        /*--- Entropy balance at walls (Theorem A10): -sum w.(R_rho, R_m, R_E - R_k) - sum rho G = 0 with the spatial
         * residuals (the GCL terms U G and rho k G taken out again). ---*/
        su2double w[5], Uh[5];
        ale::EntropyVariables(nDim, kGamma, state[iPoint], w);
        ale::Conservative(nDim, kGamma, state[iPoint], Uh);
        const su2double rk = state[iPoint].rho * kJump[iPoint];
        coupled -= state[iPoint].rho * G[iPoint];
        hatRate -= state[iPoint].rho * G[iPoint];
        for (unsigned short v = 0; v + 1 < nVar; ++v) {
          coupled -= w[v] * (R[iPoint][v] - Uh[v] * G[iPoint]);
          hatRate -= w[v] * (Rh[iPoint][v] - Uh[v] * G[iPoint]);
        }
        coupled -= w[nVar - 1] * ((R[iPoint][nVar - 1] - (Uh[nVar - 1] + rk) * G[iPoint]) - (Rk[iPoint] - rk * G[iPoint]));
        hatRate -= w[nVar - 1] * ((Rh[iPoint][nVar - 1] - Uh[nVar - 1] * G[iPoint]) - Rkh[iPoint]);
        for (unsigned short v = 0; v < nVar; ++v) mag += fabs(w[v] * Rh[iPoint][v]);
        mag += fabs(state[iPoint].rho * G[iPoint]);
      }
      INFO("nDim " << nDim << (farField ? " far field" : " walls"));
      CHECK(GlobalMax(worstHat) < 1e-11 * GlobalMax(scale));
      CHECK(GlobalMax(worstUniform) < 1e-11 * GlobalMax(scale));
      CHECK(fabs(GlobalSum(pairSum)) < 1e-11 * GlobalMax(scale));
      if (farField) {
        CHECK(GlobalMax(worstFree) < 1e-10 * GlobalMax(scale));
      } else {
        CHECK(fabs(GlobalSum(coupled) - GlobalSum(hatRate)) < 1e-11 * GlobalSum(mag));
        CHECK(fabs(GlobalSum(hatRate)) < 1e-8 * GlobalSum(mag));
      }
    }

    /*--- ALE edge Jacobian: FD of the matched AleFlux with k_up frozen = L(k_up) Jhat T(k) (D1 with the grid term). ---*/
    std::mt19937 gen(4711 + nDim);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    for (int trial = 0; trial < 20; ++trial) {
      su2double U[2][5], k[2], n[3] = {u(gen), u(gen), u(gen)};
      for (int s = 0; s < 2; ++s) {
        const su2double rho = exp(0.3 * u(gen)), p = exp(0.3 * u(gen));
        su2double vel2 = 0.0;
        k[s] = 0.1 * exp(u(gen));
        U[s][0] = rho;
        for (int d = 0; d < nDim; ++d) { const su2double v = 0.5 * u(gen); U[s][d + 1] = rho * v; vel2 += v * v; }
        U[s][nDim + 1] = p / (kGamma - 1.0) + 0.5 * rho * vel2 + rho * k[s];
      }
      const su2double g = 0.7 * u(gen);
      auto hatFlux = [&](const su2double (*H)[5], su2double* F) {
        ale::AleFlux(nDim, kGamma, StateFromConservative(nDim, H[0]), StateFromConservative(nDim, H[1]), n, g, F);
      };
      su2double H[2][5];
      for (int s = 0; s < 2; ++s) {
        for (int v = 0; v < nVar; ++v) H[s][v] = U[s][v];
        H[s][nVar - 1] -= U[s][0] * k[s];
      }
      su2double F0[5];
      hatFlux(H, F0);
      if (fabs(F0[0]) < 1e-3) continue;
      const su2double kUp = P1SSTMatched::KUpwind(F0[0], k[0], k[1]);
      for (int side = 0; side < 2; ++side) {
        su2activematrix J(nVar, nVar), Jfd(nVar, nVar);
        const su2double h = 1e-6;
        for (int jv = 0; jv < nVar; ++jv) {
          su2double Hp[2][5], Hm[2][5], Fp[5], Fm[5];
          for (int s = 0; s < 2; ++s) for (int v = 0; v < nVar; ++v) Hp[s][v] = Hm[s][v] = H[s][v];
          Hp[side][jv] += h; Hm[side][jv] -= h;
          hatFlux(Hp, Fp);
          hatFlux(Hm, Fm);
          for (int iv = 0; iv < nVar; ++iv) J(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
          /*--- The matched flux w.r.t. U of this side, k frozen: hat state T(k) U, plus kUp times the mass row. ---*/
          for (int s = 0; s < 2; ++s) for (int v = 0; v < nVar; ++v) Hp[s][v] = Hm[s][v] = U[s][v];
          Hp[side][jv] += h; Hm[side][jv] -= h;
          for (int s = 0; s < 2; ++s) { Hp[s][nVar - 1] -= Hp[s][0] * k[s]; Hm[s][nVar - 1] -= Hm[s][0] * k[s]; }
          hatFlux(Hp, Fp);
          hatFlux(Hm, Fm);
          Fp[nVar - 1] += kUp * Fp[0];
          Fm[nVar - 1] += kUp * Fm[0];
          for (int iv = 0; iv < nVar; ++iv) Jfd(iv, jv) = (Fp[iv] - Fm[iv]) / (2 * h);
        }
        P1SSTMatched::TransformJacobian(nVar, J, kUp, k[side]);
        for (int iv = 0; iv < nVar; ++iv)
          for (int jv = 0; jv < nVar; ++jv) CHECK(J(iv, jv) == Approx(Jfd(iv, jv)).margin(1e-6 * (1.0 + fabs(Jfd(iv, jv)))));
      }
    }
  }
}

/*--- SST matched k with AXISYMMETRIC (SSTPATHS_PLAN.md 5): the inviscid source of CSourceAxisymmetric_Flow (v/r form
 * and the axis form rho dv/dr, blended by alpha), with k in the total energy, against its hat form. ---*/
namespace {
void AxiSource(int nDim, const su2double* U, su2double k, su2double y, su2double dvdr, su2double alpha, su2double V,
               su2double* S) {
  su2double m2 = 0.0;
  for (int d = 0; d < nDim; ++d) m2 += U[d + 1] * U[d + 1];
  const su2double p = (kGamma - 1.0) * (U[nDim + 1] - 0.5 * m2 / U[0] - U[0] * k);
  const su2double H = (U[nDim + 1] + p) / U[0];
  const su2double yinv = 1.0 / y, rho = U[0], u = U[1] / U[0];
  const su2double stdS[4] = {yinv * V * U[2], yinv * V * U[1] * U[2] / U[0], yinv * V * U[2] * U[2] / U[0], yinv * V * H * U[2]};
  const su2double gradS[4] = {V * rho * dvdr, V * rho * u * dvdr, 0.0, V * rho * H * dvdr};
  for (int v = 0; v < 4; ++v) S[v] = (1.0 - alpha) * gradS[v] + alpha * stdS[v];
}
}  // namespace

TEST_CASE("P1 SST matched AXISYMMETRIC: S_E = Shat_E + k S_rho in both forms, uniform k, entropy identity, Jacobian", "[P1Flux]") {
  std::mt19937 gen(8642);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  const int nDim = 2, nVar = 4;
  for (int trial = 0; trial < 200; ++trial) {
    const su2double alpha = (trial % 3 == 0) ? 1.0 : (trial % 3 == 1) ? 0.0 : 0.5 * (1.0 + u(gen));
    const su2double y = 0.2 + exp(u(gen)), dvdr = u(gen), V = 0.3 * exp(u(gen));
    const su2double rho = exp(0.4 * u(gen)), p = exp(0.4 * u(gen)), k = 0.2 * exp(u(gen));
    const su2double vel[2] = {u(gen), u(gen)};
    su2double U[4], Uhat[4];
    U[0] = rho;
    U[1] = rho * vel[0];
    U[2] = rho * vel[1];
    U[3] = p / (kGamma - 1.0) + 0.5 * rho * (vel[0] * vel[0] + vel[1] * vel[1]) + rho * k;
    for (int v = 0; v < nVar; ++v) Uhat[v] = U[v];
    Uhat[3] -= rho * k;
    su2double S[4], Shat[4];
    AxiSource(nDim, U, k, y, dvdr, alpha, V, S);
    AxiSource(nDim, Uhat, 0.0, y, dvdr, alpha, V, Shat);

    /*--- Free stream with a k jump: (rho, u, p) fixed, the k changes only S_E, by k S_rho (the matched k row). ---*/
    for (int v = 0; v < nVar - 1; ++v) CHECK(S[v] == Approx(Shat[v]).margin(1e-14 * (1.0 + fabs(Shat[v]))));
    CHECK(S[3] - k * S[0] == Approx(Shat[3]).margin(1e-13 * (1.0 + fabs(Shat[3]))));

    /*--- Entropy identity: v.(S, k S_rho) = w.Shat; in the v/r form w.Shat = (V v / y) eta (no production). ---*/
    State5 Us;
    for (int v = 0; v < nVar; ++v) Us[v] = U[v];
    su2double w[5];
    HatEntropyVariables(nDim, Us, k, w);
    su2double coupled = 0.0, hat = 0.0;
    for (int v = 0; v < nVar - 1; ++v) { coupled += w[v] * S[v]; hat += w[v] * Shat[v]; }
    coupled += w[3] * (S[3] - k * S[0]);
    hat += w[3] * Shat[3];
    CHECK(coupled == Approx(hat).margin(1e-13 * (1.0 + fabs(hat))));
    if (alpha == 1.0) {
      const su2double eta = -rho * (log(p) - kGamma * log(rho)) / (kGamma - 1.0);
      CHECK(hat == Approx(V * vel[1] * eta / y).margin(1e-12 * (1.0 + fabs(hat))));
    }

    /*--- Jacobians with k frozen: dS/dU = L(k) dShat/dUhat T(k) (D1 with k_up = k_i), and the k-row diagonal
     * d(k S_rho)/d(rho k) = S_rho/rho at a frozen flow. ---*/
    su2activematrix J(nVar, nVar), Jfd(nVar, nVar);
    const su2double h = 1e-6;
    for (int jv = 0; jv < nVar; ++jv) {
      su2double Up[4], Um[4], Sp[4], Sm[4];
      for (int v = 0; v < nVar; ++v) { Up[v] = Uhat[v]; Um[v] = Uhat[v]; }
      Up[jv] += h; Um[jv] -= h;
      AxiSource(nDim, Up, 0.0, y, dvdr, alpha, V, Sp);
      AxiSource(nDim, Um, 0.0, y, dvdr, alpha, V, Sm);
      for (int iv = 0; iv < nVar; ++iv) J(iv, jv) = (Sp[iv] - Sm[iv]) / (2 * h);
      for (int v = 0; v < nVar; ++v) { Up[v] = U[v]; Um[v] = U[v]; }
      Up[jv] += h; Um[jv] -= h;
      AxiSource(nDim, Up, k, y, dvdr, alpha, V, Sp);
      AxiSource(nDim, Um, k, y, dvdr, alpha, V, Sm);
      for (int iv = 0; iv < nVar; ++iv) Jfd(iv, jv) = (Sp[iv] - Sm[iv]) / (2 * h);
    }
    P1SSTMatched::TransformJacobian(nVar, J, k, k);
    for (int iv = 0; iv < nVar; ++iv)
      for (int jv = 0; jv < nVar; ++jv) CHECK(J(iv, jv) == Approx(Jfd(iv, jv)).margin(1e-6 * (1.0 + fabs(Jfd(iv, jv)))));
    const su2double rk = rho * k;
    const su2double fd = ((rk + h) / rho * S[0] - (rk - h) / rho * S[0]) / (2 * h);
    CHECK(fd == Approx(S[0] / rho).margin(1e-8));
  }
}

/*--- BC_ENTROPY_P1_STRONG_SLIP (ROE_TECNO_PLAN.md 6.8): the per-point projector P = I - Q^T Q of P1StrongSlip. ---*/
TEST_CASE("Strong slip: wall-normal basis, projector, entropy identity and Jacobian rows", "[P1Flux]") {
  namespace pss = P1StrongSlip;
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> uni(-1.0, 1.0);
  const su2double pi = 4.0 * atan(1.0);

  /*--- P as a matrix on the momentum components (iVel = 1 of a 5-vector). ---*/
  auto projector = [&](unsigned short nDim, unsigned short nq, const su2double (*Q)[3], su2double (*P)[3]) {
    for (unsigned short c = 0; c < nDim; ++c) {
      su2double v[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
      v[1 + c] = 1.0;
      pss::SlipProject(nDim, nq, Q, 1, v);
      for (unsigned short r = 0; r < nDim; ++r) P[r][c] = v[1 + r];
    }
  };

  struct Case { unsigned short nDim, nNormals, rank; su2double n[4][3]; };
  const su2double a1 = 1.0 * pi / 180.0, a5 = 5.0 * pi / 180.0;
  const std::vector<Case> cases = {
    {2, 1, 1, {{0.0, -1.0, 0.0}}},
    {2, 2, 2, {{0.0, -1.0, 0.0}, {1.0, 0.0, 0.0}}},
    {2, 2, 1, {{0.0, -1.0, 0.0}, {sin(a1), -cos(a1), 0.0}}},          /*--- nearly parallel: one direction ---*/
    {2, 2, 2, {{0.0, -1.0, 0.0}, {sin(a5), -cos(a5), 0.0}}},          /*--- 5 deg: two directions ---*/
    {3, 2, 2, {{0.3, -0.9, 0.2}, {0.0, 0.0, 1.0}}},                   /*--- oblique wall meeting a symmetry plane ---*/
    {3, 3, 3, {{1.0, 0.2, 0.0}, {0.1, 1.0, 0.3}, {0.0, 0.4, 1.0}}},
    {3, 4, 3, {{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {0.5, 0.5, 0.5}}},
    {3, 2, 1, {{0.0, 0.0, -1.0}, {0.0, sin(a1), -cos(a1)}}},
  };

  for (const auto& cs : cases) {
    su2double n[4][3] = {{0.0}};
    for (unsigned short a = 0; a < cs.nNormals; ++a) {
      su2double norm = 0.0;
      for (unsigned short d = 0; d < 3; ++d) norm += cs.n[a][d] * cs.n[a][d];
      for (unsigned short d = 0; d < 3; ++d) n[a][d] = cs.n[a][d] / sqrt(norm);
    }
    su2double Q[3][3] = {{0.0}};
    const auto nq = pss::SlipBasis(cs.nDim, cs.nNormals, n, Q);
    REQUIRE(nq == cs.rank);
    /*--- Orthonormal rows. ---*/
    for (unsigned short r = 0; r < nq; ++r)
      for (unsigned short t = 0; t < nq; ++t) {
        su2double dot = 0.0;
        for (unsigned short d = 0; d < cs.nDim; ++d) dot += Q[r][d] * Q[t][d];
        CHECK(dot == Approx(r == t ? 1.0 : 0.0).margin(1e-14));
      }
    su2double P[3][3] = {{0.0}};
    projector(cs.nDim, nq, Q, P);
    /*--- Symmetric, idempotent, trace = nDim - rank. ---*/
    su2double trace = 0.0;
    for (unsigned short r = 0; r < cs.nDim; ++r) {
      trace += P[r][r];
      for (unsigned short c = 0; c < cs.nDim; ++c) {
        CHECK(P[r][c] == Approx(P[c][r]).margin(1e-14));
        su2double pp = 0.0;
        for (unsigned short k = 0; k < cs.nDim; ++k) pp += P[r][k] * P[k][c];
        CHECK(pp == Approx(P[r][c]).margin(1e-14));
      }
    }
    CHECK(trace == Approx(cs.nDim - nq).margin(1e-13));
    /*--- The first normal is removed exactly, a dropped (nearly parallel) one up to sin 2.5 deg. ---*/
    for (unsigned short a = 0; a < cs.nNormals; ++a) {
      su2double v[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
      for (unsigned short d = 0; d < cs.nDim; ++d) v[1 + d] = n[a][d];
      pss::SlipProject(cs.nDim, nq, Q, 1, v);
      su2double rest = 0.0;
      for (unsigned short d = 0; d < cs.nDim; ++d) rest += v[1 + d] * v[1 + d];
      CHECK(sqrt(rest) <= ((a == 0) ? 1e-14 : sqrt(pss::PARALLEL_SIN2) + 1e-14));
    }

    for (int trial = 0; trial < 20; ++trial) {
      const unsigned short nVar = cs.nDim + 2;
      /*--- Entropy identity at a tangent state: w . P(r) = w . r. ---*/
      P1BoundaryClosure::EsState S;
      S.rho = exp(0.5 * uni(gen)); S.p = exp(0.5 * uni(gen));
      su2double m[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
      for (unsigned short d = 0; d < cs.nDim; ++d) m[1 + d] = uni(gen);
      CHECK(pss::SlipPenetration(cs.nDim, nq, Q, 1, m, 0.0) <= 1.0 + 1e-14);
      pss::SlipProject(cs.nDim, nq, Q, 1, m);
      /*--- After the projection Q m is roundoff; relative to a reference momentum 1 (m may itself be roundoff at
       * rank = nDim). ---*/
      CHECK(pss::SlipPenetration(cs.nDim, nq, Q, 1, m, 1.0) <= 1e-14);
      for (unsigned short d = 0; d < cs.nDim; ++d) S.vel[d] = m[1 + d];
      su2double w[5] = {0.0};
      P1BoundaryClosure::EsEntropyVariables(cs.nDim, kGamma, S, w);
      su2double r[5] = {0.0}, Pr[5] = {0.0};
      for (unsigned short v = 0; v < nVar; ++v) Pr[v] = r[v] = uni(gen);
      pss::SlipProject(cs.nDim, nq, Q, 1, Pr);
      su2double wr = 0.0, wPr = 0.0, scale = 0.0;
      for (unsigned short v = 0; v < nVar; ++v) {
        wr += w[v] * r[v]; wPr += w[v] * Pr[v]; scale += fabs(w[v] * r[v]);
      }
      CHECK(fabs(wr - wPr) <= 1e-14 * (1.0 + scale));
      /*--- Non-momentum components untouched. ---*/
      CHECK(Pr[0] == r[0]);
      CHECK(Pr[nVar - 1] == r[nVar - 1]);

      /*--- Jacobian rows: P(J) x = P(J x). ---*/
      su2double J[25] = {0.0}, x[5] = {0.0}, Jx[5] = {0.0}, PJx[5] = {0.0};
      for (unsigned short v = 0; v < nVar * nVar; ++v) J[v] = uni(gen);
      for (unsigned short v = 0; v < nVar; ++v) x[v] = uni(gen);
      for (unsigned short i = 0; i < nVar; ++i)
        for (unsigned short j = 0; j < nVar; ++j) Jx[i] += J[i * nVar + j] * x[j];
      pss::SlipProjectRows(cs.nDim, nVar, nq, Q, 1, J);
      for (unsigned short i = 0; i < nVar; ++i)
        for (unsigned short j = 0; j < nVar; ++j) PJx[i] += J[i * nVar + j] * x[j];
      pss::SlipProject(cs.nDim, nq, Q, 1, Jx);
      for (unsigned short i = 0; i < nVar; ++i) CHECK(PJx[i] == Approx(Jx[i]).margin(1e-14));
    }
  }
  su2double zero[5] = {0.0, 0.0, 0.0, 0.0, 0.0}, Qz[3][3] = {{0.0, 1.0, 0.0}};
  CHECK(pss::SlipPenetration(2, 1, Qz, 1, zero, 0.0) == 0.0);
  su2double mz[5] = {0.0, 0.0, 3.0, 0.0, 0.0};
  CHECK(pss::SlipPenetration(2, 1, Qz, 1, mz, 0.0) == Approx(1.0));
  CHECK(pss::SlipPenetration(2, 1, Qz, 1, mz, 6.0) == Approx(0.5));
}

/*--- EULER_WALL_CREASE_NORMALS (ROE_TECNO_PLAN.md 6.14): CreaseGroups::SubspaceGradientCorrection. Rank 1 equals Blazek's
 * correction (detail::correctGradient); rank 2 does not depend on the basis of the subspace S (two oblique crease normals
 * and two different orthonormal bases give the same result), is idempotent, removes the normal derivatives of the
 * scalars along both original normals and makes the velocity gradient invariant under R = I - 2 P_S. ---*/
TEST_CASE("Euler-wall crease normals: subspace gradient correction", "[P1Flux]") {
  namespace cg = CreaseGroups;
  std::mt19937 gen(515);
  std::uniform_real_distribution<double> uni(-1.0, 1.0);
  auto unit = [](su2double* v) {
    const su2double n = GeometryToolbox::Norm(3, v);
    for (int d = 0; d < 3; ++d) v[d] /= n;
  };
  for (int trial = 0; trial < 20; ++trial) {
    su2double G0[5][3];
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) G0[v][d] = uni(gen);
    /*--- Rank 1: Blazek. ---*/
    su2double n[3] = {uni(gen), uni(gen), uni(gen)};
    unit(n);
    su2double A[5][3], B[5][3];
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) A[v][d] = B[v][d] = G0[v][d];
    su2double Q1[3][3] = {{n[0], n[1], n[2]}};
    detail::correctGradient<3>(0, 5, 1, n, A);
    cg::SubspaceGradientCorrection<3>(0, 5, 1, 1, Q1, B);
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) CHECK(A[v][d] == Approx(B[v][d]).margin(1e-13));
    /*--- Rank 2 from two oblique normals (a wedge), two bases (Gram-Schmidt in both orders). ---*/
    su2double n1[3] = {uni(gen), uni(gen), uni(gen)}, n2[3] = {uni(gen), uni(gen), uni(gen)};
    unit(n1);
    unit(n2);
    su2double L12[2][3] = {{n1[0], n1[1], n1[2]}, {n2[0], n2[1], n2[2]}};
    su2double L21[2][3] = {{n2[0], n2[1], n2[2]}, {n1[0], n1[1], n1[2]}};
    su2double Qa[3][3] = {{0.0}}, Qb[3][3] = {{0.0}};
    REQUIRE(cg::Basis(3, 2, L12, Qa) == 2);
    REQUIRE(cg::Basis(3, 2, L21, Qb) == 2);
    su2double C[5][3], D[5][3];
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) C[v][d] = D[v][d] = G0[v][d];
    cg::SubspaceGradientCorrection<3>(0, 5, 1, 2, Qa, C);
    cg::SubspaceGradientCorrection<3>(0, 5, 1, 2, Qb, D);
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) CHECK(C[v][d] == Approx(D[v][d]).margin(1e-13));
    /*--- Idempotent. ---*/
    cg::SubspaceGradientCorrection<3>(0, 5, 1, 2, Qa, D);
    for (int v = 0; v < 5; ++v)
      for (int d = 0; d < 3; ++d) CHECK(C[v][d] == Approx(D[v][d]).margin(1e-13));
    /*--- Scalars: no derivative along either original normal. ---*/
    for (const int v : {0, 4}) {
      CHECK(fabs(GeometryToolbox::DotProduct(3, C[v], n1)) < 1e-13);
      CHECK(fabs(GeometryToolbox::DotProduct(3, C[v], n2)) < 1e-13);
    }
    /*--- Velocity gradient invariant under R = I - 2 P_S: R G R = G. ---*/
    su2double P[3][3] = {{0.0}}, R[3][3], RG[3][3] = {{0.0}};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        for (int r = 0; r < 2; ++r) P[i][j] += Qa[r][i] * Qa[r][j];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) R[i][j] = ((i == j) ? 1.0 : 0.0) - 2.0 * P[i][j];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        for (int k = 0; k < 3; ++k) RG[i][j] += R[i][k] * C[1 + k][j];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) {
        su2double RGR = 0.0;
        for (int k = 0; k < 3; ++k) RGR += RG[i][k] * R[k][j];
        CHECK(RGR == Approx(C[1 + i][j]).margin(1e-13));
      }
  }
}

/*--- BC_ENTROPY_P1_STRONG_SLIP crease groups (ROE_TECNO_PLAN.md 6.11, item 2): P1StrongSlip::SlipFaceGroups. ---*/
TEST_CASE("Strong slip: crease groups of the incident wall faces", "[P1Flux]") {
  namespace pss = P1StrongSlip;
  const su2double pi = 4.0 * atan(1.0);
  /*--- 3D fan of 6 triangles around the point 0 (other nodes 1..6 on a ring), face f = (0, f+1, f+2 mod 6); the ring
   * node k at angle 60 k deg, height z_k. Returns the groups and checks the summed normal of each group. ---*/
  auto fan = [&](const su2double* z, su2double (*groupN)[3]) {
    su2double x[7][3] = {{0.0, 0.0, 0.0}};
    for (unsigned short k = 0; k < 6; ++k) {
      x[k + 1][0] = cos(pi * k / 3.0); x[k + 1][1] = sin(pi * k / 3.0); x[k + 1][2] = z[k];
    }
    su2double N[6][3];
    unsigned long other[6][3] = {{0}};
    unsigned short nOther[6];
    for (unsigned short f = 0; f < 6; ++f) {
      const unsigned short a = f + 1, b = (f + 1) % 6 + 1;
      su2double u[3], v[3];
      for (unsigned short d = 0; d < 3; ++d) { u[d] = x[a][d]; v[d] = x[b][d]; }
      N[f][0] = 0.5 * (u[1] * v[2] - u[2] * v[1]);
      N[f][1] = 0.5 * (u[2] * v[0] - u[0] * v[2]);
      N[f][2] = 0.5 * (u[0] * v[1] - u[1] * v[0]);
      other[f][0] = a; other[f][1] = b; nOther[f] = 2;
    }
    return pss::SlipFaceGroups(3, 6, N, other, nOther, groupN);
  };
  su2double g[32][3];
  /*--- Flat and gently curved: one group (the vertex normal is kept). ---*/
  const su2double flat[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, bump[6] = {-0.3, -0.2, -0.4, -0.3, -0.1, -0.5};
  CHECK(fan(flat, g) == 1);
  CHECK(fan(bump, g) == 1);
  CHECK(g[0][2] > 0.0);
  /*--- Sharp edge along the ring nodes 1 and 4 (x axis): the half y > 0 folded down to a thin wedge, the half y < 0
   * flat: faces 0-2 (y >= 0) and 3-5 fold by more than 90 deg across the edges 0-1 and 0-4 -> two groups with the
   * normals of the two halves. ---*/
  const su2double wedge = 164.0 * pi / 180.0;
  su2double xr[7][3] = {{0.0, 0.0, 0.0}};
  for (unsigned short k = 0; k < 6; ++k) {
    const su2double c = cos(pi * k / 3.0), s = sin(pi * k / 3.0);
    xr[k + 1][0] = c;
    xr[k + 1][1] = (s > 1e-12) ? s * cos(wedge) : s;
    xr[k + 1][2] = (s > 1e-12) ? s * sin(wedge) : 0.0;
  }
  {
    su2double N[6][3];
    unsigned long other[6][3] = {{0}};
    unsigned short nOther[6];
    for (unsigned short f = 0; f < 6; ++f) {
      const unsigned short a = f + 1, b = (f + 1) % 6 + 1;
      const su2double* u = xr[a]; const su2double* v = xr[b];
      N[f][0] = 0.5 * (u[1] * v[2] - u[2] * v[1]);
      N[f][1] = 0.5 * (u[2] * v[0] - u[0] * v[2]);
      N[f][2] = 0.5 * (u[0] * v[1] - u[1] * v[0]);
      other[f][0] = a; other[f][1] = b; nOther[f] = 2;
    }
    const auto n = pss::SlipFaceGroups(3, 6, N, other, nOther, g);
    REQUIRE(n == 2);
    /*--- Each group normal is parallel to the normals of its faces; the two together give rank 2 in SlipBasis, so the
     * slip velocity is along the edge (x axis). ---*/
    for (unsigned short q = 0; q < 2; ++q) {
      const su2double ng = sqrt(g[q][0] * g[q][0] + g[q][1] * g[q][1] + g[q][2] * g[q][2]);
      unsigned short nPar = 0;
      for (unsigned short f = 0; f < 6; ++f) {
        const su2double nf = sqrt(N[f][0] * N[f][0] + N[f][1] * N[f][1] + N[f][2] * N[f][2]);
        const su2double c = (g[q][0] * N[f][0] + g[q][1] * N[f][1] + g[q][2] * N[f][2]) / (ng * nf);
        if (c > 1.0 - 1e-12) ++nPar;
      }
      CHECK(nPar == 3);
    }
    su2double unit[2][3], Q[3][3];
    for (unsigned short q = 0; q < 2; ++q) {
      const su2double ng = sqrt(g[q][0] * g[q][0] + g[q][1] * g[q][1] + g[q][2] * g[q][2]);
      for (unsigned short d = 0; d < 3; ++d) unit[q][d] = g[q][d] / ng;
    }
    REQUIRE(pss::SlipBasis(3, 2, unit, Q) == 2);
    su2double m[5] = {0.0, 0.3, -0.7, 0.4, 0.0};
    pss::SlipProject(3, 2, Q, 1, m);
    CHECK(fabs(m[2]) < 1e-14);
    CHECK(fabs(m[3]) < 1e-14);
    CHECK(m[1] == Approx(0.3).margin(1e-14));
    /*--- With the vertex normal alone (sum of all faces, the bisector) the slip plane contains a velocity that crosses
     * the faces almost normally: t = nbar x e_x, |t . n_f| > 0.9 for the faces of both halves. ---*/
    su2double S[3] = {0.0, 0.0, 0.0};
    for (unsigned short f = 0; f < 6; ++f)
      for (unsigned short d = 0; d < 3; ++d) S[d] += N[f][d];
    const su2double t[3] = {0.0, S[2], -S[1]}, nt = sqrt(S[1] * S[1] + S[2] * S[2]);
    for (unsigned short f = 0; f < 6; ++f) {
      const su2double nf = sqrt(N[f][0] * N[f][0] + N[f][1] * N[f][1] + N[f][2] * N[f][2]);
      CHECK(fabs(t[0] * N[f][0] + t[1] * N[f][1] + t[2] * N[f][2]) / (nt * nf) > 0.9);
    }
  }
  /*--- A fold of exactly 90 deg or less is not a crease (N_f . N_g > 0 required to join; 90 deg gives 0 -> split). ---*/
  {
    su2double N[2][3] = {{0.0, 0.0, 1.0}, {0.0, sin(0.4 * pi), cos(0.4 * pi)}};
    unsigned long other[2][3] = {{1, 2, 0}, {2, 3, 0}};
    unsigned short nOther[2] = {2, 2};
    CHECK(pss::SlipFaceGroups(3, 2, N, other, nOther, g) == 1);
    N[1][1] = 1.0; N[1][2] = 0.0;
    CHECK(pss::SlipFaceGroups(3, 2, N, other, nOther, g) == 2);
    /*--- Not adjacent (no common other node): never joined. ---*/
    other[1][0] = 5; other[1][1] = 6;
    N[1][1] = 0.0; N[1][2] = 1.0;
    CHECK(pss::SlipFaceGroups(3, 2, N, other, nOther, g) == 2);
  }
  /*--- Acute chain (Codex review 1 of 6.11): adjacent products positive, N_0 . N_2 < 0. The pairwise rule keeps face 2
   * apart, and every group normal is inside the dual cone of its faces (n . N_f >= |N_f|^2). ---*/
  {
    const su2double r3 = sqrt(3.0);
    su2double N[3][3] = {{0.0, 0.0, 1.0}, {0.5 * r3, 0.0, 0.5}, {r3, 3.0, -2.0}};
    unsigned long other[3][3] = {{1, 2, 0}, {2, 3, 0}, {3, 4, 0}};
    unsigned short nOther[3] = {2, 2, 2};
    REQUIRE(pss::SlipFaceGroups(3, 3, N, other, nOther, g) == 2);
    CHECK(g[0][0] == Approx(0.5 * r3));
    CHECK(g[1][1] == Approx(3.0));
    for (unsigned short f = 0; f < 3; ++f) {
      const unsigned short q = (f < 2) ? 0 : 1;
      const su2double nf2 = N[f][0] * N[f][0] + N[f][1] * N[f][1] + N[f][2] * N[f][2];
      CHECK(g[q][0] * N[f][0] + g[q][1] * N[f][1] + g[q][2] * N[f][2] >= nf2 - 1e-14);
    }
  }
  /*--- 2D: the two segments of a point; a thin wedge (164 deg fold) splits, a smooth wall does not. ---*/
  {
    su2double N[2][3] = {{0.0, -1.0, 0.0}, {sin(0.1), -cos(0.1), 0.0}};
    unsigned long other[2][3] = {{1, 0, 0}, {2, 0, 0}};
    unsigned short nOther[2] = {1, 1};
    CHECK(pss::SlipFaceGroups(2, 2, N, other, nOther, g) == 1);
    CHECK(g[0][0] == Approx(sin(0.1)).margin(1e-15));
    N[1][0] = sin(wedge); N[1][1] = -cos(wedge);
    CHECK(N[0][0] * N[1][0] + N[0][1] * N[1][1] < 0.0);
    CHECK(pss::SlipFaceGroups(2, 2, N, other, nOther, g) == 2);
  }
}

TEST_CASE("Crease groups: order-independent groups at corners", "[P1Flux]") {
  /*--- Groups of a fan of faces for every permutation of the face order (all n! orders): the partition (canonical: groups
   * numbered in the order of the first face of the original order) must not depend on the order. Returns it. ---*/
  auto partition = [&](unsigned short nDim, unsigned short n, const su2double (*N)[3], const unsigned long (*edge)[3],
                       const unsigned short* nEdge) {
    std::vector<unsigned short> perm(n), ref;
    for (unsigned short f = 0; f < n; ++f) perm[f] = f;
    bool first = true, same = true;
    do {
      su2double Np[32][3], g[32][3];
      unsigned long ep[32][3] = {{0}};
      unsigned short nep[32], fg[32];
      for (unsigned short a = 0; a < n; ++a) {
        for (unsigned short d = 0; d < 3; ++d) Np[a][d] = N[perm[a]][d];
        for (unsigned short k = 0; k < 3; ++k) ep[a][k] = edge[perm[a]][k];
        nep[a] = nEdge[perm[a]];
      }
      CreaseGroups::FaceGroups(nDim, n, Np, ep, nep, g, fg);
      std::vector<unsigned short> byFace(n), canon(n), slot(32, 99);
      for (unsigned short a = 0; a < n; ++a) byFace[perm[a]] = fg[a];
      unsigned short next = 0;
      for (unsigned short f = 0; f < n; ++f) {
        if (slot[byFace[f]] == 99) slot[byFace[f]] = next++;
        canon[f] = slot[byFace[f]];
      }
      if (first) ref = canon;
      same = same && (canon == ref);
      first = false;
    } while (std::next_permutation(perm.begin(), perm.end()));
    CHECK(same);
    return ref;
  };
  auto rankOf = [&](unsigned short n, const su2double (*N)[3], const std::vector<unsigned short>& part) {
    su2double unit[32][3] = {{0.0}}, Q[3][3];
    unsigned short nG = 0;
    for (auto q : part) nG = std::max<unsigned short>(nG, q + 1);
    for (unsigned short q = 0; q < nG; ++q) {
      su2double s[3] = {0.0, 0.0, 0.0};
      for (unsigned short f = 0; f < n; ++f)
        if (part[f] == q) for (unsigned short d = 0; d < 3; ++d) s[d] += N[f][d];
      const su2double l = sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
      for (unsigned short d = 0; d < 3; ++d) unit[q][d] = s[d] / l;
    }
    return CreaseGroups::Basis(3, nG, unit, Q);
  };
  /*--- Closed fan of 6 faces around a point, face f adjacent to f + 1 (shared other node f + 1) and face 5 to face 0. ---*/
  unsigned long ring[6][3] = {{0}};
  unsigned short nRing[6];
  for (unsigned short f = 0; f < 6; ++f) {
    ring[f][0] = f + 1;
    ring[f][1] = (f + 1) % 6 + 1;
    nRing[f] = 2;
  }
  const su2double pi = 4.0 * atan(1.0);
  /*--- Box corner: three planes at 90 deg, two faces each (unequal areas): three groups, rank 3. ---*/
  {
    const su2double N[6][3] = {{1.0, 0, 0}, {0.4, 0, 0}, {0, 0.7, 0}, {0, 2.0, 0}, {0, 0, 0.3}, {0, 0, 1.1}};
    const auto part = partition(3, 6, N, ring, nRing);
    CHECK(part == std::vector<unsigned short>{0, 0, 1, 1, 2, 2});
    CHECK(rankOf(6, N, part) == 3);
  }
  /*--- Wing-tip-like corner: trailing edge along y, upper faces (0, 1) and lower faces (4, 5) of a 10 deg wedge (normals
   * (sin 5, 0, +-cos 5) tilted by e towards the cap; across the trailing edge between faces 5 and 0 they fold by about
   * 170 deg) and a cap (2, 3, normal y) at 90 - e deg to both halves. e = 5 deg (cap at 85 deg): the cap is compatible
   * with both halves, which are incompatible with each other; equal cosines: the cap forms its own group (rank 3). Cap
   * tilted 1 deg towards the upper half (84 / 86 deg): it joins the upper half (larger cosine; folds below 90 deg are
   * averaged), rank 2. e = -5 deg (cap at 95 deg to both): three groups, rank 3. Unequal face areas. ---*/
  for (const su2double capDeg : {85.0, 95.0}) {
    const su2double w = 5.0 * pi / 180.0, e = (90.0 - capDeg) * pi / 180.0;
    const su2double U[3] = {sin(w) * cos(e), sin(e), cos(w) * cos(e)};
    su2double N[6][3] = {{U[0], U[1], U[2]}, {0.6 * U[0], 0.6 * U[1], 0.6 * U[2]}, {0, 0.8, 0}, {0, 0.8, 0},
                         {0.6 * U[0], 0.6 * U[1], -0.6 * U[2]}, {U[0], U[1], -U[2]}};
    const auto part = partition(3, 6, N, ring, nRing);
    CHECK(part == std::vector<unsigned short>{0, 0, 1, 1, 2, 2});
    CHECK(rankOf(6, N, part) == 3);
    if (capDeg < 90.0) {
      const su2double t = pi / 180.0;
      N[2][1] = N[3][1] = 0.8 * cos(t);
      N[2][2] = N[3][2] = 0.8 * sin(t);
      const auto tilted = partition(3, 6, N, ring, nRing);
      CHECK(tilted == std::vector<unsigned short>{0, 0, 0, 0, 1, 1});
      CHECK(rankOf(6, N, tilted) == 2);
    }
  }
  /*--- Compatibility threshold: cosine 0.0005 (below COMPATIBLE_COS = 0.001) is a crease, cosine 0.002 is not. ---*/
  {
    const su2double t[2] = {0.0005, 0.002};
    for (unsigned short k = 0; k < 2; ++k) {
      const su2double N[2][3] = {{0.0, 0.0, 1.0}, {0.0, sqrt(1.0 - t[k] * t[k]), t[k]}};
      const unsigned long edge[2][3] = {{1, 2, 0}, {2, 3, 0}};
      const unsigned short nEdge[2] = {2, 2};
      const auto part = partition(3, 2, N, edge, nEdge);
      CHECK(part == (k == 0 ? std::vector<unsigned short>{0, 1} : std::vector<unsigned short>{0, 0}));
    }
  }
  /*--- ONERA M6 wing (hybrid mesh, 258969 points), point 46 (tip, trailing edge on the tip ridge z = 0) and point 47 (tip
   * ridge): corner vectors and other nodes of the incident faces. Lower faces (z component < 0) and upper faces fold by
   * 108 deg across the trailing edge and by 88 deg across the ridge; groups: lower and upper halves for every face order
   * (rank 2: the velocity along the sharp edge). The earlier greedy merge in face order gave 2 or 3 groups at point 46
   * depending on the order (3 for the sorted order: a group across the ridge, rank 3, zero velocity). ---*/
  {
    const su2double N[6][3] = {{-3.4527637101296927e-06, 0.00013549416073123523, -0.00015240393609880425},
                               {-3.425224979111915e-06, 0.00013441347941039864, 0.00023411606631673615},
                               {-5.6299153361818569e-06, 0.0001216527217636005, -0.00011034177632880386},
                               {-5.8212976089669138e-06, 0.0001257881612846936, 0.00012987386080468954},
                               {1.2126984884427711e-05, 0.00012108851495268514, -0.00012929906974200344},
                               {5.2382358223712074e-05, 0.00012513052349801823, 0.00017125460926028838}};
    const unsigned long edge[6][3] = {{45, 1441}, {3123, 45}, {1407, 47}, {47, 3121}, {1441, 1407}, {3121, 3123}};
    const unsigned short nEdge[6] = {2, 2, 2, 2, 2, 2};
    const auto part = partition(3, 6, N, edge, nEdge);
    CHECK(part == std::vector<unsigned short>{0, 1, 0, 1, 0, 1});
    CHECK(rankOf(6, N, part) == 2);
  }
  {
    const su2double N[7][3] = {{-5.6299153361818536e-06, 0.00012165272176360047, -0.00011034177632880187},
                               {-5.8212976089685045e-06, 0.00012578816128469322, 0.00012987386080468927},
                               {-5.8941065175494447e-06, 8.69062243930457e-05, -6.1310200144633052e-05},
                               {-5.53290568833489e-06, 8.158046378434997e-05, 4.8596030875096337e-05},
                               {7.18835195206529e-06, 9.514498481312483e-05, -7.9450342581273144e-05},
                               {5.3368426594275388e-05, 5.4546638530220041e-05, 0.00010323437735996845},
                               {-4.3552878196415469e-05, 9.095605988952612e-05, 0.0001297251427599337}};
    const unsigned long edge[7][3] = {{46, 1407}, {3121, 46}, {1391, 48}, {48, 3091}, {1407, 1391}, {3091, 3093}, {3093, 3121}};
    const unsigned short nEdge[7] = {2, 2, 2, 2, 2, 2, 2};
    const auto part = partition(3, 7, N, edge, nEdge);
    CHECK(part == std::vector<unsigned short>{0, 1, 0, 1, 0, 1, 1});
    CHECK(rankOf(7, N, part) == 2);
  }
}

/*--- JST_P1ES_JACOBIAN_DIAG.md 8.3: the split-pair pattern of EDGE_FORM_P1_MIXED holds both blocks of every split pair
 * (face and body diagonals of the non-simplex cells), and the edge-addressed blocks are the (i, j) and (j, i) blocks of
 * the pattern; with the plain pattern the edge map is the identity as before. ---*/
TEST_CASE("EDGE_FORM_P1_MIXED: split-pair Jacobian pattern and edge block addressing", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_mixed_pattern_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.2, 1.0);
    MeshCase test(mesh, MixedOptions);
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    const auto& splitNodes = geometry.edges->GetSplitNodes();
    /*--- Global counts only: a partition may hold no split pair (no REQUIRE that could stop one rank). ---*/
    auto globalSum = [](unsigned long x) {
      unsigned long y = 0;
      SU2_MPI::Allreduce(&x, &y, 1, MPI_UNSIGNED_LONG, MPI_SUM, SU2_MPI::GetComm());
      return y;
    };
    const auto nPairs = globalSum(splitNodes.size());
    INFO("nDim " << nDim << " split pairs " << nPairs);
    CHECK(nPairs > 0);
    const unsigned short nVar = nDim + 2;

    for (bool extended : {false, true}) {
      CSysMatrix<su2mixedfloat> J;
      J.SetSplitPairPattern(extended);
      J.Initialize(geometry.GetnPoint(), geometry.GetnPointDomain(), nVar, nVar, true, &geometry, test.config.get());
      unsigned long missingPairs = 0, wrongEdges = 0;
      for (const auto& pair : splitNodes) {
        missingPairs += (J.GetBlock(pair[0], pair[1]) == nullptr) + (J.GetBlock(pair[1], pair[0]) == nullptr);
      }
      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const auto iPoint = geometry.edges->GetNode(iEdge, 0), jPoint = geometry.edges->GetNode(iEdge, 1);
        su2mixedfloat *bii = nullptr, *bij = nullptr, *bji = nullptr, *bjj = nullptr;
        J.GetBlocks(iEdge, iPoint, jPoint, bii, bij, bji, bjj);
        wrongEdges += (bij != J.GetBlock(iPoint, jPoint)) + (bji != J.GetBlock(jPoint, iPoint)) +
                      (bii != J.GetBlock(iPoint, iPoint)) + (bjj != J.GetBlock(jPoint, jPoint));
      }
      /*--- The reset of each assembly clears the added non-edge blocks of the split-pair pattern. ---*/
      unsigned long notReset = 0;
      if (extended) {
        su2double ones[pbc::ES_NVAR * pbc::ES_NVAR];
        for (auto& v : ones) v = 1.0;
        for (const auto& pair : splitNodes) J.AddBlock(pair[0], pair[1], ones);
        J.SetValDiagonalZero();
        for (const auto& pair : splitNodes) {
          const auto* b = J.GetBlock(pair[0], pair[1]);
          for (unsigned short k = 0; k < nVar * nVar; ++k) notReset += (b[k] != 0.0);
        }
      }
      INFO("extended " << extended);
      CHECK(globalSum(wrongEdges) == 0);
      CHECK(globalSum(notReset) == 0);
      if (extended) CHECK(globalSum(missingPairs) == 0);
      else CHECK(globalSum(missingPairs) > 0);
    }
  }
}

/*--- Compare the bits of blocks accumulated via references and node pairs on both stored patterns. ---*/
TEST_CASE("P1 viscous block references match indexed writes on a mixed mesh", "[P1Flux]") {
  const std::string mesh = "p1_mixed_block_ref.su2";
  WriteMixedMesh(mesh, 3, 3, 0.2, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = *test.geometry;
  constexpr unsigned short nVar = 5;

  for (bool extended : {false, true}) {
    CAPTURE(extended);
    CSysMatrix<su2mixedfloat> indexed, cached;
    for (auto* matrix : {&indexed, &cached}) {
      matrix->SetSplitPairPattern(extended);
      matrix->Initialize(geometry.GetnPoint(), geometry.GetnPointDomain(), nVar, nVar, true, &geometry,
                         test.config.get());
    }

    for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
      const auto* element = geometry.elem[iElem];
      for (auto a = 0u; a < element->GetnNodes(); ++a) {
        const auto row = element->GetNode(a);
        if (!geometry.nodes->GetDomain(row)) continue;
        for (auto b = 0u; b < element->GetnNodes(); ++b) {
          const auto col = element->GetNode(b);
          su2double values[nVar][nVar];
          const su2double* rows[nVar];
          for (auto i = 0u; i < nVar; ++i) {
            rows[i] = values[i];
            for (auto j = 0u; j < nVar; ++j) values[i][j] = 0.1 * (1 + iElem + a + 2 * b + 3 * i + 5 * j);
          }

          const auto ref = cached.GetBlockRef(row, col);
          const auto expected = indexed.GetBlockView(row, col);
          const auto actual = cached.GetBlockView(row, col);
          CHECK(static_cast<bool>(expected) == (ref != decltype(cached)::BlockRef::Absent));
          auto checkEntries = [&] {
            if (!expected) return;
            for (auto i = 0u; i < nVar; ++i) {
              for (auto j = 0u; j < nVar; ++j) {
                const auto x = expected(i, j), y = actual(i, j);
                CHECK(std::memcmp(&x, &y, sizeof(x)) == 0);
              }
            }
          };
          indexed.AddBlock(row, col, rows);
          cached.AddBlock(ref, rows);
          indexed.AddBlock(row, col, rows, 0.625);
          cached.AddBlock(ref, rows, 0.625);
          checkEntries();
          indexed.SubtractBlock(row, col, rows);
          cached.SubtractBlock(ref, rows);
          checkEntries();
        }
      }
    }
  }
}

TEST_CASE("P1 viscous point states match per-simplex gathers after each refresh", "[P1Flux]") {
  if constexpr (!std::is_same_v<su2double, passivedouble>) return;

  struct TestNodes {
    su2double shift = 0.0;
    su2double GetDensity(unsigned long i) const { return 1.0 + 0.1 * i + shift; }
    su2double GetPressure(unsigned long i) const { return 1.0 + 0.2 * i; }
    su2double GetVelocity(unsigned long i, unsigned short d) const { return 0.1 * (i + d); }
    su2double GetEddyViscosity(unsigned long i) const { return i % 2 ? 0.04 : -0.02; }
    su2double GetLaminarViscosity(unsigned long i) const { return 0.01 * (i + 1); }
    su2double GetThermalConductivity(unsigned long) const { return 0.03; }
    su2double GetSpecificHeatCp(unsigned long) const { return 2.45; }
    su2double GetSolution(unsigned long i, unsigned long) const { return 0.05 * i + shift; }
  } nodes;

  const pve::TransportLaw law{true, 0.3, true, 0.72};
  const su2double prandtlTurb = 0.9;
  const auto sameBits = [](const su2double& a, const su2double& b) {
    const auto x = SU2_TYPE::GetValue(a), y = SU2_TYPE::GetValue(b);
    return std::memcmp(&x, &y, sizeof(x)) == 0;
  };
  const unsigned long point[2][4] = {{0, 2, 1, 4}, {2, 4, 3, 1}};
  std::array<pve::PointState, 5> cache;

  for (const unsigned short nDim : {2, 3}) {
    for (bool full : {true, false, true}) {
      nodes.shift += 0.125;
      const auto* turbNodes = full ? &nodes : nullptr;
      const auto* transport = full ? &law : nullptr;
      for (auto i = 0ul; i < cache.size(); ++i)
        cache[i].Set(nodes, turbNodes, i, nDim, prandtlTurb, kGamma, kGas, true, transport);

      for (const auto& simplex : point) {
        for (unsigned short a = 0; a <= nDim; ++a) {
          const auto i = simplex[a];
          CAPTURE(nDim, full, i);
          pve::NodeState fresh;
          pve::GatherNode(nodes, i, nDim, prandtlTurb, fresh);
          if (turbNodes) fresh.k = turbNodes->GetSolution(i, 0);
          pve::EntropyJacobianRow dwdu[pve::MAXNVAR];
          pve::EntropyVariableJacobian(nDim, kGamma, fresh, dwdu);
          if (transport) pve::GatherTransportDerivatives(nodes, i, kGas, *transport, fresh);

          const auto& stored = cache[i].node;
          for (const auto field : {&pve::NodeState::rho, &pve::NodeState::p, &pve::NodeState::mu,
                                   &pve::NodeState::kappa, &pve::NodeState::dmudT, &pve::NodeState::dkappadT,
                                   &pve::NodeState::mut, &pve::NodeState::k})
            CHECK(sameBits(stored.*field, fresh.*field));
          for (unsigned short d = 0; d < nDim; ++d) CHECK(sameBits(stored.vel[d], fresh.vel[d]));
          for (unsigned short row = 0; row < nDim + 2; ++row)
            for (unsigned short col = 0; col < nDim + 2; ++col)
              CHECK(sameBits(cache[i].dwdu[row][col], dwdu[row][col]));
        }
      }
    }
  }
}

/*--- Check geometry and wall terms against recomputation, including after a coordinate update. ---*/
TEST_CASE("P1 viscous simplex geometry cache matches recomputation on a mixed mesh", "[P1Flux]") {
  const std::string mesh = "p1_mixed_simplex_geometry.su2";
  WriteMixedMesh(mesh, 3, 3, 0.2, 1.0);
  MeshCase test(mesh, MixedOptions);
  auto& geometry = *test.geometry;
  geometry.UpdateP1FluxCoefficients(test.config.get());

  for (bool moved : {false, true}) {
    CAPTURE(moved);
    if (moved) {
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint)
        geometry.nodes->SetCoord(iPoint, 0, 2.0 * geometry.nodes->GetCoord(iPoint, 0));
      geometry.UpdateP1FluxCoefficients(test.config.get());
    }
    geometry.PrepareP1SimplexGeometry(true);
    for (auto iElem = 0ul; iElem < geometry.GetnElem(); ++iElem) {
      CAPTURE(iElem);
      const auto* element = geometry.elem[iElem];
      const auto* cached = geometry.GetP1SimplexGeometry(iElem);
      if constexpr (!std::is_same<su2double, passivedouble>::value) {
        CHECK(cached == nullptr);
        continue;
      }
      CHECK(cached != nullptr);
      if (!cached) continue;

      auto checkSimplex = [&](const std::array<unsigned short, 4>& localNodes) {
        const su2double* coord[4];
        for (auto a = 0u; a < 4; ++a) coord[a] = geometry.nodes->GetCoord(element->GetNode(localNodes[a]));
        P1Simplex::Geometry fresh;
        fresh.Set(3, coord);
        CHECK(*cached == fresh);

        pve::NodeState state[4];
        su2double dwdu[4][5][5];
        for (auto a = 0u; a < 4; ++a) {
          state[a].rho = 1.0 + 0.1 * a;
          state[a].p = 0.9 + 0.2 * a;
          state[a].vel[0] = 0.1 * (a + 1);
          state[a].mu = 0.02;
          state[a].kappa = 0.03;
          state[a].k = 0.01 * (a + 1);
          pve::EntropyVariableJacobian(3, kGamma, state[a], dwdu[a]);
        }
        pve::Element original, reused;
        REQUIRE(original.Set(3, coord, state, kGas) > 0.0);
        REQUIRE(reused.SetFromGeometry(3, *cached, state, kGas) > 0.0);
        constexpr unsigned short faceNodes[3] = {1, 2, 3};
        su2double normal[3], cachedNormal[3];
        pve::WallFaceNormal(3, coord, 0, faceNodes, normal);
        pve::WallFaceNormal(3, coord, 0, faceNodes, cachedNormal);
        auto wall = [&](const pve::Element& E, const su2double* N, auto& residual, auto& jacobian) {
          pve::NoSlipWall(E, 3, faceNodes, N, true, 1.1, 1, pve::NOSLIP_SIPG, pve::NOSLIP_PENALTY,
                          residual, dwdu, jacobian);
        };
        su2double residual[4][5], cachedResidual[4][5], jacobian[4][4][5][5], cachedJacobian[4][4][5][5];
        wall(original, normal, residual, jacobian);
        wall(reused, cachedNormal, cachedResidual, cachedJacobian);
        CHECK(std::memcmp(residual, cachedResidual, sizeof(residual)) == 0);
        CHECK(std::memcmp(jacobian, cachedJacobian, sizeof(jacobian)) == 0);
        ++cached;
      };
      if (element->GetnNodes() == 4) {
        checkSimplex({0, 1, 2, 3});
      } else {
        for (const auto& entry : geometry.GetMixedSimplices(element->GetVTK_Type())) checkSimplex(entry.nodes);
      }
    }
  }
}

/*--- JST_P1ES_JACOBIAN_DIAG.md 8.3: the split-pair blocks of the mean flux are the Ismail-Roe Jacobian at equal states,
 * EsIsmailRoeJacobian(S, S, n) = (0.5 A(U).n, 0.5 A(U).n), the derivative of 0.5 (F_i + F_k).n. ---*/
TEST_CASE("EDGE_FORM_P1_MIXED: split-pair mean-flux blocks are the Ismail-Roe Jacobian at equal states", "[P1Flux]") {
  std::mt19937 gen(9606);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  su2double worst = 0.0;
  for (int nDim : {2, 3}) {
    const int nVar = nDim + 2;
    for (int trial = 0; trial < 50; ++trial) {
      const pbc::EsState S = JacRandomState(gen, nDim, 0.5, 0.8);
      su2double n[3] = {0.0, 0.0, 0.0};
      for (int d = 0; d < nDim; ++d) n[d] = u(gen);
      su2double jl[pbc::ES_NVAR][pbc::ES_NVAR], jr[pbc::ES_NVAR][pbc::ES_NVAR];
      pbc::EsIsmailRoeJacobian(nDim, kGamma, S, S, n, jl, jr);
      su2double U[pbc::ES_NVAR] = {0.0};
      pbc::EsConservative(nDim, kGamma, S, U);
      auto halfFlux = [&](const pbc::EsState& s, su2double* f) {
        su2double un = 0.0, v2 = 0.0;
        for (int d = 0; d < nDim; ++d) {
          un += s.vel[d] * n[d];
          v2 += s.vel[d] * s.vel[d];
        }
        const su2double H = kGamma * s.p / ((kGamma - 1.0) * s.rho) + 0.5 * v2;
        f[0] = 0.5 * s.rho * un;
        for (int d = 0; d < nDim; ++d) f[d + 1] = 0.5 * (s.rho * s.vel[d] * un + s.p * n[d]);
        f[nDim + 1] = 0.5 * s.rho * H * un;
      };
      su2double ref = 0.0, err = 0.0;
      for (int c = 0; c < nVar; ++c) {
        const su2double h = 1e-6 * std::max(su2double(1.0), su2double(fabs(U[c])));
        su2double Up[pbc::ES_NVAR], Um[pbc::ES_NVAR];
        for (int v = 0; v < nVar; ++v) Up[v] = Um[v] = U[v];
        Up[c] += h;
        Um[c] -= h;
        su2double fp[pbc::ES_NVAR], fm[pbc::ES_NVAR];
        halfFlux(JacStateOf(nDim, Up), fp);
        halfFlux(JacStateOf(nDim, Um), fm);
        for (int v = 0; v < nVar; ++v) {
          const su2double fd = (fp[v] - fm[v]) / (2.0 * h);
          err = std::max({err, su2double(fabs(fd - jl[v][c])), su2double(fabs(fd - jr[v][c]))});
          ref = std::max(ref, su2double(fabs(fd)));
        }
      }
      worst = std::max(worst, err / ref);
    }
  }
  INFO("worst relative error " << worst);
  CHECK(worst < 1e-6);
}

/*--- EDGE_FORM_P1_MIXED_DISS (MIXED_DIAG_SOURCE_CHECK.md, section 3.3): the JST term of the true edges on the split
 * pairs (face and body diagonals) of EDGE_FORM_P1_MIXED, P1PairJST as called by CEulerSolver::SplitEdgeResidual. ---*/
namespace {

namespace pjst = P1PairJST;

/*--- Random nodal JST data: state (rho, u, p) with its dissipated variables (rho, rho u, rho H), Laplacian, sensor,
 * nodal spectral radius, true-edge neighbour count and weak-wall flag. ---*/
pjst::Node RandomPairNode(std::mt19937& gen, int nDim) {
  std::uniform_real_distribution<double> u(-1.0, 1.0), pos(0.5, 2.0), unit(0.0, 1.0);
  pjst::Node N;
  const su2double rho = pos(gen), p = pos(gen);
  su2double v2 = 0.0;
  for (int d = 0; d < nDim; ++d) {
    N.vel[d] = 0.6 * u(gen);
    v2 += N.vel[d] * N.vel[d];
  }
  N.soundSpeed = sqrt(kGamma * p / rho);
  N.diss[0] = rho;
  for (int d = 0; d < nDim; ++d) N.diss[d + 1] = rho * N.vel[d];
  N.diss[nDim + 1] = rho * (kGamma * p / ((kGamma - 1.0) * rho) + 0.5 * v2);
  for (int v = 0; v < nDim + 2; ++v) N.lapl[v] = 0.1 * u(gen);
  N.sensor = unit(gen);
  N.lambda = 5.0 * pos(gen);
  N.nNeighbor = 4 + gen() % 12;
  N.wall = (gen() % 3 == 0) ? 1.0 : 0.0;
  return N;
}

/*--- Residual, Jacobian blocks and inviscid spectral sums of a model JST-P1 operator on a mesh, in the order of the
 * solver: true edges (central mean of the dissipated variables on n, JST on the dual normal), then the split pairs
 * (central part on n_ik, and with pairDiss the pair JST and the time-step term of AddSplitPairSpectralRadius, on the
 * edge projection of n_ik with aligned). ---*/
struct ModelOperator {
  std::vector<su2double> R, lambdaInv;
  std::map<std::pair<unsigned long, unsigned long>, std::array<su2double, 25>> J;
};

ModelOperator ModelJSTOperator(const CGeometry& g, const std::vector<pjst::Node>& node, const pjst::Params& par,
                               bool pairDiss, bool aligned = false) {
  const int nDim = g.GetnDim(), nVar = nDim + 2;
  ModelOperator op;
  op.R.assign(g.GetnPoint() * nVar, 0.0);
  op.lambdaInv.assign(g.GetnPoint(), 0.0);

  auto addPair = [&](unsigned long i, unsigned long k, const su2double* n, const su2double* nDiss, bool jst) {
    su2double flux[5] = {}, jac_i[5][5] = {}, jac_k[5][5] = {};
    su2double projVel = 0.0;
    for (int d = 0; d < nDim; ++d) projVel += 0.5 * (node[i].vel[d] + node[k].vel[d]) * n[d];
    for (int v = 0; v < nVar; ++v) {
      flux[v] = 0.5 * (node[i].diss[v] + node[k].diss[v]) * projVel;
      jac_i[v][v] = jac_k[v][v] = 0.5 * projVel;
    }
    if (jst) {
      pjst::AddPairDissipation(nDim, par, node[i], node[k], nDiss, flux, true, jac_i, jac_k);
      const su2double lam = pjst::SpectralRadius(nDim, node[i], node[k], nDiss);
      op.lambdaInv[i] += lam;
      op.lambdaInv[k] += lam;
    }
    auto& Jii = op.J[{i, i}];
    auto& Jik = op.J[{i, k}];
    auto& Jki = op.J[{k, i}];
    auto& Jkk = op.J[{k, k}];
    for (int v = 0; v < nVar; ++v) {
      op.R[i * nVar + v] += flux[v];
      op.R[k * nVar + v] -= flux[v];
      for (int w = 0; w < nVar; ++w) {
        Jii[v * nVar + w] += jac_i[v][w];
        Jik[v * nVar + w] += jac_k[v][w];
        Jki[v * nVar + w] -= jac_i[v][w];
        Jkk[v * nVar + w] -= jac_k[v][w];
      }
    }
  };
  for (auto iEdge = 0ul; iEdge < g.GetnEdge(); ++iEdge) {
    addPair(g.edges->GetNode(iEdge, 0), g.edges->GetNode(iEdge, 1), g.edges->GetFormNormal()[iEdge],
            g.edges->GetNormal(iEdge), true);
  }
  const auto& pairs = g.edges->GetSplitNodes();
  for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
    const auto i = pairs[iSplit][0], k = pairs[iSplit][1];
    const su2double* n = g.edges->GetSplitNormal()[iSplit];
    su2double buffer[3];
    const su2double* nDiss = pjst::DissipationNormal(nDim, aligned, n, g.nodes->GetCoord(i), g.nodes->GetCoord(k), buffer);
    addPair(i, k, n, nDiss, pairDiss);
  }
  return op;
}

bool BitwiseEqual(const ModelOperator& a, const ModelOperator& b) {
  auto same = [](const su2double* x, const su2double* y, size_t n) {
    return std::memcmp(x, y, n * sizeof(su2double)) == 0;
  };
  if (!same(a.R.data(), b.R.data(), a.R.size()) || !same(a.lambdaInv.data(), b.lambdaInv.data(), a.lambdaInv.size()))
    return false;
  if (a.J.size() != b.J.size()) return false;
  for (const auto& block : a.J) {
    const auto it = b.J.find(block.first);
    if ((it == b.J.end()) || !same(block.second.data(), it->second.data(), 25)) return false;
  }
  return true;
}

/*--- Stores the nodal spectral radii as CVariable::GetLambda for correctedSpectralRadius. ---*/
struct NodalLambda {
  su2activevector lambda;
  const su2activevector& GetLambda() const { return lambda; }
};

}  // namespace

TEST_CASE("EDGE_FORM_P1_MIXED_DISS: pair JST is conservative, zero at free stream, Rusanov at eps2 = 1/2", "[P1Flux]") {
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> u(-1.0, 1.0), pos(0.5, 2.0);
  const int nDim = 3, nVar = 5;
  for (double stretch : {1.0, 1e-3}) {
    const std::string mesh = "p1_mixed_pairdiss_3d.su2";
    WriteMixedMesh(mesh, nDim, 3, 0.3, stretch);
    MeshCase test(mesh, MixedOptions + "EDGE_FORM_P1_MIXED_DISS= YES\n");
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    const auto& pairs = geometry.edges->GetSplitNodes();
    const auto& pairNormal = geometry.edges->GetSplitNormal();
    REQUIRE(GlobalSum(su2double(pairs.size())) > 0.0);
    INFO("stretch " << stretch);

    pjst::Params par;
    par.weakWall = true;
    std::vector<pjst::Node> node(geometry.GetnPoint());
    for (auto& N : node) N = RandomPairNode(gen, nDim);

    /*--- Conservation: the flux from k to i (reversed normal) is minus the flux from i to k, and the assembled pair
     * residual sums to zero. Free stream: equal states and Laplacians give no flux, whatever the other node data. ---*/
    su2double antisym = 0.0, scale = 0.0, freeStream = 0.0;
    for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
      const auto i = pairs[iSplit][0], k = pairs[iSplit][1];
      const su2double* n = pairNormal[iSplit];
      const su2double nRev[3] = {-n[0], -n[1], -n[2]};
      su2double f_ik[5] = {}, f_ki[5] = {}, f_eq[5] = {}, jac_i[5][5] = {}, jac_k[5][5] = {};
      pjst::AddPairDissipation(nDim, par, node[i], node[k], n, f_ik, false, jac_i, jac_k);
      pjst::AddPairDissipation(nDim, par, node[k], node[i], nRev, f_ki, false, jac_i, jac_k);
      pjst::Node same = node[i];
      std::copy(node[k].diss, node[k].diss + nVar, same.diss);
      std::copy(node[k].lapl, node[k].lapl + nVar, same.lapl);
      pjst::AddPairDissipation(nDim, par, same, node[k], n, f_eq, false, jac_i, jac_k);
      for (int v = 0; v < nVar; ++v) {
        antisym = std::max(antisym, su2double(fabs(f_ik[v] + f_ki[v])));
        scale = std::max(scale, su2double(fabs(f_ik[v])));
        freeStream = std::max(freeStream, su2double(fabs(f_eq[v])));
      }
    }
    su2double residualSum = 0.0;
    {
      std::vector<su2double> Rnode(geometry.GetnPoint() * nVar, 0.0);
      for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
        const auto i = pairs[iSplit][0], k = pairs[iSplit][1];
        su2double flux[5] = {}, jac_i[5][5] = {}, jac_k[5][5] = {};
        pjst::AddPairDissipation(nDim, par, node[i], node[k], pairNormal[iSplit], flux, false, jac_i, jac_k);
        for (int v = 0; v < nVar; ++v) {
          Rnode[i * nVar + v] += flux[v];
          Rnode[k * nVar + v] -= flux[v];
        }
      }
      for (int v = 0; v < nVar; ++v) {
        su2double sum = 0.0;
        for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) sum += Rnode[iPoint * nVar + v];
        residualSum = std::max(residualSum, su2double(fabs(sum)));
      }
    }
    CHECK(GlobalMax(scale) > 0.0);
    CHECK(GlobalMax(antisym) <= 1e-14 * GlobalMax(scale));
    CHECK(GlobalMax(residualSum) <= 1e-12 * GlobalMax(scale));
    CHECK(GlobalMax(freeStream) == 0.0);

    /*--- Pair positivity (P): scalar linear advection u_t + div(a u) = 0 in the first row, |a| <= c, eps2 = 1/2,
     * eps4 = 0, nodal spectral radii of the true edges on the dual normal (as SetMax_Eigenvalue). The coefficients of
     * the neighbour in both node residuals, 1/2 (a.n -+ lambda) with the opposite sign, must be <= 0 (LED). ---*/
    su2double worstLED = -1.0, lamScale = 0.0;
    for (int draw = 0; draw < 4; ++draw) {
      su2double a[3];
      const su2double c = pos(gen);
      for (int d = 0; d < nDim; ++d) a[d] = c * u(gen) / sqrt(3.0);
      std::vector<su2double> nodalLambda(geometry.GetnPoint(), 0.0);
      for (auto iEdge = 0ul; iEdge < geometry.GetnEdge(); ++iEdge) {
        const su2double* nu = geometry.edges->GetNormal(iEdge);
        su2double an = 0.0, area2 = 0.0;
        for (int d = 0; d < nDim; ++d) {
          an += a[d] * nu[d];
          area2 += nu[d] * nu[d];
        }
        const su2double lam = fabs(an) + c * sqrt(area2);
        nodalLambda[geometry.edges->GetNode(iEdge, 0)] += lam;
        nodalLambda[geometry.edges->GetNode(iEdge, 1)] += lam;
      }
      for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
        const auto i = pairs[iSplit][0], k = pairs[iSplit][1];
        /*--- Halo nodes see only part of their true edges here (the solver exchanges the nodal radii). ---*/
        if (!geometry.nodes->GetDomain(i) || !geometry.nodes->GetDomain(k)) continue;
        const su2double* n = pairNormal[iSplit];
        pjst::Node Ni, Nk;
        for (auto* N : {&Ni, &Nk}) {
          for (int d = 0; d < nDim; ++d) N->vel[d] = a[d];
          N->soundSpeed = c;
          N->sensor = 1.0;
        }
        Ni.lambda = nodalLambda[i];
        Nk.lambda = nodalLambda[k];
        Ni.nNeighbor = geometry.nodes->GetnNeighbor(i);
        Nk.nNeighbor = geometry.nodes->GetnNeighbor(k);
        const su2double sc2 = 3 * (Ni.nNeighbor + Nk.nNeighbor) / (Ni.nNeighbor * Nk.nNeighbor);
        pjst::Params rusanov;
        rusanov.kappa2 = 0.5 / sc2;
        rusanov.kappa4 = 0.0;
        const auto eps = pjst::DissipationCoefficients(rusanov, Ni, Nk);
        REQUIRE(fabs(eps.eps2 - 0.5) < 1e-14);
        REQUIRE(eps.eps4 == 0.0);

        su2double an = 0.0;
        for (int d = 0; d < nDim; ++d) an += a[d] * n[d];
        su2double jac_i[5][5] = {}, jac_k[5][5] = {};
        su2double d_k[5] = {}, d_i[5] = {};
        Nk.diss[0] = 1.0; /*--- u_i = 0, u_k = 1: the coefficient of u_k in R_i. ---*/
        pjst::AddPairDissipation(nDim, rusanov, Ni, Nk, n, d_k, false, jac_i, jac_k);
        Nk.diss[0] = 0.0;
        Ni.diss[0] = 1.0; /*--- u_i = 1, u_k = 0: R_k gets minus the flux. ---*/
        pjst::AddPairDissipation(nDim, rusanov, Ni, Nk, n, d_i, false, jac_i, jac_k);
        const su2double coeff_ik = 0.5 * an + d_k[0];
        const su2double coeff_ki = -(0.5 * an + d_i[0]);
        worstLED = std::max({worstLED, coeff_ik, coeff_ki});
        lamScale = std::max(lamScale, su2double(fabs(d_i[0])));
      }
    }
    INFO("largest neighbour coefficient " << GlobalMax(worstLED) << " (scale " << GlobalMax(lamScale) << ")");
    CHECK(GlobalMax(worstLED) <= 1e-14 * GlobalMax(lamScale));
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS: pure tetrahedral meshes are unchanged, residual and Jacobian bitwise", "[P1Flux]") {
  /*--- The pair term and its time-step term run over the split pairs only, which a mesh of simplices does not have:
   * the model operator with and without the option is bitwise the same there, and differs on a mixed mesh. ---*/
  std::mt19937 gen(5151);
  for (const bool mixed : {false, true}) {
    const std::string mesh = mixed ? "p1_pairdiss_mixed_3d.su2" : "p1_pairdiss_tet_3d.su2";
    if (mixed) {
      WriteMixedMesh(mesh, 3, 3, 0.3, 1.0);
    } else {
      WriteSimplexMesh(mesh, 3, 4, 0.3, 1.0);
    }
    MeshCase test(mesh, MixedOptions + "EDGE_FORM_P1_MIXED_DISS= YES\n");
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    INFO("mixed " << mixed);
    CHECK((GlobalSum(su2double(geometry.edges->GetSplitNodes().size())) == 0.0) == !mixed);

    std::vector<pjst::Node> node(geometry.GetnPoint());
    for (auto& N : node) N = RandomPairNode(gen, 3);
    pjst::Params par;
    par.weakWall = true;
    const auto off = ModelJSTOperator(geometry, node, par, false);
    for (const bool aligned : {false, true}) {
      INFO("aligned " << aligned);
      const auto on = ModelJSTOperator(geometry, node, par, true, aligned);
      const su2double ranksDiffering = GlobalSum(BitwiseEqual(off, on) ? 0.0 : 1.0);
      CHECK((ranksDiffering == 0.0) == !mixed);
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS: pair flux and Jacobian are the JST kernel of the true edges", "[P1Flux]") {
  /*--- The same numbers as CJSTScheme::finalizeFlux with the edge helpers of numerics_simd (correctedSpectralRadius,
   * jstWallFactor, scalarDissipationJacobian), on the pair coefficient n_ik as normal; weak walls on and off. ---*/
  std::mt19937 gen(6262);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  constexpr int nDim = 3, nVar = 5;
  su2double errFlux = 0.0, errJac = 0.0, scaleFlux = 0.0, scaleJac = 0.0;
  for (int draw = 0; draw < 200; ++draw) {
    const auto Ni = RandomPairNode(gen, nDim), Nk = RandomPairNode(gen, nDim);
    su2double n[3];
    for (int d = 0; d < nDim; ++d) n[d] = 0.1 * u(gen);
    pjst::Params par;
    par.gamma = kGamma;
    par.kappa2 = 0.5;
    par.kappa4 = 0.02 + 0.1 * (draw % 3);
    par.fixFactor = 4.0;
    par.weakWall = (draw % 2 == 0);

    su2double flux[5] = {}, jac_i[5][5] = {}, jac_k[5][5] = {};
    pjst::AddPairDissipation(nDim, par, Ni, Nk, n, flux, true, jac_i, jac_k);

    /*--- Reference: finalizeFlux, line by line, with avgV the arithmetic mean of the primitives. ---*/
    CCompressiblePrimitives<3, 8> Vi, Vk;
    Double projVel = 0.0, area2 = 0.0;
    for (int d = 0; d < nDim; ++d) {
      Vi.velocity(d) = Ni.vel[d];
      Vk.velocity(d) = Nk.vel[d];
      projVel += 0.5 * (Ni.vel[d] + Nk.vel[d]) * n[d];
      area2 += n[d] * n[d];
    }
    NodalLambda nodal;
    nodal.lambda.resize(2);
    nodal.lambda(0) = Ni.lambda;
    nodal.lambda(1) = Nk.lambda;
    Double lambda = abs(projVel) + 0.5 * (Ni.soundSpeed + Nk.soundSpeed) * sqrt(area2);
    const unsigned long index_i = 0, index_k = 1;
    lambda = correctedSpectralRadius(Int(index_i), Int(index_k), lambda, su2double(0.3), nodal);

    const Double ni = Ni.nNeighbor, nj = Nk.nNeighbor;
    const Double sc2 = 3 * (ni + nj) / (ni * nj);
    const Double sc4 = 0.25 * pow(sc2, 2);
    Double eps2 = par.kappa2 * 0.5 * (Ni.sensor + Nk.sensor) * sc2;
    Double eps4 = fmax(0.0, par.kappa4 - eps2) * sc4;
    const Double eps2Jac = eps2;
    if (par.weakWall) {
      const Double keep = jstWallFactor(Double(Ni.wall), Double(Nk.wall));
      eps4 *= keep;
      eps2 *= keep;
    }
    for (int v = 0; v < nVar; ++v) {
      const Double ref = (eps2 * (Ni.diss[v] - Nk.diss[v]) - eps4 * (Ni.lapl[v] - Nk.lapl[v])) * lambda;
      errFlux = std::max(errFlux, su2double(fabs(flux[v] - ref[0])));
      scaleFlux = std::max(scaleFlux, su2double(fabs(ref[0])));
    }
    MatrixDbl<nVar> ref_i, ref_k;
    ref_i = Double(0.0);
    ref_k = Double(0.0);
    const Double dissip_i = par.fixFactor * (eps2Jac + eps4 * (ni + 1)) * lambda;
    const Double dissip_j = -par.fixFactor * (eps2Jac + eps4 * (nj + 1)) * lambda;
    scalarDissipationJacobian(Vi, Double(par.gamma), dissip_i, ref_i);
    scalarDissipationJacobian(Vk, Double(par.gamma), dissip_j, ref_k);
    for (int v = 0; v < nVar; ++v) {
      for (int w = 0; w < nVar; ++w) {
        errJac = std::max({errJac, su2double(fabs(jac_i[v][w] - ref_i(v, w)[0])),
                           su2double(fabs(jac_k[v][w] - ref_k(v, w)[0]))});
        scaleJac = std::max({scaleJac, su2double(fabs(ref_i(v, w)[0])), su2double(fabs(ref_k(v, w)[0]))});
      }
    }
  }
  INFO("flux error " << errFlux << " of " << scaleFlux << ", Jacobian error " << errJac << " of " << scaleJac);
  CHECK(scaleFlux > 0.0);
  CHECK(errFlux <= 1e-14 * scaleFlux);
  CHECK(errJac <= 1e-14 * scaleJac);
}

/*--- EDGE_FORM_P1_MIXED_DISS_ALIGNED (ONE_GEOMETRY_DISS.md, variant (d)): the pair JST on the edge projection
 * nu_ik = (n_ik.e_ik/|e_ik|^2) e_ik of the pair coefficient, e_ik = x_k - x_i. ---*/
TEST_CASE("EDGE_FORM_P1_MIXED_DISS_ALIGNED: the dissipation normal is the edge projection of n_ik", "[P1Flux]") {
  const int nDim = 3;
  auto cross2 = [](const su2double* a, const su2double* b) {
    const su2double c[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    return c[0] * c[0] + c[1] * c[1] + c[2] * c[2];
  };
  auto dot = [](const su2double* a, const su2double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };

  /*--- A known pair: e = (1.2, -0.7, 1.0), n.e = 1.9, |e|^2 = 2.93, so nu = (1.9/2.93) e. ---*/
  const su2double n[3] = {0.3, -1.2, 0.7}, x_i[3] = {0.1, 0.2, -0.4}, x_k[3] = {1.3, -0.5, 0.6};
  const su2double e[3] = {1.2, -0.7, 1.0};
  su2double buffer[3];
  const su2double* nu = pjst::DissipationNormal(nDim, true, n, x_i, x_k, buffer);
  REQUIRE(nu == buffer);
  for (int d = 0; d < nDim; ++d) CHECK(nu[d] == Approx(1.9 / 2.93 * e[d]).epsilon(1e-14));
  CHECK(cross2(nu, e) <= 1e-28 * dot(nu, nu) * dot(e, e));
  CHECK(dot(nu, e) == Approx(dot(n, e)).epsilon(1e-14));

  /*--- Option off (variant (b)): the pair coefficient itself, the same pointer, nothing is computed. ---*/
  CHECK(pjst::DissipationNormal(nDim, false, n, x_i, x_k, buffer) == n);

  /*--- The split pairs of a stretched prism mesh (the face diagonals are nearly perpendicular to n_ik): nu_ik is
   * parallel to e_ik, keeps n.e and is never longer than n_ik. ---*/
  for (double stretch : {1.0, 1e-3}) {
    INFO("stretch " << stretch);
    const std::string mesh = "p1_pairdiss_aligned_3d.su2";
    WriteMixedMesh(mesh, nDim, 3, 0.3, stretch);
    MeshCase test(mesh, MixedOptions + "EDGE_FORM_P1_MIXED_DISS= YES\nEDGE_FORM_P1_MIXED_DISS_ALIGNED= YES\n");
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    const auto& pairs = geometry.edges->GetSplitNodes();
    REQUIRE(GlobalSum(su2double(pairs.size())) > 0.0);
    su2double worstCross = 0.0, worstDot = 0.0, worstLength = 0.0;
    for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
      const auto i = pairs[iSplit][0], k = pairs[iSplit][1];
      const su2double* np = geometry.edges->GetSplitNormal()[iSplit];
      const su2double* xi = geometry.nodes->GetCoord(i);
      const su2double* xk = geometry.nodes->GetCoord(k);
      const su2double ep[3] = {xk[0] - xi[0], xk[1] - xi[1], xk[2] - xi[2]};
      su2double buf[3];
      const su2double* nup = pjst::DissipationNormal(nDim, true, np, xi, xk, buf);
      const su2double scale = dot(np, np) * dot(ep, ep);
      worstCross = std::max(worstCross, su2double(cross2(nup, ep) / scale));
      worstDot = std::max(worstDot, su2double(fabs(dot(nup, ep) - dot(np, ep)) / sqrt(scale)));
      worstLength = std::max(worstLength, su2double(sqrt(dot(nup, nup) / dot(np, np))));
    }
    INFO("cross " << GlobalMax(worstCross) << ", n.e " << GlobalMax(worstDot) << ", |nu|/|n| " << GlobalMax(worstLength));
    CHECK(GlobalMax(worstCross) <= 1e-28);
    CHECK(GlobalMax(worstDot) <= 1e-14);
    CHECK(GlobalMax(worstLength) <= 1.0 + 1e-14);
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS_ALIGNED: a pair with n_ik perpendicular to e_ik gets no dissipation", "[P1Flux]") {
  std::mt19937 gen(7373);
  const int nDim = 3, nVar = 5;
  /*--- n.e = 0 exactly, so nu = 0 and lambda = 0: flux and Jacobian blocks unchanged and finite. With n_ik itself
   * (variant (b)) the same pair is dissipated. ---*/
  const su2double n[3] = {0.0, 0.4, -0.8}, x_i[3] = {0.5, 0.1, 0.2}, x_k[3] = {2.5, 0.1, 0.2};
  su2double buffer[3];
  const su2double* nu = pjst::DissipationNormal(nDim, true, n, x_i, x_k, buffer);
  for (int d = 0; d < nDim; ++d) REQUIRE(nu[d] == 0.0);

  for (int draw = 0; draw < 20; ++draw) {
    const auto Ni = RandomPairNode(gen, nDim), Nk = RandomPairNode(gen, nDim);
    pjst::Params par;
    par.weakWall = (draw % 2 == 0);
    CHECK(pjst::SpectralRadius(nDim, Ni, Nk, nu) == 0.0);

    su2double flux[5], jac_i[5][5], jac_k[5][5];
    for (int v = 0; v < nVar; ++v) {
      flux[v] = 0.1 * (v + 1);
      for (int w = 0; w < nVar; ++w) jac_i[v][w] = jac_k[v][w] = 0.01 * (v - w);
    }
    pjst::AddPairDissipation(nDim, par, Ni, Nk, nu, flux, true, jac_i, jac_k);
    for (int v = 0; v < nVar; ++v) {
      CHECK(flux[v] == 0.1 * (v + 1));
      for (int w = 0; w < nVar; ++w) {
        CHECK(jac_i[v][w] == 0.01 * (v - w));
        CHECK(jac_k[v][w] == 0.01 * (v - w));
      }
    }

    su2double fluxFull[5] = {}, jFull_i[5][5] = {}, jFull_k[5][5] = {};
    pjst::AddPairDissipation(nDim, par, Ni, Nk, n, fluxFull, true, jFull_i, jFull_k);
    su2double sizeFull = 0.0;
    for (int v = 0; v < nVar; ++v) sizeFull += fabs(jFull_i[v][v]);
    CHECK(sizeFull > 0.0);
  }
}

/*--- EDGE_FORM_P1_MIXED_DISS_MEAN: the pair JST as the mean over the conforming splits, with pi_ik the share of the
 * splits that hold the pair (P1Mixed::NeighbourFanPairShares, CEdge::GetSplitShare). ---*/
namespace {
const std::string MixedMeanOptions = MixedOptions +
    "EDGE_FORM_P1_MIXED_DISS= YES\nEDGE_FORM_P1_MIXED_DISS_ALIGNED= YES\nEDGE_FORM_P1_MIXED_DISS_MEAN= YES\n";
}  // namespace

TEST_CASE("Mixed split-pair cache matches indexed residual and Jacobian assembly", "[P1Flux]") {
  if constexpr (!std::is_same_v<su2double, passivedouble>) return;

  constexpr unsigned short nDim = 3, nVar = nDim + 2;
  const std::string mesh = "p1_mixed_split_pair_cache.su2";
  WriteMixedMesh(mesh, nDim, 3, 0.2, 1.0);
  for (const bool meanDiss : {false, true}) {
    CAPTURE(meanDiss);
    const auto options = meanDiss ? MixedMeanOptions : MixedOptions +
        "EDGE_FORM_P1_MIXED_DISS= YES\nEDGE_FORM_P1_MIXED_DISS_ALIGNED= YES\n";
    MeshCase test(mesh, options + "EDGE_FORM_EC_FLUX= YES\nTIME_DISCRE_FLOW= EULER_IMPLICIT\n"
                                  "EDGE_COLORING_GROUP_SIZE= 1\n");
    auto& geometry = *test.geometry;
    auto* config = test.config.get();
    geometry.PreprocessP2PComms(&geometry, config);
    geometry.UpdateP1FluxCoefficients(config);
    config->SetKind_TimeIntScheme(EULER_IMPLICIT);
    CEulerSolver solver(&geometry, config, MESH_0);
    const auto nEdge = geometry.GetnEdge();
    const auto nSplit = geometry.edges->GetSplitNodes().size();
    const bool pattern = solver.Jacobian.HasSplitPairPattern();
    std::ostringstream diagnostic;
    diagnostic << "Mixed split-pair cache: rank=" << SU2_MPI::GetRank() << " nEdge=" << nEdge
               << " nPointDomain=" << geometry.GetnPointDomain() << " nSplit=" << nSplit
               << " HasSplitPairPattern=" << std::boolalpha << pattern << '\n';
    std::cout << diagnostic.str() << std::flush;

    // Empty edge maps can have a null data pointer.
    CHECK((pattern || nEdge == 0));
    CHECK((nEdge > 0 || nSplit == 0));
    const auto nPatternRanks = GlobalSum(su2double(pattern ? 1 : 0));
    const auto nSplitGlobal = GlobalSum(su2double(nSplit));
    const auto nQuantizedRanks = GlobalSum(su2double(solver.Jacobian.IsQuantized() ? 1 : 0));
    REQUIRE(nPatternRanks > 0.0);
    REQUIRE(nSplitGlobal > 0.0);
    REQUIRE(nQuantizedRanks == 0.0);

    auto assemble = [&](unsigned short meshLevel) {
      geometry.SetMGLevel(meshLevel);
      solver.LinSysRes.SetValZero();
      solver.Jacobian.SetValZero();
      solver.SplitEdgeResidual(&geometry, config);
      std::vector<std::array<su2double, nVar>> residual;
      std::vector<std::array<su2mixedfloat, nVar * nVar>> blocks;
      for (auto row = 0ul; row < geometry.GetnPointDomain(); ++row) {
        std::copy_n(solver.LinSysRes.GetBlock(row), nVar, residual.emplace_back().begin());
        auto saveBlock = [&](unsigned long col) {
          std::copy_n(solver.Jacobian.GetBlock(row, col), nVar * nVar, blocks.emplace_back().begin());
        };
        saveBlock(row);
        solver.Jacobian.ForEachOffDiagColumn(row, saveBlock);
      }
      return std::make_pair(std::move(residual), std::move(blocks));
    };

    auto* nodes = solver.GetNodes();
    for (auto pass = 0u; pass < 3; ++pass) {
      CAPTURE(pass);
      for (auto point = 0ul; point < geometry.GetnPoint(); ++point) {
        const auto id = geometry.nodes->GetGlobalIndex(point);
        const su2double U[nVar] = {1.0 + 0.01 * (id % 7), 0.2, 0.02 * (id % 11), 0.01, 2.5};
        nodes->SetSolution(point, U);
        CHECK(nodes->SetPrimVar(point, solver.GetFluidModel()));
        nodes->SetLambda(point, 3.0 + 0.1 * (id % 7 + pass));
        nodes->SetSensor(point, 0.02 * (id % 3 + pass));
        for (auto v = 0u; v < nVar; ++v)
          nodes->GetUndivided_Laplacian(point)[v] = 0.03 * (id % (v + 2));
      }
      if (pass == 2) {
        for (auto point = 0ul; point < geometry.GetnPoint(); ++point)
          geometry.nodes->SetCoord(point, 2, 1.1 * geometry.nodes->GetCoord(point)[2]);
        geometry.UpdateP1FluxCoefficients(config);
      }
      // The coarse-level guard selects indexed assembly on the same geometry and matrix.
      const auto indexed = assemble(MESH_0 + 1);
      const auto cached = assemble(MESH_0);
      const bool sameResidualSize = indexed.first.size() == cached.first.size();
      const bool sameBlockCount = indexed.second.size() == cached.second.size();
      CHECK(sameResidualSize);
      CHECK(sameBlockCount);
      if (sameResidualSize && !indexed.first.empty())
        CHECK(std::memcmp(indexed.first.data(), cached.first.data(),
                          indexed.first.size() * sizeof(indexed.first.front())) == 0);
      if (sameBlockCount && !indexed.second.empty())
        CHECK(std::memcmp(indexed.second.data(), cached.second.data(),
                          indexed.second.size() * sizeof(indexed.second.front())) == 0);
    }
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS_MEAN: split shares pi of the node pairs per cell type and on a mixed mesh", "[P1Flux]") {
  for (int nDim : {2, 3}) {
    const std::string mesh = "p1_pairdiss_mean_" + std::to_string(nDim) + "d.su2";
    WriteMixedMesh(mesh, nDim, (nDim == 2) ? 6 : 3, 0.3, 1.0);
    MeshCase test(mesh, MixedMeanOptions);
    auto& geometry = static_cast<CPhysicalGeometry&>(*test.geometry);

    /*--- Per cell type: every node pair is held by some kept split; pi = 1 on the cell edges, 1/2 on the quad face
     * diagonals, 1/4 on the 4 body diagonals of the hexahedron (one per Kuhn triangulation). Cross-check: pi is the
     * fraction of the kept splits (KeptSplits) whose sub-simplices hold the pair. ---*/
    for (const int vtk : MixedTypes) {
      if ((vtk == QUADRILATERAL) != (nDim == 2)) continue;
      INFO("VTK type " << vtk);
      const auto cell = MakeCell(vtk);
      const auto shares = P1Mixed::NeighbourFanPairShares(*cell, nDim, geometry.GetSplitPatterns(cell.get()));
      const unsigned short nNodes = cell->GetnNodes();
      CHECK(shares.size() == size_t(nNodes) * (nNodes - 1) / 2);

      auto isEdge = [&](unsigned short a, unsigned short b) {
        for (unsigned short j = 0; j < cell->GetnNeighbor_Nodes(a); ++j)
          if (cell->GetNeighbor_Nodes(a, j) == b) return true;
        return false;
      };
      auto onQuadFace = [&](unsigned short a, unsigned short b) {
        if (nDim == 2) return true; /*--- The quadrilateral itself. ---*/
        for (unsigned short iFace = 0; iFace < cell->GetnFaces(); ++iFace) {
          if (cell->GetnNodesFace(iFace) != 4) continue;
          bool hasA = false, hasB = false;
          for (unsigned short k = 0; k < 4; ++k) {
            hasA = hasA || (cell->GetFaces(iFace, k) == a);
            hasB = hasB || (cell->GetFaces(iFace, k) == b);
          }
          if (hasA && hasB) return true;
        }
        return false;
      };
      const auto splits = KeptSplits(geometry, *cell, nDim);
      auto heldFraction = [&](unsigned short a, unsigned short b) {
        su2double held = 0.0;
        for (const auto& split : splits) {
          bool found = false;
          for (const auto& t : split) {
            bool hasA = false, hasB = false;
            for (int p = 0; p <= nDim; ++p) {
              hasA = hasA || (t.nodes[p] == a);
              hasB = hasB || (t.nodes[p] == b);
            }
            found = found || (hasA && hasB);
          }
          if (found) held += 1.0;
        }
        return held / splits.size();
      };

      unsigned short nBody = 0;
      for (const auto& pair : shares) {
        INFO("pair " << pair.a << "-" << pair.b);
        CHECK(pair.share == heldFraction(pair.a, pair.b));
        if (isEdge(pair.a, pair.b)) {
          CHECK(pair.share == 1.0);
        } else if (onQuadFace(pair.a, pair.b)) {
          CHECK(pair.share == 0.5);
        } else {
          CHECK(vtk == HEXAHEDRON);
          CHECK(pair.share == 0.25);
          ++nBody;
        }
      }
      CHECK(nBody == ((vtk == HEXAHEDRON) ? 4 : 0));
    }

    /*--- On the mesh: one share per split pair, the mean over the cells that hold it. The quad faces between two
     * cells (hexahedron-prism, prism-prism, hexahedron-pyramid) get 1/2 from both, the body diagonals 1/4. ---*/
    geometry.SetEdgeFormP1(true);
    const auto& pairs = geometry.edges->GetSplitNodes();
    const auto& share = geometry.edges->GetSplitShare();
    REQUIRE(share.size() == pairs.size());
    su2double nHalf = 0.0, nQuarter = 0.0, nOther = 0.0;
    for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
      if (share(iSplit) == 0.5) nHalf += 1.0;
      else if (share(iSplit) == 0.25) nQuarter += 1.0;
      else nOther += 1.0;
    }
    INFO("nDim " << nDim);
    CHECK(GlobalSum(nHalf) > 0.0);
    CHECK((GlobalSum(nQuarter) > 0.0) == (nDim == 3));
    CHECK(GlobalSum(nOther) == 0.0);
  }
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS_MEAN: pi^0.3 is the split mean of the corrected radius, pair term and Jacobian", "[P1Flux]") {
  std::mt19937 gen(8484);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  constexpr int nDim = 3, nVar = 5;
  su2double errMean = 0.0, errFlux = 0.0, errJac = 0.0, scaleFlux = 0.0, scaleJac = 0.0;
  for (int draw = 0; draw < 100; ++draw) {
    const auto Ni = RandomPairNode(gen, nDim), Nk = RandomPairNode(gen, nDim);
    su2double n[3];
    for (int d = 0; d < nDim; ++d) n[d] = 0.1 * u(gen);
    /*--- A quad face diagonal (pi = 1/2) and a hexahedron body diagonal (pi = 1/4). ---*/
    const su2double share = (draw % 2 == 0) ? 0.5 : 0.25;
    const su2double factor = pjst::ShareFactor(share);
    CHECK(factor == Approx(pow(share, 0.3)).epsilon(1e-15));

    /*--- Derivation: in the share pi of the splits the pair has the coefficient n/pi, so the mean of the corrected
     * radius over the splits is pi Phi(lambda/pi) lambda/pi = pi^0.3 Phi(lambda) lambda. ---*/
    const su2double radius = pjst::SpectralRadius(nDim, Ni, Nk, n);
    const su2double splitMean = share * pjst::CorrectedRadius(radius / share, Ni, Nk);
    const su2double corrected = factor * pjst::CorrectedRadius(radius, Ni, Nk);
    errMean = std::max(errMean, su2double(fabs(splitMean - corrected) / corrected));

    /*--- The pair term with the share: pi^0.3 times the term without it (eps2, eps4 and the nodal data unchanged), and
     * the surrogate Jacobian with that radius and the fourth-difference count n_i + pi of the weighted Laplacian. ---*/
    pjst::Params par;
    par.gamma = kGamma;
    par.kappa4 = 0.02 + 0.1 * (draw % 3);
    par.weakWall = (draw % 3 == 0);
    su2double fOne[5] = {}, fPi[5] = {}, jOne_i[5][5] = {}, jOne_k[5][5] = {}, jPi_i[5][5] = {}, jPi_k[5][5] = {};
    pjst::AddPairDissipation(nDim, par, Ni, Nk, n, fOne, true, jOne_i, jOne_k);
    pjst::AddPairDissipation(nDim, par, Ni, Nk, n, fPi, true, jPi_i, jPi_k, share);
    for (int v = 0; v < nVar; ++v) {
      errFlux = std::max(errFlux, su2double(fabs(fPi[v] - factor * fOne[v])));
      scaleFlux = std::max(scaleFlux, su2double(fabs(fOne[v])));
    }
    const auto eps = pjst::DissipationCoefficients(par, Ni, Nk);
    const su2double lambda = pjst::CorrectedRadius(radius, Ni, Nk) * factor;
    su2double ref_i[5][5] = {}, ref_k[5][5] = {};
    pjst::AddSurrogateJacobian(nDim, par.gamma, Ni.vel, par.fixFactor * (eps.eps2Jac + eps.eps4 * (Ni.nNeighbor + share)) * lambda, ref_i);
    pjst::AddSurrogateJacobian(nDim, par.gamma, Nk.vel, -par.fixFactor * (eps.eps2Jac + eps.eps4 * (Nk.nNeighbor + share)) * lambda, ref_k);
    for (int v = 0; v < nVar; ++v) {
      for (int w = 0; w < nVar; ++w) {
        errJac = std::max({errJac, su2double(fabs(jPi_i[v][w] - ref_i[v][w])), su2double(fabs(jPi_k[v][w] - ref_k[v][w]))});
        scaleJac = std::max({scaleJac, su2double(fabs(ref_i[v][w])), su2double(fabs(ref_k[v][w]))});
      }
    }

    /*--- pi = 1 (true edges, and every pair with the option off): the same bits as without the argument. ---*/
    su2double fUnit[5] = {}, jUnit_i[5][5] = {}, jUnit_k[5][5] = {};
    pjst::AddPairDissipation(nDim, par, Ni, Nk, n, fUnit, true, jUnit_i, jUnit_k, 1.0);
    CHECK(std::memcmp(fUnit, fOne, sizeof(fOne)) == 0);
    CHECK(std::memcmp(jUnit_i, jOne_i, sizeof(jOne_i)) == 0);
    CHECK(std::memcmp(jUnit_k, jOne_k, sizeof(jOne_k)) == 0);
  }
  INFO("split mean " << errMean << ", flux " << errFlux << " of " << scaleFlux << ", Jacobian " << errJac << " of " << scaleJac);
  CHECK(errMean <= 1e-14);
  CHECK(scaleFlux > 0.0);
  CHECK(errFlux <= 1e-14 * scaleFlux);
  CHECK(errJac <= 1e-14 * scaleJac);
}

TEST_CASE("EDGE_FORM_P1_MIXED_DISS_MEAN: pair-graph neighbour weights, no pair terms on simplex meshes", "[P1Flux]") {
  /*--- The nodal passes of the option (Laplacian, sensor, nodal radius) run over the split pairs (ForEachOwnedPairEnd,
   * CFVMFlowSolverBase::AddSplitPairNodalLambda): a mesh of simplices has none, and its neighbour weights are the
   * true-edge counts bitwise. The true-edge nodal radius on n_ik instead of the dual normal is the same up to round-off
   * on the median dual ("P1 edge form reduces to the median normal on the median dual"). ---*/
  for (const bool mixed : {false, true}) {
    const std::string mesh = mixed ? "p1_pairdiss_mean_mixed_3d.su2" : "p1_pairdiss_mean_tet_3d.su2";
    if (mixed) {
      WriteMixedMesh(mesh, 3, 3, 0.3, 1.0);
    } else {
      WriteSimplexMesh(mesh, 3, 4, 0.3, 1.0);
    }
    MeshCase test(mesh, MixedMeanOptions);
    auto& geometry = *test.geometry;
    geometry.SetEdgeFormP1(true);
    INFO("mixed " << mixed);

    su2activevector weights;
    pjst::NeighborWeights(geometry, weights);
    REQUIRE(weights.size() == geometry.GetnPoint());

    /*--- Visits of owned pair ends, without and with the boundary-neighbour rule. ---*/
    su2double visits = 0.0, visitsRule = 0.0;
    pjst::ForEachOwnedPairEnd(geometry, false, [&](unsigned long, unsigned long, su2double) { visits += 1.0; });
    pjst::ForEachOwnedPairEnd(geometry, true, [&](unsigned long a, unsigned long b, su2double) {
      CHECK(!(geometry.nodes->GetPhysicalBoundary(a) && !geometry.nodes->GetPhysicalBoundary(b)));
      visitsRule += 1.0;
    });

    /*--- Owned nodes: n_i - nNeighbor_i is the sum of the shares of the split pairs at i, multiples of 1/4. ---*/
    std::vector<su2double> pairSum(geometry.GetnPoint(), 0.0);
    const auto& pairs = geometry.edges->GetSplitNodes();
    for (auto iSplit = 0ul; iSplit < pairs.size(); ++iSplit) {
      for (int end = 0; end < 2; ++end) pairSum[pairs[iSplit][end]] += geometry.edges->GetSplitShare()(iSplit);
    }
    su2double worst = 0.0, offDyadic = 0.0, extra = 0.0;
    for (auto iPoint = 0ul; iPoint < geometry.GetnPointDomain(); ++iPoint) {
      const su2double added = weights(iPoint) - geometry.nodes->GetnNeighbor(iPoint);
      worst = std::max(worst, su2double(fabs(added - pairSum[iPoint])));
      const passivedouble quarters = SU2_TYPE::GetValue(4.0 * added);
      offDyadic = std::max(offDyadic, su2double(fabs(quarters - std::round(quarters))));
      extra += added;
    }
    CHECK(GlobalMax(worst) == 0.0);
    CHECK(GlobalMax(offDyadic) == 0.0);
    CHECK((GlobalSum(extra) > 0.0) == mixed);
    CHECK((GlobalSum(visits) > 0.0) == mixed);
    CHECK(GlobalSum(visitsRule) <= GlobalSum(visits));

    if (!mixed) {
      su2double changed = 0.0;
      for (auto iPoint = 0ul; iPoint < geometry.GetnPoint(); ++iPoint) {
        const su2double count = geometry.nodes->GetnNeighbor(iPoint);
        changed += (std::memcmp(&weights(iPoint), &count, sizeof(su2double)) != 0);
      }
      CHECK(GlobalSum(changed) == 0.0);
    }
  }
}

/*--- TURB_VISC_P1_GALERKIN (TURB_GALERKIN_DIFFUSION.md): P1 Galerkin diffusion of the turbulence equations. ---*/
namespace {

namespace ptg = P1TurbGalerkin;

/*!
 * \brief Random simplex near the reference one, stretched by `stretch` in the last direction, |T| > 0.
 */
void TurbGalerkinSimplex(std::mt19937& gen, int nDim, double stretch, su2double (*x)[3]) {
  std::uniform_real_distribution<double> u(-0.2, 0.2);
  for (int a = 0; a <= nDim; ++a) {
    for (int i = 0; i < 3; ++i) x[a][i] = 0.0;
    for (int i = 0; i < nDim; ++i) x[a][i] = ((a == i + 1) ? 1.0 : 0.0) + u(gen);
    x[a][nDim - 1] *= stretch;
  }
}

/*!
 * \brief Dense sum over a patch of simplices of their stiffness matrices S^T (node lists into the coordinates).
 */
std::vector<std::vector<su2double>> TurbGalerkinAssemble(int nDim, const std::vector<std::array<su2double, 3>>& x,
                                                         const std::vector<std::array<unsigned long, 4>>& simplices) {
  std::vector<std::vector<su2double>> A(x.size(), std::vector<su2double>(x.size(), 0.0));
  for (const auto& t : simplices) {
    const su2double* c[4];
    for (int a = 0; a <= nDim; ++a) c[a] = x[t[a]].data();
    su2double g[4][3];
    const su2double size = fabs(P1Simplex::ShapeGradients(nDim, c, g));
    REQUIRE(size > 0.0);
    su2double S[4][4];
    ptg::Stiffness(nDim, size, g, S);
    for (int a = 0; a <= nDim; ++a)
      for (int b = 0; b <= nDim; ++b) A[t[a]][t[b]] += S[a][b];
  }
  return A;
}

/*!
 * \brief Nodes of a (n+1)^2 lattice of dx x dy rectangles, each split by the diagonal (i,j)-(i+1,j+1) (the split-quad
 *        meshes of T3), index i (n+1) + j.
 */
void TurbGalerkinSplitGrid(int n, double dx, double dy, std::vector<std::array<su2double, 3>>& x,
                           std::vector<std::array<unsigned long, 4>>& tris) {
  auto id = [n](int i, int j) { return static_cast<unsigned long>(i * (n + 1) + j); };
  for (int i = 0; i <= n; ++i)
    for (int j = 0; j <= n; ++j) x.push_back({i * dx, j * dy, 0.0});
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      tris.push_back({id(i, j), id(i + 1, j), id(i + 1, j + 1), 0});
      tris.push_back({id(i, j), id(i + 1, j + 1), id(i, j + 1), 0});
    }
  }
}

}  // namespace

TEST_CASE("P1 turbulence caches match recomputed residuals and indexed FV blocks on a mixed mesh", "[P1Flux]") {
  if constexpr (!std::is_same_v<su2double, passivedouble>) return;

  constexpr unsigned short nDim = 3, nNodes = nDim + 1;
  const std::string mesh = "p1_mixed_turb_cache.su2";
  WriteMixedMesh(mesh, nDim, 3, 0.2, 1.0);

  enum class Diffusion { SA, SST, SST_K };
  for (const auto model : {Diffusion::SA, Diffusion::SST, Diffusion::SST_K}) {
    CAPTURE(static_cast<int>(model));
    MeshCase test(mesh, MixedOptions);
    auto& geometry = *test.geometry;
    geometry.UpdateP1FluxCoefficients(test.config.get());
    const unsigned short nVar = model == Diffusion::SA ? 1 : 2;
    using Residual = std::vector<std::array<su2double, 2>>;
    CSysMatrix<su2mixedfloat> indexed, cached;
    for (auto* matrix : {&indexed, &cached})
      matrix->Initialize(geometry.GetnPoint(), geometry.GetnPointDomain(), nVar, nVar, true, &geometry,
                         test.config.get());

    auto assemble = [&](CSysMatrix<su2mixedfloat>& matrix, const P1CellBlocks& cellBlocks, bool useCache) {
      Residual residual(geometry.GetnPoint(), {0.0, 0.0});
      auto addSimplex = [&](const unsigned long* point, const su2double* const* coord,
                            const P1Simplex::Geometry* simplex, const P1Mixed::Simplex& entry, bool subCell,
                            P1CellBlocks::Cell blocks) {
        CHECK((simplex != nullptr) == useCache);
        CHECK((blocks.refs != nullptr) == useCache);
        su2double localGrad[nNodes][3];
        const su2double size = simplex ? simplex->size : fabs(P1Simplex::ShapeGradients(nDim, coord, localGrad));
        const auto* grad = simplex ? simplex->grad : localGrad;
        su2double k[nNodes], omega[nNodes], mu[nNodes], muT[nNodes], F1[nNodes], rho[nNodes], nu[nNodes];
        for (auto a = 0u; a < nNodes; ++a) {
          const auto i = geometry.nodes->GetGlobalIndex(point[a]);
          k[a] = 0.01 * (1 + i % 7);
          omega[a] = 0.5 + 0.02 * (i % 11);
          mu[a] = 0.003 * (1 + i % 3);
          muT[a] = 0.004 * (1 + i % 5);
          F1[a] = 0.1 * (i % 9);
          rho[a] = 1.0 + 0.05 * (i % 4);
          nu[a] = mu[a] / rho[a];
        }

        su2double res[nNodes], resOmega[nNodes] = {};
        su2double saJac[nNodes][nNodes], sstJac[nNodes][nNodes][2][2] = {};
        const su2double weight = entry.weight;
        if (model == Diffusion::SST_K) {
          const auto D = P1SSTMatched::ElementKineDiffusivity(nNodes, mu, muT, F1);
          P1SSTMatched::KineDiffusion(nDim, size, grad, k, D, res);
          for (auto a = 0u; a < nNodes; ++a)
            for (auto b = 0u; b < nNodes; ++b)
              sstJac[a][b][0][0] = P1SSTMatched::KineDiffusionJacobian(nDim, size, grad, D, a, b) / rho[b];
        } else {
          su2double S[nNodes][nNodes];
          ptg::Stiffness(nDim, size, grad, S);
          if (model == Diffusion::SA) {
            su2double dD = 0.0;
            const auto D = ptg::SADiffusivity(nNodes, nu, k, false, dD);
            ptg::SAResidual(nDim, size, grad, S, k, D, res);
            ptg::SAJacobian(nDim, size, grad, S, k, D, dD, true, saJac);
          } else {
            const auto coeff = ptg::MakeSSTCoefficients(nNodes, mu, muT, F1, rho, omega);
            ptg::SSTResidual(nNodes, S, k, omega, coeff, true, res, resOmega);
            ptg::SSTJacobian(nNodes, S, k, omega, rho, coeff, true, true, sstJac);
          }
        }

        for (auto a = 0u; a < nNodes; ++a) {
          const auto row = point[a];
          if (!geometry.nodes->GetDomain(row)) continue;
          residual[row][0] += (model == Diffusion::SST_K && !subCell) ? res[a] : weight * res[a];
          if (model == Diffusion::SST) residual[row][1] += weight * resOmega[a];
          for (auto b = 0u; b < nNodes; ++b) {
            auto& block = sstJac[a][b];
            if (model == Diffusion::SA) block[0][0] = weight * saJac[a][b];
            if (model == Diffusion::SST)
              for (auto& blockRow : block)
                for (auto& value : blockRow) value *= weight;
            if (model == Diffusion::SST_K && subCell) block[0][0] *= weight;
            const su2double* rows[2] = {block[0], block[1]};
            if (a == b) matrix.AddBlock2Diag(row, rows);
            else if (useCache) blocks.AddOffDiag(matrix, entry.nodes[a], entry.nodes[b], row, point[b], rows);
            else matrix.AddBlock(row, point[b], rows);
          }
        }
      };
      ptg::ForEachSimplex(geometry, nDim, true, cellBlocks, "Expected a mixed mesh.", addSimplex);
      return residual;
    };

    const auto expected = assemble(indexed, P1CellBlocks{}, false);
    geometry.PrepareP1SimplexGeometry(true);
    P1CellBlocks cellBlocks;
    cellBlocks.Build(geometry, cached);
    const auto actual = assemble(cached, cellBlocks, true);
    for (auto row = 0ul; row < geometry.GetnPointDomain(); ++row) {
      CHECK(std::memcmp(expected[row].data(), actual[row].data(), nVar * sizeof(su2double)) == 0);
      auto checkBlock = [&](unsigned long col) {
        CHECK(std::memcmp(indexed.GetBlock(row, col), cached.GetBlock(row, col),
                          nVar * nVar * sizeof(su2mixedfloat)) == 0);
      };
      checkBlock(row);
      indexed.ForEachOffDiagColumn(row, checkBlock);
    }
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: the stiffness is symmetric, positive semi-definite, zero row sum, linearly exact", "[P1Flux]") {
  std::mt19937 gen(4242);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const int nNodes = nDim + 1;
    for (int trial = 0; trial < 100; ++trial) {
      su2double x[4][3], g[4][3], S[4][4];
      TurbGalerkinSimplex(gen, nDim, (trial % 2) ? 1.0 : 1e-3, x);
      const su2double size = fabs(P1Simplex::ShapeGradients(nDim, x, g));
      REQUIRE(size > 0.0);
      ptg::Stiffness(nDim, size, g, S);
      su2double scale = 0.0;
      for (int a = 0; a < nNodes; ++a) scale = fmax(scale, fabs(S[a][a]));
      for (int a = 0; a < nNodes; ++a) {
        su2double rowSum = 0.0;
        for (int b = 0; b < nNodes; ++b) {
          rowSum += S[a][b];
          CHECK(S[a][b] == S[b][a]);
        }
        CHECK(fabs(rowSum) <= 1e-12 * scale);
      }
      /*--- phi^T S phi = |T| |grad phi_T|^2 >= 0 (the residual operator; -S is the negative semi-definite Laplacian). ---*/
      su2double phi[4], gradPhi[3];
      for (int a = 0; a < nNodes; ++a) phi[a] = u(gen);
      ptg::ElementGradient(nDim, g, phi, gradPhi);
      su2double quad = 0.0, energy = 0.0;
      for (int a = 0; a < nNodes; ++a) quad += phi[a] * ptg::StiffnessRow(nNodes, S, a, phi);
      for (int i = 0; i < nDim; ++i) energy += size * gradPhi[i] * gradPhi[i];
      CHECK(quad >= 0.0);
      CHECK(quad == Approx(energy).epsilon(1e-10));
      /*--- Linear phi = c + b.x: (S phi)_a = |T| b.g_a. ---*/
      su2double b[3] = {u(gen), u(gen), u(gen)};
      for (int a = 0; a < nNodes; ++a) {
        phi[a] = 0.4;
        for (int i = 0; i < nDim; ++i) phi[a] += b[i] * x[a][i];
      }
      for (int a = 0; a < nNodes; ++a) {
        su2double bg = 0.0;
        for (int i = 0; i < nDim; ++i) bg += b[i] * g[a][i];
        CHECK(ptg::StiffnessRow(nNodes, S, a, phi) == Approx(size * bg).margin(1e-10 * scale));
      }
    }
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: cotangent weights of a right-angle split are the quad 5-point stencil", "[P1Flux]") {
  /*--- Stretched cells as near a wall: the diagonal gets weight 0, the edges dy/dx and dx/dy (no wall-normal flux on
   * the streamwise and diagonal edges, unlike the median-dual faces of the edge scheme). ---*/
  for (const double dy : {1.0, 1e-2, 1e-5}) {
    const double dx = 1.0;
    std::vector<std::array<su2double, 3>> x;
    std::vector<std::array<unsigned long, 4>> tris;
    TurbGalerkinSplitGrid(2, dx, dy, x, tris);
    const auto A = TurbGalerkinAssemble(2, x, tris);
    const unsigned long c = 4;  // node (1,1), interior
    const double tol = 1e-12 * (dx / dy + dy / dx);
    CHECK(A[c][c] == Approx(2.0 * (dx / dy + dy / dx)).epsilon(1e-12));
    CHECK(A[c][1] == Approx(-dy / dx).margin(tol));  // (0,1)
    CHECK(A[c][7] == Approx(-dy / dx).margin(tol));  // (2,1)
    CHECK(A[c][3] == Approx(-dx / dy).margin(tol));  // (1,0)
    CHECK(A[c][5] == Approx(-dx / dy).margin(tol));  // (1,2)
    CHECK(A[c][0] == Approx(0.0).margin(tol));       // (0,0), diagonal edge
    CHECK(A[c][8] == Approx(0.0).margin(tol));       // (2,2), diagonal edge
    CHECK(A[c][2] == 0.0);                           // (0,2), no edge
    CHECK(A[c][6] == 0.0);                           // (2,0), no edge
    /*--- Element of one cell: the pair across the diagonal has S = 0. ---*/
    su2double xt[3][3] = {{0.0, 0.0, 0.0}, {dx, 0.0, 0.0}, {dx, dy, 0.0}}, g[3][3], S[4][4];
    const su2double size = fabs(P1Simplex::ShapeGradients(2, xt, g));
    ptg::Stiffness(2, size, g, S);
    CHECK(S[0][2] == Approx(0.0).margin(tol));
    CHECK(S[0][1] == Approx(-0.5 * dy / dx).margin(tol));
    CHECK(S[1][2] == Approx(-0.5 * dx / dy).margin(tol));
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: patches, linear exactness at interior nodes and the 7-point stencil of Kuhn bricks", "[P1Flux]") {
  /*--- 2D: an interior node of a stretched split grid has zero residual for a linear field. ---*/
  {
    std::vector<std::array<su2double, 3>> x;
    std::vector<std::array<unsigned long, 4>> tris;
    TurbGalerkinSplitGrid(2, 0.3, 1e-4, x, tris);
    const auto A = TurbGalerkinAssemble(2, x, tris);
    su2double row = 0.0, scale = 0.0;
    for (unsigned long j = 0; j < x.size(); ++j) {
      row += A[4][j] * (0.2 + 1.7 * x[j][0] - 0.9 * x[j][1]);
      scale += fabs(A[4][j]) * fabs(0.2 + 1.7 * x[j][0] - 0.9 * x[j][1]);
    }
    CHECK(fabs(row) <= 1e-12 * scale);
  }
  /*--- 3D: 2x2x2 bricks hx x hy x hz, each in the 6 Kuhn tetrahedra around its main diagonal. The centre row is the
   * 7-point stencil (axis neighbours -h_j h_k / h_i, the face and body diagonals 0) and is exact for linear fields. ---*/
  const double h[3] = {1.0, 0.5, 0.2};
  auto id = [](int i, int j, int k) { return static_cast<unsigned long>((i * 3 + j) * 3 + k); };
  std::vector<std::array<su2double, 3>> x;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k) x.push_back({i * h[0], j * h[1], k * h[2]});
  std::vector<std::array<unsigned long, 4>> tets;
  int perm[3] = {0, 1, 2};
  for (int i = 0; i < 2; ++i) {
    for (int j = 0; j < 2; ++j) {
      for (int k = 0; k < 2; ++k) {
        std::sort(perm, perm + 3);
        do {
          int c[3] = {i, j, k};
          std::array<unsigned long, 4> t;
          t[0] = id(c[0], c[1], c[2]);
          for (int s = 0; s < 3; ++s) {
            ++c[perm[s]];
            t[s + 1] = id(c[0], c[1], c[2]);
          }
          tets.push_back(t);
        } while (std::next_permutation(perm, perm + 3));
      }
    }
  }
  REQUIRE(tets.size() == 48);
  const auto A = TurbGalerkinAssemble(3, x, tets);
  const unsigned long c = id(1, 1, 1);
  const double axis[3] = {h[1] * h[2] / h[0], h[0] * h[2] / h[1], h[0] * h[1] / h[2]};
  const double tol = 1e-12 * (axis[0] + axis[1] + axis[2]);
  CHECK(A[c][c] == Approx(2.0 * (axis[0] + axis[1] + axis[2])).epsilon(1e-12));
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      for (int k = 0; k < 3; ++k) {
        const int dist = (i != 1) + (j != 1) + (k != 1);
        if (dist == 0) continue;
        su2double expected = 0.0;
        if (dist == 1) expected = -((i != 1) ? axis[0] : (j != 1) ? axis[1] : axis[2]);
        CHECK(A[c][id(i, j, k)] == Approx(expected).margin(tol));
      }
    }
  }
  su2double row = 0.0;
  for (unsigned long j = 0; j < x.size(); ++j) row += A[c][j] * (0.5 - 0.3 * x[j][0] + 1.1 * x[j][1] + 2.3 * x[j][2]);
  CHECK(fabs(row) <= tol);
}

TEST_CASE("TURB_VISC_P1_GALERKIN: SST rows, Jacobian vs finite differences, k row left to P1KineDiffusion", "[P1Flux]") {
  std::mt19937 gen(5151);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int nDim : {2, 3}) {
    const unsigned short nNodes = nDim + 1;
    for (int trial = 0; trial < 50; ++trial) {
      su2double x[4][3], g[4][3], S[4][4];
      TurbGalerkinSimplex(gen, nDim, 1.0, x);
      const su2double size = fabs(P1Simplex::ShapeGradients(nDim, x, g));
      ptg::Stiffness(nDim, size, g, S);
      su2double U[8] = {}, rho[4] = {}, mu[4] = {}, muT[4] = {}, F1[4] = {};
      for (int a = 0; a < nNodes; ++a) {
        rho[a] = 1.0 + 0.3 * u(gen);
        mu[a] = 1e-2 * exp(u(gen));
        muT[a] = exp(u(gen));
        F1[a] = 0.5 * (1.0 + u(gen));
        U[a] = rho[a] * exp(u(gen));                // rho k
        U[4 + a] = rho[a] * 10.0 * exp(2.0 * u(gen));  // rho omega
      }
      /*--- Residual of the conserved unknowns (rho k, rho omega) at a fixed density, as the solver's linear system. ---*/
      auto residual = [&](const su2double* V, bool kineRow, su2double* rK, su2double* rW) {
        su2double k[4], w[4];
        for (int a = 0; a < nNodes; ++a) {
          k[a] = V[a] / rho[a];
          w[a] = V[4 + a] / rho[a];
        }
        const auto C = ptg::MakeSSTCoefficients(nNodes, mu, muT, F1, rho, w);
        ptg::SSTResidual(nNodes, S, k, w, C, kineRow, rK, rW);
      };
      su2double k[4] = {}, w[4] = {};
      for (int a = 0; a < nNodes; ++a) {
        k[a] = U[a] / rho[a];
        w[a] = U[4 + a] / rho[a];
      }
      const auto C = ptg::MakeSSTCoefficients(nNodes, mu, muT, F1, rho, w);
      CHECK(C.diffKine == P1SSTMatched::ElementKineDiffusivity(nNodes, mu, muT, F1));
      CHECK(C.diffOmega > 0.0);
      su2double jacA[4][4][2][2], jacP[4][4][2][2];
      ptg::SSTJacobian(nNodes, S, k, w, rho, C, true, true, jacA);
      ptg::SSTJacobian(nNodes, S, k, w, rho, C, true, false, jacP);

      for (int b = 0; b < nNodes; ++b) {
        for (int col = 0; col < 2; ++col) {
          su2double Vp[8], Vm[8], rKp[4], rWp[4], rKm[4], rWm[4];
          std::copy(U, U + 8, Vp);
          std::copy(U, U + 8, Vm);
          const su2double step = 1e-6 * fabs(U[4 * col + b]);
          Vp[4 * col + b] += step;
          Vm[4 * col + b] -= step;
          residual(Vp, true, rKp, rWp);
          residual(Vm, true, rKm, rWm);
          for (int a = 0; a < nNodes; ++a) {
            const su2double fdK = (rKp[a] - rKm[a]) / (2 * step), fdW = (rWp[a] - rWm[a]) / (2 * step);
            const su2double tolK = 1e-6 * (1.0 + fabs(fdK)), tolW = 1e-6 * (1.0 + fabs(fdW));
            CHECK(jacA[a][b][0][col] == Approx(fdK).margin(tolK));
            CHECK(jacA[a][b][1][col] == Approx(fdW).margin(tolW));
            /*--- Picard: exact in the k columns (the residual is linear in k), the omega column misses dCross only. ---*/
            if (col == 0) {
              CHECK(jacP[a][b][0][0] == jacA[a][b][0][0]);
              CHECK(jacP[a][b][1][0] == jacA[a][b][1][0]);
            }
          }
        }
      }

      /*--- kineRow = false (SST_ENERGY_CONSISTENT with VISC_P1_ENTROPY): no k row, the omega row is unchanged. ---*/
      su2double rK[4], rW[4], rK0[4], rW0[4], jac0[4][4][2][2];
      residual(U, true, rK, rW);
      residual(U, false, rK0, rW0);
      ptg::SSTJacobian(nNodes, S, k, w, rho, C, false, true, jac0);
      for (int a = 0; a < nNodes; ++a) {
        CHECK(rK0[a] == 0.0);
        CHECK(rW0[a] == rW[a]);
        for (int b = 0; b < nNodes; ++b) {
          CHECK(jac0[a][b][0][0] == 0.0);
          /*--- Same expressions and inputs; the two inlined calls (constant kineRow true / false) may contract to FMA
           * differently, so they agree to rounding only (the build showed last-bit differences). ---*/
          CHECK(jac0[a][b][1][1] == Approx(jacA[a][b][1][1]).epsilon(1e-12));
          CHECK(jac0[a][b][1][0] == Approx(jacA[a][b][1][0]).epsilon(1e-12));
        }
      }
    }
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: SST cross diffusion is -V (lambda/omega) grad k . grad omega for linear k, omega", "[P1Flux]") {
  /*--- Interior node of a stretched split grid, F1 = 0 and rho = 1 (lambda = 2 sigma_om2), mu = mu_t = 0 so that only
   * the cross weight acts: sum_T CrossWeight_c (S k)_c -> -V_c (lambda/omega_c) b.c, V_c = sum |T|/3. ---*/
  for (const double scale : {1e-2, 1e-3}) {
    std::vector<std::array<su2double, 3>> x;
    std::vector<std::array<unsigned long, 4>> tris;
    TurbGalerkinSplitGrid(2, scale, 0.4 * scale, x, tris);
    const su2double b[2] = {0.7, -1.3}, cw[2] = {2.0, 0.5};
    const unsigned long c = 4;
    su2double cross = 0.0, volume = 0.0;
    for (const auto& t : tris) {
      int ac = -1;
      for (int a = 0; a < 3; ++a) if (t[a] == c) ac = a;
      if (ac < 0) continue;
      const su2double* xc[3] = {x[t[0]].data(), x[t[1]].data(), x[t[2]].data()};
      su2double g[3][3], S[4][4];
      const su2double size = fabs(P1Simplex::ShapeGradients(2, xc, g));
      ptg::Stiffness(2, size, g, S);
      su2double k[3], w[3], zero[3] = {0.0, 0.0, 0.0}, F1[3] = {0.0, 0.0, 0.0}, rho[3] = {1.0, 1.0, 1.0};
      for (int a = 0; a < 3; ++a) {
        k[a] = b[0] * xc[a][0] + b[1] * xc[a][1];
        w[a] = 10.0 + cw[0] * xc[a][0] + cw[1] * xc[a][1];
      }
      const auto C = ptg::MakeSSTCoefficients(3, zero, zero, F1, rho, w);
      CHECK(C.lambda == Approx(2.0 * ptg::sigma_om2));
      su2double rK[3], rW[3];
      ptg::SSTResidual(3, S, k, w, C, true, rK, rW);
      cross += rW[ac];
      volume += size / 3.0;
    }
    const su2double omega_c = 10.0 + cw[0] * x[c][0] + cw[1] * x[c][1];
    const su2double expected = -volume * 2.0 * ptg::sigma_om2 / omega_c * (b[0] * cw[0] + b[1] * cw[1]);
    CHECK(cross == Approx(expected).epsilon(1e-4));
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: SA coefficient is positive, Jacobian vs finite differences", "[P1Flux]") {
  std::mt19937 gen(6262);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  /*--- D > 0: standard SA with nu_tilde >= 0, SA-neg for any chi (fn of Allmaras, Johnson & Spalart). ---*/
  for (int draw = 0; draw < 200; ++draw) {
    const su2double nu[3] = {1e-3, 1.2e-3, 0.9e-3};
    const su2double t = 50.0 * u(gen);
    const su2double nuTilde[3] = {t * 1e-3, 0.8 * t * 1e-3, 1.1 * t * 1e-3};
    su2double dD = 0.0;
    if (t >= 0.0) CHECK(ptg::SADiffusivity(3, nu, nuTilde, false, dD) > 0.0);
    CHECK(ptg::SADiffusivity(3, nu, nuTilde, true, dD) > 0.0);
    /*--- dD/dnu_tilde_b against finite differences (same for every b). ---*/
    for (const bool neg : {false, true}) {
      su2double plus[3], minus[3], d0 = 0.0, dummy = 0.0;
      ptg::SADiffusivity(3, nu, nuTilde, neg, d0);
      std::copy(nuTilde, nuTilde + 3, plus);
      std::copy(nuTilde, nuTilde + 3, minus);
      const su2double step = 1e-9;
      plus[1] += step;
      minus[1] -= step;
      const su2double fd = (ptg::SADiffusivity(3, nu, plus, neg, dummy) - ptg::SADiffusivity(3, nu, minus, neg, dummy)) /
                           (2 * step);
      CHECK(d0 == Approx(fd).margin(1e-6 * (1.0 + fabs(fd))));
    }
  }
  for (int nDim : {2, 3}) {
    const unsigned short nNodes = nDim + 1;
    for (int trial = 0; trial < 50; ++trial) {
      su2double x[4][3], g[4][3], S[4][4];
      TurbGalerkinSimplex(gen, nDim, 1.0, x);
      const su2double size = fabs(P1Simplex::ShapeGradients(nDim, x, g));
      ptg::Stiffness(nDim, size, g, S);
      su2double nu[4] = {}, nt[4] = {};
      for (int a = 0; a < nNodes; ++a) {
        nu[a] = 1e-3 * exp(0.2 * u(gen));
        nt[a] = 1e-2 * exp(u(gen));
      }
      auto residual = [&](const su2double* v, su2double* r) {
        su2double dD = 0.0;
        const su2double D = ptg::SADiffusivity(nNodes, nu, v, false, dD);
        ptg::SAResidual(nDim, size, g, S, v, D, r);
      };
      su2double dD = 0.0;
      const su2double D = ptg::SADiffusivity(nNodes, nu, nt, false, dD);
      su2double jacA[4][4], jacP[4][4];
      ptg::SAJacobian(nDim, size, g, S, nt, D, dD, true, jacA);
      ptg::SAJacobian(nDim, size, g, S, nt, D, dD, false, jacP);
      for (int b = 0; b < nNodes; ++b) {
        su2double vp[4], vm[4], rp[4], rm[4];
        std::copy(nt, nt + 4, vp);
        std::copy(nt, nt + 4, vm);
        const su2double step = 1e-6 * nt[b];
        vp[b] += step;
        vm[b] -= step;
        residual(vp, rp);
        residual(vm, rm);
        for (int a = 0; a < nNodes; ++a) {
          const su2double fd = (rp[a] - rm[a]) / (2 * step);
          CHECK(jacA[a][b] == Approx(fd).margin(1e-6 * (1.0 + fabs(fd))));
          CHECK(jacP[a][b] == D * S[a][b]);
        }
      }
    }
  }
}

TEST_CASE("TURB_VISC_P1_GALERKIN: off by default, the edge options are unchanged when off", "[P1Flux]") {
  auto makeConfig = [](const std::string& model, const std::string& extra) {
    std::stringstream options;
    options << "SOLVER= RANS\nKIND_TURB_MODEL= " << model << "\nMACH_NUMBER= 0.3\nREYNOLDS_NUMBER= 1e6\n" << extra;
    return std::make_unique<CConfig>(options, SU2_COMPONENT::SU2_CFD, false);
  };
  /*--- The two flags of ScalarFluxOptions that the switch can touch. ---*/
  struct Flags {
    bool viscous = true;
    bool convective = true;
  };
  for (const std::string model : {"SST", "SA"}) {
    const auto configOff = makeConfig(model, "");
    const auto configOn = makeConfig(model, "TURB_VISC_P1_GALERKIN= YES\n");
    CHECK_FALSE(configOff->GetTurb_Visc_P1_Galerkin());
    CHECK(configOn->GetTurb_Visc_P1_Galerkin());

    Flags off, coarse, on;
    CHECK_FALSE(ptg::ElementDiffusionReplacesEdges(*configOff, MESH_0, off));
    CHECK(off.viscous);
    CHECK(off.convective);
    CHECK_FALSE(ptg::ElementDiffusionReplacesEdges(*configOn, MESH_0 + 1, coarse));
    CHECK(coarse.viscous);
    CHECK(ptg::ElementDiffusionReplacesEdges(*configOn, MESH_0, on));
    CHECK_FALSE(on.viscous);
    CHECK(on.convective);
  }
}

namespace {
namespace es4test {
using Row = std::array<su2double, 4>;
using State = P1BoundaryClosure::EsState;
constexpr double GasGamma = 1.4;
constexpr double turbulentK = 0.03;
constexpr auto option = "JST_ENTROPY_FOURTH_DIFFERENCE= ";

enum class Field { Nonuniform, Uniform, OddPlus, OddMinus };

struct SolversDeleter {
  void operator()(CSolver** solvers) const {
    for (auto i = 0u; i < MAX_SOLS; ++i) delete solvers[i];
    delete[] solvers;
  }
};

struct Fixture : MeshCase {
  std::unique_ptr<CSolver*, SolversDeleter> solvers;
  CEulerSolver* flow;
  CEulerVariable* nodes;
  std::vector<su2double> sensor;
  std::vector<bool> boundary;
  std::vector<State> state;

  Fixture(const std::string& mesh, const std::string& opts, bool es4, bool fourth,
          Field field = Field::Nonuniform, bool sst = false, bool wall = false, bool partitionCrossing = false,
          bool second = true, bool sa = false, bool custom = false, bool implicit = true,
          PointPartition partition = nullptr)
      : MeshCase(mesh, Options(opts, es4, fourth, sst, wall || custom, second, implicit) +
                           (sa ? "KIND_TURB_MODEL= SA\n" : ""),
                 sst || sa ? "RANS" : (wall || custom) ? "NAVIER_STOKES" : "EULER", wall, partitionCrossing, custom,
                 partition),
        sensor(geometry->GetnPoint()), boundary(geometry->GetnPoint()), state(geometry->GetnPoint()) {
    geometry->PreprocessP2PComms(geometry.get(), config.get());
    geometry->InitiateComms(geometry.get(), config.get(), MPI_QUANTITIES::NEIGHBORS);
    geometry->CompleteComms(geometry.get(), config.get(), MPI_QUANTITIES::NEIGHBORS);
    geometry->UpdateP1FluxCoefficients(config.get());
    config->SetKind_TimeIntScheme(implicit ? EULER_IMPLICIT : EULER_EXPLICIT);
    const auto nOwn = geometry->GetnPointDomain();
    std::vector<bool> rawHalo;
    for (auto i = 0ul; i < geometry->GetnPoint(); ++i) {
      const auto* xy = geometry->nodes->GetCoord(i);
      boundary[i] = xy[0] == 0 || xy[0] == 1 || xy[1] == 0 || xy[1] == 1;
      if (partitionCrossing && es4 && i >= nOwn) {
        // Force the owner flag exchange to overwrite a deliberately wrong halo flag.
        rawHalo.push_back(geometry->nodes->GetPhysicalBoundary(i));
        geometry->nodes->SetPhysicalBoundary(i, !boundary[i]);
      }
    }
    solvers.reset(CSolverFactory::CreateSolverContainer(config->GetKind_Solver(), config.get(), geometry.get(), MESH_0));
    flow = static_cast<CEulerSolver*>(solvers.get()[FLOW_SOL]);
    nodes = static_cast<CEulerVariable*>(flow->GetNodes());
    for (size_t i = 0; i < rawHalo.size(); ++i) geometry->nodes->SetPhysicalBoundary(nOwn + i, rawHalo[i]);
    SetState(field, sst, wall || sa || custom);
    if (sa) {
      auto* turbulence = solvers.get()[TURB_SOL]->GetNodes();
      for (auto i = 0ul; i < geometry->GetnPoint(); ++i)
        turbulence->SetSolution(i, 0, 1e-5 * (1 + geometry->nodes->GetGlobalIndex(i) % 7));
    }
    flow->SetCentered_Dissipation_Sensor(geometry.get(), config.get());
    for (auto i = 0ul; i < geometry->GetnPoint(); ++i) {
      const auto id = geometry->nodes->GetGlobalIndex(i);
      sensor[i] = nodes->GetSensor(i);
      // Fixed global-index coefficients isolate MPI assembly from the legacy sensor.
      nodes->SetSensor(i, field == Field::Nonuniform && id % 17 == 0 ? 0.3 : 0.0);
      nodes->SetLambda(i, field == Field::Nonuniform ? 0.6 + 0.03 * (id % 7) : 0.6);
    }
    if (!es4) flow->SetUndivided_Laplacian(geometry.get(), config.get());
  }

  static std::string Options(const std::string& opts, bool es4, bool fourth, bool sst, bool wall, bool second,
                             bool implicit = true) {
    const auto groupSize = omp_get_max_threads() > 1 ? Double::Size : 1;
    std::string text = opts + "TIME_DISCRE_FLOW= " + (implicit ? "EULER_IMPLICIT" : "EULER_EXPLICIT") +
                       "\nEDGE_COLORING_GROUP_SIZE= " + std::to_string(groupSize) + "\nMGLEVEL= 0\n" +
                       option + (es4 ? "YES\n" : "NO\n") + "JST_SENSOR_COEFF= ( " +
                       (second ? "0.5" : "0.0") + (fourth ? ", 0.025 )\n" : ", 0.0 )\n");
    if (sst) text += "KIND_TURB_MODEL= SST\nMUSCL_TURB= NO\n";
    if (wall) text += "BC_WALL_ENTROPY_P1= YES\nVISC_P1_ENTROPY= YES\n"
                      "CONDUCTIVITY_MODEL= CONSTANT_PRANDTL\nJST_WEAK_WALL_DISSIPATION= YES\n";
    return text;
  }

  void SetState(Field field, bool sst, bool wall, double uniformStep = 0.0) {
    for (auto i = 0ul; i < geometry->GetnPoint(); ++i) {
      State s;
      const auto id = geometry->nodes->GetGlobalIndex(i);
      const auto* xy = geometry->nodes->GetCoord(i);
      if (field == Field::Nonuniform) {
        s.vel[0] = 0.16;
        s.vel[1] = -0.08;
        s.rho += 0.02 * (id % 9);
        s.p += (xy[0] >= 0.5 ? 0.37 : 0.0) + 0.03 * (id % 5);
        s.vel[0] += 0.014 * (id % 6);
        s.vel[1] -= 0.016 * (id % 4);
      }
      if (field == Field::OddPlus || field == Field::OddMinus) {
        const auto parity = (id / 9 + id % 9) % 2;
        s.rho += (field == Field::OddPlus ? 1e-4 : -1e-4) * (parity ? -1 : 1);
      }
      if (field == Field::Uniform && uniformStep != 0.0) {
        s.rho += uniformStep * (id % 7);
        s.vel[0] += uniformStep * (id % 5);
        s.vel[1] -= uniformStep * (id % 3);
        s.p += uniformStep * (id % 11);
      }
      state[i] = s;
      Row U;
      P1BoundaryClosure::EsConservative(2, GasGamma, s, U.data());
      if (sst) {
        U[3] += s.rho * turbulentK;
        solvers.get()[TURB_SOL]->GetNodes()->SetSolution(i, 0, turbulentK);
      }
      nodes->SetSolution(i, U.data());
      if (sst || wall)
        REQUIRE(static_cast<CNSVariable*>(nodes)->SetPrimVar(i, 0.0, sst ? turbulentK : 0.0, flow->GetFluidModel()));
      else
        REQUIRE(nodes->SetPrimVar(i, flow->GetFluidModel()));
    }
  }

  void Assemble(bool flipHalo = false) {
    if (flipHalo) {
      for (auto i = geometry->GetnPointDomain(); i < geometry->GetnPoint(); ++i)
        geometry->nodes->SetPhysicalBoundary(i, !boundary[i]);
    }
    flow->LinSysRes.SetValZero();
    if (config->GetKind_TimeIntScheme() == EULER_IMPLICIT) flow->Jacobian.SetValZero();
    flow->Centered_Residual(geometry.get(), solvers.get(), nullptr, config.get(), MESH_0, 0);
  }

  std::vector<Row> TrueEdgeFluxes() {
    const auto* turb = solvers.get()[TURB_SOL];
    const auto* turbNodes = turb ? turb->GetNodes() : nullptr;
    std::unique_ptr<CNumericsSIMD> kernel(CNumericsSIMD::CreateNumerics(*config, 2, MESH_0, turbNodes));
    const auto nEdge = geometry->GetnEdge();
    CSysVector<su2double> edgeFlux(nEdge, nEdge, 4);
    SparseMatrixType unused;
    const auto timeScheme = config->GetKind_TimeIntScheme();
    config->SetKind_TimeIntScheme(EULER_EXPLICIT);
    std::vector<Row> out(nEdge);
    // Match the solver's contiguous endpoint loads and repeat a valid index for tail gathers.
    for (auto e = 0ul; e < nEdge; e += Double::Size) {
      const auto count = std::min<unsigned long>(Double::Size, nEdge - e);
      Int iEdge;
      Double mask;
      for (auto lane = 0ul; lane < Double::Size; ++lane) {
        const bool valid = lane < count;
        iEdge[lane] = valid ? e + lane : e;
        mask[lane] = valid;
      }
      kernel->ComputeFlux(iEdge, *config, *geometry, *nodes, UpdateType::REDUCTION, mask, edgeFlux, unused, nullptr);
      for (auto lane = 0ul; lane < count; ++lane)
        std::copy_n(edgeFlux.GetBlock(e + lane), 4, out[e + lane].begin());
    }
    config->SetKind_TimeIntScheme(timeScheme);
    return out;
  }
};

struct Coupling {
  unsigned long i, k, index;
  bool split;
  su2double chi, share, eps2Lambda;
  su2double a = 0.0, b = 0.0;
  su2double unmaskedChi = 0.0;
};

/*--- Independent reconstruction from the raw normals, Lambda, pressure sensor and pi. ---*/
struct RawCoefficients { su2double chi, eps2Lambda, unmaskedChi; };

su2double NeighborWeight(const Fixture& f, unsigned long point) {
  if (f.config->GetEdge_Form_P1_Mixed_Diss_Mean()) return f.nodes->JSTPairNeighbor(point);
  return f.geometry->nodes->GetnNeighbor(point);
}

RawCoefficients RawChi(const Fixture& f, unsigned long i, unsigned long k, const su2double* n, bool projection,
                 bool split, su2double share) {
  const auto ni = NeighborWeight(f, i), nk = NeighborWeight(f, k);
  const auto& si = f.state[i];
  const auto& sk = f.state[k];
  const auto* xi = f.geometry->nodes->GetCoord(i);
  const auto* xk = f.geometry->nodes->GetCoord(k);
  const su2double ex = xk[0] - xi[0], ey = xk[1] - xi[1];
  const auto dx = 0.5 * (si.vel[0] + sk.vel[0]), dy = 0.5 * (si.vel[1] + sk.vel[1]);
  auto area = std::hypot(n[0], n[1]);
  auto speedArea = dx * n[0] + dy * n[1];
  if (projection) {
    area = (n[0] * ex + n[1] * ey) / std::hypot(ex, ey);
    speedArea = area / std::hypot(ex, ey) * (dx * ex + dy * ey);
    if (split) area = std::abs(area);
  }
  const auto radius = std::abs(speedArea) + 0.5 * (f.nodes->GetSoundSpeed(i) + f.nodes->GetSoundSpeed(k)) * area;
  if (radius == 0.0) return {};
  const auto phi_i = std::pow(f.nodes->GetLambda(i) / (4.0 * radius), 0.3);
  const auto phi_k = std::pow(f.nodes->GetLambda(k) / (4.0 * radius), 0.3);
  const auto scale = 3.0 * (ni + nk) / (ni * nk);
  const auto eps2 = 0.5 * f.config->GetKappa_2nd_Flow() * (f.nodes->GetSensor(i) + f.nodes->GetSensor(k)) * scale;
  const auto eps4 = std::max(0.0, f.config->GetKappa_4th_Flow() - eps2) * scale * scale / 4.0;
  const auto keep = !f.config->GetJST_Weak_Wall_Diss() || f.nodes->JSTWallNode(i) == f.nodes->JSTWallNode(k);
  const auto lambda = std::pow(share, 0.3) * radius * (4.0 * phi_i * phi_k / (phi_i + phi_k));
  return {keep * eps4 * lambda, eps2 * lambda, eps4 * lambda};
}

std::vector<Coupling> RawGraph(const Fixture& f) {
  const auto& edges = *f.geometry->edges;
  const auto nOwn = f.geometry->GetnPointDomain();
  const bool aligned = f.config->GetEdge_Form_P1_Diss_Aligned();
  std::vector<Coupling> graph;
  for (auto e = 0ul; e < f.geometry->GetnEdge(); ++e) {
    const auto i = edges.GetNode(e, 0), k = edges.GetNode(e, 1);
    if (i >= nOwn && k >= nOwn) {
      CHECK(f.nodes->ESFourthEdgeWeight(e) == 0.0);
      continue;
    }
    const auto* n = aligned ? edges.GetFormNormal()[e] : edges.GetNormal(e);
    const auto chi = RawChi(f, i, k, n, aligned || f.config->GetEdge_Diss_Projected(), false, 1.0);
    graph.push_back({i, k, e, false, chi.chi, 1.0, chi.eps2Lambda, 0.0, 0.0, chi.unmaskedChi});
  }
  if (!f.config->GetEdge_Form_P1_Mixed_Diss_Mean()) return graph;
  for (auto e = 0ul; e < edges.GetSplitNodes().size(); ++e) {
    const auto i = edges.GetSplitNodes()[e][0], k = edges.GetSplitNodes()[e][1];
    if (i >= nOwn && k >= nOwn) {
      CHECK(f.flow->GetESFourthPairWeight()(e) == 0.0);
      continue;
    }
    const auto share = edges.GetSplitShare()(e);
    const auto chi = RawChi(f, i, k, edges.GetSplitNormal()[e], true, true, share);
    graph.push_back({i, k, e, true, chi.chi, share, chi.eps2Lambda});
    const auto a = f.flow->GetESFourthPairWeight()(e);
    CHECK(a * a == Approx(share * chi.chi).epsilon(1e-12));
  }
  return graph;
}

bool Directed(ES4_VARIANT variant) {
  return variant == ES4_VARIANT::TENSOR_WEIGHTS || variant == ES4_VARIANT::WALL_LINEAR_GHOST;
}

std::array<su2double, 2> UnitEdge(const Fixture& f, unsigned long i, unsigned long k) {
  const auto* a = f.geometry->nodes->GetCoord(i);
  const auto* b = f.geometry->nodes->GetCoord(k);
  const auto length = std::hypot(b[0] - a[0], b[1] - a[1]);
  if (length == 0.0) return {};
  return {{(b[0] - a[0]) / length, (b[1] - a[1]) / length}};
}

// Modified Gram-Schmidt on the raw chi design, independent of the solver's Householder reflectors.
bool ReferenceQR(const std::vector<std::array<su2double, 4>>& samples, su2double* K) {
  if (samples.size() < 3) return false;
  std::vector<std::array<su2double, 4>> q = samples;
  su2double R[3][3]{}, rhs[3]{};
  auto dot = [&](unsigned i, unsigned k) {
    su2double sum = 0.0;
    for (const auto& row : q) sum += row[i] * row[k];
    return sum;
  };
  const auto norm = std::sqrt(std::max({dot(0, 0), dot(1, 1), dot(2, 2)}));
  const auto tol = samples.size() * std::numeric_limits<su2double>::epsilon() * norm;
  for (auto k = 0u; k < 3; ++k) {
    R[k][k] = std::sqrt(dot(k, k));
    if (!(R[k][k] > tol)) return false;
    for (auto& row : q) row[k] /= R[k][k];
    rhs[k] = dot(k, 3);
    for (auto j = k + 1; j < 3; ++j) {
      R[k][j] = dot(k, j);
      for (auto& row : q) row[j] -= R[k][j] * row[k];
    }
  }
  for (auto k = 3u; k-- > 0;) {
    K[k] = rhs[k];
    for (auto j = k + 1; j < 3; ++j) K[k] -= R[k][j] * K[j];
    K[k] /= R[k][k];
  }
  return true;
}

std::vector<su2double> GlobalPointData(const Fixture& f, const std::vector<su2double>& local, int width) {
  std::vector<su2double> global(local.size());
  SU2_MPI::Allreduce(local.data(), global.data(), global.size(), MPI_DOUBLE, MPI_SUM, SU2_MPI::GetComm());
  std::vector<su2double> result(f.geometry->GetnPoint() * width);
  for (auto i = 0ul; i < f.geometry->GetnPoint(); ++i) {
    const auto id = f.geometry->nodes->GetGlobalIndex(i);
    std::copy_n(global.data() + width * id, width, result.data() + width * i);
  }
  return result;
}

void ReferenceTensorWeights(const Fixture& f, std::vector<Coupling>& graph) {
  const auto nOwn = f.geometry->GetnPointDomain();
  std::vector<std::vector<std::array<su2double, 4>>> samples(nOwn);
  for (const auto& e : graph) {
    if (e.split || e.chi <= 0.0) continue;
    const auto t = UnitEdge(f, e.i, e.k);
    const std::array<su2double, 4> row{{t[0] * t[0], 2.0 * t[0] * t[1], t[1] * t[1], e.chi}};
    if (e.i < nOwn) samples[e.i].push_back(row);
    if (e.k < nOwn) samples[e.k].push_back(row);
  }
  std::vector<su2double> fits(4 * f.geometry->GetGlobal_nPointDomain());
  for (auto i = 0ul; i < nOwn; ++i) {
    auto* fit = fits.data() + 4 * f.geometry->nodes->GetGlobalIndex(i);
    fit[3] = ReferenceQR(samples[i], fit);
  }
  const auto global = GlobalPointData(f, fits, 4);
  for (auto i = 0ul; i < f.geometry->GetnPoint(); ++i)
    CHECK(f.nodes->ESFourthNodeData(i, 3) == global[4 * i + 3]);
  for (auto& e : graph) {
    if (e.split || e.chi <= 0.0) continue;
    const auto t = UnitEdge(f, e.i, e.k);
    auto fitWeight = [&](unsigned long i, su2double& a) {
      const auto* K = global.data() + 4 * i;
      if (K[3]) a = std::sqrt(std::max(su2double(0), K[0] * t[0] * t[0] + 2 * K[1] * t[0] * t[1] + K[2] * t[1] * t[1]));
    };
    fitWeight(e.i, e.a);
    fitWeight(e.k, e.b);
  }
}

void ReferenceGhostWeights(const Fixture& f, std::vector<Coupling>& graph) {
  const auto nOwn = f.geometry->GetnPointDomain();
  const auto& points = *f.geometry->nodes;
  auto wall = [&](unsigned long i) { return points.GetCoord(i, 1) == 0.0; };
  std::vector<su2double> ghosts(2 * f.geometry->GetGlobal_nPointDomain());
  for (auto i = 0ul; i < nOwn; ++i) {
    if (f.boundary[i]) continue;
    std::array<su2double, 2> direction{};
    auto* ghost = ghosts.data() + 2 * points.GetGlobalIndex(i);
    std::vector<unsigned long> targets;
    for (const auto& e : graph) {
      if (e.split || (e.i != i && e.k != i)) continue;
      const auto k = e.i == i ? e.k : e.i;
      if (!wall(k)) {
        targets.push_back(k);
        continue;
      }
      const auto t = UnitEdge(f, i, k);
      if (t == std::array<su2double, 2>{}) continue;
      const auto a = std::sqrt(e.unmaskedChi);
      ghost[0] += a;
      for (auto d = 0u; d < 2; ++d) direction[d] += a * t[d];
    }
    const auto norm = std::hypot(direction[0], direction[1]);
    if (!(ghost[0] > 0.0 && norm > 0.0)) continue;
    std::pair<su2double, unsigned long> best{-0.9, std::numeric_limits<unsigned long>::max()};
    for (const auto k : targets) {
      const auto t = UnitEdge(f, i, k);
      best = std::min(best, std::make_pair((t[0] * direction[0] + t[1] * direction[1]) / norm, points.GetGlobalIndex(k)));
    }
    if (best.second != std::numeric_limits<unsigned long>::max()) ghost[1] = best.second + 1;
  }
  const auto global = GlobalPointData(f, ghosts, 2);
  for (auto i = 0ul; i < f.geometry->GetnPoint(); ++i) {
    const auto& data = f.nodes->ESFourthNodeData;
    CHECK(data(i, 0) == Approx(global[2 * i]).margin(1e-14));
    unsigned long target;
    const bool found = JSTEntropyFourth::DecodeGhostTarget(data[i] + 1, target);
    CHECK(found == (global[2 * i + 1] != 0.0));
    if (found) CHECK(target + 1 == global[2 * i + 1]);
  }
  for (auto& e : graph) {
    if (e.split) continue;
    if (global[2 * e.i + 1] == points.GetGlobalIndex(e.k) + 1) e.a -= global[2 * e.i];
    if (global[2 * e.k + 1] == points.GetGlobalIndex(e.i) + 1) e.b -= global[2 * e.k];
  }
}

std::vector<Coupling> Graph(const Fixture& f, ES4_VARIANT variant = ES4_VARIANT::NONE) {
  auto graph = RawGraph(f);
  for (auto& e : graph) e.a = e.b = std::sqrt(e.chi * e.share);
  if (variant == ES4_VARIANT::TENSOR_WEIGHTS) ReferenceTensorWeights(f, graph);
  if (variant == ES4_VARIANT::WALL_LINEAR_GHOST) ReferenceGhostWeights(f, graph);
  return graph;
}

void LegacyParity(Fixture& active, Fixture& legacy, Fixture& zero, const std::vector<Coupling>& graph) {
  const auto full = legacy.TrueEdgeFluxes(), base = zero.TrueEdgeFluxes();
  const auto nPoint = legacy.geometry->GetnPointDomain();
  double masked = 0.0;
  std::vector<Row> predicted(nPoint), incident(nPoint);
  for (const auto& e : graph) {
    CAPTURE(e.index, e.split, active.geometry->nodes->GetGlobalIndex(e.i), active.geometry->nodes->GetGlobalIndex(e.k));
    if (active.config->GetJST_Weak_Wall_Diss() && active.nodes->JSTWallNode(e.i) != active.nodes->JSTWallNode(e.k)) {
      CHECK(e.chi == 0.0);
      ++masked;
    }
    for (auto v = 0u; v < 4; ++v) {
      const auto jump = legacy.nodes->GetUndivided_Laplacian(e.i, v) - legacy.nodes->GetUndivided_Laplacian(e.k, v);
      const auto expected = -e.chi * jump;
      if (!e.split) {
        const auto weight = active.nodes->ESFourthEdgeWeight(e.index);
        CHECK(weight * weight == Approx(e.chi).epsilon(1e-12));
        CHECK(full[e.index][v] - base[e.index][v] ==
              Approx(expected).epsilon(1e-12).margin(4e-15 * std::abs(base[e.index][v])));
      }
      if (e.i < nPoint) {
        predicted[e.i][v] += expected;
        incident[e.i][v] += std::abs(expected);
      }
      if (e.k < nPoint) {
        predicted[e.k][v] -= expected;
        incident[e.k][v] += std::abs(expected);
      }
    }
  }
  if (active.config->GetJST_Weak_Wall_Diss()) CHECK(GlobalSum(masked) > 0.0);
  legacy.Assemble();
  zero.Assemble();
  for (auto i = 0ul; i < nPoint; ++i) {
    const auto* fullRow = legacy.flow->LinSysRes.GetBlock(i);
    const auto* baseRow = zero.flow->LinSysRes.GetBlock(i);
    for (auto v = 0u; v < 4; ++v)
      CHECK(fullRow[v] - baseRow[v] == Approx(predicted[i][v]).margin(1e-12 * incident[i][v] + 5e-15));
  }
}

using Block = std::array<su2double, 16>;

// T_i is the derivative of (rho, rho v, rho H) with respect to the hat conservative state.
Block ReferenceBlock(const State& s, su2double coefficient) {
  Block block{};
  block[0] = block[5] = block[10] = coefficient;
  block[15] = coefficient * GasGamma;
  const auto energy = coefficient * (GasGamma - 1.0);
  for (auto d = 0u; d < 2; ++d) {
    block[12] += energy * 0.5 * s.vel[d] * s.vel[d];
    block[13 + d] -= energy * s.vel[d];
  }
  return block;
}

Row ReferenceMultiply(const Block& matrix, const Row& row) {
  Row result{};
  for (auto v = 0u; v < 4; ++v)
    for (auto j = 0u; j < 4; ++j) result[v] += matrix[4 * v + j] * row[j];
  return result;
}

// Assemble the symmetric Hessian from its density, velocity and entropy quadratic form in primitive variations.
Block ReferenceEntropyHessian(const State& s) {
  const std::array<Row, 2> velocity{{{{-s.vel[0] / s.rho, 1.0 / s.rho, 0.0, 0.0}},
                                     {{-s.vel[1] / s.rho, 0.0, 1.0 / s.rho, 0.0}}}};
  const Row entropy{{(GasGamma - 1.0) * 0.5 * (s.vel[0] * s.vel[0] + s.vel[1] * s.vel[1]) / s.p - 1.0 / s.rho,
                     -(GasGamma - 1.0) * s.vel[0] / s.p, -(GasGamma - 1.0) * s.vel[1] / s.p,
                     (GasGamma - 1.0) / s.p}};
  Block W{};
  W[0] = 1.0 / s.rho;
  for (auto v = 0u; v < 4; ++v)
    for (auto j = 0u; j < 4; ++j)
      W[4 * v + j] += s.rho * s.rho / s.p * (velocity[0][v] * velocity[0][j] + velocity[1][v] * velocity[1][j]) +
                      s.rho / (GasGamma - 1.0) * entropy[v] * entropy[j];
  return W;
}

Block ReferenceMidpoint(const Row& wi, const Row& wk) {
  Row mid;
  for (auto v = 0u; v < 4; ++v) mid[v] = 0.5 * (wi[v] + wk[v]);
  State state;
  P1BoundaryClosure::EsStateFromEntropyVariables(2, GasGamma, mid.data(), state);
  su2double dP[5][5], dU[5][5];
  P1BoundaryClosure::EsProjectionJacobian(2, GasGamma, state, dP);
  P1BoundaryClosure::EsConservativeJacobian(2, GasGamma, state, dU);
  Block H{};
  for (auto v = 0u; v < 4; ++v)
    for (auto j = 0u; j < 4; ++j)
      for (auto p = 0u; p < 4; ++p) H[4 * v + j] += dU[v][p] * dP[p][j];
  return H;
}

struct ClosureLine {
  unsigned long b, k, k2;
  su2double a;
};

std::vector<ClosureLine> ReferenceClosure(const Fixture& f, const std::vector<Coupling>& graph) {
  const auto& points = *f.geometry->nodes;
  std::vector<ClosureLine> lines;
  for (const auto& edge : graph) {
    if (edge.split || edge.a <= 0.0 || f.boundary[edge.i] == f.boundary[edge.k]) continue;
    const auto b = f.boundary[edge.i] ? edge.i : edge.k;
    const auto k = f.boundary[edge.i] ? edge.k : edge.i;
    const auto outward = UnitEdge(f, k, b);
    std::map<unsigned long, unsigned long> candidates;
    for (const auto& neighbor : graph) {
      if (neighbor.split || (neighbor.i != k && neighbor.k != k)) continue;
      const auto m = neighbor.i == k ? neighbor.k : neighbor.i;
      if (!f.boundary[m]) candidates.emplace(points.GetGlobalIndex(m), m);
    }
    auto target = f.geometry->GetnPoint();
    double best = -0.9;
    for (const auto& candidate : candidates) {
      const auto m = candidate.second;
      const auto direction = UnitEdge(f, k, m);
      const auto cosine = outward[0] * direction[0] + outward[1] * direction[1];
      if (cosine <= -0.9 && (target == f.geometry->GetnPoint() || cosine < best - 1e-14)) {
        best = cosine;
        target = m;
      }
    }
    if (target != f.geometry->GetnPoint()) lines.push_back({b, k, target, edge.a});
  }
  return lines;
}

// Form the dense closure matrix in entropy variables from reconstructed weights and analytic Jacobians.
std::vector<Block> ClosureBlocks(const Fixture& f, const std::vector<ClosureLine>& lines, bool chord) {
  const auto n = f.state.size();
  std::vector<Block> B(n * n);
  std::vector<Row> w(n);
  for (auto i = 0ul; i < n; ++i)
    P1BoundaryClosure::EsEntropyVariables(2, GasGamma, f.state[i], w[i].data());
  for (const auto& line : lines) {
    const auto b = line.b, k = line.k, k2 = line.k2;
    const auto W = ReferenceEntropyHessian(f.state[b]);
    auto add = [&](unsigned long minus, const Block& H) {
      for (auto v = 0u; v < 4; ++v) {
        for (auto j = 0u; j < 4; ++j) {
          su2double block = v == j ? line.a : 0.0;
          if (chord) {
            block = 0.0;
            for (auto p = 0u; p < 4; ++p) block += line.a * W[4 * v + p] * H[4 * p + j];
          }
          B[b * n + k][4 * v + j] += block;
          B[b * n + minus][4 * v + j] -= block;
        }
      }
    };
    add(b, ReferenceMidpoint(w[b], w[k]));
    if (k2 != n) add(k2, ReferenceMidpoint(w[k], w[k2]));
  }
  return B;
}

void ApplyClosureTranspose(const std::vector<Block>& B, const std::vector<Row>& q,
                           std::vector<Row>& residual, std::vector<Row>& scale) {
  if (B.empty()) return;
  const auto n = q.size();
  for (auto i = 0ul; i < n; ++i)
    for (auto k = 0ul; k < n; ++k)
      for (auto v = 0u; v < 4; ++v)
        for (auto j = 0u; j < 4; ++j) {
          const auto term = B[i * n + k][4 * j + v] * q[i][j];
          residual[k][v] += term;
          scale[k][v] += std::abs(term);
        }
}

struct Expected {
  std::vector<Row> rowInput, x, q, residual, xScale, qScale, rScale;
  std::vector<su2double> sum, rho;
  su2double splitFlux = 0.0;

  explicit Expected(size_t n = 0)
      : rowInput(n), x(n), q(n), residual(n), xScale(n), qScale(n), rScale(n), sum(n), rho(n, 1.0) {}
};

State ReferenceMean(const Fixture& f) {
  su2double sums[5]{}, global[5]{};
  for (auto i = 0ul; i < f.geometry->GetnPointDomain(); ++i) {
    const auto vol = f.geometry->nodes->GetVolume(i);
    const auto& s = f.state[i];
    sums[0] += vol;
    sums[1] += vol * s.rho;
    sums[2] += vol * s.p;
    for (auto d = 0u; d < 2; ++d) sums[3 + d] += vol * s.vel[d];
  }
  SU2_MPI::Allreduce(sums, global, 5, MPI_DOUBLE, MPI_SUM, SU2_MPI::GetComm());
  State result;
  result.rho = global[1] / global[0];
  result.p = global[2] / global[0];
  for (auto d = 0u; d < 2; ++d) result.vel[d] = global[3 + d] / global[0];
  return result;
}

Expected Apply(const Fixture& f, const std::vector<Coupling>& graph, ES4_VARIANT variant = ES4_VARIANT::NONE,
               const std::vector<Block>& closure = {}) {
  const auto n = f.geometry->GetnPoint(), nOwn = f.geometry->GetnPointDomain();
  Expected out(n);
  const bool match = variant == ES4_VARIANT::DIAGONAL_MATCH;
  const bool reference = variant == ES4_VARIANT::REFERENCE_STATE_J;
  const bool linearized = variant == ES4_VARIANT::LINEARIZED_STATE_MAP;
  const bool chord = IsES4ChordRow(variant);
  const auto mean = reference ? ReferenceMean(f) : State{};
  std::vector<su2double> C(nOwn), Q(nOwn);
  for (auto i = 0ul; i < n; ++i) {
    if (linearized)
      P1BoundaryClosure::EsConservative(2, GasGamma, f.state[i], out.rowInput[i].data());
    else
      P1BoundaryClosure::EsEntropyVariables(2, GasGamma, f.state[i], out.rowInput[i].data());
  }
  auto add = [&](unsigned long i, unsigned long k, su2double a, const Coupling& e) {
    if (i >= nOwn) return;
    if (match) {
      C[i] += e.chi * (NeighborWeight(f, i) + e.share);
      if (!f.boundary[k] || f.boundary[i]) Q[i] += e.chi * e.share;
    }
    if (f.boundary[i] && !f.boundary[k]) return;
    out.sum[i] += a;
    Row jump;
    for (auto v = 0u; v < 4; ++v) jump[v] = out.rowInput[i][v] - out.rowInput[k][v];
    if (chord && a != 0.0)
      jump = ReferenceMultiply(ReferenceEntropyHessian(f.state[i]),
                               ReferenceMultiply(ReferenceMidpoint(out.rowInput[i], out.rowInput[k]), jump));
    for (auto v = 0u; v < 4; ++v) {
      const auto term = a * jump[v];
      out.x[i][v] += term;
      out.xScale[i][v] += std::abs(term);
    }
  };
  for (const auto& e : graph) {
    add(e.i, e.k, e.a, e);
    add(e.k, e.i, e.b, e);
  }
  for (auto i = 0ul; i < nOwn; ++i) {
    if (!closure.empty()) {
      // The dense B rows sum to zero. Center w at the receiving node to avoid canceling the uniform component.
      for (auto k = 0ul; k < n; ++k) {
        Row jump;
        for (auto v = 0u; v < 4; ++v) jump[v] = out.rowInput[k][v] - out.rowInput[i][v];
        const auto term = ReferenceMultiply(closure[i * n + k], jump);
        for (auto v = 0u; v < 4; ++v) {
          out.x[i][v] += term[v];
          out.xScale[i][v] += std::abs(term[v]);
        }
      }
    }
    const auto diagonal = out.sum[i] * out.sum[i] + Q[i];
    if (match && diagonal > 0.0) out.rho[i] = C[i] / diagonal;
    if (linearized) {
      const auto T = ReferenceBlock(f.state[i], 1.0);
      for (auto v = 0u; v < 4; ++v)
        for (auto j = 0u; j < 4; ++j) {
          const auto term = T[4 * v + j] * out.x[i][j];
          out.q[i][v] += term;
          out.qScale[i][v] += std::abs(term);
        }
      continue;
    }
    // Use the analytic primitive Jacobians independently of EntropyStateAction.
    su2double dP[5][5], dU[5][5];
    const auto& state = reference ? mean : f.state[i];
    P1BoundaryClosure::EsProjectionJacobian(2, GasGamma, state, dP);
    P1BoundaryClosure::EsConservativeJacobian(2, GasGamma, state, dU);
    dU[3][3] += 1.0;
    for (auto v = 0u; v < 4; ++v)
      for (auto p = 0u; p < 4; ++p)
        for (auto j = 0u; j < 4; ++j) {
          const auto term = out.rho[i] * dU[v][p] * dP[p][j] * out.x[i][j];
          out.q[i][v] += term;
          out.qScale[i][v] += std::abs(term);
        }
  }
  return out;
}

Row ReferenceCouplingFlux(const Fixture& f, const Expected& out, const Coupling& e, ES4_VARIANT variant) {
  const bool s = !f.boundary[e.i] || f.boundary[e.k], t = !f.boundary[e.k] || f.boundary[e.i];
  Row flux{};
  if (IsES4ChordRow(variant)) {
    if (e.a == 0.0 && e.b == 0.0) return flux;
    const auto H = ReferenceMidpoint(out.rowInput[e.i], out.rowInput[e.k]);
    const auto left = ReferenceMultiply(H, ReferenceMultiply(ReferenceEntropyHessian(f.state[e.i]), out.q[e.i]));
    const auto right = ReferenceMultiply(H, ReferenceMultiply(ReferenceEntropyHessian(f.state[e.k]), out.q[e.k]));
    for (auto v = 0u; v < 4; ++v) flux[v] = s * e.a * left[v] - t * e.b * right[v];
  } else {
    for (auto v = 0u; v < 4; ++v) flux[v] = s * e.a * out.q[e.i][v] - t * e.b * out.q[e.k][v];
  }
  return flux;
}

/*--- The test reconstructs the global directed graph by exchanging independent q rows in global-ID order. ---*/
void ExpectedTranspose(const Fixture& f, const std::vector<Coupling>& graph, Expected& out,
                       ES4_VARIANT variant = ES4_VARIANT::NONE, const std::vector<Block>& closure = {}) {
  const auto nOwn = f.geometry->GetnPointDomain();
  constexpr int width = 10;
  std::vector<su2double> local(width * f.geometry->GetGlobal_nPointDomain());
  for (auto i = 0ul; i < nOwn; ++i) {
    auto* row = local.data() + width * f.geometry->nodes->GetGlobalIndex(i);
    std::copy_n(out.q[i].data(), 4, row);
    std::copy_n(out.qScale[i].data(), 4, row + 4);
    row[8] = out.sum[i];
    row[9] = out.rho[i];
  }
  const auto global = GlobalPointData(f, local, width);
  for (auto i = nOwn; i < f.geometry->GetnPoint(); ++i) {
    const auto* row = global.data() + width * i;
    std::copy_n(row, 4, out.q[i].data());
    std::copy_n(row + 4, 4, out.qScale[i].data());
    out.sum[i] = row[8];
    if (variant == ES4_VARIANT::DIAGONAL_MATCH) out.rho[i] = row[9];
  }
  for (const auto& e : graph) {
    const auto expectedFlux = ReferenceCouplingFlux(f, out, e, variant);
    for (auto v = 0u; v < 4; ++v) {
      const auto flux = expectedFlux[v];
      out.residual[e.i][v] += flux;
      out.residual[e.k][v] -= flux;
      out.rScale[e.i][v] += std::abs(flux);
      out.rScale[e.k][v] += std::abs(flux);
      if (e.split) out.splitFlux = std::max(out.splitFlux, std::abs(flux));
    }
  }
  ApplyClosureTranspose(closure, out.q, out.residual, out.rScale);
}

Row FourthRow(const Fixture& f, const Fixture& zero, unsigned long i, double k = 0.0) {
  Row row{};
  for (auto v = 0u; v < 4; ++v) row[v] = f.flow->LinSysRes(i, v) - zero.flow->LinSysRes(i, v);
  // Constant k gives k_face * R_rho on both paths. Remove it to recover the hat-energy row.
  row[3] -= k * row[0];
  return row;
}

void CheckIdentity(const Fixture& full, const Fixture& zero, const Expected& expected, bool sst = false) {
  Row sum{}, scale{};
  const auto variant = full.config->GetJST_ES4_Variant();
  const bool entropyIdentity = variant != ES4_VARIANT::LINEARIZED_STATE_MAP;
  const bool closed = variant == ES4_VARIANT::CHORD_ROW_CLOSED;
  const double tolerance = closed ? 64 * std::numeric_limits<su2double>::epsilon() : 1e-12;
  double rate = 0.0, production = 0.0, magnitude = 0.0;
  for (auto i = 0ul; i < full.geometry->GetnPointDomain(); ++i) {
    CAPTURE(i, full.geometry->nodes->GetGlobalIndex(i));
    const auto r = FourthRow(full, zero, i, sst ? turbulentK : 0.0);
    double term = 0.0;
    for (auto v = 0u; v < 4; ++v) {
      CHECK(r[v] == Approx(expected.residual[i][v]).margin(1e-12 * expected.rScale[i][v] + 5e-15));
      CHECK(full.nodes->ESFourthNodal(i, v) == Approx(expected.q[i][v]).epsilon(1e-12).margin(1e-14));
      if (entropyIdentity) {
        term -= expected.rowInput[i][v] * r[v];
        production -= expected.x[i][v] * expected.q[i][v];
        if (closed) magnitude += std::abs(expected.rowInput[i][v] * r[v]);
      }
      sum[v] += r[v];
      scale[v] += closed ? std::abs(r[v]) : expected.rScale[i][v];
    }
    CHECK(full.nodes->ESFourthNodal(i, 4) == Approx(expected.sum[i]).epsilon(1e-12));
    rate += term;
    if (!closed) magnitude += std::abs(term);
  }
  if (entropyIdentity) {
    rate = GlobalSum(rate);
    production = GlobalSum(production);
    magnitude = GlobalSum(magnitude);
    CAPTURE(rate, production, magnitude, std::abs(rate - production) / magnitude);
    CHECK(std::abs(rate - production) <= tolerance * magnitude);
    CHECK(production < 0.0);
  }
  double conservation = 0.0;
  for (auto v = 0u; v < 4; ++v) {
    const auto error = std::abs(GlobalSum(sum[v])) / GlobalSum(scale[v]);
    CAPTURE(v, error);
    CHECK(error <= tolerance);
    conservation = std::max(conservation, error);
  }
  if (entropyIdentity && SU2_MPI::GetRank() == MASTER_NODE)
    std::cout << "ES4 entropy rate " << rate << ", relative identity error "
              << std::abs(rate - production) / magnitude << ", relative conservation error " << conservation << '\n';
}

std::string RankSuffix() {
  return std::to_string(SU2_MPI::GetSize()) + "_" + std::to_string(SU2_MPI::GetRank()) + ".csv";
}

std::vector<Row> LegacySecond(Fixture& legacy) {
  const auto nOwn = legacy.geometry->GetnPointDomain();
  for (auto i = 0ul; i < legacy.geometry->GetnPoint(); ++i) legacy.nodes->SetSensor(i, 0.0);
  legacy.Assemble();
  std::vector<Row> difference(nOwn);
  for (auto i = 0ul; i < nOwn; ++i) {
    const auto* central = legacy.flow->LinSysRes.GetBlock(i);
    for (auto v = 0u; v < 4; ++v) difference[i][v] = -central[v];
  }
  for (auto i = 0ul; i < legacy.geometry->GetnPoint(); ++i) legacy.nodes->SetSensor(i, legacy.sensor[i]);
  legacy.Assemble();
  for (auto i = 0ul; i < nOwn; ++i) {
    const auto* centered = legacy.flow->LinSysRes.GetBlock(i);
    for (auto v = 0u; v < 4; ++v) difference[i][v] += centered[v];
  }
  return difference;
}

void SaveRows(const Fixture& full, const Fixture& zero, const Expected& expected, const std::vector<Coupling>& graph,
              const std::vector<Row>& second, const std::string& variant = "") {
  const auto suffix = variant.empty() ? RankSuffix() : variant + "_" + RankSuffix();
  const bool directed = Directed(full.config->GetJST_ES4_Variant());
  const auto nOwn = full.geometry->GetnPointDomain();
  const auto& points = *full.geometry->nodes;
  std::ofstream rows("es4_rows_" + suffix);
  rows.precision(17);
  rows << "id,sensor,r0,r1,r2,r3,x0,x1,x2,x3,sr0,sr1,sr2,sr3,sx0,sx1,sx2,sx3,eps20,eps21,eps22,eps23\n";
  for (auto i = 0ul; i < nOwn; ++i) {
    rows << points.GetGlobalIndex(i) << ',' << full.sensor[i];
    for (const auto& row : {FourthRow(full, zero, i), expected.x[i], expected.rScale[i], expected.xScale[i], second[i]})
      for (const auto value : row) rows << ',' << value;
    rows << '\n';
  }
  REQUIRE(rows.good());
  std::ofstream weights("es4_weights_" + suffix);
  weights.precision(17);
  weights << (variant.empty() ? "i,k,split,a\n" : "i,k,split,a_i,a_k\n");
  for (const auto& e : graph) {
    auto i = points.GetGlobalIndex(e.i), k = points.GetGlobalIndex(e.k);
    auto a = e.split ? full.flow->GetESFourthPairWeight()(e.index) : full.nodes->ESFourthEdgeWeight(e.index);
    auto b = !e.split && directed ? full.nodes->ESFourthEdgeWeightK(e.index) : a;
    if (i > k) {
      std::swap(i, k);
      std::swap(a, b);
    }
    weights << i << ',' << k << ',' << e.split << ',' << a;
    if (!variant.empty()) weights << ',' << b;
    weights << '\n';
  }
  REQUIRE(weights.good());
}

void CheckFixtureCoverage(const Fixture& f, const std::vector<Coupling>& graph) {
  const auto nOwn = f.geometry->GetnPointDomain();
  unsigned zero = 0, asymmetric = 0, split = 0, cross = 0, splitCross = 0;
  double minWeight = std::numeric_limits<double>::max(), maxWeight = 0.0;
  for (const auto& e : graph) {
    const bool asymmetricEntry = f.boundary[e.i] != f.boundary[e.k];
    const bool partition = (e.i < nOwn) != (e.k < nOwn);
    if (e.chi == 0.0) {
      ++zero;
      continue;
    }
    const auto a = std::sqrt(e.chi * e.share);
    minWeight = std::min(minWeight, a);
    maxWeight = std::max(maxWeight, a);
    asymmetric += asymmetricEntry;
    split += e.split;
    cross += partition && !e.split && asymmetricEntry;
    splitCross += partition && e.split;
  }
  CHECK(GlobalSum(zero) > 0.0);
  CHECK(GlobalSum(asymmetric) > 0.0);
  CHECK(GlobalSum(split) > 0.0);
  CHECK(GlobalMax(maxWeight) > 1.01 * -GlobalMax(-minWeight));
  if (SU2_MPI::GetSize() == 2) {
    CHECK(GlobalSum(cross) > 0.0);
    CHECK(GlobalSum(splitCross) > 0.0);
    double mismatch = 0.0;
    for (auto i = nOwn; i < f.geometry->GetnPoint(); ++i) {
      CHECK(f.nodes->ESFourthBoundary(i) == f.boundary[i]);
      mismatch += f.geometry->nodes->GetPhysicalBoundary(i) != f.boundary[i];
    }
    CHECK(GlobalSum(mismatch) > 0.0);
  }
}

std::vector<Row> IncidentFluxScale(Fixture& legacy) {
  const auto& geometry = *legacy.geometry;
  const auto& edges = *geometry.edges;
  std::vector<Row> scale(geometry.GetnPointDomain());
  auto add = [&](unsigned long point, const Row& flux) {
    if (point >= scale.size()) return;
    for (auto v = 0u; v < flux.size(); ++v) scale[point][v] += std::abs(flux[v]);
  };
  const auto trueFluxes = legacy.TrueEdgeFluxes();
  for (auto e = 0ul; e < trueFluxes.size(); ++e) {
    add(edges.GetNode(e, 0), trueFluxes[e]);
    add(edges.GetNode(e, 1), trueFluxes[e]);
  }

  // The S4 split flux is the mean projected Euler flux plus the second difference, with constant matched k in SST.
  const auto& nodes = *legacy.nodes;
  const auto tke = legacy.config->GetTke_Matched_P1() ? turbulentK : 0.0;
  const P1PairJST::Params par{GasGamma, legacy.config->GetKappa_2nd_Flow(), 0.0};
  for (auto e = 0ul; e < edges.GetSplitNodes().size(); ++e) {
    const auto i = edges.GetSplitNodes()[e][0], k = edges.GetSplitNodes()[e][1];
    const auto* normal = edges.GetSplitNormal()[e];
    Row flux{};
    auto addCentral = [&](unsigned long p) {
      P1PairJST::Node state;
      const auto rho = nodes.GetDensity(p), enthalpy = nodes.GetEnthalpy(p) - tke;
      state.vel[0] = nodes.GetVelocity(p, 0);
      state.vel[1] = nodes.GetVelocity(p, 1);
      state.diss[0] = rho;
      state.diss[1] = rho * state.vel[0];
      state.diss[2] = rho * state.vel[1];
      state.diss[3] = rho * enthalpy;
      state.soundSpeed = nodes.GetSoundSpeed(p);
      state.sensor = nodes.GetSensor(p);
      state.lambda = nodes.GetLambda(p);
      state.nNeighbor = nodes.JSTPairNeighbor(p);
      const auto mass = 0.5 * rho * (state.vel[0] * normal[0] + state.vel[1] * normal[1]);
      flux[0] += mass;
      flux[1] += mass * state.vel[0] + 0.5 * nodes.GetPressure(p) * normal[0];
      flux[2] += mass * state.vel[1] + 0.5 * nodes.GetPressure(p) * normal[1];
      flux[3] += mass * enthalpy;
      return state;
    };
    const auto left = addCentral(i), right = addCentral(k);
    su2double projected[3], unused[5][5]{};
    const auto* dissNormal = P1PairJST::DissipationNormal(2, true, normal, geometry.nodes->GetCoord(i),
                                                         geometry.nodes->GetCoord(k), projected);
    P1PairJST::AddPairDissipation(2, par, left, right, dissNormal, flux.data(), false, unused, unused,
                                 edges.GetSplitShare()(e), nullptr, false);
    flux[3] += tke * flux[0];
    add(i, flux);
    add(k, flux);
  }
  return scale;
}

void CheckJacobianRoundoff(const Fixture& on, const Fixture& off) {
  constexpr auto roundoff = 8 * std::numeric_limits<su2mixedfloat>::epsilon();
  const auto& a = on.flow->Jacobian;
  const auto& b = off.flow->Jacobian;
  for (auto i = 0ul; i < off.geometry->GetnPointDomain(); ++i) {
    CAPTURE(i);
    std::vector<unsigned long> onColumns, offColumns;
    a.ForEachOffDiagColumn(i, [&](unsigned long k) { onColumns.push_back(k); });
    b.ForEachOffDiagColumn(i, [&](unsigned long k) { offColumns.push_back(k); });
    REQUIRE(onColumns == offColumns);
    std::array<su2double, 16> diagonalScale{};
    for (const auto k : offColumns) {
      CAPTURE(k);
      const auto* onBlock = a.GetBlock(i, k);
      const auto* offBlock = b.GetBlock(i, k);
      // Each pair contributes opposite blocks to the two rows in a column.
      const auto* incident = b.GetBlock(k, i);
      REQUIRE(incident != nullptr);
      for (auto v = 0u; v < diagonalScale.size(); ++v) {
        CAPTURE(v);
        CHECK(std::abs(onBlock[v] - offBlock[v]) <= roundoff * std::abs(offBlock[v]));
        diagonalScale[v] += std::abs(incident[v]);
      }
    }
    const auto* onDiag = a.GetBlock(i, i);
    const auto* offDiag = b.GetBlock(i, i);
    for (auto v = 0u; v < diagonalScale.size(); ++v) {
      CAPTURE(v);
      CHECK(std::abs(onDiag[v] - offDiag[v]) <= roundoff * diagonalScale[v]);
    }
  }
}
void CheckSplitActivity(Fixture& full, Fixture& zero, const Expected& expected, const std::vector<Coupling>& graph,
                        const std::vector<Block>& closure = {}) {
  const auto nOwn = full.geometry->GetnPointDomain();
  double rowMax = 0.0, splitMax = 0.0;
  std::vector<Row> isolated(nOwn), predicted(nOwn), scale(nOwn);
  ApplyClosureTranspose(closure, expected.q, predicted, scale);
  const auto edges = full.TrueEdgeFluxes(), zeroEdges = zero.TrueEdgeFluxes();
  const auto variant = full.config->GetJST_ES4_Variant();
  for (auto i = 0ul; i < nOwn; ++i) {
    isolated[i] = FourthRow(full, zero, i);
    for (const auto value : isolated[i]) rowMax = std::max(rowMax, std::abs(value));
  }
  for (const auto& e : graph) {
    const auto referenceFlux = ReferenceCouplingFlux(full, expected, e, variant);
    for (auto v = 0u; v < 4; ++v) {
      const auto flux = e.split ? referenceFlux[v] : edges[e.index][v] - zeroEdges[e.index][v];
      if (!e.split && IsES4ChordRow(variant))
        CHECK(flux == Approx(referenceFlux[v]).margin(1e-12 * std::abs(referenceFlux[v]) + 5e-15));
      auto add = [&](unsigned long i, su2double signedFlux) {
        if (i >= nOwn) return;
        if (e.split) predicted[i][v] += signedFlux;
        else isolated[i][v] -= signedFlux;
        scale[i][v] += std::abs(flux);
      };
      add(e.i, flux);
      add(e.k, -flux);
    }
  }
  for (auto i = 0ul; i < nOwn; ++i) {
    for (auto v = 0u; v < 4; ++v) {
      CHECK(isolated[i][v] == Approx(predicted[i][v]).margin(1e-12 * scale[i][v] + 5e-15));
      splitMax = std::max(splitMax, std::abs(isolated[i][v]));
    }
  }
  CHECK(GlobalMax(rowMax) > 1e-10);
  CHECK(GlobalMax(expected.splitFlux) > 1e-10);
  CHECK(GlobalMax(splitMax) > 1e-10);
}

void CheckBlockDelta(const Fixture& full, const Fixture& zero, unsigned long row, unsigned long col,
                     const Block& ref, const Block& incident, bool hat) {
  const auto* on = full.flow->Jacobian.GetBlock(row, col);
  const auto* off = zero.flow->Jacobian.GetBlock(row, col);
  REQUIRE(on != nullptr);
  REQUIRE(off != nullptr);
  Block delta{}, scale = incident;
  for (auto v = 0u; v < 16; ++v) {
    delta[v] = su2double(on[v]) - su2double(off[v]);
    scale[v] += std::abs(on[v]) + std::abs(off[v]);
  }
  if (hat) {
    // Undo the constant-k row transform first, then the conservative column transform.
    for (auto v = 0u; v < 4; ++v) {
      delta[12 + v] -= turbulentK * delta[v];
      scale[12 + v] += turbulentK * scale[v];
    }
    for (auto v = 0u; v < 16; v += 4) {
      delta[v] += turbulentK * delta[v + 3];
      scale[v] += turbulentK * scale[v + 3];
    }
  }
  /*--- Block-norm tolerance: 32 eps of the largest entry scale of the block. The energy-row entries are sums of
   products with the velocity, so their round-off follows the block magnitude, not their own (possibly near-zero)
   value; 2 ranks change the summation order (measured: diff 2.4e-17 on an entry of 5.7e-4, block scale 0.30). ---*/
  double blockScale = 0.0;
  for (auto v = 0u; v < 16; ++v) blockScale = std::max(blockScale, double(scale[v]));
  for (auto v = 0u; v < 16; ++v) {
    const double tol = 32 * std::numeric_limits<su2mixedfloat>::epsilon() * blockScale;
    char values[192];  // scientific print: Catch shows tiny doubles as 0.0
    std::snprintf(values, sizeof(values), "delta %.17e ref %.17e diff %.3e tol %.3e scale %.3e blockScale %.3e",
                  double(delta[v]), double(ref[v]), double(delta[v] - ref[v]), tol, double(scale[v]), blockScale);
    CAPTURE(row, col, v, std::string(values));
    CHECK(std::abs(delta[v] - ref[v]) <= tol);
  }
}

void CheckVariantJacobian(const Fixture& full, const Fixture& zero, const Expected& expected,
                          const std::vector<Coupling>& graph, ES4_VARIANT variant, bool hat = false) {
  const auto nOwn = full.geometry->GetnPointDomain();
  const auto fix = full.config->GetCent_Jac_Fix_Factor();
  std::vector<Block> diagonals(nOwn), incident(nOwn);
  std::vector<unsigned> offDiagonalCount(nOwn);
  for (const auto& e : graph) {
    const auto i = e.i, k = e.k;
    const auto beta = (full.boundary[i] && !full.boundary[k]) ? 0.0 : e.a;
    const auto eta = (full.boundary[k] && !full.boundary[i]) ? 0.0 : e.b;
    const bool legacy = variant == ES4_VARIANT::LEGACY_JACOBIAN || variant == ES4_VARIANT::LINEARIZED_STATE_MAP ||
                        IsES4ChordRow(variant);
    const auto dI = legacy ? e.eps2Lambda + e.chi * (NeighborWeight(full, i) + e.share) :
        expected.rho[i] * expected.sum[i] * beta + expected.rho[k] * eta * eta;
    const auto dK = legacy ? e.eps2Lambda + e.chi * (NeighborWeight(full, k) + e.share) :
        expected.rho[k] * expected.sum[k] * eta + expected.rho[i] * beta * beta;
    auto add = [&](unsigned long row, unsigned long col, su2double diagonal, su2double offDiagonal) {
      if (row >= nOwn) return;
      const auto diag = ReferenceBlock(full.state[row], fix * diagonal);
      const auto eps2 = ReferenceBlock(full.state[row], fix * e.eps2Lambda);
      for (auto v = 0u; v < 16; ++v) {
        diagonals[row][v] += diag[v];
        incident[row][v] += std::abs(diag[v]) + std::abs(eps2[v]);
      }
      const auto ref = ReferenceBlock(full.state[col], -fix * offDiagonal);
      auto scale = ReferenceBlock(full.state[col], fix * e.eps2Lambda);
      for (auto v = 0u; v < 16; ++v) scale[v] = std::abs(scale[v]) + std::abs(ref[v]);
      CheckBlockDelta(full, zero, row, col, ref, scale, hat);
      ++offDiagonalCount[row];
    };
    add(i, k, dI, dK);
    add(k, i, dK, dI);
  }
  for (auto i = 0ul; i < nOwn; ++i) {
    CHECK(offDiagonalCount[i] > 0);
    CheckBlockDelta(full, zero, i, i, diagonals[i], incident[i], hat);
  }
}

void CheckVariantCoverage(const Fixture& f, const std::vector<Coupling>& graph, const Expected& expected,
                          ES4_VARIANT variant, bool pairs) {
  const auto nOwn = f.geometry->GetnPointDomain();
  double split = 0.0, asymmetric = 0.0, acrossRho = 0.0, acrossGhost = 0.0, sensorZero = 0.0;
  double maskedEdgeJac = 0.0, maskedPairJac = 0.0, maskedCrossing = 0.0;
  /*--- The wall flags are allocated only with JST_WEAK_WALL_DISSIPATION; without it no node is a wall node. ---*/
  const bool wallFlags = f.config->GetJST_Weak_Wall_Diss();
  const auto sameWallFlag = [&](unsigned long i, unsigned long k) {
    return !wallFlags || f.nodes->JSTWallNode(i) == f.nodes->JSTWallNode(k);
  };
  for (const auto& e : graph) {
    const bool crosses = (e.i < nOwn) != (e.k < nOwn);
    split += e.split && e.share != 1.0 && e.chi > 0.0;
    asymmetric += !e.split && std::abs(e.a - e.b) > 1e-10;
    if (variant == ES4_VARIANT::DIAGONAL_MATCH)
      acrossRho += crosses && e.chi > 0.0 && std::abs(expected.rho[e.i] - expected.rho[e.k]) > 1e-10;
    acrossGhost += crosses && !e.split && std::min(e.a, e.b) < 0.0;
    sensorZero += !e.split && e.chi == 0.0 && std::min(e.a, e.b) < 0.0 &&
                  sameWallFlag(e.i, e.k);
    if (e.eps2Lambda > 0.0 && !sameWallFlag(e.i, e.k)) ++(e.split ? maskedPairJac : maskedEdgeJac);
    maskedCrossing += crosses && e.chi == 0.0 && !sameWallFlag(e.i, e.k);
    if (!e.split)
      CHECK(f.nodes->ESFourthEdgeWeight(e.index) == Approx(e.a).epsilon(1e-12).margin(1e-14));
    if (Directed(variant) && !e.split) {
      CHECK(f.nodes->ESFourthEdgeWeightK(e.index) == Approx(e.b).epsilon(1e-12).margin(1e-14));
      if (variant == ES4_VARIANT::TENSOR_WEIGHTS && e.chi == 0.0) {
        CHECK(f.nodes->ESFourthEdgeWeight(e.index) == 0.0);
        CHECK(f.nodes->ESFourthEdgeWeightK(e.index) == 0.0);
      }
    }
  }
  if (pairs) {
    CHECK(GlobalSum(split) > 0.0);
    CHECK(f.flow->Jacobian.HasSplitPairPattern());
  } else {
    CHECK(f.flow->GetESFourthPairWeight().empty());
  }
  if (Directed(variant)) CHECK(GlobalSum(asymmetric) > 0.0);
  if (variant == ES4_VARIANT::DIAGONAL_MATCH && SU2_MPI::GetSize() == 2) CHECK(GlobalSum(acrossRho) > 0.0);
  if (variant == ES4_VARIANT::WALL_LINEAR_GHOST) {
    CHECK(GlobalSum(sensorZero) > 0.0);
    if (SU2_MPI::GetSize() == 2) CHECK(GlobalSum(acrossGhost) > 0.0);
  }
  if (variant == ES4_VARIANT::LEGACY_JACOBIAN) CHECK(GlobalSum(maskedEdgeJac + maskedPairJac) > 0.0);
  if (variant == ES4_VARIANT::CHORD_ROW && SU2_MPI::GetSize() == 2) CHECK(GlobalSum(maskedCrossing) > 0.0);
  if (variant == ES4_VARIANT::LINEARIZED_STATE_MAP || variant == ES4_VARIANT::CHORD_ROW) {
    CHECK(GlobalSum(maskedEdgeJac) > 0.0);
    CHECK(GlobalSum(maskedPairJac) > 0.0);
  }
}

void CheckVariantNodes(const Fixture& full, const Expected& expected, ES4_VARIANT variant) {
  const auto nOwn = full.geometry->GetnPointDomain();
  double fallback = 0.0, volumeMax = 0.0, volumeMin = std::numeric_limits<double>::max();
  for (auto i = 0ul; i < full.geometry->GetnPoint(); ++i) {
    CAPTURE(i, full.geometry->nodes->GetGlobalIndex(i));
    for (auto v = 0u; v < 4; ++v)
      CHECK(full.nodes->ESFourthNodal(i, v) == Approx(expected.q[i][v]).margin(1e-12 * expected.qScale[i][v] + 1e-14));
    CHECK(full.nodes->ESFourthNodal(i, 4) == Approx(expected.sum[i]).epsilon(1e-12).margin(1e-14));
    if (variant == ES4_VARIANT::DIAGONAL_MATCH)
      CHECK(full.nodes->ESFourthNodal(i, 5) == Approx(expected.rho[i]).epsilon(1e-12));
    if (i >= nOwn) continue;
    if (variant == ES4_VARIANT::TENSOR_WEIGHTS) fallback += full.nodes->ESFourthNodeData(i, 3) == 0.0;
    const auto vol = full.geometry->nodes->GetVolume(i);
    volumeMax = std::max(volumeMax, vol);
    volumeMin = std::min(volumeMin, vol);
  }
  if (variant == ES4_VARIANT::TENSOR_WEIGHTS) CHECK(GlobalSum(fallback) > 0.0);
  if (variant == ES4_VARIANT::REFERENCE_STATE_J) CHECK(GlobalMax(volumeMax) > 1.1 * -GlobalMax(-volumeMin));
}

}  // namespace es4test
}  // namespace

TEST_CASE("S1 ES4 true and split coefficients match the legacy flux", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_coefficients.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  const std::string median = MixedOptions;
  const std::string projected = "CONV_NUM_METHOD_FLOW= JST\nEDGE_DISS_PROJECTED= YES\nBC_WEAK_P1= YES\n";
  const std::string aligned = MixedMeanOptions + "EDGE_FORM_P1_DISS_ALIGNED= YES\nMOD_CENTROIDS_EXPONENT= 0\n";
  for (const auto& opts : {median, projected, aligned}) {
    const bool wall = opts == aligned;
    CAPTURE(opts);
    Fixture active(mesh, opts, true, true, Field::Nonuniform, false, wall);
    Fixture legacy(mesh, opts, false, true, Field::Nonuniform, false, wall);
    Fixture zero(mesh, opts, false, false, Field::Nonuniform, false, wall);
    for (auto* f : {&active, &legacy, &zero}) f->flow->SetMax_Eigenvalue(f->geometry.get(), f->config.get());
    active.Assemble();
    const auto graph = Graph(active);
    LegacyParity(active, legacy, zero, graph);

    // Recover the split coefficient separately from the real scalar pair flux.
    for (const auto& e : graph) {
      if (!e.split) continue;
      P1PairJST::Node Ni, Nk;
      auto fill = [&](P1PairJST::Node& N, unsigned long i) {
        const auto* nodes = active.nodes;
        N.vel[0] = nodes->GetVelocity(i, 0);
        N.vel[1] = nodes->GetVelocity(i, 1);
        N.soundSpeed = nodes->GetSoundSpeed(i);
        N.nNeighbor = nodes->JSTPairNeighbor(i);
        N.lambda = nodes->GetLambda(i);
        N.sensor = nodes->GetSensor(i);
        N.wall = active.config->GetJST_Weak_Wall_Diss() ? nodes->JSTWallNode(i) : su2double(0.0);  // flags exist only with weak-wall dissipation
      };
      fill(Ni, e.i);
      fill(Nk, e.k);
      Ni.lapl[0] = 1.0;
      su2double buffer[3], ji[5][5]{}, jk[5][5]{};
      Row flux{};
      const auto& g = *active.geometry;
      const auto* n = P1PairJST::DissipationNormal(2, true, g.edges->GetSplitNormal()[e.index],
                                                  g.nodes->GetCoord(e.i), g.nodes->GetCoord(e.k), buffer);
      P1PairJST::Params jst;
      jst.kappa4 = 0.025;
      jst.weakWall = true;
      P1PairJST::AddPairDissipation(2, jst, Ni, Nk, n, flux.data(), false, ji, jk, e.share);
      CHECK(-flux[0] == Approx(e.chi).epsilon(1e-12).margin(1e-16));
    }
  }
}

TEST_CASE("S2 S3 ES4 residual identity and partition-crossing transpose", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_mixed.su2";
  // The two-rank linear cut after ID 31 crosses active triangle edge (24,33) and quad diagonal (26,33).
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  for (auto mode = 0; mode < 3; ++mode) {
    const bool sst = (mode == 2);
    const auto& opts = mode == 1 ? MixedOptions : MixedMeanOptions;
    Fixture full(mesh, opts, true, true, Field::Nonuniform, sst, false, true);
    Fixture zero(mesh, opts, true, false, Field::Nonuniform, sst, false, true);
    full.Assemble(true);
    zero.Assemble(true);
    const auto graph = Graph(full);
    auto expected = Apply(full, graph);
    ExpectedTranspose(full, graph, expected);
    CheckIdentity(full, zero, expected, sst);
    if (mode == 0) {
      CheckFixtureCoverage(full, graph);
      CheckSplitActivity(full, zero, expected, graph);
      Fixture legacy(mesh, opts, false, false, Field::Nonuniform, false, false, true);
      SaveRows(full, zero, expected, graph, LegacySecond(legacy));
    }
    if (mode == 1) CHECK(full.flow->GetESFourthPairWeight().empty());
  }
}

TEST_CASE("S2 ES4 uniform and odd-even recovery through centered assembly", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_regular.su2";
  const auto equilateral = [](double* p) {
    p[0] -= 0.5 * p[1];
    p[1] *= std::sqrt(3.0) / 2.0;
  };
  WriteSimplexMesh(mesh, 2, 8, 0.0, 1.0, equilateral, false);
  const std::string opts = "CONV_NUM_METHOD_FLOW= JST\nEDGE_DISS_PROJECTED= YES\n";
  Fixture uniform(mesh, opts, true, true, Field::Uniform);
  Fixture uniformZero(mesh, opts, true, false, Field::Uniform);
  uniform.Assemble();
  uniformZero.Assemble();
  for (auto i = 0ul; i < uniform.geometry->GetnPointDomain(); ++i) CHECK(FourthRow(uniform, uniformZero, i) == Row{});

  Fixture plus(mesh, opts, true, true, Field::OddPlus), plusZero(mesh, opts, true, false, Field::OddPlus);
  Fixture minus(mesh, opts, true, true, Field::OddMinus), minusZero(mesh, opts, true, false, Field::OddMinus);
  Fixture oldPlus(mesh, opts, false, true, Field::OddPlus), oldPlusZero(mesh, opts, false, false, Field::OddPlus);
  Fixture oldMinus(mesh, opts, false, true, Field::OddMinus), oldMinusZero(mesh, opts, false, false, Field::OddMinus);
  for (auto* f : {&plus, &plusZero, &minus, &minusZero, &oldPlus, &oldPlusZero, &oldMinus, &oldMinusZero}) f->Assemble();
  double checked = 0.0;
  for (auto i = 0ul; i < plus.geometry->GetnPointDomain(); ++i) {
    // The two-ring of the center (4,4) is interior and has equal weights at the uniform state.
    if (plus.geometry->nodes->GetGlobalIndex(i) != 4 * 9 + 4) continue;
    ++checked;
    const auto rp = FourthRow(plus, plusZero, i), rm = FourthRow(minus, minusZero, i);
    const auto lp = FourthRow(oldPlus, oldPlusZero, i), lm = FourthRow(oldMinus, oldMinusZero, i);
    CHECK(std::abs(lp[0] - lm[0]) > 1e-6);
    for (auto v = 0u; v < 4; ++v)
      CHECK(rp[v] - rm[v] == Approx(lp[v] - lm[v]).epsilon(2e-6).margin(2e-11));
  }
  CHECK(GlobalSum(checked) == 1.0);
}

TEST_CASE("S4 ES4 kappa4 zero preserves residual and Jacobian to round-off", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_isolation.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  // Fast math can reassociate the two paths. Option-off bit identity is the P0 restart gate vs bin 85-c9.
  constexpr auto roundoff = 8 * std::numeric_limits<su2double>::epsilon();
  for (const bool sst : {false, true}) {
    CAPTURE(sst);
    Fixture on(mesh, MixedMeanOptions, true, false, Field::Nonuniform, sst);
    Fixture off(mesh, MixedMeanOptions, false, false, Field::Nonuniform, sst);
    on.Assemble();
    off.Assemble();
    REQUIRE(on.geometry->GetnPointDomain() == off.geometry->GetnPointDomain());
    const auto scale = IncidentFluxScale(off);
    for (auto i = 0ul; i < scale.size(); ++i) {
      const auto* onRow = on.flow->LinSysRes.GetBlock(i);
      const auto* offRow = off.flow->LinSysRes.GetBlock(i);
      for (auto v = 0u; v < scale[i].size(); ++v) {
        CAPTURE(i, v);
        CHECK(std::abs(onRow[v] - offRow[v]) <= roundoff * scale[i][v]);
      }
    }
    CheckJacobianRoundoff(on, off);
  }
}

namespace {

void CheckJ1Control(const std::string& mesh, const es4test::Fixture& full, const es4test::Expected& expected,
                    const std::vector<es4test::Coupling>& graph) {
  using namespace es4test;
  Fixture legacy(mesh, MixedMeanOptions + "JST_ES4_VARIANT= LEGACY_JACOBIAN\n",
                 true, true, Field::Nonuniform, false, true, true);
  Fixture central(mesh, MixedMeanOptions, true, false, Field::Nonuniform, false, true, true, false);
  legacy.Assemble(true);
  central.Assemble(true);

  const auto nOwn = full.geometry->GetnPointDomain();
  const auto variant = full.config->GetJST_ES4_Variant();
  if (variant == ES4_VARIANT::LINEARIZED_STATE_MAP) {
    const auto e0 = Apply(legacy, graph);
    Expected removal(full.geometry->GetnPoint());
    for (auto i = 0ul; i < nOwn; ++i)
      for (auto v = 0u; v < 4; ++v)
        removal.q[i][v] = expected.q[i][v] - e0.q[i][v];
    ExpectedTranspose(full, graph, removal);
    double signal = 0.0;
    for (auto i = 0ul; i < nOwn; ++i)
      for (auto v = 0u; v < 4; ++v) {
        CAPTURE(i, v);
        const auto delta = full.flow->LinSysRes(i, v) - legacy.flow->LinSysRes(i, v);
        CHECK(delta == Approx(removal.residual[i][v]).margin(1e-12 * expected.rScale[i][v] + 5e-15));
        signal = std::max(signal, std::abs(removal.residual[i][v]));
      }
    CHECK(GlobalMax(signal) > 1e-10);
  }

  // The central-only twin exposes the whole surrogate, including unmasked eps2Jac on wall crossings.
  CheckVariantJacobian(full, central, expected, graph, variant);
  for (auto i = 0ul; i < nOwn; ++i)
    CheckBlockDelta(full, legacy, i, i, Block{}, Block{}, false);
  for (const auto& e : graph) {
    CAPTURE(e.split);
    if (e.i < nOwn) CheckBlockDelta(full, legacy, e.i, e.k, Block{}, Block{}, false);
    if (e.k < nOwn) CheckBlockDelta(full, legacy, e.k, e.i, Block{}, Block{}, false);
  }
}

TEST_CASE("S5 S7 ES4 diagnostic variants match independent directed assembly", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_diag_mixed.su2", wallMesh = "es4_diag_wall.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  WriteMixedMesh(wallMesh, 2, 7, 0.18, 1.0, true);
  const std::array<std::pair<ES4_VARIANT, const char*>, 7> cases{{
      {ES4_VARIANT::REFERENCE_STATE_J, "REFERENCE_STATE_J"},
      {ES4_VARIANT::DIAGONAL_MATCH, "DIAGONAL_MATCH"},
      {ES4_VARIANT::TENSOR_WEIGHTS, "TENSOR_WEIGHTS"},
      {ES4_VARIANT::WALL_LINEAR_GHOST, "WALL_LINEAR_GHOST"},
      {ES4_VARIANT::LINEARIZED_STATE_MAP, "LINEARIZED_STATE_MAP"},
      {ES4_VARIANT::CHORD_ROW, "CHORD_ROW"},
      {ES4_VARIANT::TENSOR_WEIGHTS, "TENSOR_WEIGHTS_CENTRAL"}
  }};
  for (size_t ic = 0; ic < cases.size(); ++ic) {
    const auto variant = cases[ic].first;
    const std::string tag = cases[ic].second;
    const bool j1Control = variant == ES4_VARIANT::LINEARIZED_STATE_MAP || variant == ES4_VARIANT::CHORD_ROW;
    const bool wall = variant == ES4_VARIANT::WALL_LINEAR_GHOST || j1Control;
    const bool pairs = ic + 1 < cases.size();
    const auto& path = wall ? wallMesh : mesh;
    const auto& base = pairs ? MixedMeanOptions : MixedOptions;
    const auto options = base + "JST_ES4_VARIANT= " + (pairs ? tag : "TENSOR_WEIGHTS") + "\n";
    CAPTURE(tag);
    Fixture full(path, options, true, true, Field::Nonuniform, false, wall, true);
    Fixture zero(path, options, true, false, Field::Nonuniform, false, wall, true);
    REQUIRE(full.config->GetJST_ES4_Variant() == variant);
    full.Assemble(true);
    zero.Assemble(true);
    const auto graph = Graph(full, variant);
    auto expected = Apply(full, graph, variant);
    ExpectedTranspose(full, graph, expected, variant);
    CheckIdentity(full, zero, expected);
    CheckVariantNodes(full, expected, variant);
    CheckVariantCoverage(full, graph, expected, variant, pairs);
    if (pairs) CheckSplitActivity(full, zero, expected, graph);
    if (j1Control) {
      CheckFixtureCoverage(full, graph);
      CheckJ1Control(path, full, expected, graph);
      continue;
    }
    CheckVariantJacobian(full, zero, expected, graph, variant);
    if (pairs && variant != ES4_VARIANT::REFERENCE_STATE_J) {
      Fixture legacy(path, base, false, false, Field::Nonuniform, false, wall, true);
      SaveRows(full, zero, expected, graph, LegacySecond(legacy), tag);
    }
  }
}

TEST_CASE("CHORD_ROW_CLOSED matches dense closure on a mixed mesh", "[ES4][ES4Solver]") {
  using namespace es4test;
  if (SU2_MPI::GetSize() != 1 || omp_get_max_threads() != 1) return;
  const std::string mesh = "es4_closed_mixed.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  constexpr auto variant = ES4_VARIANT::CHORD_ROW_CLOSED;
  const auto options = MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW_CLOSED\n";
  Fixture full(mesh, options, true, true, Field::Nonuniform, false, false, false, true, false, true);
  Fixture zero(mesh, options, true, false, Field::Nonuniform, false, false, false, true, false, true);
  REQUIRE(full.config->GetJST_Weak_Wall_Diss());  // The actual custom-marker setup must pass.
  full.Assemble();
  zero.Assemble();
  CHECK(zero.flow->GetESFourthClosure().empty());
  const auto graph = Graph(full, variant);
  const auto lines = ReferenceClosure(full, graph);
  const auto& actual = full.flow->GetESFourthClosure();
  const auto& points = *full.geometry->nodes;
  REQUIRE(actual.size() == lines.size());
  REQUIRE(lines.size() >= 2);
  const auto n = full.geometry->GetnPoint();
  std::vector<unsigned> destinations(n);
  for (auto i = 0ul; i < lines.size(); ++i) {
    CHECK(points.GetGlobalIndex(actual[i].row) == points.GetGlobalIndex(lines[i].b));
    CHECK(points.GetGlobalIndex(actual[i].near) == points.GetGlobalIndex(lines[i].k));
    CHECK(points.GetGlobalIndex(actual[i].far) == points.GetGlobalIndex(lines[i].k2));
    CHECK(actual[i].a == Approx(lines[i].a).epsilon(1e-12));
    for (auto node : {lines[i].b, lines[i].k, lines[i].k2}) ++destinations[node];
  }
  CHECK(*std::max_element(destinations.begin(), destinations.end()) >= 2);

  const auto B = ClosureBlocks(full, lines, true);
  auto expected = Apply(full, graph, variant, B);
  ExpectedTranspose(full, graph, expected, variant, B);
  CheckIdentity(full, zero, expected);
  CheckSplitActivity(full, zero, expected, graph, B);
  bool oneSided = false;
  for (const auto& pair : graph) {
    if (!pair.split || pair.a == 0.0 || full.boundary[pair.i] == full.boundary[pair.k] ||
        !(destinations[pair.i] || destinations[pair.k])) continue;
    const auto flux = ReferenceCouplingFlux(full, expected, pair, variant);
    for (const auto value : flux) oneSided |= std::abs(value) > 1e-10;
  }
  CHECK(oneSided);

  // The analytical J1 reference checks both sets of off-diagonal blocks and the nodal diagonals.
  Fixture central(mesh, options, true, false, Field::Nonuniform, false, false, false, false, false, true);
  central.Assemble();
  CheckVariantJacobian(full, central, expected, graph, variant);
  Fixture chord(mesh, MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW\n", true, true,
                Field::Nonuniform, false, false, false, true, false, true);
  chord.Assemble();
  for (auto i = 0ul; i < n; ++i) CheckBlockDelta(full, chord, i, i, Block{}, Block{}, false);
  for (const auto& e : graph) {
    CAPTURE(e.split);
    CheckBlockDelta(full, chord, e.i, e.k, Block{}, Block{}, false);
    CheckBlockDelta(full, chord, e.k, e.i, Block{}, Block{}, false);
  }

  // Force an empty closure while keeping the base chord dissipation active on edges and split pairs.
  for (auto* f : {&full, &chord}) {
    f->nodes->ESFourthBoundary = su2double(0.0);
    f->Assemble();
  }
  CHECK(full.flow->GetESFourthClosure().empty());
  for (auto i = 0ul; i < n; ++i)
    CHECK(std::memcmp(full.flow->LinSysRes.GetBlock(i), chord.flow->LinSysRes.GetBlock(i),
                      4 * sizeof(su2double)) == 0);
}

TEST_CASE("J1C adds the closure Laplacian to the implicit flow matrix", "[ES4][ES4Solver]") {
  using namespace es4test;
  if (SU2_MPI::GetSize() != 1 || omp_get_max_threads() != 1) return;
  const bool wall = GENERATE(false, true);
  const std::string mesh = wall ? "es4_closed_mpi_wall.su2" : "es4_j1c_mixed.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0, wall);
  constexpr auto variant = ES4_VARIANT::CHORD_ROW_CLOSED;
  constexpr double fixFactor = 2.75;
  const auto options = MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW_CLOSED\nCENTRAL_JACOBIAN_FIX_FACTOR= 2.75\n";
  const auto onOptions = options + "JST_ES4_CLOSURE_JACOBIAN= YES\n";
  const auto offOptions = options + "JST_ES4_CLOSURE_JACOBIAN= NO\n";
  const bool implicit = GENERATE(true, false);
  Fixture off(mesh, offOptions, true, true, Field::Nonuniform, false, wall, false, true, false, !wall, implicit);
  Fixture on(mesh, onOptions, true, true, Field::Nonuniform, false, wall, false, true, false, !wall, implicit);
  REQUIRE(on.config->GetJST_ES4_Closure_Jacobian());
  REQUIRE_FALSE(off.config->GetJST_ES4_Closure_Jacobian());
  off.Assemble();
  on.Assemble();

  const auto n = off.geometry->GetnPoint();
  REQUIRE(on.flow->GetESFourthClosure().size() >= 2);
  for (auto i = 0ul; i < n; ++i)
    CHECK(std::memcmp(on.flow->LinSysRes.GetBlock(i), off.flow->LinSysRes.GetBlock(i), sizeof(Row)) == 0);
  if (!implicit) return;

  Fixture baseline(mesh, options, true, true, Field::Nonuniform, false, wall, false, true, false, !wall);
  REQUIRE_FALSE(baseline.config->GetJST_ES4_Closure_Jacobian());
  baseline.Assemble();
  const auto lines = ReferenceClosure(off, Graph(off, variant));
  const auto& records = on.flow->GetESFourthClosure();
  const auto bCount = std::count_if(records.begin(), records.end(), [&](const auto& r) { return r.far != n; });
  REQUIRE(lines.size() == static_cast<size_t>(bCount));
  CHECK((records.size() > lines.size()) == wall);
  std::vector<unsigned> destinations(n);
  std::vector<su2double> expected(n * n);
  for (const auto& line : lines) {
    const auto b = line.b, k = line.k, k2 = line.k2;
    const auto weight = fixFactor * line.a * line.a;
    for (const auto point : {b, k, k2}) ++destinations[point];
    for (const auto& edge : {std::make_pair(b, k), std::make_pair(k, k2)}) {
      const auto i = edge.first, j = edge.second;
      REQUIRE(on.flow->Jacobian.GetBlock(i, j) != nullptr);
      REQUIRE(on.flow->Jacobian.GetBlock(j, i) != nullptr);
      expected[i * n + i] += 2.0 * weight;
      expected[j * n + j] += 2.0 * weight;
      expected[i * n + j] -= 2.0 * weight;
      expected[j * n + i] -= 2.0 * weight;
    }
  }
  REQUIRE(*std::max_element(destinations.begin(), destinations.end()) >= 2);
  for (auto i = 0ul; i < n; ++i) {
    Block rowSum{};
    double rowScale = 0.0;
    auto check = [&](unsigned long j) {
      const auto* no = off.flow->Jacobian.GetBlock(i, j);
      const auto* def = baseline.flow->Jacobian.GetBlock(i, j);
      const auto* yes = on.flow->Jacobian.GetBlock(i, j);
      REQUIRE(no != nullptr);
      REQUIRE(def != nullptr);
      REQUIRE(yes != nullptr);
      CHECK(std::memcmp(no, def, 16 * sizeof(*no)) == 0);
      Block ref{};
      for (auto v = 0u; v < 16; v += 5) ref[v] = expected[i * n + j];
      CheckBlockDelta(on, off, i, j, ref, ref, false);
      for (auto v = 0u; v < 16; ++v) {
        rowSum[v] += su2double(yes[v]) - su2double(no[v]);
        rowScale += std::abs(yes[v]) + std::abs(no[v]);
      }
    };
    check(i);
    off.flow->Jacobian.ForEachOffDiagColumn(i, check);
    for (const auto sum : rowSum)
      CHECK(std::abs(sum) <= 32 * std::numeric_limits<su2mixedfloat>::epsilon() * rowScale);
  }
}

TEST_CASE("CHORD_ROW_CLOSED selects weighted true-edge records in global-ID order", "[ES4][ES4Solver]") {
  using namespace es4test;
  if (SU2_MPI::GetSize() != 1 || omp_get_max_threads() != 1) return;
  const std::string mesh = "es4_closed_selector.su2";
  WriteMixedMesh(mesh, 2, 4, 0.0, 1.0);
  Fixture f(mesh, MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW_CLOSED\n", true, true);
  auto& points = *f.geometry->nodes;
  const auto& edges = *f.geometry->edges;
  auto k = 0ul;
  const auto n = f.geometry->GetnPoint();
  while (k < n && points.GetGlobalIndex(k) != 12) ++k;
  REQUIRE(k < n);
  std::vector<unsigned long> neighbors;
  for (auto edge : points.GetEdges(k)) {
    const auto i = edges.GetNode(edge, 0);
    neighbors.push_back(i == k ? edges.GetNode(edge, 1) : i);
  }
  REQUIRE(neighbors.size() >= 4);
  // Make the higher global ID appear first in the actual edge order.
  const auto b = neighbors[0], high = neighbors[1], low = neighbors[2], excluded = neighbors[3];
  const auto first = points.GetGlobalIndex(high), second = points.GetGlobalIndex(low);
  if (first < second) {
    points.SetGlobalIndex(high, second);
    points.SetGlobalIndex(low, first);
  }
  const su2double origin[] = {0.0, 0.0}, outward[] = {1.0, 0.0}, side[] = {0.0, 1.0}, opposite[] = {-1.0, 0.0};
  points.SetCoord(k, origin);
  for (auto i : neighbors) points.SetCoord(i, side);
  points.SetCoord(b, outward);
  points.SetCoord(excluded, opposite);
  auto direction = [&](unsigned long i, double cosine) {
    const su2double position[] = {cosine, std::sqrt(1.0 - cosine * cosine)};
    points.SetCoord(i, position);
  };
  f.nodes->ESFourthBoundary = su2double(0.0);
  f.nodes->ESFourthBoundary(b) = f.nodes->ESFourthBoundary(excluded) = 1.0;
  f.nodes->ESFourthEdgeWeight = su2double(0.0);
  const auto edge = f.geometry->FindEdge(b, k);
  f.nodes->ESFourthEdgeWeight(edge) = 0.125;
  auto checkRecord = [&](unsigned long target) {
    f.flow->BuildEntropyFourthClosure(*f.geometry, *f.config);
    const auto& records = f.flow->GetESFourthClosure();
    REQUIRE(records.size() == 1);
    CHECK(points.GetGlobalIndex(records[0].row) == points.GetGlobalIndex(b));
    CHECK(points.GetGlobalIndex(records[0].near) == points.GetGlobalIndex(k));
    CHECK(points.GetGlobalIndex(records[0].far) == points.GetGlobalIndex(target));
    CHECK(records[0].a == 0.125);
  };
  direction(low, -0.95);
  direction(high, -0.95);
  checkRecord(low);
  direction(high, -0.95 - 5e-15);
  checkRecord(low);
  direction(high, -0.95 - 2e-14);
  checkRecord(high);
  direction(high, -0.95);
  f.nodes->ESFourthEdgeWeight(edge) = 0.0;
  f.flow->BuildEntropyFourthClosure(*f.geometry, *f.config);
  CHECK(f.flow->GetESFourthClosure().empty());
  f.nodes->ESFourthEdgeWeight(edge) = 0.125;
  points.SetCoord(low, side);
  points.SetCoord(high, side);
  f.flow->BuildEntropyFourthClosure(*f.geometry, *f.config);
  CHECK(f.flow->GetESFourthClosure().empty());
}

namespace {
using ClosureTriple = std::array<unsigned long, 3>;
using ClosureRow = std::array<su2double, 9>;

int ClosedPointPartition(unsigned long id) {
  const auto ranks = SU2_MPI::GetSize();
  if (ranks == 1) return 0;
  // Bottom point 24 has a vertical record through 25 and a diagonal record through 33 to 42.
  if (id == 24) return 0;
  if (id == 25) return ranks == 4 ? 1 : 0;
  if (id == 33) return ranks / 2;
  if (id == 42) return ranks == 4 ? 3 : 0;
  // In the four-rank case, the owner of 42 has no record centers.
  return std::min(static_cast<int>(id * ranks / 64), ranks == 4 ? 2 : 1);
}

int WallClosurePointPartition(unsigned long id) {
  const auto ranks = SU2_MPI::GetSize();
  if (ranks == 1 || id == 25) return 0;
  // The wall node 24 and the sensor-zero target 34 must both be halos for row 25.
  if (id == 24) return 1;
  if (id == 34) return ranks - 1;
  return id * ranks / 64;
}

es4test::Fixture ClosedMPIFixture(const std::string& mesh, const std::string& options, const char* variant,
                                bool wall, bool fourth = true, es4test::Field field = es4test::Field::Nonuniform) {
  return es4test::Fixture(mesh, options + "JST_ES4_VARIANT= " + variant + "\n",
                        true, fourth, field, false, wall, true, true, false, false, false,
                        wall ? WallClosurePointPartition : ClosedPointPartition);
}

ClosureTriple ClosureIds(const es4test::Fixture& f, unsigned long row, unsigned long near, unsigned long far) {
  const auto& points = *f.geometry->nodes;
  return {points.GetGlobalIndex(row), points.GetGlobalIndex(near),
          far == f.geometry->GetnPoint() ? f.geometry->GetGlobal_nPointDomain() : points.GetGlobalIndex(far)};
}

std::vector<ClosureTriple> GatherClosureTriples(const es4test::Fixture& f) {
  std::vector<unsigned long> local;
  for (const auto& r : f.flow->GetESFourthClosure()) {
    const auto ids = ClosureIds(f, r.row, r.near, r.far);
    local.insert(local.end(), ids.begin(), ids.end());
  }
  const auto ranks = SU2_MPI::GetSize();
  const auto comm = SU2_MPI::GetComm();
  const int count = local.size();
  std::vector<int> counts(ranks), offsets(ranks);
  SU2_MPI::Allgather(&count, 1, MPI_INT, counts.data(), 1, MPI_INT, comm);
  for (int r = 1; r < ranks; ++r) offsets[r] = offsets[r - 1] + counts[r - 1];
  std::vector<unsigned long> entries(offsets.back() + counts.back());
  SU2_MPI::Allgatherv(local.data(), count, MPI_UNSIGNED_LONG, entries.data(), counts.data(), offsets.data(),
                      MPI_UNSIGNED_LONG, comm);
  std::vector<ClosureTriple> triples;
  for (auto i = 0ul; i < entries.size(); i += 3)
    triples.push_back({entries[i], entries[i + 1], entries[i + 2]});
  std::sort(triples.begin(), triples.end());
  return triples;
}

ClosureRow ReadClosureRow(const es4test::Fixture& closed, const es4test::Fixture& chord, unsigned long i) {
  CHECK(closed.geometry->nodes->GetGlobalIndex(i) == chord.geometry->nodes->GetGlobalIndex(i));
  ClosureRow row;
  std::copy_n(closed.nodes->ESFourthNodal[i], 5, row.begin());
  // Subtract the open chord residual to include exactly the changes due to closing the row.
  const auto delta = es4test::FourthRow(closed, chord, i);
  std::copy(delta.begin(), delta.end(), row.begin() + 5);
  return row;
}

struct SerialClosure {
  std::vector<ClosureTriple> triples;
  std::vector<ClosureRow> rows;
  std::map<ClosureTriple, su2double> weights;
};

void CheckWallClosureDense(const std::string& mesh, const std::string& options, const es4test::Fixture& closed) {
  using namespace es4test;
  constexpr auto variant = ES4_VARIANT::CHORD_ROW_CLOSED;
  auto zero = ClosedMPIFixture(mesh, options, "CHORD_ROW_CLOSED", true, false);
  auto ghost = ClosedMPIFixture(mesh, options, "WALL_LINEAR_GHOST", true);
  zero.Assemble();
  ghost.Assemble();
  CHECK(zero.flow->GetESFourthClosure().empty());
  const auto graph = Graph(closed, variant);
  const auto directed = Graph(ghost, ES4_VARIANT::WALL_LINEAR_GHOST);
  auto lines = ReferenceClosure(closed, graph);
  const auto boundaryCount = lines.size();
  REQUIRE(boundaryCount > 0);
  const auto n = closed.geometry->GetnPoint();
  const auto& points = *closed.geometry->nodes;
  bool sensorZero = false;
  for (const auto& edge : directed) {
    if (edge.split) continue;
    const auto base = std::sqrt(edge.chi);
    auto add = [&](unsigned long row, unsigned long near, su2double weight, su2double actual) {
      if (weight == base) return;
      CHECK(actual == Approx(weight).margin(1e-14).epsilon(1e-12));
      lines.push_back({row, near, n, base - weight});
      sensorZero |= points.GetGlobalIndex(row) == 25 && points.GetGlobalIndex(near) == 34 &&
                    base == 0.0 && weight < 0.0;
    };
    add(edge.i, edge.k, edge.a, ghost.nodes->ESFourthEdgeWeight(edge.index));
    add(edge.k, edge.i, edge.b, ghost.nodes->ESFourthEdgeWeightK(edge.index));
  }
  CHECK(sensorZero);
  REQUIRE(lines.size() > boundaryCount);
  const auto& records = closed.flow->GetESFourthClosure();
  REQUIRE(records.size() == lines.size());
  for (const auto& line : lines) {
    const auto record = std::find_if(records.begin(), records.end(), [&](const auto& r) {
      return r.row == line.b && r.near == line.k && r.far == line.k2;
    });
    REQUIRE(record != records.end());
    CHECK(record->a == Approx(line.a).epsilon(1e-12).margin(1e-14));
  }
  const auto closure = ClosureBlocks(closed, lines, true);
  auto expected = Apply(closed, graph, variant, closure);
  ExpectedTranspose(closed, graph, expected, variant, closure);
  CheckIdentity(closed, zero, expected);

  // W2 changes only the outgoing weights of the interior rows. Apply those rows with chords.
  const auto directedChord = Apply(ghost, directed, ES4_VARIANT::CHORD_ROW);
  for (auto line = boundaryCount; line < lines.size(); ++line) {
    const auto row = lines[line].b;
    for (auto v = 0u; v < 4; ++v)
      CHECK(closed.nodes->ESFourthNodal(row, v) == Approx(directedChord.q[row][v]).epsilon(1e-12).margin(1e-14));
  }

  auto uniform = ClosedMPIFixture(mesh, options, "CHORD_ROW_CLOSED", true, true, Field::Uniform);
  auto uniformZero = ClosedMPIFixture(mesh, options, "CHORD_ROW_CLOSED", true, false, Field::Uniform);
  uniform.Assemble();
  uniformZero.Assemble();
  const auto& uniformRecords = uniform.flow->GetESFourthClosure();
  CHECK(std::any_of(uniformRecords.begin(), uniformRecords.end(), [&](const auto& r) { return r.far == n; }));
  for (auto i = 0ul; i < n; ++i) CHECK(FourthRow(uniform, uniformZero, i) == Row{});
}

SerialClosure GetSerialClosure(const std::string& mesh, const std::string& options, bool wall) {
  const bool checkDense = wall && SU2_MPI::GetSize() == 1;
#ifdef HAVE_MPI
  struct ScopedSerialComm {
    const SU2_MPI::Comm previous = SU2_MPI::GetComm();
    const bool change = SU2_MPI::GetSize() > 1;
    ScopedSerialComm() { if (change) SU2_MPI::SetComm(MPI_COMM_SELF); }
    ~ScopedSerialComm() { if (change) SU2_MPI::SetComm(previous); }
  } serialComm;
#endif
  auto closed = ClosedMPIFixture(mesh, options, "CHORD_ROW_CLOSED", wall);
  auto chord = ClosedMPIFixture(mesh, options, "CHORD_ROW", wall);
  closed.Assemble();
  chord.Assemble();
  if (checkDense) CheckWallClosureDense(mesh, options, closed);
  const auto n = closed.geometry->GetnPointDomain();
  SerialClosure result{GatherClosureTriples(closed), std::vector<ClosureRow>(n), {}};
  for (const auto& r : closed.flow->GetESFourthClosure())
    result.weights.emplace(ClosureIds(closed, r.row, r.near, r.far), r.a);
  for (auto i = 0ul; i < n; ++i)
    result.rows[closed.geometry->nodes->GetGlobalIndex(i)] = ReadClosureRow(closed, chord, i);
  return result;
}

void CheckClosurePartition(const es4test::Fixture& f) {
  const auto& records = f.flow->GetESFourthClosure();
  const auto nOwn = f.geometry->GetnPointDomain();
  const auto& points = *f.geometry->nodes;
  int local[4] = {0, 0, 0, records.empty() && f.geometry->GetnPoint() > nOwn}, global[4] = {};
  for (const auto& r : records) {
    CHECK(r.near < nOwn);
    if (points.GetGlobalIndex(r.row) == 24) {
      local[0] |= r.row >= nOwn;
      local[2] = 1;
    }
    local[1] |= points.GetGlobalIndex(r.far) == 42 && r.far >= nOwn;
  }
  SU2_MPI::Allreduce(local, global, 4, MPI_INT, MPI_SUM, SU2_MPI::GetComm());
  const bool fourRanks = SU2_MPI::GetSize() == 4;
  CHECK(global[0] >= (fourRanks ? 2 : 1));
  CHECK(global[1] > 0);
  CHECK(global[2] >= 2);  // One owned boundary row receives the inner term from distinct ranks.
  if (fourRanks) CHECK(global[3] > 0);
}

void CheckWallClosurePartition(const es4test::Fixture& f) {
  const auto n = f.geometry->GetnPoint(), nOwn = f.geometry->GetnPointDomain();
  const auto& points = *f.geometry->nodes;
  int local[3] = {}, global[3] = {};
  for (const auto& r : f.flow->GetESFourthClosure()) {
    if (r.far != n) {
      local[0] = 1;
      CHECK(r.near < nOwn);
      continue;
    }
    CHECK(r.row < nOwn);
    if (points.GetGlobalIndex(r.row) != 25) continue;
    local[1] |= r.near >= nOwn && points.GetGlobalIndex(r.near) == 34;
    for (const auto s : points.GetPoints(r.row))
      local[2] |= s >= nOwn && points.GetGlobalIndex(s) == 24 && f.nodes->JSTWallNode(s) != 0.0;
  }
  SU2_MPI::Allreduce(local, global, 3, MPI_INT, MPI_SUM, SU2_MPI::GetComm());
  CHECK(global[0] > 0);
  CHECK(global[1] == 1);
  CHECK(global[2] == 1);
}

void SetClosureSSTState(es4test::Fixture& f, bool zeroK) {
  using namespace es4test;
  auto* turb = f.solvers.get()[TURB_SOL]->GetNodes();
  for (auto i = 0ul; i < f.geometry->GetnPoint(); ++i) {
    const auto id = f.geometry->nodes->GetGlobalIndex(i);
    const auto k = zeroK || f.geometry->nodes->GetCoord(i)[1] == 0.0 ? 0.0 : 0.01 * (1 + id % 7);
    Row U;
    P1BoundaryClosure::EsConservative(2, GasGamma, f.state[i], U.data());
    U[3] += f.state[i].rho * k;
    turb->SetSolution(i, 0, k);
    f.nodes->SetSolution(i, U.data());
    REQUIRE(static_cast<CNSVariable*>(f.nodes)->SetPrimVar(i, 0.0, k, f.flow->GetFluidModel()));
  }
}

std::vector<su2double> ReferenceClosureK(const es4test::Fixture& f, const es4test::Expected& input) {
  using namespace es4test;
  const auto n = f.geometry->GetnPoint(), nOwn = f.geometry->GetnPointDomain();
  const auto& points = *f.geometry->nodes;
  const auto* turb = f.solvers.get()[TURB_SOL]->GetNodes();
  std::vector<su2double> local(2 * f.geometry->GetGlobal_nPointDomain());
  int coverage[4] = {}, global[4] = {};
  for (const auto& r : f.flow->GetESFourthClosure()) {
    const auto Wq = ReferenceMultiply(ReferenceEntropyHessian(f.state[r.row]), input.q[r.row]);
    auto add = [&](unsigned long i, unsigned long j, su2double sign) {
      const auto H = ReferenceMidpoint(input.rowInput[i], input.rowInput[j]);
      const auto mass = sign * r.a * ReferenceMultiply(H, Wq)[0];
      const auto up = mass >= 0.0 ? i : j;
      const auto flux = mass * turb->GetSolution(up, 0);
      auto* left = local.data() + 2 * points.GetGlobalIndex(i);
      auto* right = local.data() + 2 * points.GetGlobalIndex(j);
      left[0] += flux;
      right[0] -= flux;
      local[2 * points.GetGlobalIndex(up) + 1] += std::abs(mass) / f.state[up].rho;
      coverage[0] |= mass > 1e-14;
      coverage[1] |= mass < -1e-14;
      coverage[r.far == n ? 3 : 2] |= (i >= nOwn || j >= nOwn) && std::abs(flux) > 1e-14;
    };
    add(r.row, r.near, -1.0);
    if (r.far != n) add(r.near, r.far, 1.0);
  }
  SU2_MPI::Allreduce(coverage, global, 4, MPI_INT, MPI_SUM, SU2_MPI::GetComm());
  CHECK(global[0] > 0);
  CHECK(global[1] > 0);
  if (SU2_MPI::GetSize() > 1) {
    CHECK(global[2] > 0);
    CHECK(global[3] > 0);
  }
  return GlobalPointData(f, local, 2);
}

es4test::Fixture ClosedSSTFixture(const std::string& mesh) {
  using namespace es4test;
  const auto options = MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW_CLOSED\nBC_ENTROPY_P1= YES\n"
                                          "WALL_ROUGHNESS= ( bottom, 0.0 )\n";
  return Fixture(mesh, options, true, true, Field::Nonuniform, true, true, true, true, false, false, false,
                 WallClosurePointPartition);
}
}  // namespace

TEST_CASE("CHORD_ROW_CLOSED agrees with serial on MPI partitions and an OpenMP team", "[ES4][ES4Solver]") {
  const auto ranks = SU2_MPI::GetSize();
  if (ranks != 1 && ranks != 2 && ranks != 4) return;
  const auto meshKind = GENERATE(0, 1, 2);
  const bool mixed = meshKind != 0, wall = meshKind == 2;
  const std::string mesh = wall ? "es4_closed_mpi_wall.su2" : mixed ? "es4_closed_mpi_mix.su2" : "es4_closed_mpi_tri.su2";
  const auto& options = mixed ? MixedMeanOptions : MixedOptions;
  CAPTURE(ranks, mixed, wall);
  if (mixed)
    WriteMixedMesh(mesh, 2, 7, wall ? 0.18 : 0.0, 1.0, wall);
  else
    WriteSimplexMesh(mesh, 2, 7, 0.0, 1.0, nullptr, false);
  SU2_MPI::Barrier(SU2_MPI::GetComm());

  struct ScopedThreads {
    const int previous = omp_get_max_threads();
    ~ScopedThreads() { omp_set_num_threads(previous); }
  } threads;
  omp_set_num_threads(1);
  const auto serial = GetSerialClosure(mesh, options, wall);
  REQUIRE_FALSE(serial.triples.empty());

  omp_set_num_threads(2);
  auto closed = ClosedMPIFixture(mesh, options, "CHORD_ROW_CLOSED", wall);
  auto chord = ClosedMPIFixture(mesh, options, "CHORD_ROW", wall);
  SU2_OMP_PARALLEL_ON(2) { chord.Assemble(); }
  END_SU2_OMP_PARALLEL
  for (int pass = 0; pass < 2; ++pass) {
    int teamSize = 0;
    SU2_OMP_PARALLEL_ON(2) {
      SU2_OMP_MASTER
      teamSize = omp_get_num_threads();
      END_SU2_OMP_MASTER
      closed.Assemble();
    }
    END_SU2_OMP_PARALLEL
    CAPTURE(pass);
    CHECK(teamSize == omp_get_max_threads());
    CHECK(GatherClosureTriples(closed) == serial.triples);
    if (ranks > 1) {
      if (wall)
        CheckWallClosurePartition(closed);
      else
        CheckClosurePartition(closed);
    }
    for (const auto& r : closed.flow->GetESFourthClosure()) {
      const auto expected = serial.weights.find(ClosureIds(closed, r.row, r.near, r.far));
      CHECK(expected != serial.weights.end());
      if (expected != serial.weights.end()) CHECK(r.a == Approx(expected->second).epsilon(1e-12).margin(1e-14));
    }
    for (auto i = 0ul; i < closed.geometry->GetnPointDomain(); ++i) {
      const auto id = closed.geometry->nodes->GetGlobalIndex(i);
      const auto actual = ReadClosureRow(closed, chord, i);
      const auto& expected = serial.rows[id];
      CAPTURE(id);
      for (auto v = 0ul; v < actual.size(); ++v) {
        CAPTURE(v);
        CHECK(std::abs(actual[v] - expected[v]) <= 1e-14 + 1e-12 * std::abs(expected[v]));
      }
    }
  }
}

TEST_CASE("CHORD_ROW_CLOSED matches the SST closure lift on owned rows", "[ES4][ES4Solver]") {
  using namespace es4test;
  const auto ranks = SU2_MPI::GetSize();
  if (ranks != 1 && ranks != 2 && ranks != 4) return;
  const std::string mesh = "es4_closed_mpi_sst.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0, true);
  SU2_MPI::Barrier(SU2_MPI::GetComm());

  struct ScopedThreads {
    const int previous = omp_get_max_threads();
    ~ScopedThreads() { omp_set_num_threads(previous); }
  } threads;
  omp_set_num_threads(2);
  auto matched = ClosedSSTFixture(mesh);
  auto hat = ClosedSSTFixture(mesh);
  SetClosureSSTState(matched, false);
  SetClosureSSTState(hat, true);
  SU2_OMP_PARALLEL_ON(2) {
    hat.Assemble();
    matched.Assemble();
    matched.Assemble();  // A second scatter must start with empty closure buffers.
  }
  END_SU2_OMP_PARALLEL

  auto& geometry = *matched.geometry;
  const auto n = geometry.GetnPoint(), nOwn = geometry.GetnPointDomain();
  auto& turb = *matched.solvers.get()[TURB_SOL];
  const auto k = [&](unsigned long i) { return turb.GetNodes()->GetSolution(i, 0); };
  const auto fluxK = [&](unsigned long i, unsigned long j, su2double m) { return (m >= 0.0 ? k(i) : k(j)) * m; };
  Expected input(n);
  for (auto i = 0ul; i < n; ++i) {
    P1BoundaryClosure::EsEntropyVariables(2, GasGamma, matched.state[i], input.rowInput[i].data());
    std::copy_n(matched.nodes->ESFourthNodal[i], 4, input.q[i].begin());
  }
  // 3c R5: assemble the closure transpose by global ID, then add the independently computed split lift.
  auto expected = ReferenceClosureK(matched, input);
  for (const auto& pair : Graph(matched, ES4_VARIANT::CHORD_ROW_CLOSED)) {
    if (!pair.split) continue;
    const auto i = pair.i, j = pair.k;
    const auto& left = matched.state[i];
    const auto& right = matched.state[j];
    const auto* normal = geometry.edges->GetSplitNormal()[pair.index];
    auto mass = ReferenceCouplingFlux(matched, input, pair, ES4_VARIANT::CHORD_ROW_CLOSED)[0];
    for (auto d = 0u; d < 2; ++d)
      mass += 0.5 * (left.rho * left.vel[d] + right.rho * right.vel[d]) * normal[d];
    if (matched.nodes->JSTWallNode(i) == matched.nodes->JSTWallNode(j)) mass += pair.eps2Lambda * (left.rho - right.rho);
    const auto lift = fluxK(i, j, mass);
    expected[2 * i] += lift;
    expected[2 * j] -= lift;
    const auto up = mass >= 0.0 ? i : j;
    expected[2 * up + 1] += std::abs(mass) / matched.state[up].rho;
  }

  std::vector<su2double> edgeK(n);
  const auto edgeFlux = matched.TrueEdgeFluxes();
  for (auto e = 0ul; e < geometry.GetnEdge(); ++e) {
    const auto i = geometry.edges->GetNode(e, 0), j = geometry.edges->GetNode(e, 1);
    const auto lift = fluxK(i, j, edgeFlux[e][0]);
    edgeK[i] += lift;
    edgeK[j] -= lift;
  }
  for (auto i = 0ul; i < nOwn; ++i) {
    CAPTURE(geometry.nodes->GetGlobalIndex(i));
    CHECK(matched.flow->GetP1KNodalRes()(i) == Approx(expected[2 * i]).margin(1e-13));
    CHECK(matched.flow->GetP1KNodalJac()(i) == Approx(expected[2 * i + 1]).margin(1e-13));
    turb.LinSysRes(i, 0) = edgeK[i] + matched.flow->GetP1KNodalRes()(i);
  }
  for (auto marker = 0u; marker < geometry.GetnMarker(); ++marker) {
    if (matched.config->GetMarker_All_TagBound(marker) != "bottom") continue;
    for (auto v = 0ul; v < geometry.nVertex[marker]; ++v)
      geometry.vertex[marker][v]->SetNearestNeighborDistance(0.1);
    turb.BC_HeatFlux_Wall(&geometry, matched.solvers.get(), nullptr, nullptr, matched.config.get(), marker);
  }

  double wallRate = 0.0;
  for (auto i = 0ul; i < nOwn; ++i) {
    CAPTURE(geometry.nodes->GetGlobalIndex(i));
    const auto delta = FourthRow(matched, hat, i);
    CHECK(delta[3] == Approx(edgeK[i] + expected[2 * i]).margin(1e-13));
    const auto effectiveK = turb.LinSysRes(i, 0);
    if (geometry.nodes->GetCoord(i)[1] == 0.0) {
      // 3c R1': smooth stationary boundary faces have zero k lift. C4 uses the total lift and the strong k row.
      CHECK(effectiveK == 0.0);
      const auto rate = -input.rowInput[i][3] * (delta[3] - effectiveK);
      CHECK(rate <= 1e-13);
      wallRate += rate;
    } else {
      CHECK(delta[3] == Approx(effectiveK).margin(1e-13));
    }
  }
  CHECK(GlobalSum(wallRate) < -1e-13);
}

TEST_CASE("CHORD_ROW_CLOSED setup accepts weak walls and requires one rank for its Jacobian", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_closed_guards.su2";
  WriteMixedMesh(mesh, 2, 4, 0.0, 1.0);
  const auto opts = Fixture::Options(MixedMeanOptions + "JST_ES4_VARIANT= CHORD_ROW_CLOSED\n",
                                     true, true, false, true, true);
  MeshCase custom(mesh, opts, "NAVIER_STOKES", false, true, true);
  MeshCase wall(mesh, opts, "NAVIER_STOKES", true, true);
  MeshCase jacobian(mesh, opts + "JST_ES4_CLOSURE_JACOBIAN= YES\n", "NAVIER_STOKES", false, true, true);
  const auto guard = CEulerSolver::GetEntropyFourthClosedSetupError;
  const auto ranks = SU2_MPI::GetSize();
  CHECK(guard(*custom.config, ranks) == nullptr);
  CHECK(guard(*wall.config, ranks) == nullptr);
  CHECK(guard(*jacobian.config, 1) == nullptr);
  const auto* rankError = guard(*jacobian.config, std::max(2, ranks));
  REQUIRE(rankError != nullptr);
  CHECK(std::string(rankError) == "closure Jacobian requires one MPI rank");
}

namespace {

void CheckUniformTangent(const std::string& variant) {
  using namespace es4test;
  const std::string mesh = "es4_" + variant + "_uniform.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  Fixture candidate(mesh, MixedMeanOptions + "JST_ES4_VARIANT= " + variant + "\n",
                    true, true, Field::Uniform, false, false, true);
  Fixture e0(mesh, MixedMeanOptions, true, true, Field::Uniform, false, false, true);
  Fixture zero(mesh, MixedMeanOptions, true, false, Field::Uniform, false, false, true);
  const bool closed = variant == "CHORD_ROW_CLOSED";
  const auto nOwn = candidate.geometry->GetnPointDomain();
  for (auto* f : {&candidate, &e0, &zero}) f->Assemble();
  for (auto i = 0ul; i < nOwn; ++i) {
    CHECK(FourthRow(candidate, zero, i) == Row{});
    CHECK(FourthRow(e0, zero, i) == Row{});
  }

  // Compare centered differences of the residual itself, including state-dependent weights.
  constexpr double h = 1e-5;
  std::vector<Row> e0Plus(nOwn), candidatePlus(nOwn);
  auto assemblePerturbed = [&](double step) {
    for (auto* f : {&candidate, &e0, &zero}) {
      f->SetState(Field::Uniform, false, false, step);
      f->Assemble();
    }
  };
  auto closedE0 = [&]() {
    const auto graph = Graph(e0, ES4_VARIANT::NONE);
    const auto lines = ReferenceClosure(e0, graph);
    REQUIRE_FALSE(lines.empty());
    const auto B = ClosureBlocks(e0, lines, false);
    auto expected = Apply(e0, graph, ES4_VARIANT::NONE, B);
    ExpectedTranspose(e0, graph, expected, ES4_VARIANT::NONE, B);
    return expected.residual;
  };
  assemblePerturbed(h);
  const auto closedPlus = closed ? closedE0() : std::vector<Row>{};
  for (auto i = 0ul; i < nOwn; ++i) {
    e0Plus[i] = FourthRow(e0, zero, i);
    candidatePlus[i] = FourthRow(candidate, zero, i);
  }
  assemblePerturbed(-h);
  const auto closedMinus = closed ? closedE0() : std::vector<Row>{};
  Row error{}, scale{};
  double closureSignal = 0.0;
  for (auto i = 0ul; i < nOwn; ++i) {
    const auto e0Minus = FourthRow(e0, zero, i), candidateMinus = FourthRow(candidate, zero, i);
    for (auto v = 0u; v < 4; ++v) {
      const auto base = (e0Plus[i][v] - e0Minus[v]) / (2 * h);
      const auto reference = closed ? (closedPlus[i][v] - closedMinus[i][v]) / (2 * h) : base;
      closureSignal = std::max(closureSignal, std::abs(reference - base));
      const auto actual = (candidatePlus[i][v] - candidateMinus[v]) / (2 * h);
      error[v] = std::max(error[v], std::abs(actual - reference));
      scale[v] = std::max(scale[v], std::abs(reference));
    }
  }
  if (closed) CHECK(closureSignal > 1e-8);
  for (auto v = 0u; v < 4; ++v) {
    CAPTURE(v);
    const auto maxScale = GlobalMax(scale[v]);
    CHECK(maxScale > 1e-8);
    CHECK(GlobalMax(error[v]) < 1e-6 * maxScale);
  }
}

}  // namespace

TEST_CASE("X3 and E0 have the same residual tangent at a uniform state", "[ES4][ES4Solver]") {
  CheckUniformTangent("LINEARIZED_STATE_MAP");
}

TEST_CASE("CHORD_ROW and E0 have the same residual tangent at a uniform state", "[ES4][ES4Solver]") {
  CheckUniformTangent("CHORD_ROW");
}

TEST_CASE("CHORD_ROW_CLOSED has the E0 tangent with signed closure entries", "[ES4][ES4Solver]") {
  if (SU2_MPI::GetSize() == 1 && omp_get_max_threads() == 1) CheckUniformTangent("CHORD_ROW_CLOSED");
}

TEST_CASE("S6 ES4 legacy Jacobian keeps the active ES4 residual bitwise", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_legacy_jacobian.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0);
  constexpr auto variant = ES4_VARIANT::LEGACY_JACOBIAN;
  for (const bool sst : {false, true}) {
    CAPTURE(sst);
    Fixture none(mesh, MixedMeanOptions, true, true, Field::Nonuniform, sst, true, true);
    Fixture legacy(mesh, MixedMeanOptions + "JST_ES4_VARIANT= LEGACY_JACOBIAN\n",
                   true, true, Field::Nonuniform, sst, true, true);
    // The central-only twin lets the reference check the unmasked eps2Jac on wall crossings too.
    Fixture zero(mesh, MixedMeanOptions, true, false, Field::Nonuniform, sst, true, true, false);
    for (auto* f : {&none, &legacy, &zero}) f->Assemble(true);
    if (sst) REQUIRE(legacy.config->GetTke_Matched_P1());
    for (auto i = 0ul; i < legacy.geometry->GetnPointDomain(); ++i) {
      CAPTURE(i);
      CHECK(std::memcmp(none.flow->LinSysRes.GetBlock(i), legacy.flow->LinSysRes.GetBlock(i),
                        4 * sizeof(su2double)) == 0);
    }
    const auto graph = Graph(legacy, variant);
    const Expected unused;
    CheckVariantCoverage(legacy, graph, unused, variant, true);
    CheckVariantJacobian(legacy, zero, unused, graph, variant, sst);
  }
}

TEST_CASE("U16 ES4 wall ghost chooses an eligible true-edge line", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_ghost_target.su2";
  WriteMixedMesh(mesh, 2, 4, 0.0, 1.0);
  Fixture full(mesh, MixedMeanOptions + "JST_ES4_VARIANT= WALL_LINEAR_GHOST\n",
               true, true, Field::Nonuniform, false, true, true);
  const auto nOwn = full.geometry->GetnPointDomain();
  auto& points = *full.geometry->nodes;
  double tested = 0.0;
  for (auto i = 0ul; i < nOwn; ++i) {
    if (points.GetGlobalIndex(i) != 12) continue;
    ++tested;
    std::vector<unsigned long> neighbors;
    for (const auto k : points.GetPoints(i)) neighbors.push_back(k);
    REQUIRE(neighbors.size() >= 3);
    const auto first = points.GetGlobalIndex(neighbors[0]), second = points.GetGlobalIndex(neighbors[1]);
    // Arrange for the lower global ID to be visited second.
    if (first < second) {
      points.SetGlobalIndex(neighbors[0], second);
      points.SetGlobalIndex(neighbors[1], first);
    }
    const su2double origin[2] = {0.0, 0.0}, wallward[2] = {0.0, -1.0};
    const su2double side[2] = {1.0, 0.0}, opposite[2] = {0.0, 1.0}, farther[2] = {0.0, 2.0};
    points.SetCoord(i, origin);
    auto target = [&](const su2double* direction, unsigned long& id) {
      return CEulerSolver::FindEntropyFourthGhostTarget(*full.geometry, *full.nodes, i, direction, id);
    };
    for (const auto k : neighbors) {
      points.SetCoord(k, side);
      full.nodes->JSTWallNode(k) = 0.0;
    }
    auto& boundary = full.nodes->ESFourthBoundary(i);
    boundary = 0.0;
    full.nodes->JSTWallNode(i) = 0.0;
    unsigned long result = std::numeric_limits<unsigned long>::max();
    CHECK_FALSE(target(origin, result));
    CHECK_FALSE(target(wallward, result));
    CHECK(result == std::numeric_limits<unsigned long>::max());
    points.SetCoord(neighbors[0], opposite);
    points.SetCoord(neighbors[1], farther);
    points.SetCoord(neighbors[2], origin);
    full.nodes->SetSensor(neighbors[1], 0.3);
    REQUIRE(target(wallward, result));
    CHECK(result == points.GetGlobalIndex(neighbors[1]));
    full.nodes->JSTWallNode(neighbors[1]) = 1.0;
    REQUIRE(target(wallward, result));
    CHECK(result == points.GetGlobalIndex(neighbors[0]));
    boundary = 1.0;
    CHECK_FALSE(target(wallward, result));
  }
  CHECK(GlobalSum(tested) == 1.0);
  // The sensor-zero target receiving a negative entry is also required by S5 on the assembled wall fixture.
}

TEST_CASE("CHORD_ROW fourth difference agrees between SA and laminar flow", "[ES4][ES4Solver]") {
  using namespace es4test;
  const std::string mesh = "es4_chord_sa.su2";
  WriteMixedMesh(mesh, 2, 7, 0.18, 1.0, true);
  for (const bool split : {false, true}) {
    CAPTURE(split);
    const auto options = (split ? MixedMeanOptions : MixedOptions) + "JST_ES4_VARIANT= CHORD_ROW\n";
    Fixture laminar(mesh, options, true, true, Field::Nonuniform, false, true, true);
    Fixture laminarZero(mesh, options, true, false, Field::Nonuniform, false, true, true);
    Fixture sa(mesh, options, true, true, Field::Nonuniform, false, true, true, /*second=*/true, /*sa=*/true);
    Fixture saZero(mesh, options, true, false, Field::Nonuniform, false, true, true, /*second=*/true, /*sa=*/true);
    for (auto* f : {&laminar, &laminarZero, &sa, &saZero}) f->Assemble(true);

    const auto variant = ES4_VARIANT::CHORD_ROW;
    const auto graph = Graph(laminar, variant);
    auto expected = Apply(laminar, graph, variant);
    ExpectedTranspose(laminar, graph, expected, variant);
    CheckIdentity(laminar, laminarZero, expected);
    CheckIdentity(sa, saZero, expected);
    if (split) {
      CheckFixtureCoverage(sa, graph);
      CheckSplitActivity(sa, saZero, expected, graph);
    } else {
      CHECK(sa.flow->GetESFourthPairWeight().empty());
      double crossing = 0.0;
      const auto owned = sa.geometry->GetnPointDomain();
      for (const auto& e : graph)
        crossing += e.chi > 0.0 && ((e.i < owned) != (e.k < owned));
      if (SU2_MPI::GetSize() == 2) CHECK(GlobalSum(crossing) > 0.0);
    }

    // Hold state and weights fixed, and remove all contributions independent of kappa4.
    REQUIRE(laminar.geometry->GetnPointDomain() == sa.geometry->GetnPointDomain());
    for (auto i = 0ul; i < laminar.geometry->GetnPointDomain(); ++i) {
      REQUIRE(laminar.geometry->nodes->GetGlobalIndex(i) == sa.geometry->nodes->GetGlobalIndex(i));
      CHECK(FourthRow(laminar, laminarZero, i) == FourthRow(sa, saZero, i));
    }
  }
}

TEST_CASE("ES4 config rejects incompatible diagnostic variants", "[ES4][ES4Solver]") {
  using V = ES4_VARIANT;
  auto error = [](V variant, bool entropyFourth, bool weakWall, TURB_MODEL turbulence, bool closureJacobian = false,
                  bool matchedSst = false, bool entropyBoundary = false, bool standardFarfield = false,
                  bool roughWall = false, bool newtonKrylov = false) {
    return CConfig::GetJST_ES4_VariantError(variant, entropyFourth, weakWall, turbulence, closureJacobian,
                                           matchedSst, entropyBoundary, standardFarfield, roughWall, newtonKrylov);
  };
  CHECK(error(V::NONE, false, false, TURB_MODEL::NONE) == nullptr);
  const auto* withoutVariant = error(V::NONE, false, false, TURB_MODEL::NONE, true);
  REQUIRE(withoutVariant != nullptr);
  CHECK(std::string(withoutVariant).find("JST_ES4_CLOSURE_JACOBIAN") != std::string::npos);
  for (const auto variant : {V::REFERENCE_STATE_J, V::DIAGONAL_MATCH, V::TENSOR_WEIGHTS,
                             V::WALL_LINEAR_GHOST, V::LEGACY_JACOBIAN, V::LINEARIZED_STATE_MAP, V::CHORD_ROW,
                             V::CHORD_ROW_CLOSED}) {
    const auto* message = error(variant, false, true, TURB_MODEL::NONE);
    REQUIRE(message != nullptr);
    CHECK(std::string(message).find("JST_ENTROPY_FOURTH_DIFFERENCE") != std::string::npos);
    CHECK(error(variant, true, true, TURB_MODEL::NONE) == nullptr);
    const auto* closure = error(variant, true, true, TURB_MODEL::NONE, true);
    if (variant == V::CHORD_ROW_CLOSED) {
      CHECK(closure == nullptr);
    } else {
      REQUIRE(closure != nullptr);
      CHECK(std::string(closure).find("JST_ES4_CLOSURE_JACOBIAN") != std::string::npos);
    }
  }
  CHECK(error(V::CHORD_ROW_CLOSED, true, true, TURB_MODEL::SA, true) == nullptr);
  const auto* wall = error(V::WALL_LINEAR_GHOST, true, false, TURB_MODEL::NONE);
  REQUIRE(wall != nullptr);
  CHECK(std::string(wall).find("JST_WEAK_WALL_DISSIPATION") != std::string::npos);
  for (const auto variant : {V::CHORD_ROW, V::CHORD_ROW_CLOSED}) {
    CHECK(error(variant, true, false, TURB_MODEL::SA) == nullptr);
    constexpr auto SST = TURB_MODEL::SST;
    CHECK(error(variant, true, false, SST, false, true, true) == nullptr);
    auto rejects = [](const char* message, const char* option) {
      REQUIRE(message != nullptr);
      CHECK(std::string(message).find(option) != std::string::npos);
    };
    // 3c R3': each incompatible option is tested with the other SST prerequisites satisfied.
    rejects(error(variant, true, false, SST, false, false, true), "matched P1");
    rejects(error(variant, true, false, SST, false, true, false), "BC_ENTROPY_P1= YES");
    rejects(error(variant, true, false, SST, false, true, true, true), "BC_ENTROPY_P1_STANDARD_FARFIELD");
    rejects(error(variant, true, false, SST, false, true, true, false, true), "WALL_ROUGHNESS");
    rejects(error(variant, true, false, SST, false, true, true, false, false, true), "NEWTON_KRYLOV");
    rejects(error(variant, true, false, SST, true, true, true), "JST_ES4_CLOSURE_JACOBIAN");
  }
  for (const auto variant : {V::REFERENCE_STATE_J, V::LINEARIZED_STATE_MAP}) {
    for (const auto model : {TURB_MODEL::SST, TURB_MODEL::SA}) {
      const auto* turbulence = error(variant, true, false, model);
      REQUIRE(turbulence != nullptr);
      CHECK(std::string(turbulence).find("laminar") != std::string::npos);
    }
  }
}

}  // namespace
