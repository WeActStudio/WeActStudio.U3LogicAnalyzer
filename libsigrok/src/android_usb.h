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

#ifndef LIBSIGROK_SRC_ANDROID_USB_H
#define LIBSIGROK_SRC_ANDROID_USB_H

/*
 * Android hands out USB access as a file descriptor owned by a
 * UsbDeviceConnection, and the device nodes themselves stay unreadable. The
 * drivers therefore cannot enumerate or open the bus on their own; they ask
 * the framework through this bridge and hand the fd to libusb.
 */

#ifdef __ANDROID__

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

struct sr_android_usb_dev {
	char *name;             /* Device name, e.g. /dev/bus/usb/001/002 */
	char *serial;           /* Empty when the framework would not reveal it */
	int vid;
	int pid;
	gboolean permitted;
};

/*
 * The JVM is only reachable from the library the framework loads, so that
 * side registers these calls instead of libsigrok looking for the VM itself:
 * the linker namespaces keep it out of reach from here.
 */
struct sr_android_usb_bridge {
	int (*enumerate)(struct sr_android_usb_dev **devs);
	void (*free_devices)(struct sr_android_usb_dev *devs, int count);
	int (*open)(const char *name);
	void (*close)(const char *name);
};

/* Called once by the application library before the first scan runs. */
void sr_android_usb_set_bridge(const struct sr_android_usb_bridge *bridge);

/* Returns the number of devices, or a negative value when the bridge is not
 * available at all (nothing registered, helper class missing). */
int sr_android_usb_enumerate(struct sr_android_usb_dev **devs);

void sr_android_usb_free_devices(struct sr_android_usb_dev *devs, int count);

/* Returns the fd owned by the framework, or -1 on failure. */
int sr_android_usb_open(const char *name);

void sr_android_usb_close(const char *name);

/*
 * The firmware version the fx2lafw driver read from the board at this
 * connection id ("usb/<bus>-<addr>"), as "major.minor", or NULL when the
 * driver has not opened that board yet. The front end's version dialog reads
 * it from here: on this platform libusb cannot walk the bus, so the front
 * end's own prefetch has nothing to ask.
 */
const char *sr_fx2lafw_android_firmware_version(const char *connection_id);

#ifdef __cplusplus
}
#endif

#endif /* __ANDROID__ */

#endif
