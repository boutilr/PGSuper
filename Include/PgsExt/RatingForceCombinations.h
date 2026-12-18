///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as
// published by the Washington State Department of Transportation,
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source
// License along with this program; if not, write to the Washington
// State Department of Transportation, Bridge and Structures Office,
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace PGS { namespace Rating {

// Indices of independently extreme moment, axial and shear effects, in that
// order. Call separately for each vehicle, analysis case and section face.
// Equal extrema are emitted once (zero axial force gives four M/V cases).
template<class Case, class ForceGetter>
std::vector<std::array<std::size_t, 3>> ExtremeForceCombinations(
   const std::vector<Case>& cases, ForceGetter forces)
{
   if (cases.empty()) return {};
   std::array<std::array<std::size_t, 2>, 3> indices{};
   auto component = [&](std::size_t i, int c) {
      const auto state = forces(cases[i]);
      return c == 0 ? state.Moment : (c == 1 ? state.Axial : state.Shear);
   };
   for (int c = 0; c < 3; ++c)
      for (std::size_t i = 1; i < cases.size(); ++i)
      {
         if (component(i, c) < component(indices[c][0], c)) indices[c][0] = i;
         if (component(indices[c][1], c) < component(i, c)) indices[c][1] = i;
      }
   std::vector<std::array<std::size_t, 3>> result;
   for (int m = 0; m < (indices[0][0] == indices[0][1] ? 1 : 2); ++m)
      for (int n = 0; n < (indices[1][0] == indices[1][1] ? 1 : 2); ++n)
         for (int v = 0; v < (indices[2][0] == indices[2][1] ? 1 : 2); ++v)
            result.push_back({ indices[0][m], indices[1][n], indices[2][v] });
   return result;
}

} }
