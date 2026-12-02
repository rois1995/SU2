/*!
 * \file CNativeLocalPatchConfig_tests.cpp
 * \brief Default resolution of ADAP_NATIVE_LOCAL_PATCH (design ZR2 2.1, gate 4.2).
 * \version 8.5.0 "Harrier"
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

#include <memory>
#include <sstream>
#include <string>

#include "../../../Common/include/CConfig.hpp"

namespace {

// A minimal native-remesher configuration; the local core options are appended per case.
const std::string baseOptions =
    "SOLVER= EULER\nMESH_FORMAT= BOX\nINIT_OPTION= TD_CONDITIONS\nMGLEVEL= 0\n"
    "MARKER_FAR= (x_minus, x_plus, y_minus, y_plus, z_minus, z_plus)\n"
    "ITER= 10\nCFL_NUMBER= 1\nCOMPUTE_METRIC= YES\nADAP_SENSOR= (MACH)\n"
    "ADAP_REMESHER= NATIVE_CAVITY\nADAP_NATIVE_LOCAL_CORE= YES\n";

// quiet hides the configuration printout; the rejection case keeps it, because SU2_MPI::Error prints its message to
// std::cout before it aborts and the outside check reads that message.
std::unique_ptr<CConfig> MakeConfig(const std::string& options, bool quiet = true) {
  std::stringstream ss(baseOptions + options);
  auto* origBuf = quiet ? std::cout.rdbuf(nullptr) : nullptr;
  auto config = std::make_unique<CConfig>(ss, SU2_COMPONENT::SU2_CFD, false);
  if (quiet) std::cout.rdbuf(origBuf);
  return config;
}

}  // namespace

TEST_CASE("ADAP_NATIVE_LOCAL_PATCH follows the surface option when omitted", "[NativeLocalPatchConfig]") {
  CHECK(MakeConfig("ADAP_NATIVE_LOCAL_SURFACE= YES\n")->GetAdap_Native_Local_Patch());
  CHECK_FALSE(MakeConfig("")->GetAdap_Native_Local_Patch());
  CHECK_FALSE(MakeConfig("ADAP_NATIVE_LOCAL_SURFACE= NO\n")->GetAdap_Native_Local_Patch());
}

TEST_CASE("An explicit ADAP_NATIVE_LOCAL_PATCH value is kept", "[NativeLocalPatchConfig]") {
  CHECK_FALSE(MakeConfig("ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NATIVE_LOCAL_PATCH= NO\n")->GetAdap_Native_Local_Patch());
  CHECK(MakeConfig("ADAP_NATIVE_LOCAL_SURFACE= YES\nADAP_NATIVE_LOCAL_PATCH= YES\n")->GetAdap_Native_Local_Patch());
}

// Aborts through SU2_MPI::Error, so it runs in its own one-rank process (N/ZR2/run_config_reject.py) and is checked
// from outside: non-zero exit and the message "ADAP_NATIVE_LOCAL_PATCH requires ADAP_NATIVE_LOCAL_SURFACE= YES.".
TEST_CASE("An explicit ADAP_NATIVE_LOCAL_PATCH= YES without the surface option is rejected",
          "[.][NativeLocalPatchConfigReject]") {
  MakeConfig("ADAP_NATIVE_LOCAL_PATCH= YES\n", false);
  FAIL("the configuration was accepted");
}
