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

#ifndef PULSEVIEW_PV_ANDROID_ANDROID_METRICS_HPP
#define PULSEVIEW_PV_ANDROID_ANDROID_METRICS_HPP

#include <QByteArray>
#include <QtGlobal>

namespace pv {
namespace android {

/*
 * How much of the desktop the screen shows at once.
 *
 * The window keeps the layout it was written for, and the screen is told to
 * be a larger surface than it is instead of the layout being rebuilt for a
 * small one. density.cpp hands this number to Qt as QT_SCALE_FACTOR before
 * the application object exists, which is when Qt reads it.
 *
 * A logical pixel is therefore 0.65dp, and a control sized in logical pixels
 * after the desktop's measurelands at a third of the finger it needs. Every
 * target on this platform is written in dp and converted here, so the one
 * The target below is the width the layout needs to stand in one piece - the
 * toolbar alone is about 1300 of it - so the ratio is whatever makes the
 * screen that wide. A larger phone keeps more of the desktop, a smaller one
 * hands less of it over, and nothing has to be tuned per device.
 */
constexpr double TargetLogicalWidth = 1350.0;
constexpr double MinScaleFactor = 0.5;
constexpr double MaxScaleFactor = 1.0;
constexpr double FallbackScaleFactor = 0.63;

/* The ratio in use: what density.cpp handed Qt, read back here so that every
 * length on the platform is measured against the number the screen is. */
inline double scale_factor()
{
	static const double value = []() {
		const QByteArray env = qgetenv("QT_SCALE_FACTOR");

		bool ok = false;
		const double parsed = env.toDouble(&ok);
		if (ok && parsed > 0.0)
			return parsed;

		return FallbackScaleFactor;
	}();

	return value;
}

/* A length in dp, as the logical pixels Qt lays out in. */
inline int dp(int value)
{
	return qRound(value / scale_factor());
}

} // namespace android
} // namespace pv

#endif