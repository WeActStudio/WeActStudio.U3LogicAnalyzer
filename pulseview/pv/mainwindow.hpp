/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnalyzer is based on PulseView.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
 * Copyright (C) 2026 Q2H2
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#ifndef PULSEVIEW_PV_MAINWINDOW_HPP
#define PULSEVIEW_PV_MAINWINDOW_HPP

#include <list>
#include <map>
#include <memory>
#include <vector>

#include <QMainWindow>
#include <QElapsedTimer>
#include <QSet>
#include <QShortcut>
#include <QTimer>
#include <QTabWidget>
#include <QToolButton>
#include <QString>
#include <QHash>
#include <QStringList>
#include <QCheckBox>
#include <QDialog>
#include <QLineEdit>
#include <QPointer>
#include <future>
#include "devicemanager.hpp"
#include "session.hpp"
#include "subwindows/subwindowbase.hpp"
#include "subwindows/decoder_selector/subwindow.hpp"
using std::list;
using std::map;
using std::shared_ptr;
using std::string;

struct srd_decoder;

class QEvent;
class QVBoxLayout;

namespace pv {

class DeviceManager;

namespace toolbars {
class ContextBar;
class MainBar;
}

namespace view {
class View;
class ViewBase;
}

namespace widgets {
#ifdef ENABLE_DECODE
class DecoderMenu;
#endif
}

using pv::views::ViewBase;
using pv::views::ViewType;

class MainWindow : public QMainWindow
{
	Q_OBJECT

private:
	static QString WindowTitle;

public:
	static bool checkSystemRequirements();

	/**
	 * Tell the user when a SIMD instruction set the software accelerates
	 * with is not supported here, and offer not to mention it again.
	 */
	static void checkInstructionSupport(QWidget *parent = nullptr);

	/** Offer to install the udev access rules (Linux only, no-op elsewhere). */
	static bool checkUdevRules();
	explicit MainWindow(QWidget *parent = nullptr);

	~MainWindow();

	static void show_session_error(const QString text, const QString info_text,
		QWidget *parent = nullptr);
 	
	shared_ptr<views::ViewBase> get_active_view() const;

	shared_ptr<views::ViewBase> add_view(ViewType type, Session &session);

	void remove_view(shared_ptr<ViewBase> view);

	shared_ptr<subwindows::SubWindowBase> add_subwindow(
		subwindows::SubWindowType type, Session &session);

	/**
	 * Give a side window a usable width, and put it back where it was left.
	 *
	 * Left to itself the window layout shares the space out on every show,
	 * which opened this one as wide as half of a maximised window and gave
	 * it a different width each time it was closed and opened again. The
	 * width it was last left at is kept in the settings and asked for again
	 * whenever the window comes back; the splitter next to it stays usable,
	 * since a width that is only asked for can still be dragged away from.
	 */
	void apply_sub_window_width(QDockWidget *dock);
	void save_sub_window_width(QDockWidget *dock);
	/**
	 * Start keeping the width of a side window, at the given narrowest.
	 *
	 * Both kinds of side window - the ones a session adds and the decoder
	 * views - go through this, so they behave the same way: a width of
	 * their own, kept across sessions, and a splitter that can be dragged.
	 */
	void track_sub_window_width(QDockWidget *dock, int floor);

	shared_ptr<Session> add_session();

	void remove_session(shared_ptr<Session> session);

	/**
	 * Point every session at the given device manager.
	 *
	 * A session only keeps a raw pointer to the manager, so replacing the
	 * manager has to be propagated to all of them: updating just the focused
	 * session leaves the rest holding a pointer to a deleted object.
	 */
	void update_sessions_device_manager(pv::DeviceManager *device_manager);

	/**
	 * Let every session take the instance the last scan made for the board
	 * it is on, keeping what the session holds, and say whose board is no
	 * longer on the list.
	 *
	 * A scan hands out new instances, so each board that stayed plugged in
	 * has to be taken back - by the session that is on it, and without the
	 * data going away with the instance. The session whose board is gone is
	 * returned for the detach question.
	 */
	/* Fills in every page whose board the scan did not find, and returns
	 * the first of them: the one the question about saving is asked for. */
	shared_ptr<Session> adopt_device_in_sessions(
		std::vector<shared_ptr<Session>> *lost = nullptr);

