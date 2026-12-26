/*!
 * \file wall_function_force_tests.cpp
 * \brief Viscous force on a wall with wall functions.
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
#include "../../UnitQuadTestCase.hpp"

TEST_CASE("The viscous force of a wall function is the wall shear stress", "[Wall_functions]") {
  /*--- WALLMODEL_MINYPLUS= -1 activates the wall function where y+ is still zero. ---*/
  UnitQuadTestCase test;
  test.config_options =
      "SOLVER= RANS\nKIND_TURB_MODEL= SA\nMACH_NUMBER= 0.2\nREYNOLDS_NUMBER= 1e6\n"
      "MESH_FORMAT= RECTANGLE\nMESH_BOX_SIZE= 5,5,0\nMESH_BOX_LENGTH= 1,1,0\n"
      "MARKER_HEATFLUX= (y_minus, 0.0)\nMARKER_FAR= (x_minus, x_plus, y_plus)\n"
      "MARKER_MONITORING= (y_minus)\nMARKER_WALL_FUNCTIONS= (y_minus, STANDARD_WALL_FUNCTION)\n"
      "WALLMODEL_MINYPLUS= -1\n";
  test.InitConfig();
  test.InitGeometry();
  test.InitSolver();

  /*--- Shear du/dy and a normal gradient dv/dy, which gives a wall-normal viscous stress. ---*/
  const su2double tauWall = 3.0;
  auto* solver = test.solver[FLOW_SOL];
  auto* nodes = solver->GetNodes();
  for (auto iPoint = 0ul; iPoint < test.geometry->GetnPoint(); ++iPoint) {
    nodes->SetLaminarViscosity(iPoint, 0.1);
    nodes->SetTau_Wall(iPoint, tauWall);
    auto gradient = nodes->GetGradient_Primitive(iPoint, 1);
    for (auto iDim = 0u; iDim < 2; ++iDim)
      for (auto jDim = 0u; jDim < 2; ++jDim) gradient[iDim][jDim] = 0.0;
    gradient[0][1] = 2.0;
    gradient[1][1] = 5.0;
  }

  solver->Friction_Forces(test.geometry.get(), test.config.get());

  /*--- The wall has unit length, so the force is tauWall in the flow direction and nothing normal to the wall. ---*/
  const su2double forceRef = solver->GetAeroCoeffsReferenceForce();
  CHECK(solver->GetAllBound_CFx_Visc() * forceRef == Approx(tauWall));
  CHECK(solver->GetAllBound_CFy_Visc() * forceRef == Approx(0.0).margin(1e-10));

  delete test.solver[TURB_SOL];
}
