/*!
 * \file COptionDVParam_tests.cpp
 * \brief Unit tests for the parsing of the DV_PARAM option.
 * \author SU2 Contributors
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
#include <vector>
#define ENABLE_MAPS
#include "../../Common/include/option_structure.hpp"
#undef ENABLE_MAPS

namespace {

struct ParsedDVParam {
  std::string message;                         /*!< \brief Error message, empty if there is no error. */
  unsigned short nDV = 0;                      /*!< \brief Number of design variables after reading DV_PARAM. */
  std::vector<std::vector<su2double>> paramDV; /*!< \brief Parameters of each design variable. */
};

/*--- Reads the DV_PARAM tokens for DV_KIND = HICKS_HENNE, TRANSLATION, which take 2 and 3 parameters. ---*/
ParsedDVParam ParseDVParam(const std::vector<std::string>& tokens) {
  const unsigned short nParam[] = {2, 3};
  unsigned short design_variable[] = {HICKS_HENNE, TRANSLATION};
  unsigned short* design_variable_ptr = design_variable;
  su2double** paramDV = nullptr;
  std::string* FFDTag = nullptr;

  ParsedDVParam result;
  result.nDV = 2;

  COptionDVParam option("DV_PARAM", result.nDV, paramDV, FFDTag, design_variable_ptr);
  result.message = option.SetValue(tokens);

  if (paramDV != nullptr) {
    for (unsigned short iDV = 0; iDV < result.nDV; iDV++) {
      if (result.message.empty()) result.paramDV.emplace_back(paramDV[iDV], paramDV[iDV] + nParam[iDV]);
      delete[] paramDV[iDV];
    }
    delete[] paramDV;
  }
  delete[] FFDTag;
  return result;
}

}  // namespace

TEST_CASE("DV_PARAM number of parameters", "[Config]") {
  using Parameters = std::vector<std::vector<su2double>>;

  const auto both = ParseDVParam({"1", "0.5", ";", "1.0", "0.0", "-2.0"});
  CHECK(both.message.empty());
  CHECK(both.nDV == 2);
  CHECK((both.paramDV == Parameters{{1.0, 0.5}, {1.0, 0.0, -2.0}}));

  /*--- Fewer design variables than entries in DV_KIND, the others are not used. ---*/

  const auto one = ParseDVParam({"1", "0.5"});
  CHECK(one.message.empty());
  CHECK(one.nDV == 1);
  CHECK((one.paramDV == Parameters{{1.0, 0.5}}));

  /*--- Too few parameters for the last design variable. ---*/

  CHECK_FALSE(ParseDVParam({"1", "0.5", ";", "1.0", "0.0"}).message.empty());

  /*--- Too few parameters for the first design variable. This was an error also before the check
   * of the number of parameters, it must stay one. ---*/

  CHECK_FALSE(ParseDVParam({"1", ";", "1.0", "0.0", "0.0"}).message.empty());

  /*--- More design variables than entries in DV_KIND. ---*/

  CHECK_FALSE(ParseDVParam({"1", "0.5", ";", "1.0", "0.0", "0.0", ";", "1", "0.5"}).message.empty());
}
