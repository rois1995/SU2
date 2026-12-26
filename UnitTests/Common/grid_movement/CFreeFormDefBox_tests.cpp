/*!
 * \file CFreeFormDefBox_tests.cpp
 * \brief Free-form deformation boxes with 2D meshes.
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
#include <cstdio>
#include <string>
#include "../../UnitQuadTestCase.hpp"
#include "../../../Common/include/grid_movement/CFreeFormDefBox.hpp"
#include "../../../Common/include/grid_movement/CSurfaceMovement.hpp"

namespace {

void InitMesh2D(UnitQuadTestCase& test) {
  test.config_options =
      "SOLVER= EULER\nMESH_FORMAT= RECTANGLE\nMESH_BOX_SIZE= 5,5,0\nMESH_BOX_LENGTH= 1,1,0\n"
      "MARKER_EULER= (y_minus)\nMARKER_FAR= (x_minus, x_plus, y_plus)\nDV_MARKER= (y_minus)\n";
  test.InitConfig();
  test.InitGeometry();
}

unsigned short Degree[3] = {2, 2, 2}, SplineOrder[3] = {2, 2, 2};

}  // namespace

TEST_CASE("Writing a FFD box of a 2D mesh does not change its dimension", "[FFD]") {
  UnitQuadTestCase test;
  InitMesh2D(test);

  /*--- In the unit cube the cartesian and the parametric coordinates are the same. ---*/
  CFreeFormDefBox box(Degree, SplineOrder, BEZIER);
  box.SetUnitCornerPoints();
  box.SetControlPoints_Parallelepiped();

  su2double before[3] = {0.25, 0.5, 0.1}, after[3] = {0.5, 0.25, 0.75};
  REQUIRE(box.EvalCartesianCoord(before)[2] == Approx(before[2]));

  /*--- The box index is in the name of the file, each rank writes its own. ---*/
  const unsigned short iFFDBox = 1000 + SU2_MPI::GetRank();
  box.SetParaview(test.geometry.get(), iFFDBox, true);
  std::remove(("ffd_boxes_" + std::to_string(iFFDBox) + ".vtk").c_str());

  const auto* coord = box.EvalCartesianCoord(after);
  for (auto iDim = 0; iDim < 3; ++iDim) CHECK(coord[iDim] == Approx(after[iDim]));
}

TEST_CASE("The points of a 2D mesh stay in the plane z = 0 of the FFD box", "[FFD]") {
  UnitQuadTestCase test;
  InitMesh2D(test);
  auto* geometry = test.geometry.get();

  /*--- Box around the unit square, z = 0 is in the middle. ---*/
  CFreeFormDefBox box(Degree, SplineOrder, BEZIER);
  box.SetUnitCornerPoints();
  for (auto iCorner = 0; iCorner < 8; ++iCorner) {
    const auto* unit = box.GetCoordCornerPoints(iCorner);
    const su2double corner[3] = {3 * unit[0] - 1, 3 * unit[1] - 1, 4 * unit[2] - 2};
    box.SetCoordCornerPoints(corner, iCorner);
  }
  box.SetControlPoints_Parallelepiped();

  su2double zero[3] = {0.0, 0.0, 0.0}, center[3] = {0.5, 0.5, 0.5};
  for (auto iMarker = 0u; iMarker < geometry->GetnMarker(); ++iMarker) {
    if (test.config->GetMarker_All_DV(iMarker) != YES) continue;
    for (auto iVertex = 0ul; iVertex < geometry->GetnVertex(iMarker); ++iVertex) {
      box.Set_MarkerIndex(iMarker);
      box.Set_VertexIndex(iVertex);
      box.Set_PointIndex(geometry->vertex[iMarker][iVertex]->GetNode());
      box.Set_CartesianCoord(zero);
      box.Set_ParametricCoord(center);
    }
  }
  REQUIRE(box.GetnSurfacePoint() == 5);

  auto* orig_buf = cout.rdbuf(nullptr);
  CSurfaceMovement surface;
  surface.UpdateParametricCoord(geometry, test.config.get(), &box, 0);
  cout.rdbuf(orig_buf);

  for (auto iPoint = 0ul; iPoint < box.GetnSurfacePoint(); ++iPoint) {
    const su2double x = geometry->nodes->GetCoord(box.Get_PointIndex(iPoint), 0);
    CHECK(box.Get_CartesianCoord(iPoint)[2] == Approx(0.0).margin(1e-12));
    CHECK(box.Get_ParametricCoord(iPoint)[0] == Approx((x + 1) / 3));
    CHECK(box.Get_ParametricCoord(iPoint)[2] == Approx(0.5));
  }
}
