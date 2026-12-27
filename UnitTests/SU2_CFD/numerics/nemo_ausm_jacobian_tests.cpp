/*!
 * \file nemo_ausm_jacobian_tests.cpp
 * \brief Jacobians of the NEMO AUSM schemes.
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

#include "NEMOConvectionFixture.hpp"
#include "../../UnitQuadTestCase.hpp"
#include "../../../SU2_CFD/include/numerics/NEMO/convection/ausm_slau.hpp"

TEST_CASE("The Jacobians of NEMO AUSM agree with finite differences of the flux", "[NEMO][Jacobian]") {
  /*--- The truncation error of the finite differences is about 3e-5 for the strong shock. ---*/
  const su2double relStep = 1e-4, tolerance = 5e-5;

  for (const unsigned short nDim : {2, 3}) {
    NEMOConvectionFixture fixture(nDim, "5.0");
    CUpwAUSM_NEMO ausm(nDim, fixture.nVar, fixture.nPrimVar, fixture.nPrimVarGrad, fixture.config.get());

    for (const auto& faceCase : FaceCases(fixture)) {
      INFO("nDim = " << nDim << ", " << faceCase.name);
      CHECK(fixture.JacobianError(ausm, faceCase.state_i, faceCase.state_j, relStep) < tolerance);
    }
  }
}

TEST_CASE("The Jacobians of NEMO AUSM+-up2 are zero for the downstream state of supersonic flow", "[NEMO][Jacobian]") {
  NEMOConvectionFixture fixture(2, "5.0");
  CUpwAUSMPLUSUP2_NEMO ausmPlusUp2(2, fixture.nVar, fixture.nPrimVar, fixture.nPrimVarGrad, fixture.config.get());

  for (const su2double direction : {1.0, -1.0}) {
    const NEMOFaceState state_i = {5000.0, 900.0, 1200.0, fixture.Velocity(direction * 2200.0, 500.0)};
    const NEMOFaceState state_j = {5600.0, 950.0, 1150.0, fixture.Velocity(direction * 2100.0, 650.0)};
    const auto U_i = fixture.Conservatives(state_i);
    const auto U_j = fixture.Conservatives(state_j);
    fixture.Tve_start[0] = state_i.temperature_ve;
    fixture.Tve_start[1] = state_j.temperature_ve;

    const auto residual = fixture.Evaluate(ausmPlusUp2, U_i, U_j);
    const auto* const* downstream = direction > 0 ? residual.jacobian_j : residual.jacobian_i;
    for (auto iVar = 0u; iVar < fixture.nVar; iVar++) {
      for (auto jVar = 0u; jVar < fixture.nVar; jVar++) {
        INFO("direction = " << direction << ", iVar = " << iVar << ", jVar = " << jVar);
        CHECK(downstream[iVar][jVar] == 0.0);
      }
    }
  }
}

TEST_CASE("The Jacobians of NEMO AUSM+-up2 use the Mach numbers of the two sides", "[NEMO][Jacobian]") {
  /*--- AUSM+-up2 uses the Jacobians of AUSM, which are only an approximation. This subsonic face was chosen because
   they are close to finite differences of the flux there (error about 0.35). On other faces the error can be much
   larger. Here it is 1 or more if M_L and M_R are zero, swapped, use the sound speeds of the points, or are 20% too
   small or 25% too large. ---*/
  const su2double relStep = 1e-4, tolerance = 0.6;

  for (const unsigned short nDim : {2, 3}) {
    NEMOConvectionFixture fixture(nDim, "5.0");
    CUpwAUSMPLUSUP2_NEMO ausmPlusUp2(nDim, fixture.nVar, fixture.nPrimVar, fixture.nPrimVarGrad, fixture.config.get());

    for (const su2double direction : {1.0, -1.0}) {
      const NEMOFaceState slow = {5500.0, 2250.0, 1900.0, fixture.Velocity(direction * 500.0, 100.0)};
      const NEMOFaceState fast = {8500.0, 1650.0, 1300.0, fixture.Velocity(direction * 1150.0, 300.0)};
      INFO("nDim = " << nDim << ", direction = " << direction);
      const su2double error = direction > 0 ? fixture.JacobianError(ausmPlusUp2, slow, fast, relStep)
                                            : fixture.JacobianError(ausmPlusUp2, fast, slow, relStep);
      CHECK(error < tolerance);
    }
  }
}