	/**
	 * Looks the device up by its identity, which is what tells two boards
	 * of the same model apart. Null when no device reports that identity.
	 */
	shared_ptr<devices::HardwareDevice> find_device_by_identity(
		const QString &identity);

	/**
	 * The same board under another port. A port is part of an identity, and
	 * a board that re-enumerates can come back on a different one - an FX2
	 * lands on another bus number, for one. The serial number survives that
	 * and is what is matched; it is not unique, so the answer is only taken
	 * when exactly one free board answers to it.
	 */
	shared_ptr<devices::HardwareDevice> find_moved_board(
		const shared_ptr<Session> &session);

	void add_session_with_file(string open_file_name, string open_file_format,
		string open_setup_file_name);

	void add_default_session();

	void save_sessions();
	void restore_sessions();
	void add_default_setting();
	/* Starts the hot-plug watcher on the page in front. It is not tied to a board
	 * page: a run that only opens files still has to notice a board later. */
	void start_hot_plug();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

	/* Called when the application language changed. */
	void changeEvent(QEvent *event) override;


private:
	void retranslate_ui();
	void setup_ui();
	void update_acq_button(Session *session);
	/* Puts the toolbar button and the controls back after a stop that was
	 * pressed between the frames of a repeat. */
	void refresh_after_repeat_stop(Session *session);

	void save_ui_settings();
	void restore_ui_settings();

	shared_ptr<Session> get_tab_session(int index) const;

	void closeEvent(QCloseEvent *event);

	virtual QMenu* createPopupMenu();

	virtual bool restoreState(const QByteArray &state, int version = 0);

	void show_session_info_with_auto_close(const QString info_text);

Q_SIGNALS:
	void show_error();
	void save_session();

public Q_SLOTS:
	void on_run_stop_clicked();
	void on_show_error(QString err);
	void show_session_info(const QString info_text);
	void show_device_detach(const shared_ptr<Session> &session);
	void on_get_repeat_acquisition(bool& is_repeat_acquisition_state);
	void on_device_attached();
	void run_device_attached();
	/* Pages whose board went while a capture keeps the pass waiting. */
	void on_devices_went_offline(const QStringList &identities);
	/* Ends the captures whose board has left, so the pass can run. */
	void on_capture_board_gone(const QStringList &identities);
	/* The body of the above, once the board had its moment to come back. */
	void apply_devices_went_offline(const QStringList &identities);
	/* A page is writing firmware: it gets the mask, and its tab cannot be
	 * closed until that is over - the worker belongs to the page. The end of
	 * it is reported by another page as often as by that one. */
	void on_device_upgrading(bool active, int percent);

private:
	/* The page that holds this board, if any: the one place a device
	 * identity is matched against the pages. */
	shared_ptr<Session> session_holding(const QString &identity) const;
	void do_device_detach_switch(const shared_ptr<Session> &session);

	/* Reads the bus again and moves the page to a board that is there. The
	 * page keeps the capture it holds - it is the board that left, not the
	 * data - and its own board is left out: it was just tried. */
	void switch_to_free_device(const shared_ptr<Session> &session);

	/*
	 * A page whose board is on its way back: it is on the bus but answers
	 * nothing yet, an FX2 being flashed again every time it is plugged. The
	 * page waits under a mask instead of being asked to give its capture up;
	 * the question comes only if the board never answers. Returns false when
	 * there is nothing to wait for and the caller has to carry on.
	 *
	 * "asked" is whether the question about the capture is already behind
	 * the page: a wait that gives up then settles it, rather than asking the
	 * same thing again.
	 */
	bool start_board_wait(const shared_ptr<Session> &session,
		bool close_on_fail, bool asked);
	void poll_board_wait();
	void give_up_board_wait(const shared_ptr<Session> &session,
		const char *reason);

