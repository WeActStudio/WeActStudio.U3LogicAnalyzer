/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on libsigrok.
 *
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Hands the scale factor to Qt before the application object exists.
 *
 * It has to run before QGuiApplication is constructed, which is the moment Qt
 * reads QT_SCALE_FACTOR; a global constructor of this library is early enough.
 *
 * The value is not read back from the platform here. A global constructor runs
 * on whichever thread loaded the library, before Qt has a thread of its own and
 * before its JNI environment is set up; asking Android for the display from
 * there leaves Qt parenting objects across threads, which it refuses. The
 * ratio is stated once, in android_metrics.hpp, and is the same one the rest of
 * the platform measures against.
 */

#include <cstdio>
#include <cstdlib>

#include "pv/android/android_metrics.hpp"

namespace {

struct DensitySetup {
	DensitySetup()
	{
		if (getenv("QT_SCALE_FACTOR"))
			return;

		char scale[8];
		snprintf(scale, sizeof scale, "%.2f", pv::android::FallbackScaleFactor);
		setenv("QT_SCALE_FACTOR", scale, 1);
	}
};

DensitySetup density_setup;

} // namespace
