/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on libsigrok.
 *
 * Copyright (C) 2026 Q2H2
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
 * USB device discovery for Android.
 *
 * The platform does not expose usbfs to applications: /dev/bus/usb is owned by
 * root:usb and only becomes usable through the connection that UsbManager opens
 * after the user grants permission. libusb has no way to find that connection on
 * its own, and scanning the bus fails with LIBUSB_ERROR_IO, so the descriptors
 * come from the framework instead.
 *
 * The framework is reached through Qt, which owns the JVM in this application.
 * The linker namespaces keep the runtime out of reach from a library loaded as
 * a dependency, so that side registers the calls into the table below.
 */

#include <config.h>

#ifdef __ANDROID__

#include <glib.h>
#include <android/log.h>

#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"
#include "android_usb.h"

#define LOG_PREFIX "android-usb"

static const struct sr_android_usb_bridge *usb_bridge;

void sr_android_usb_set_bridge(const struct sr_android_usb_bridge *bridge)
{
	usb_bridge = bridge;

	__android_log_print(ANDROID_LOG_INFO, "PV-USB", "bridge registered: %s",
		bridge ? "yes" : "no");
}

int sr_android_usb_enumerate(struct sr_android_usb_dev **devs)
{
	if (!devs)
		return SR_ERR_ARG;

	*devs = NULL;

	if (!usb_bridge || !usb_bridge->enumerate) {
		__android_log_print(ANDROID_LOG_ERROR, "PV-USB",
			"no bridge registered, USB devices are not reachable");
		return SR_ERR;
	}

	return usb_bridge->enumerate(devs);
}

void sr_android_usb_free_devices(struct sr_android_usb_dev *devs, int count)
{
	if (usb_bridge && usb_bridge->free_devices)
		usb_bridge->free_devices(devs, count);
}

int sr_android_usb_open(const char *name)
{
	if (!usb_bridge || !usb_bridge->open)
		return -1;

	return usb_bridge->open(name);
}

void sr_android_usb_close(const char *name)
{
	if (usb_bridge && usb_bridge->close)
		usb_bridge->close(name);
}

#endif /* __ANDROID__ */