	/* Whether this page is waiting for its board under the mask: the question
	 * was answered, so nothing is asked again until the wait settles it. */
	bool board_wait_active(const shared_ptr<Session> &session) const;

	/* The rest of a detach, once the scan it started has finished on its
	 * worker: hands the new list to the pages, takes the boards back and
	 * moves the session to one that is there. Runs on the GUI thread. */
	void finish_device_detach_switch(pv::DeviceManager *manager,
		const shared_ptr<Session> &session, const QString &lost_identity);

	/* Tells every bar what its device selector may offer: the capture page
	 * lists every board, a session opened for one board lists that one,
	 * and a session showing a file hides the selector outright. */
	void update_session_roles();

	/* Names the tabs, eliding what is too long for the strip. The full
	 * name is in the bubble a click on the tab opens. The capture page
	 * keeps no close button: it is the window's way back to a device. */
	void update_session_tabs();

	/* What the tab of a page says about it, one line per fact. */
	QStringList session_tab_lines(const shared_ptr<Session> &session) const;

	/* The bubble with those lines, anchored above the tab. */
	void show_session_info_popup(int index);

	void apply_session_role(const shared_ptr<Session> &session);

	/* Names a copied session after the board it came from, the decoder that
	 * was put on the trace, and the moment it was copied. */
	QString copy_session_name(const shared_ptr<Session> &session);

	/**
	 * Hands the capture of one page to a page of its own. True when there
	 * was something to hand over: the question asked when a board goes
	 * away keeps the data this way, since the page itself cannot keep it -
	 * the board it was capturing from is the one that left.
	 */
	bool copy_session_to_new_session(shared_ptr<Session> source);

	/**
	 * Writes the capture of a page into a session file and waits for it to
	 * be there. Returns false when nothing was written.
	 */
	bool store_capture_to(const shared_ptr<Session> &session,
		const QString &path);

	/* The answer to the detach question: read the device list again, move
	 * the session to what is there, and let device events through. */
	void apply_device_detach(const shared_ptr<Session> &session);

	/* Tells the user about the drivers whose scan had to be given up on,
	 * so a device that is missing from the list has a reason on screen. */
	void report_stalled_devices();

	/* Lets device events through again. A change that arrived meanwhile is
	 * run again only when replay_pending is set: the answer to the detach
	 * question has just read the whole device list, and running the pass
	 * again would put the same question to the user twice. */
	void resume_device_events(bool replay_pending = true);
	
private Q_SLOTS:
	void on_add_view(ViewType type, Session *session);

	/**
	 * Sets a dock up the way the views are: it is stacked with the ones
	 * already in the window, and can be taken out and put back with a
	 * double click on its title bar. Shared by the views and the sub
	 * windows.
	 */
	void make_dock_floatable(QDockWidget *dock);

	void on_focus_changed();
	void on_focused_session_changed(shared_ptr<Session> session);

	void on_new_session_clicked();
	void on_settings_clicked();

	void on_session_name_changed();
	void on_session_device_changed();
	void on_session_capture_state_changed(int state);
	/* One page's worst case; the pages are added up here, since they are
	 * captured at the same time and share one machine. */
	void on_memory_estimate(qint64 bytes);

	/* A width change re-filters the stored capture; these put the cover up,
	 * move it along and take it down again. */
	void on_filter_rebuild_started();
	void on_filter_rebuild_progress(int percent);
	void on_filter_rebuild_finished();

	void on_sample_rate_too_low(qulonglong configured, qulonglong reason,
		qulonglong delivered);

	void on_new_view(Session *session, int view_type);
	void on_view_close_clicked();

	void on_tab_changed(int index);
	void on_tab_close_requested(int index);
	/* Puts the capture page back at the left end after a drag. */
	void keep_capture_tab_first();
	void on_tab_double_clicked(int index);
	void on_tab_clicked(int index);
	void on_tab_rename_finished();
	/* Ends the rename, keeping the typed name only when apply is set. */
	void finish_tab_rename(bool apply);

