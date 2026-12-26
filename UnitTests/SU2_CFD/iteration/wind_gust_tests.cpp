/*!
 * \file wind_gust_tests.cpp
 * \brief Superposition of a wind gust and the grid velocity of the mesh motion.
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
#include <string>
#include "../../UnitQuadTestCase.hpp"
#include "../../../SU2_CFD/include/iteration/CFluidIteration.hpp"

namespace {

/*--- 2D unit square with a top-hat gust of 5 m/s in y. The gust is 10 m long, starts 5 m upstream and moves with the
 * free-stream (about 68 m/s), it covers the square when it begins and has left it 1 s later. ---*/
void InitGust(UnitQuadTestCase& test, const std::string& motion) {
  test.config_options =
      "SOLVER= EULER\nREF_DIMENSIONALIZATION= DIMENSIONAL\nMACH_NUMBER= 0.2\n"
      "MESH_FORMAT= RECTANGLE\nMESH_BOX_SIZE= 5,5,0\nMESH_BOX_LENGTH= 1,1,0\nMGLEVEL= 0\n"
      "MARKER_EULER= (y_minus)\nMARKER_FAR= (x_minus, x_plus, y_plus)\nMARKER_MONITORING= (y_minus)\n"
      "TIME_DOMAIN= YES\nTIME_MARCHING= DUAL_TIME_STEPPING-2ND_ORDER\n"
      "WIND_GUST= YES\nGUST_TYPE= TOP_HAT\nGUST_DIR= Y_DIR\nGUST_WAVELENGTH= 10.0\nGUST_PERIODS= 1.0\n"
      "GUST_AMPL= 5.0\nGUST_BEGIN_LOC= -5.0\n" +
      motion;
  test.InitConfig();
  test.InitGeometry();
  test.InitSolver();
}

/*--- Start of an outer iteration, where the gust is applied. ---*/
void StartIteration(UnitQuadTestCase& test, unsigned long timeIter, unsigned long outerIter = 0) {
  auto* config = test.config.get();
  config->SetTimeIter(timeIter);
  config->SetOuterIter(outerIter);
  CGeometry* mesh = test.geometry.get();
  CGeometry** inst = &mesh;
  CGeometry*** zone = &inst;
  CSolver*** solverInst = &test.solver;
  CSolver**** solverZone = &solverInst;
  CFluidIteration iteration(config);
  iteration.Preprocess(nullptr, nullptr, &zone, &solverZone, nullptr, &config, nullptr, nullptr, nullptr, ZONE_0,
                       INST_0);
}

/*--- Uniform velocity of the mesh motion. ---*/
const su2double motionVel[2] = {0.5, 2.0};

void SetMotion(UnitQuadTestCase& test) {
  for (auto iPoint = 0ul; iPoint < test.geometry->GetnPoint(); ++iPoint)
    test.geometry->nodes->SetGridVel(iPoint, motionVel);
}

void CheckMotionAndGust(UnitQuadTestCase& test, const su2double& gust) {
  for (auto iPoint = 0ul; iPoint < test.geometry->GetnPoint(); ++iPoint) {
    CHECK(test.geometry->nodes->GetGridVel(iPoint)[0] == Approx(motionVel[0]));
    CHECK(test.geometry->nodes->GetGridVel(iPoint)[1] == Approx(motionVel[1] - gust));
  }
}

}  // namespace

TEST_CASE("A gust is added to the grid velocity of an aeroelastic mesh", "[Gust]") {
  for (const auto* gridMovement : {"GUST", "NONE"}) {
    UnitQuadTestCase test;
    InitGust(test, std::string("GRID_MOVEMENT= ") + gridMovement +
                       "\nSURFACE_MOVEMENT= AEROELASTIC\nMARKER_MOVING= (y_minus)\n"
                       "TIME_STEP= 1.0\nGUST_BEGIN_TIME= 0.0\n");

    /*--- The velocity of the mesh deformation stays until the next deformation. ---*/
    SetMotion(test);
    StartIteration(test, 0);
    CheckMotionAndGust(test, 5.0);

    /*--- The gust has left the domain. ---*/
    StartIteration(test, 1);
    CheckMotionAndGust(test, 0.0);
  }
}

TEST_CASE("The gust of the previous time step is removed when it begins at a time step", "[Gust]") {
  UnitQuadTestCase test;
  InitGust(test,
           "GRID_MOVEMENT= GUST\nSURFACE_MOVEMENT= AEROELASTIC\nMARKER_MOVING= (y_minus)\n"
           "TIME_STEP= 0.01\nGUST_BEGIN_TIME= 0.02\n");
  SetMotion(test);
  for (auto timeIter = 0ul; timeIter < 5; ++timeIter) {
    StartIteration(test, timeIter);
    CheckMotionAndGust(test, timeIter < 2 ? 0.0 : 5.0);
  }
}

TEST_CASE("The gust is applied once in the outer iterations of a multizone problem", "[Gust]") {
  const std::string surface = "MARKER_MOVING= (y_minus)\nSURFACE_MOVEMENT= ";
  for (const auto& motion :
       {std::string("GRID_MOVEMENT= RIGID_MOTION\n"), std::string("GRID_MOVEMENT= ROTATING_FRAME\n"),
        "GRID_MOVEMENT= GUST\n" + surface + "EXTERNAL\n", "GRID_MOVEMENT= GUST\n" + surface + "AEROELASTIC\n"}) {
    UnitQuadTestCase test;
    InitGust(test, motion + "TIME_STEP= 0.01\nGUST_BEGIN_TIME= 0.0\n");
    SetMotion(test);
    for (auto outerIter = 0ul; outerIter < 3; ++outerIter) {
      StartIteration(test, 0, outerIter);
      CheckMotionAndGust(test, 5.0);
    }
  }
}

TEST_CASE("A gust is added to the velocity of the moving walls", "[Gust]") {
  for (const auto* gridMovement : {"GUST", "NONE"}) {
    UnitQuadTestCase test;
    InitGust(test, std::string("GRID_MOVEMENT= ") + gridMovement +
                       "\nSURFACE_MOVEMENT= MOVING_WALL\nMARKER_MOVING= (y_minus)\n"
                       "SURFACE_TRANSLATION_RATE= 3.0 0.0 0.0\nTIME_STEP= 1.0\nGUST_BEGIN_TIME= 0.0\n");
    auto* nodes = test.geometry->nodes;

    /*--- The gust must not accumulate when it is applied again. ---*/
    for (auto outerIter = 0ul; outerIter < 2; ++outerIter) {
      test.geometry->SetWallVelocity(test.config.get());
      StartIteration(test, 0, outerIter);
    }
    for (auto iPoint = 0ul; iPoint < test.geometry->GetnPoint(); ++iPoint) {
      const bool wall = nodes->GetCoord(iPoint, 1) < 1e-6;
      CHECK(nodes->GetGridVel(iPoint)[0] == Approx(wall ? 3.0 : 0.0));
      CHECK(nodes->GetGridVel(iPoint)[1] == Approx(-5.0));
    }
  }
}
