/*
 * This file is part of the sigrok-androidutils project.
 *
 * Copyright (C) 2014 Marcus Comstedt <marcus@mc.pp.se>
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

package org.sigrok.androidutils;

import android.content.Context;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbManager;
import android.util.Log;
import java.util.HashMap;

public final class UsbHelper
{
	private static UsbManager manager;
	private static Context context;
	private static UsbEventMonitor eventMonitor;

	/*
	 * libusb only borrows the fd, so the connection that owns it has to stay
	 * alive for as long as the native handle uses it. Keeping it here also
	 * makes repeated opens of the same device return the same fd instead of
	 * leaking one connection per attempt.
	 */
	private static final HashMap<String,UsbDeviceConnection> connections =
		new HashMap<String,UsbDeviceConnection>();

	/*
	 * Every attach and detach the system reports moves this counter on. The
	 * native side polls it: the scan it triggers has to run on the thread
	 * that owns the device list, and a broadcast arrives on the main thread
	 * of the framework instead.
	 */
	private static volatile int hotplugGeneration = 0;

	private static final UsbEventListener hotplugListener = new UsbEventListener()
	{
		@Override
		public void onUsbDeviceAction(String name, boolean removed)
		{
			hotplugGeneration++;
			Log.i("UsbHelper", "hotplug " + (removed ? "removed " : "added ") + name);
		}
	};

	public static int hotplugGeneration()
	{
		return hotplugGeneration;
	}

	public static void setContext(Context ctx)
	{
		context = ctx;
		if (ctx == null)
			manager = null;
		else
			manager = (UsbManager) ctx.getSystemService(Context.USB_SERVICE);

		/*
		 * A board plugged in while the application runs has to appear by
		 * itself: the list is only rebuilt when something says the bus
		 * changed, and nothing did before this monitor was started.
		 */
		startEventMonitor(context, manager, hotplugListener);
	}

	private static int open(UsbManager manager, String name, int mode)
	{
		if (manager == null) {
			Log.w("UsbHelper", "no manager");
			return -1;
		}
		HashMap<String,UsbDevice> devlist = manager.getDeviceList();
		UsbDevice dev = (devlist == null ? null : devlist.get(name));
		if (dev == null)
			return -1;
		if (!manager.hasPermission(dev))
			return -1;
		synchronized (connections) {
			UsbDeviceConnection cached = connections.get(name);
			if (cached != null)
				return cached.getFileDescriptor();
			UsbDeviceConnection conn = manager.openDevice(dev);
			if (conn == null)
				return -1;
			connections.put(name, conn);
			return conn.getFileDescriptor();
		}
	}

	/*
	 * The native side enumerates through here instead of scanning /dev/bus/usb:
	 * without the permission granted by UsbManager the device nodes are not
	 * readable, and libusb refuses to initialize at all.
	 *
	 * Each row is "name vid pid permitted serial". The serial decides which
	 * board variant a device is, and Android only reveals it once the device
	 * is open, so a permitted device is opened here - the connection is cached
	 * and the same descriptor is reused when the driver asks for it.
	 */
	public static String[] deviceDetails()
	{
		try {
			UsbManager m = manager;
			if (m == null) {
				Log.w("UsbHelper", "no manager");
				return null;
			}
			HashMap<String,UsbDevice> devlist = m.getDeviceList();
			if (devlist == null)
				return null;
			String[] list = new String[devlist.size()];
			int i = 0;
			for (UsbDevice dev : devlist.values()) {
				String name = dev.getDeviceName();
				boolean permitted = m.hasPermission(dev);
				String serial = "";

				try {
					String reported = dev.getSerialNumber();
					if (reported != null)
						serial = reported;
				} catch (Exception e) {
					Log.w("UsbHelper", "no serial in the device record: " + e);
				}

				if (serial.length() == 0 && permitted) {
					int fd = open(m, name, 0);
					UsbDeviceConnection conn = null;
					synchronized (connections) {
						conn = connections.get(name);
					}
					if (fd >= 0 && conn != null) {
						try {
							String reported = conn.getSerial();
							if (reported != null)
								serial = reported;
						} catch (Exception e) {
							Log.w("UsbHelper", "no serial from the connection: " + e);
						}
					}
				}

				list[i++] = name + " " + dev.getVendorId() + " "
					+ dev.getProductId() + " " + (permitted ? 1 : 0) + " "
					+ serial.replace(' ', '_');
			}
			return list;
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
			return null;
		}
	}

	public static void closeDevice(String name)
	{
		try {
			synchronized (connections) {
				UsbDeviceConnection conn = connections.remove(name);
				if (conn != null)
					conn.close();
			}
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
		}
	}

	private static synchronized void startEventMonitor(Context context, UsbManager manager, UsbEventListener listener)
	{
		if (eventMonitor != null) {
			eventMonitor.stop();
			eventMonitor = null;
		}
		if (context == null) {
			Log.w("UsbHelper", "no context");
			return;
		}
		if (manager == null) {
			Log.w("UsbHelper", "no manager");
			return;
		}
		eventMonitor = new UsbEventMonitor(context, manager, listener);
		eventMonitor.start();
	}

	private static synchronized void stopEventMonitor(Context context)
	{
		if (eventMonitor != null) {
			eventMonitor.stop();
			eventMonitor = null;
		}
	}

	private static String[] scanDevices(UsbManager manager)
	{
		if (manager == null) {
			Log.w("UsbHelper", "no manager");
			return null;
		}
		HashMap<String,UsbDevice> devlist = manager.getDeviceList();
		if (devlist == null)
			return null;
		String[] list = devlist.keySet().toArray(new String[devlist.size()]);
		return list;
	}

	public static int open(String name, int mode)
	{
		try {
			return open(manager, name, mode);
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
			return -1;
		}
	}

	public static void startEventMonitor(UsbEventListener listener)
	{
		try {
			startEventMonitor(context, manager, listener);
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
		}
	}

	public static void stopEventMonitor()
	{
		try {
			stopEventMonitor(context);
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
		}
	}

	public static String[] scanDevices()
	{
		try {
			return scanDevices(manager);
		} catch (Exception e) {
			Log.w("UsbHelper", "caught exception " + e);
			return null;
		}
	}
}

