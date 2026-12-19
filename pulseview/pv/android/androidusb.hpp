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

#ifndef PULSEVIEW_PV_ANDROIDUSB_HPP
#define PULSEVIEW_PV_ANDROIDUSB_HPP

namespace pv {

/*
 * Hands libsigrok the calls it needs to reach a USB device on Android. The
 * library itself cannot find the JVM: it is loaded as a dependency of this one,
 * outside the namespace the runtime lives in.
 */
void install_android_usb_bridge();

/*
 * Counts the times the system has reported a board plugged in or pulled out.
 * The value only means something as a change: the caller remembers the last
 * one it saw and rebuilds the device list when it is different.
 */
int android_usb_hotplug_generation();

} // namespace pv

#endif
