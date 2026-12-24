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

#ifndef PULSEVIEW_PV_PLATFORM_HOOKS_HPP
#define PULSEVIEW_PV_PLATFORM_HOOKS_HPP

#include <QString>

#include <cstdint>

class QDockWidget;
class QElapsedTimer;
class QEvent;
class QMainWindow;
class QMenu;
class QObject;
class QTabWidget;
class QWidget;

namespace pv {

/*
 * Where the desktop and the phone part ways.
 *
 * The window, the bar and the dialog code call these; which implementation is
 * linked decides what they do. A desktop build links pv/platform_desktop.cpp,
 * where every one of them leaves the behaviour as it was written, and a mobile
 * build links pv/android/ instead. That way the code shared by both platforms
 * carries no conditional of its own.
 */
namespace platform {

/* A dialog is about to be shown. Fits it to the screen where that matters. */
void prepare_dialog(QObject *receiver, QEvent *event);

/* True when the platform placed the panel itself, false to let the caller put
 * it on the right edge with a width of its own. */
bool panel_placement(QMainWindow *window, QDockWidget *dock);

/* A page was added or removed; the strip that switches between them may have
 * become pointless. */
void update_session_strip(QTabWidget *tabs);

/* Puts the bars where a screen of this shape wants them. */
void place_bars(QMainWindow *window);

/*
 * The application font the platform wants. Called after every theme pass,
 * which is the one moment it can be set without being reset a frame later:
 * installing a style hands the application the platform's own font.
 */
void apply_platform_font();

/* Hooks that follow the window for the rest of its life. */
void install_window_hooks(QMainWindow *window);

/* False while the window is still being built: nothing a signal asks for at
 * that point is a request from the user. */
bool panels_ready();

/* True when the layout of the last run cannot be applied to this screen. */
bool skip_layout_restore();

/* Checks that only make sense on a desktop: the memory floor and the udev
 * rules file. Both are answered with "skip" where they do not apply. */
bool skip_memory_check();
bool skip_udev_check();

/*
 * The memory the platform reports for this device, in bytes: the total and
 * what the system can still hand out. A phone answers from its activity
 * manager, the figures its own memory management goes by; a desktop has no
 * such service and answers false, and the callers read the system's own
 * figures as they always have.
 */
bool device_memory(uint64_t *total, uint64_t *available);

/*
 * Answers an event before it is delivered, for the cases where the platform
 * knows better than the widget. Returns true when the event is to be dropped:
 * a touch that dismisses an open pop-up must not also press what is under it.
 */
bool consume_event(QObject *receiver, QEvent *event);

/*
 * Opens a document that travels inside the application rather than being
 * installed beside it - the user guide, on a phone. Returns false when the
 * platform keeps its documents on disk and the caller should look there.
 */
bool open_bundled_document(const QString &name);

/*
 * A directory of Qt's own translations that the package carries, or an empty
 * string when Qt installed them where it looks for them itself.
 */
QString translations_directory();

/*
 * Whether the platform can cut a window to a shape.
 *
 * A bubble - the options of a channel, of a board - is drawn with a margin and
 * an arrow around it, and the margin is cut away with a window mask. A phone
 * window has no shape to cut, and asking for one only prints a warning; the
 * caller then paints the margin transparent instead.
 */
bool window_masks_supported();

/* Whatever lets libsigrok see the bus on this platform. */
void install_device_transport();

/*
 * Answers a press that has been held: the short buzz a phone gives when the
 * gesture it was waiting for has been recognised. A platform without one
 * leaves it silent.
 */
void haptic_tick();

/*
 * Shows what a menu holds. A desktop drops the menu below the button it
 * belongs to, however long it is; a screen that is smaller than the menu
 * needs a list that scrolls, so the platform decides how it is shown.
 *
 * closed_at, when given, is started at the moment the list goes off the
 * screen - the caller that has to tell the release of the tap that put the
 * list away from a tap on the button needs to know.
 */
void show_action_list(QWidget *anchor, QMenu *menu,
	QElapsedTimer *closed_at = nullptr);

/*
 * What the protocol decoders need before their interpreter can start: the
 * standard library, and the scripts the decoders are written in. A desktop
 * carries both beside the executable; a package that does not is unpacked
 * here. True when the decoders can be initialised.
 */
bool prepare_decoders();

/*
 * The phone's file dialogs hand out content:// URIs - a document, not a path
 * - while the libraries underneath open session files with their own file
 * calls. These carry the content between the two: the URI is asked whether
 * it is one; a local copy is made for reading; for writing an empty local
 * file is handed out whose content is copied over the document once the
 * writer has finished. A plain path goes through every one of them
 * unchanged, and on a desktop they all do nothing.
 */
/* The interface language was chosen or changed. Pieces the platform draws
 * itself - the guide of the mouse mode, in Java - follow it. */
void note_language(const QString &language);

/*
 * Bring the platform's permission prompt back for devices that are plugged
 * in but not permitted yet. A denied USB prompt is otherwise silent until
 * the application is brought to the front again or the board is replugged.
 */
void request_usb_permissions();

bool is_content_uri(const QString &path);
QString local_copy_for_reading(const QString &path);
QString local_file_for_writing(const QString &path);
bool finish_content_write(const QString &path, const QString &local);
void drop_local_file(const QString &local);

} // namespace platform
} // namespace pv

#endif
