/*
  LanguagePlanter - the planter control's own LCD texts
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
#pragma once

#define NEDERLANDS

#include "TritonText.hpp"

// Every line is exactly 20 characters, the LCD's width.
#if defined NEDERLANDS
#define L_DEVICE        " Pootm.best. v 2.00 "
#define L_OFFSET        "Offset:             "
#elif defined ENGLISH
#define L_DEVICE        "Planter control 2.00"
#define L_OFFSET        "Offset:             "
#endif
