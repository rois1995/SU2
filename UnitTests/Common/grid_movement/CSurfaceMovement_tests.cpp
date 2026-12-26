/*!
 * \file CSurfaceMovement_tests.cpp
 * \brief FFD information written in the mesh file.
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
#include <fstream>
#include <sstream>
#include "../../UnitQuadTestCase.hpp"
#include "../../../Common/include/grid_movement/CFreeFormDefBox.hpp"
#include "../../../Common/include/grid_movement/CSurfaceMovement.hpp"

namespace {

/*--- Surface movement with one FFD box, which is deleted by the destructor of the base class. ---*/
struct SurfaceMovementWithBox : public CSurfaceMovement {
  explicit SurfaceMovementWithBox(CFreeFormDefBox* box = nullptr) {
    FFDBox = new CFreeFormDefBox*[MAX_NUMBER_FFD]();
    FFDBox[0] = box;
    nFFDBox = box ? 1 : 0;
    nLevel = 1;
  }
  const CFreeFormDefBox* ReadBox(CGeometry* geometry, CConfig* config, const std::string& fileName) {
    ReadFFDInfo(geometry, config, FFDBox, fileName);
    return FFDBox[0];
  }
};

/*--- Writes the FFD information of a box as in the mesh file. ---*/
void WriteBox(UnitQuadTestCase& test, SurfaceMovementWithBox& surface) {
  CSurfaceMovement* surfaceZone = &surface;
  CConfig* config = test.config.get();
  CGeometry* mesh = test.geometry.get();
  CGeometry** inst = &mesh;
  CGeometry*** zone = &inst;
  surface.WriteFFDInfo(&surfaceZone, &zone, &config);
}

}  // namespace

TEST_CASE("The FFD boxes keep their blending and shape in the mesh file", "[FFD]") {
  for (const bool polar : {false, true}) {
    /*--- FFD_BLENDING is not in the config, the default is BEZIER. ---*/
    const std::string fileName = polar ? "ffd_info_polar_test.su2" : "ffd_info_test.su2";
    UnitQuadTestCase test;
    test.config_options =
        "SOLVER= EULER\nMESH_FORMAT= RECTANGLE\nMESH_BOX_SIZE= 5,5,0\nMESH_BOX_LENGTH= 1,1,0\n"
        "MARKER_EULER= (y_minus)\nMARKER_FAR= (x_minus, x_plus, y_plus)\nMESH_OUT_FILENAME= " +
        fileName + "\nFFD_COORD_SYSTEM= " + (polar ? "POLAR" : "CARTESIAN") + "\n";
    test.InitConfig();
    test.InitGeometry();

    /*--- The second direction of the problem is the third one of a polar box. ---*/
    const unsigned short degree[3] = {4, static_cast<unsigned short>(polar ? 1 : 3),
                                      static_cast<unsigned short>(polar ? 3 : 1)};
    unsigned short order[3] = {3, static_cast<unsigned short>(polar ? 2 : 4),
                               static_cast<unsigned short>(polar ? 4 : 2)};
    auto* box = new CFreeFormDefBox(degree, order, BSPLINE_UNIFORM);
    box->SetTag("BOX");
    box->SetLevel(0);
    if (polar) {
      /*--- The sides of a polar box are the points (x, y) rotated by -0.1 and 0.1 rad about the x axis. ---*/
      const su2double x[] = {0.3, 0.1, 1.2, 1.0}, y[] = {2.0, 1.0, 1.1, 2.1};
      const unsigned short iMinus[] = {4, 0, 1, 5}, iPlus[] = {7, 3, 2, 6};
      for (auto i = 0; i < 4; ++i) {
        box->SetCoordCornerPoints(x[i], y[i] * cos(0.1), -y[i] * sin(0.1), iMinus[i]);
        box->SetCoordCornerPoints(x[i], y[i] * cos(0.1), y[i] * sin(0.1), iPlus[i]);
      }
    } else {
      /*--- The sides of a cartesian box of a 2D problem are at z = -0.5 and z = 0.5. ---*/
      box->SetUnitCornerPoints();
      for (auto i = 0; i < 8; ++i) box->GetCoordCornerPoints(i)[2] -= 0.5;
    }
    box->SetControlPoints_Parallelepiped();

    /*--- Only the master rank writes the file, all of them read it. ---*/
    const bool master = SU2_MPI::GetRank() == MASTER_NODE;
    if (master) std::remove(fileName.c_str());
    SurfaceMovementWithBox output(box), input;
    WriteBox(test, output);
    SU2_MPI::Barrier(SU2_MPI::GetComm());

    std::stringstream content;
    content << std::ifstream(fileName).rdbuf();
    auto* orig_buf = cout.rdbuf(nullptr);
    const auto* newBox = input.ReadBox(test.geometry.get(), test.config.get(), fileName);
    cout.rdbuf(orig_buf);
    SU2_MPI::Barrier(SU2_MPI::GetComm());
    if (master) std::remove(fileName.c_str());

    CHECK_THAT(content.str(),
               Catch::Contains("FFD_BLENDING= BSPLINE_UNIFORM\nBSPLINE_ORDER_I= 3\nBSPLINE_ORDER_J= 4\n"));

    REQUIRE(newBox != nullptr);
    CHECK(newBox->GetKindBlending() == BSPLINE_UNIFORM);
    CHECK(newBox->GetlOrder() == degree[0] + 1);
    CHECK(newBox->GetmOrder() == degree[1] + 1);
    CHECK(newBox->GetnOrder() == degree[2] + 1);
    for (auto iDim = 0; iDim < 3; ++iDim) {
      CHECK(newBox->BlendingFunction[iDim]->GetOrder() == order[iDim]);
      for (auto iCorner = 0; iCorner < 8; ++iCorner)
        CHECK(newBox->GetCoordCornerPoints(iDim, iCorner) ==
              Approx(box->GetCoordCornerPoints(iDim, iCorner)).margin(1e-12));
    }
  }
}