TEST_CASE("NEMO has the same Jacobians with and without MUSCL in uniform flow", "[NEMO][Jacobian]") {
  /*--- The reconstruction does not change a uniform flow. ---*/
  std::vector<su2double> blocks_i[2], blocks_j[2];
  for (const auto muscl : {0, 1}) {
    UnitQuadTestCase test;
    test.SetOption("SOLVER= NEMO_EULER");
    test.SetOption("KIND_VERIFICATION_SOLUTION= NO_VERIFICATION_SOLUTION");
    test.SetOption("MARKER_HEATFLUX= (NONE)");
    test.SetOption("MARKER_CUSTOM= (NONE)");
    test.AddOption("MARKER_FAR= (x_minus, x_plus, y_minus, y_plus, z_minus, z_plus)");
    test.AddOption("FLUID_MODEL= SU2_NONEQ");
    test.AddOption("GAS_MODEL= AIR-5");
    test.AddOption("GAS_COMPOSITION= (0.70, 0.15, 0.03, 0.02, 0.10)");
    test.AddOption("FREESTREAM_PRESSURE= 1000.0");
    test.AddOption("FREESTREAM_TEMPERATURE= 300.0");
    test.AddOption("FREESTREAM_TEMPERATURE_VE= 300.0");
    test.AddOption("CONV_NUM_METHOD_FLOW= AUSM");
    test.AddOption("SLOPE_LIMITER_FLOW= NONE");
    test.AddOption("TIME_DISCRE_FLOW= EULER_IMPLICIT");
    test.AddOption(muscl ? "MUSCL_FLOW= YES" : "MUSCL_FLOW= NO");
    test.InitConfig();
    test.InitGeometry();
    test.InitSolver();

    auto* config = test.config.get();
    auto* geometry = test.geometry.get();
    auto* solver = test.solver[FLOW_SOL];
    auto* origBuf = cout.rdbuf(nullptr);
    solver->Preprocessing(geometry, test.solver, config, MESH_0, 0, RUNTIME_FLOW_SYS, false);
    cout.rdbuf(origBuf);
    solver->LinSysRes.SetValZero();
    solver->Jacobian.SetValZero();

    CUpwAUSM_NEMO ausm(geometry->GetnDim(), solver->GetnVar(), solver->GetnPrimVar(), solver->GetnPrimVarGrad(),
                       config);
    std::vector<CNumerics*> numerics(MAX_TERMS * omp_get_max_threads(), nullptr);
    numerics[CONV_TERM] = &ausm;
    solver->Upwind_Residual(geometry, test.solver, numerics.data(), config, MESH_0);

    /*--- The two blocks of an edge hold the Jacobian of one point each: (i,j) of point j, (j,i) of point i. ---*/
    for (auto iEdge = 0ul; iEdge < geometry->GetnEdge(); iEdge++) {
      const auto iPoint = geometry->edges->GetNode(iEdge, 0), jPoint = geometry->edges->GetNode(iEdge, 1);
      const auto* block_j = solver->Jacobian.GetBlock(iPoint, jPoint);
      const auto* block_i = solver->Jacobian.GetBlock(jPoint, iPoint);
      for (auto iVar = 0u; iVar < solver->GetnVar() * solver->GetnVar(); iVar++) {
        blocks_i[muscl].push_back(block_i[iVar]);
        blocks_j[muscl].push_back(block_j[iVar]);
      }
    }
  }

  auto maxDifference = [](const std::vector<su2double>& a, const std::vector<su2double>& b) -> su2double {
    REQUIRE(a.size() == b.size());
    su2double scale = 0.0, error = 0.0;
    for (auto i = 0ul; i < a.size(); i++) {
      scale = std::max(scale, std::fabs(a[i]));
      error = std::max(error, std::fabs(a[i] - b[i]));
    }
    REQUIRE(scale > 0.0);
    return error / scale;
  };
  CHECK(maxDifference(blocks_i[0], blocks_i[1]) < 1e-8);
  CHECK(maxDifference(blocks_j[0], blocks_j[1]) < 1e-8);
}