	/* A file was chosen in a session's menu: it always gets a session of
	 * its own, the capture page never shows a file. */
	void on_open_file_requested(QString file_name);

	/* A board was asked to open in a session of its own, and the save menu
	 * asked to copy the captured trace into one. */
	void on_device_new_session_requested(QString identity);
	void on_copy_session_requested();

	void on_show_decoder_selector(Session *session);
	void on_sub_window_close_clicked();

	void on_view_colored_bg_shortcut();
	void on_view_sticky_scrolling_shortcut();
	void on_view_show_sampling_points_shortcut();
	void on_view_show_analog_minor_grid_shortcut();

	void on_close_current_tab();

	void on_repeat_acquisition_clicked();

	void on_close_decoder_dock(Session *session);

private:
	atomic<DeviceManager *> device_manager_;
	// DeviceManager *device_manager_;

	/*
	 * A reference to the one libsigrok Context of this process, the one
	 * main() created. Every sigrok::Context destructor calls sr_exit(),
	 * which tears down the global backend and frees the device instances
	 * of *all* drivers, including those created by a newer context; a
	 * second context therefore meant a second teardown on the way out.
	 * Rescans reuse this context instead of creating one of their own.
	 */
	shared_ptr<sigrok::Context> sigrok_context_;

	list< shared_ptr<Session> > sessions_;
	shared_ptr<Session> last_focused_session_;

	/* The capture page the window starts with. It is the one session that
	 * cannot be closed and never shows a file. */
	shared_ptr<Session> default_session_;

	/* Session files written to copy a capture into another session. They
	 * are deleted on exit, once nothing holds them open. */
	QStringList copy_temp_files_;

	/* The pages whose capture is being written out for a copy, with how
	 * far the write has got: the tab shows it, and a second click is
	 * ignored. */
	QHash<const Session*, int> copy_percent_;

	map< QDockWidget*, shared_ptr<views::ViewBase> > view_docks_;
	map< QDockWidget*, shared_ptr<subwindows::SubWindowBase> > sub_windows_;
	/* Views and sub windows whose title came from a translated string,
	 * remembered as the type it was derived from. */
	map< QDockWidget*, int > view_dock_types_;
	map< QDockWidget*, int > sub_window_types_;
	/* The narrowest each side window may get, which is what its content
	 * asks for. */
	map< QDockWidget*, int > sub_window_floor_;
	/* The side window whose splitter is being dragged, with the width and
	 * the pointer position the drag started at. */
	QPointer<QDockWidget> resizing_sub_window_;
	int resize_start_x_ = 0;
	int resize_start_width_ = 0;
	/* The layout of each session window as it was last known to be good,
	 * kept so a view that comes back from a float - and takes the float's
	 * geometry with it, outside the window - can be put right by handing
	 * the whole layout back to the window. */
	map< QMainWindow*, QByteArray > window_layouts_;
	map< shared_ptr<Session>, QMainWindow*> session_windows_;

	QWidget *static_tab_widget_;
	// QToolButton *new_session_button_;
	QToolButton *run_stop_button_, *settings_button_;
	QCheckBox* repeat_acquisition_button_;
	QTabWidget session_selector_;
	/* What each page said its capture would need. */
	QHash<QObject *, qint64> memory_estimates_;
	/* The editor an exported page is renamed with, and the page it is on. */
	QLineEdit *tab_rename_edit_ = nullptr;
	shared_ptr<Session> tab_rename_session_;

	QIcon icon_red_;
	QIcon icon_green_;
	QIcon icon_grey_;

