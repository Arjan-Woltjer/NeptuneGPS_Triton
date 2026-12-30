/*
  TrimbleParser - Trimble ROXTE proprietary sentence parser
  Copyright (C) 2011-2026 J.A. Woltjer.
  All rights reserved.

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU Lesser General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "TrimbleParser.hpp"

#include <stdlib.h>
#include <string.h>

namespace triton
{

bool TrimbleParser::claimsSentenceType(const char* header) {
    if (strcmp(header, "ROXTE") != 0) return false;
    newXte = 0;
    xteValid = false;
    return true;
}

void TrimbleParser::parseTerm(byte termNumber, const char* term) {
    if (termNumber != 1) return;

    // Only a complete number counts: read as 0, "--" would mean "exactly on the
    // line". The range is what an int holds in centimetres on a 16-bit board;
    // the comparison is false for nan and inf as well.
    char*        end    = nullptr;
    const double metres = strtod(term, &end);
    if (end == term || *end != '\0' || !(metres > -320.0 && metres < 320.0)) return;

    newXte   = (int)(metres * 100);
    xteValid = true;
}

void TrimbleParser::commitTo(GuidanceSource* state) {
    if (!xteValid) return;
    state->SetXte(newXte);
}

}  // namespace triton
