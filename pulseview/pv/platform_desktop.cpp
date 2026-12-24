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
 * The desktop side of the platform hooks: every window, bar and dialog keeps
 * the behaviour it was written for. A mobile build links pv/android/ instead,
 * where the same entry points do what a touch screen needs.
 */

#include <QElapsedTimer>
#include <QEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QObject>
#include <QWidget>

#include "pv/toolbars/mainbar.hpp"
#include "pv/platform_hooks.hpp"

namespace pv {

namespace platform {

void prepare_dialog(QObject *, QEvent *)
{
}

bool panel_placement(QMainWindow *, QDockWidget *)
{
	return false;
}

void update_session_strip(QTabWidget *)
{
}

void apply_platform_font()
{
	/* The desktop takes its font from the system and keeps it: a style that
	 * is installed hands back the same size the application already had. */
}

void place_bars(QMainWindow *)
{
}

void install_window_hooks(QMainWindow *)
{
}

bool panels_ready()
{
	return true;
}

bool skip_layout_restore()
{
	return false;
}

bool skip_memory_check()
{
	return false;
}

bool device_memory(uint64_t *, uint64_t *)
{
	return false;
}

bool window_masks_supported()
{
	/* A way to see the drawing a phone gets without a phone. */
	if (qEnvironmentVariableIsSet("PV_NO_WINDOW_MASKS"))
		return false;

	/* Wayland windows have no shape to cut either, and asking prints the
	 * same warning as on a phone. */
	const QString platform = QGuiApplication::platformName();

	return platform != QLatin1String("wayland")
		&& !platform.startsWith(QLatin1String("wayland"));
}

bool open_bundled_document(const QString &)
{
	return false;
}

QString translations_directory()
{
	return QString();
}

void haptic_tick()
{
	/* A desktop answers a press with the thing it asked for; there is no
	 * buzz to give it. */
}

bool consume_event(QObject *, QEvent *)
{
	return false;
}

bool skip_udev_check()
{
	return false;
}

bool prepare_decoders()
{
	/* The interpreter finds its library the way the packaging put it there. */
	return true;
}

void show_action_list(QWidget *anchor, QMenu *menu, QElapsedTimer *closed_at)
{
	if (closed_at)
		closed_at->start();
	menu->exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
	if (closed_at)
		closed_at->start();
}

void install_device_transport()
{
	/* libusb finds the bus on its own here. */
}

void note_language(const QString &)
{
}

void request_usb_permissions()
{
}

bool is_content_uri(const QString &)
{
	return false;
}

QString local_copy_for_reading(const QString &path)
{
	return path;
}

QString local_file_for_writing(const QString &path)
{
	return path;
}

bool finish_content_write(const QString &, const QString &)
{
	return true;
}

void drop_local_file(const QString &)
{
}

} // namespace platform

namespace toolbars {

/* The bar was filled for this platform already; nothing to rearrange. */
void MainBar::apply_platform_layout()
{
}

} // namespace toolbars
} // namespace pv