	QShortcut *view_sticky_scrolling_shortcut_;
	QShortcut *view_show_sampling_points_shortcut_;
	QShortcut *view_show_analog_minor_grid_shortcut_;
	QShortcut *view_colored_bg_shortcut_;
	QShortcut *run_stop_shortcut_;
	QShortcut *close_application_shortcut_;
	QShortcut *close_current_tab_shortcut_;
	QString using_device_name;
	bool is_repeat_acq_ = false;
	/* True while the link stop warning is on screen. */
	bool link_stop_message_visible_ = false;
	/* A capture ended because its board left: the warning about the link
	 * stopping says nothing new then, the question about the page does. */
	bool link_stop_from_unplug_ = false;
	bool is_wch_device_ = false;
	bool attach_process_done = true;
	/* Set when a device change arrived while the previous one was still being
	 * handled; it is handled as soon as that pass is done. */
	bool device_event_pending_ = false;
	/*
	 * One board being plugged is reported more than once, so the pass that
	 * answers it is held back a little and the notices that arrive in the
	 * meantime join it. Without this, one plug means several rescans.
	 */
	bool device_event_queued_ = false;
	static const int DeviceEventDebounceMs = 150;
	/* How long the "device stopped sending data" warning waits for the
	 * hot-plug pass to say the board is gone: that question is the one that
	 * matters when a board was pulled mid-capture. */
	static const int LinkStopWarnDelayMs = 700;
	/* The detach question while it is on screen. Only one is ever asked: a
	 * second copy would sit exactly on top of the first, and answering one
	 * would only reveal the other. */
	QPointer<QDialog> detach_dialog_;

	/* The board the capture page is waiting to get back, by identity. */
	QString waiting_for_board_;

	/*
	 * Pages waiting for a board that is still coming up. The board is asked
	 * for its firmware version until it answers: that request is the only
	 * thing that tells a board being flashed from a board that is gone.
	 */
	struct BoardWait
	{
		shared_ptr<Session> session;
		/* "usb/4-2.2" asks the bus, "2.2" is what a bus event names. */
		QString identity;
		QString port;
		QElapsedTimer since;
		/* The page was to be closed anyway: it closes if the board never
		 * answers, instead of being asked about its capture. */
		bool close_on_fail = false;
		/* The question about the capture was answered before this wait
		 * began: giving up settles the page instead of asking it again. */
		bool asked = false;
		/* A scan that flashes the board, and the scans that take it back:
		 * one can look before the driver lists the board again. */
		bool flashed = false;
		/* When that scan ran: a board that never shows up again after it was
		 * not there to be flashed, it was pulled. */
		qint64 flashed_ms = 0;
		/* The last thing seen about the board, for one log line per change. */
		int signature = -1;
		int submits = 0;
		qint64 submitted_ms = 0;
		/* Absolute times: the clock above stops while a capture runs. */
		qint64 opened_ms = 0;
		qint64 last_seen_ms = 0;
	};
	std::vector<BoardWait> board_waits_;
	QTimer *board_wait_timer_ = nullptr;
	/* How often the board is asked, when a scan is started for it, and how
	 * long it gets before it is taken for gone. */
	static const int BoardWaitPollMs = 250;
	/* How long a blank board gets before a scan tries to flash it. */
	static const int BoardWaitFlashMs = 2500;
	/* Gone from the bus, with nothing saying it is coming back. A hand
	 * taking the plug out and putting it back needs a few seconds. */
	static const int BoardWaitGoneMs = 3000;
	/* How long a flash may take to bring the board back before the wait
	 * gives up on it. */
	static const int BoardWaitRenumMs = 4000;
	/* However badly the board behaves, the page gets its mask taken off. */
	static const int BoardWaitCapMs = 20000;
	/* A scan can still miss the board: try again, but not for ever. */
	static const int BoardWaitRetryMs = 2000;
	static const int BoardWaitRetries = 4;

	/* A pass that found a page without its board gets one more look before
	 * the board is taken for gone: a scan can miss one while the bus is
	 * being re-enumerated. */
	bool attach_retry_done_ = false;

	/* An upgrade holds its page masked until word comes that the board is
	 * back. That word crosses threads, so it is never the only way out: this
	 * takes the mask down after a while whatever happened. */
	static const int UpgradeMaskMaxMs = 120000;
	QTimer *upgrade_watchdog_ = nullptr;
};

} // namespace pv

#endif // PULSEVIEW_PV_MAINWINDOW_HPP
