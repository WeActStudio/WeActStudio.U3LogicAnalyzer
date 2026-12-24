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
 * The platform hooks on Android, answering as the desktop does.
 *
 * The window keeps the layout it was written for - one bar along the top, the
 * panels on the right - and the screen is made large enough to hold it rather
 * than the layout being rebuilt for a small one. That is what the scale factor
 * in density.cpp is for, and everything that needs a real finger-sized target
 * converts back through android_metrics.hpp.
 *
 * Only the two checks that make no sense without a desktop are answered
 * differently, and only the bus needs an installer.
 */

#include <algorithm>
#include <memory>

#include <android/log.h>
#include <jni.h>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QClipboard>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QTextBrowser>
#include <QApplication>
#include <QCursor>
#include <QDesktopServices>
#include <QContextMenuEvent>
#include <QToolTip>
#include <QTouchEvent>
#include <QUrl>
#include <QTextCursor>
#include <QHeaderView>
#include <QDialog>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QEvent>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QJniObject>
#include <QMouseEvent>
#include <QPainter>
#include <QMainWindow>
#include <QPointer>
#include <QPushButton>
#include <QListWidget>
#include <QScrollBar>
#include <QMenu>
#include <QElapsedTimer>
#include <QStackedWidget>
#include <QToolBar>
#include <QScreen>
#include <QSize>
#include <QScrollArea>
#include <QSplitterHandle>
#include <QScroller>
#include <QStandardPaths>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QWindow>

#include "pv/android/android_metrics.hpp"
#include "pv/android/androidusb.hpp"
#include "pv/globalsettings.hpp"
#include "pv/platform_hooks.hpp"
#include "pv/session.hpp"
#include "pv/toolbars/mainbar.hpp"
#include "pv/views/trace/view.hpp"
#include "pv/views/trace/viewwidget.hpp"

/* Implemented in cursor_bridge.cpp, in the global namespace: the pointer
 * hands its touches over through it. */
class QMainWindow;
void pv_set_pointer_window(QMainWindow *window);

namespace pv {

namespace platform {

namespace {
/* A signal raised while the window is still being built is not a request from
 * the user; the flag rises once the event loop takes over. */
bool ui_ready = false;

/* The page the main window shows; the window it belongs to is the one that
 * already has a surface. */
QPointer<QWidget> g_page;

/* The tone the bars were last given. The palette reaches the widgets one at a
 * time, and the platform only has to be told once. */
int bars_tone = -1;

/*
 * The window draws behind the system bars, so the band they sit on carries the
 * tone of the page underneath. Light icons read on a dark page and vanish on a
 * light one, so the activity is told which one it is and draws the icons to
 * suit.
 *
 * A palette change reaches the widgets one at a time, by hand, rather than
 * through a signal on the application; the first one is taken and the rest
 * are the same answer.
 */
void send_bar_tone(bool dark)
{
	if (bars_tone == int(dark))
		return;

	bars_tone = int(dark);

	QJniObject::callStaticMethod<void>(
		"com/weactstudio/u3logicanalyzer/PulseViewActivity",
		"setThemeIsDark", "(Z)V", jboolean(dark));
}

/*
 * Opens a dialog named by the launch intent.
 *
 * A touch cannot be injected into this device - the platform refuses it
 * without INJECT_EVENTS - so the only way to look at a dialog without a
 * finger on the screen is to ask for it from the command line:
 *
 *   adb shell am start -n com.weactstudio.u3logicanalyzer/.PulseViewActivity \
 *       --es pv_dialog about
 */
void open_auto_dialog(QWidget *window)
{	const QJniObject tag = QJniObject::getStaticObjectField(
		"com/weactstudio/u3logicanalyzer/PulseViewActivity",
		"auto_dialog", "Ljava/lang/String;");

	if (!tag.isValid())
		return;

	const QString name = tag.toString();
	if (name.isEmpty())
		return;

	auto *bar = window->findChild<pv::toolbars::MainBar *>();
	if (!bar)
		return;

	const char *slot = nullptr;
	if (name == QLatin1String("about"))
		slot = "on_action_about_triggered";
	else if (name == QLatin1String("version"))
		slot = "on_action_version_info_triggered";
	else if (name == QLatin1String("shortcuts"))
		slot = "on_action_shortcuts_triggered";
	else if (name == QLatin1String("channels"))
		slot = "channels_button_ex_clicked";
	else if (name == QLatin1String("decoders"))
		slot = "on_add_decoder_clicked";
	else if (name == QLatin1String("wavefit")) {
		QMetaObject::invokeMethod(bar, "on_actionViewZoomWaveform_triggered",
			Qt::QueuedConnection);
		return;
	}
	else if (name == QLatin1String("settings")) {
		QMetaObject::invokeMethod(bar, "settings_triggered", Qt::QueuedConnection);

		/* The dialog is on the stack of the slot that opened it, so the page
		 * is chosen once it exists. */
		const int page = QJniObject::getStaticField<jint>(
			"com/weactstudio/u3logicanalyzer/PulseViewActivity",
			"auto_page");

		if (page >= 0) {
			QTimer::singleShot(900, window, [page]() {
				/* The page list belongs to a dialog that is on the stack of
				 * the slot that opened it, so it is found by what it holds
				 * rather than by its address. */
				for (QWidget *widget : QApplication::allWidgets()) {
					auto *list = qobject_cast<QListWidget *>(widget);
					if (!list || !list->isVisible() || list->count() < page + 1)
						continue;

					list->setCurrentRow(page);
					break;
				}
			});
		}

		return;
	}

	else if (name == QLatin1String("table")) {
		/*
		 * The view of decoded results, opened the way the button in the
		 * bar opens it, and a capture a moment later so that annotations
		 * arrive in it while it is on show:
		 *
		 *   adb shell am start -n com.weactstudio.u3logicanalyzer/.PulseViewActivity \
		 *       --es pv_dialog table
		 */
		QMetaObject::invokeMethod(bar, "on_actionNewView_triggered",
			Qt::DirectConnection,
			Q_ARG(QAction *, static_cast<QAction *>(nullptr)));

		QTimer::singleShot(1500, window, [window]() {
			QMetaObject::invokeMethod(window, "on_run_stop_clicked",
				Qt::QueuedConnection);
		});

		return;
	}

	if (slot)
		QMetaObject::invokeMethod(bar, slot, Qt::QueuedConnection);
}

/*
 * Holds back the first frame of a new top-level window.
 *
 * Every top-level window on this platform gets a rendering surface of its
 * own, and that surface is created after the window is shown. Showing a window
 * also asks it to paint at once - QWidgetRepaintManager::sendUpdateRequest
 * with UpdateNow - so the first flush arrives while the surface is still being
 * created. makeCurrent fails, Qt calls qFatal, and the process goes with it.
 * Qt's tracker carries this as QTBUG-146016, "QMenu actions crash in
 * QOpenGLContext::makeCurrent() on Android", open from 6.4 through 6.11.
 *
 * The stack says the abort happens inside the paint, not in the showing: the
 * window is fine, the frame is early. So that one frame is skipped and asked
 * for again once the surface has had time to exist. A dialog stays a window
 * of its own, as it is on the desktop, and only its first frame is late.
 */
void prime_window(QWidget *window)
{
	QWidget *main_window = g_page ? g_page->window() : nullptr;

	/* A window that was there first has its surface already, and a menu is
	 * not worth the wait: only a dialog is held back. */
	if (!qobject_cast<QDialog *>(window)) {
		return;
	}

	if (window == main_window || !window->isWindow())
		return;

	if (window->property("pv_primed").toBool())
		return;

	window->setProperty("pv_primed", true);

	/*
	 * The first frame of a window is drawn while its surface is still being
	 * built, and a repaint asked for before that has nothing to draw into.
	 * The frame is simply asked for again once the surface is there.
	 *
	 * It used to switch updates off for a quarter of a second instead, which
	 * also threw away every repaint in that time: a page switched by a click
	 * during it stayed blank until something forced one, and dragging a
	 * scroll bar - which paints directly - was what made it appear.
	 */
	QPointer<QWidget> guarded(window);
	QTimer::singleShot(150, window, [guarded]() {
		if (guarded)
			guarded->update();
	});
}

/*
 * Gives a scrolling area a finger.
 *
 * Qt reads a touch as a mouse: a drag over a view selects what it crosses, and
 * the only way to move the page is the bar at its side, which a thumb cannot
 * reach while holding the device. QScroller turns the drag itself into a
 * scroll, tells a tap from one, and does the same for a mouse held down, so a
 * desktop touch screen behaves the same way.
 *
 * The waveform is left out: it drags itself, and the two would fight over
 * every move.
 */
void enable_touch_scrolling(QAbstractScrollArea *area)
{
	if (!area || area->property("pv_touch_scroll").toBool())
		return;

	if (qobject_cast<pv::views::trace::View *>(area))
		return;

	/*
	 * A list, a tree and a table have a target under every point of them,
	 * and a click has to be able to land there. Their touches stay mouse
	 * events - a press and a release is a click - and the drag is taken over
	 * only once it has moved far enough to be one, by the filter that pans
	 * whatever the finger came down on.
	 */
	if (auto *view = qobject_cast<QAbstractItemView *>(area)) {
		if (view->verticalScrollMode() == QAbstractItemView::ScrollPerItem)
			view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

		return;
	}

	/*
	 * A text view is left out too. Its scroll bar counts lines rather than
	 * pixels, and a scroller moves a bar by the distance the finger has
	 * travelled: on a page of text that is a line for every pixel, which
	 * jumps to the end of the log on the first finger's width. The filter
	 * that pans the pages knows the difference and moves it a line at a
	 * time.
	 */
	if (qobject_cast<QPlainTextEdit *>(area) || qobject_cast<QTextEdit *>(area))
		return;

	/*
	 * A page that holds another page that scrolls is left out as well. A
	 * gesture reaches the widget the finger came down on and, failing
	 * there, the pages above it: a scroller on the outer page would take
	 * the drag that belongs to the text inside it, and both would move.
	 * The filter that pans the pages moves the one that was pressed.
	 */
	if (auto *scroll = qobject_cast<QScrollArea *>(area)) {
		QWidget *inside = scroll->widget();
		if (inside && !inside->findChildren<QAbstractScrollArea *>().isEmpty())
			return;
	}

	area->setProperty("pv_touch_scroll", true);

	QWidget *viewport = area->viewport();

	/*
	 * A widget that does not take touches is handed a mouse in their place,
	 * and a mouse dragged across a text area selects what it crosses. Taking
	 * the touch means the drag is a drag, and the scroller can move the page
	 * with it.
	 */
	viewport->setAttribute(Qt::WA_AcceptTouchEvents, true);

	QScroller::grabGesture(viewport, QScroller::TouchGesture);
	QScroller::grabGesture(viewport, QScroller::LeftMouseButtonGesture);

	if (QScroller *scroller = QScroller::scroller(viewport)) {
		/*
		 * A page is read from top to bottom. The horizontal position is
		 * pinned to zero rather than merely having its bar hidden, which is
		 * what a sideways drag would otherwise still move; the axis lock
		 * then keeps a slightly diagonal drag from turning into a slow
		 * crawl across as well as down.
		 *
		 * The speed and friction stay at the values the platform gives them:
		 * Qt tunes those to the screen, and a hand-tuned set reads as either
		 * too eager or too heavy.
		 */
		scroller->setSnapPositionsX(QList<qreal>() << 0.0);

		QScrollerProperties properties = scroller->scrollerProperties();
		properties.setScrollMetric(QScrollerProperties::AxisLockThreshold, 0.5);
		properties.setScrollMetric(
			QScrollerProperties::HorizontalOvershootPolicy,
			QScrollerProperties::OvershootAlwaysOff);

		/*
		 * A press is held back while the scroller works out whether the finger
		 * is going to drag; the default half second is a click that feels
		 * broken. Sent at once, a tap is a tap, and a drag takes the press
		 * back when it starts.
		 */
		properties.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0.0);

		scroller->setScrollerProperties(properties);
	}
}

/*
 * Moves a page when the finger came down on something the page holds.
 *
 * A scroller installed on a page only sees the touches that land on the page
 * itself; a press on a label, a check box or the row of a table goes to that
 * widget, and the page stays where it is. This watches every press in the
 * application, remembers which page it belongs to, and once the finger has
 * moved far enough to be a drag rather than a tap, moves the page with it and
 * keeps the release from the widget that was pressed - a drag across a button
 * must not press it as well.
 */
class PanScrollFilter : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		switch (event->type()) {
		case QEvent::TouchBegin:
			/*
			 * A finger coming down starts a gesture of its own. What an
			 * earlier press left standing - a page still held because the
			 * release it waited for went to the pop-up that press opened -
			 * is not this gesture's to carry on: the hover a touch opens
			 * with would be read as a drag away from the old press point
			 * and throw the page.
			 */
			clear();
			return false;

		case QEvent::MouseButtonPress:
			return begin(object, static_cast<QMouseEvent *>(event));

		case QEvent::MouseMove:
			return follow(object, static_cast<QMouseEvent *>(event));

		case QEvent::MouseButtonRelease:
			return finish(object);

		default:
			return false;
		}
	}

	static const int DragDistance = 12;

	/*
	 * Whether a finger is currently carrying a page.
	 *
	 * The filter takes the moves of a drag away from everything behind it,
	 * so a control that waits on a press never hears that the finger went
	 * somewhere: it has to ask instead of being told.
	 */
	bool panning() const { return panning_; }

private:
	/*
	 * The page a press belongs to. A widget inside the viewport reaches it
	 * through its parents; a scroll bar, the header of a table and the
	 * handle between two docks are dragged themselves and are left alone.
	 */
	static QAbstractScrollArea *page_for(QWidget *widget)
	{
		if (!widget || qobject_cast<QScrollBar *>(widget)
			|| qobject_cast<QHeaderView *>(widget)
			|| qobject_cast<QSplitterHandle *>(widget)
			|| qobject_cast<QAbstractSlider *>(widget))
			return nullptr;

		/*
		 * A menu is a list of entries, not a page: it does not scroll, and
		 * holding its presses back or moving them about only puts the entry
		 * the finger is on out of reach. Menus answer their own taps.
		 */
		if (qobject_cast<QMenu *>(widget->window()))
			return nullptr;

		/*
		 * The innermost page that can actually move wins. A page of a
		 * dialog often holds another page - a document that shows a
		 * version listing, a text that is short enough to fit - and that
		 * inner one has nothing to scroll: given the drag, it moves
		 * nothing and the page around it stays where it is. The drag then
		 * belongs to whatever is above, so the search carries on up.
		 */
		QAbstractScrollArea *first = nullptr;

		/*
		 * The walk ends at the window the finger is on. A list that dropped
		 * out of a combo box is a window of its own that hangs off the combo
		 * box it was opened from: its widgets' parent chain runs on into the
		 * dialog the combo sits in. Followed past the list's window it finds
		 * the dialog's scroll area behind it - and a drag on the list would
		 * scroll the dialog.
		 */
		for (QWidget *parent = widget, *const window = widget->window(); parent;
			parent = (parent == window) ? nullptr : parent->parentWidget()) {
			auto *page = qobject_cast<QAbstractScrollArea *>(parent);
			if (!page)
				continue;

			/* The trace follows the finger itself. */
			if (qobject_cast<pv::views::trace::View *>(page))
				return nullptr;

			/*
			 * A page that cannot scroll is not the page the finger meant,
			 * but it is still the one to fall back on: a page of a dialog
			 * grows with the dialog and has nothing to scroll until it is
			 * made shorter than its content, and moving its bar then moves
			 * nothing rather than moving the wrong thing.
			 */
			if (!first)
				first = page;

			QScrollBar *vbar = page->verticalScrollBar();
			QScrollBar *hbar = page->horizontalScrollBar();

			if (vbar->maximum() > vbar->minimum()
				|| hbar->maximum() > hbar->minimum())
				return page;

			/*
			 * The page that is pressed may not scroll itself - a page of a
			 * dialog is as tall as the dialog - while the one thing on it
			 * that does is the list or the document in the middle. The
			 * drag belongs to whatever scrolls.
			 *
			 * The document is asked first and the pages around it after:
			 * the area that holds a page gives that page the height it
			 * asks for, and a document that fits in what it is given has
			 * nothing to scroll - the area around it is the one that
			 * moves. Reading the document first finds the one that is
			 * longer than its room, which is the one the finger meant.
			 */
			for (QAbstractScrollArea *inner :
					page->findChildren<QAbstractScrollArea *>()) {
				if (!inner->isVisible())
					continue;

				/*
				 * A page inside this one is only what the finger meant if
				 * the finger is on it; a document in another page of the
				 * same dialog is not.
				 */
				if (!inner->isAncestorOf(widget) && inner != widget)
					continue;

				QScrollBar *bar = inner->verticalScrollBar();
				if (bar->maximum() > bar->minimum())
					return inner;
			}
		}

		return first;
	}

	/*
	 * How far the page's bar moves for one pixel of finger travel.
	 *
	 * A scroll bar counts in pixels nearly everywhere. A page of plain text
	 * counts in lines: it has no layout of its own to scroll through, only
	 * the blocks it holds, and moving it a line for every pixel turns a
	 * short drag into a jump to the end of the log.
	 */
	static double units_per_pixel(QAbstractScrollArea *page)
	{
		if (auto *plain = qobject_cast<QPlainTextEdit *>(page)) {
			const int line = plain->fontMetrics().lineSpacing();
			if (line > 0)
				return 1.0 / line;
		}

		return 1.0;
	}

	bool begin(QObject *object, QMouseEvent *event)
	{
		/* Before clear(), which forgets what was handed the click: the
		 * control it went to is what tells the echoed press apart. */
		if (synthizing_for(object))
			return false;


		/*
		 * One press reaches this filter once for every widget it bubbles
		 * through, innermost first. The first of them already found the
		 * page and remembered it; the rest start over, find nothing - the
		 * outermost widget a dialog has no page above it - and clear what
		 * the first one found, which left the drag with nothing to move.
		 *
		 * What is remembered answers only for that gesture: the widget the
		 * press went to and the widgets it bubbles through, which are its
		 * parents. A press on any other widget is a new gesture and starts
		 * over.
		 *
		 * It has to be so: a combo box opens its list from the press itself,
		 * and while the list is up that press has not seen its release yet.
		 * The press on the list - and the drag that follows it - would
		 * otherwise be taken for the old gesture and move the page behind
		 * the list, the dialog the combo box sits in, instead of the list.
		 */
		if (page_) {
			auto *widget = qobject_cast<QWidget *>(object);
			QWidget *const pressed = pressed_.data();

			if (widget && pressed
				&& (widget == pressed || widget->isAncestorOf(pressed))) {
				return false;
			}
		}

		clear();

		auto *widget = qobject_cast<QWidget *>(object);
		if (!widget)
			return false;

		if (event->button() != Qt::LeftButton)
			return false;

		if (!start(widget, event->globalPosition().toPoint(),
				event->source() == Qt::MouseEventSynthesizedByQt))
			return false;

		return deferred_;
	}

	/*
	 * Sets a gesture up on the page \a widget belongs to: which page it
	 * is, the control the finger came down on, where the finger is
	 * (global \a global) and where the page's bar stands now. \a from_touch
	 * says whether this is a finger the window has turned into a mouse.
	 * The mouse the mouse mode's pointer produces is a mouse of its own
	 * and stays where it was put; a finger lifts.
	 */
	bool start(QWidget *widget, const QPoint &global, bool from_touch)
	{
		QAbstractScrollArea *page = page_for(widget);
		if (!page)
			return false;

		/*
		 * A page that already follows the finger itself - the scroller it
		 * was given when it appeared - is not moved here as well: two of
		 * them working on one drag move it twice as far, and neither ever
		 * settles. Only the presses that land on the page's own viewport
		 * reach that scroller; one on a label inside the page is handled
		 * here.
		 */
		if (widget == page->viewport() && QScroller::hasScroller(widget))
			return false;

		page_ = page;
		pressed_ = widget;
		origin_ = global;
		from_x_ = page->horizontalScrollBar()->value();
		from_y_ = page->verticalScrollBar()->value();
		unit_ = units_per_pixel(page);
		from_touch_ = from_touch;

		/*
		 * The press is held back for a page of icons, where a drop-down
		 * would open on it, and for a list or a table, where it would mark
		 * the row under the finger and leave it marked after the page has
		 * been dragged away from it. A page of text is held back as well:
		 * the drag then does not select the line it started on, and the
		 * tap the release hands over still places the cursor.
		 */
		deferred_ = page->property("pv_bar_page").toBool()
			|| qobject_cast<QAbstractItemView *>(page) != nullptr
			|| qobject_cast<QPlainTextEdit *>(page) != nullptr
			|| qobject_cast<QTextEdit *>(page) != nullptr;

		return true;
	}

	bool follow(QObject *object, QMouseEvent *event)
	{
		if (!page_)
			return false;

		/*
		 * Only a move made with the left button held is a hand dragging the
		 * page. The pointer of the mouse mode hovers with no button at all,
		 * and the press that opened a pop-up - the list of a combo box, say -
		 * never sees its release here: the page that press named would stay
		 * held, and every hover after it would drag that page about. Such a
		 * move ends the gesture instead: there is no drag for it to belong
		 * to. A finger's moves arrive as mouse moves with the button held
		 * (that is how Qt synthesises them), so they are all still followed.
		 */
		if (!(event->buttons() & Qt::LeftButton)) {
			clear();
			return false;
		}

		/*
		 * The move may no longer be in the window the press was made in.
		 * A pop-up opened by that press - the list of a combo box, say -
		 * is a window of its own, and the finger, still on the glass,
		 * carries on in it: the moves arrive at the list now. Taken as
		 * the gesture of the press, they dragged the page the press
		 * started on - the form the combo box sits in - about behind the
		 * list.
		 *
		 * So the gesture is handed over to the window the finger is in
		 * now: it starts again there, at the point the finger has got to.
		 * What that window holds - the list - is what moves, and nothing
		 * behind it. The hand-over is never a tap on what it is handed
		 * to: the finger in the list is the one that opened it.
		 */
		auto *const receiver = qobject_cast<QWidget *>(object);
		if (receiver && pressed_
				&& receiver->window() != pressed_->window()) {
			const QPoint at = event->globalPosition().toPoint();
			QWidget *target = receiver;
			QWidget *const under = QApplication::widgetAt(at);

			if (under && under->window() == receiver->window())
				target = under;

			const bool from_touch = from_touch_;
			clear();

			if (!start(target, at, from_touch))
				return false;

			moved_ = true;
			return deferred_;
		}

		const QPoint delta = event->globalPosition().toPoint() - origin_;

		/* A finger that has moved is not a tap, even when it has not moved
		 * far enough to move the page: handing it over as a click would
		 * mark the row it stopped on. */
		if (delta.manhattanLength() > 6)
			moved_ = true;

		if (!panning_) {
			if (delta.manhattanLength() < DragDistance)
				return deferred_;

			/* Which way the finger went decides what moves, once: a page
			 * that is read downwards must not drift sideways because the
			 * hand was a little crooked. */
			axis_ = qAbs(delta.y()) >= qAbs(delta.x()) ? 1 : 0;

			/*
			 * A drag against the end of the page is still a drag. It used
			 * to be handed back to the control here, which turned it into a
			 * click on the row the finger stopped on - the highlight that
			 * stayed behind after a scroll. The bar simply does not move.
			 */
			panning_ = true;
			deferred_ = false;

			/*
			 * The press belonged to the finger, not to the control: a drag
			 * across a button must not press it. The control is also told
			 * the pointer has gone, or a list keeps the row that was under
			 * the finger high-lighted after the page has moved.
			 */
			auto pointer_gone = [](QWidget *what) {
				if (!what)
					return;

				/*
				 * A plain leave, not a hover leave: the views that track
				 * the row under the pointer let go of it on this one, and
				 * a hover event made here would carry no position for
				 * them to read.
				 */
				QEvent leave(QEvent::Leave);
				QApplication::sendEvent(what, &leave);

				what->update();
			};

			if (QWidget *held = pressed_.data()) {
				if (auto *button = qobject_cast<QAbstractButton *>(held))
					button->setDown(false);

				pointer_gone(held);
			}

			/* The page as well: the finger came down on a row of a list it
			 * no longer sits over. */
			if (QAbstractScrollArea *page = page_.data()) {
				pointer_gone(page);
				pointer_gone(page->viewport());
			}
		}

		QScrollBar *bar = axis_ ? page_->verticalScrollBar()
			: page_->horizontalScrollBar();
		const int from = axis_ ? from_y_ : from_x_;
		const int moved = axis_ ? delta.y() : delta.x();

		/* The bar may count in lines rather than in pixels. */
		bar->setValue(from - qRound(moved * unit_));

		return true;
	}

	bool finish(QObject *object)
	{
		/* The release handed over below comes back through here as well,
		 * and must reach the control instead of being taken for another
		 * gesture - which is what made a tap on a bar button recurse until
		 * the stack ran out. */
		if (synthizing_for(object))
			return false;

		const bool was_panning = panning_;
		const bool was_deferred = deferred_;
		const bool was_moved = moved_;
		const bool was_touch = from_touch_;
		QWidget *const widget = pressed_.data();
		const QPoint origin = origin_;

		/*
		 * The gesture ends here, before the click it holds is handed over.
		 *
		 * A button that opens a dialog does it from its own press handler,
		 * and exec() does not return until that dialog is closed: everything
		 * the user does in it arrives while this call is still on the stack.
		 * A press and a point left standing would be read against the
		 * gesture that opened the dialog - the first tap in it lands far
		 * from where that gesture started, so it was taken for a drag, its
		 * release was swallowed, and the button under it never heard the
		 * pair that makes a click. That is why a dialog took two taps to
		 * close.
		 */
		clear();

		if (!was_panning && was_deferred && !was_moved && widget) {
			/* A tap after all: the press the control never saw is handed
			 * over now, together with the release that followed it. */
			const QPoint local = widget->mapFromGlobal(origin);
			const QPoint global = origin;

			/* The click handler may delete the control it was given - a
			 * dialog closed from a button takes its buttons with it - and
			 * `widget` is a bare pointer once clear() has let go of it.
			 * The guard knows when the control is gone. */
			QPointer<QWidget> guard(widget);

			synthizing_widget_ = widget;
			synthizing_ = true;

			QMouseEvent press(QEvent::MouseButtonPress, local, global,
				Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &press);

			QMouseEvent release(QEvent::MouseButtonRelease, local, global,
				Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &release);

			synthizing_ = false;
			synthizing_widget_ = nullptr;

			/*
			 * The finger that made the tap has lifted, and the mouse Qt
			 * makes of it is a stand-in: the pointer it leaves resting
			 * on the control means nothing once the tap is over.
			 *
			 * Left there, a button repainted by the click itself keeps
			 * the hover look until something else happens to redraw it:
			 * the "Start" button still looking pressed after a capture
			 * had been stopped. The control is told the pointer has gone,
			 * and told to draw itself without it - a QToolButton only
			 * repaints on a leave of its own accord when it is
			 * auto-raised, and the buttons put on the bar as widgets are
			 * not.
			 */
			if (was_touch && guard) {
				if (auto *button = qobject_cast<QAbstractButton *>(guard.data())) {
					if (button->underMouse()) {
						QEvent leave(QEvent::Leave);
						QApplication::sendEvent(button, &leave);
					}
					button->update();
				}
			}
		}

		return was_panning || was_deferred;
	}

	void clear()
	{
		page_ = nullptr;
		pressed_ = nullptr;
		panning_ = false;
		deferred_ = false;
		moved_ = false;
		from_touch_ = false;
		axis_ = -1;
		unit_ = 1.0;
	}

	/*
	 * Whether this event is the click the filter handed over itself.
	 *
	 * It is the control that was handed the click, not a switch for the whole
	 * application: the hand-over runs the control's own handler, and a button
	 * on a bar opens a menu or a dialog from inside it. Everything the user
	 * does in that dialog arrives while the hand-over has not returned, so a
	 * switch held for the duration put every page behind it out of reach -
	 * the settings opened from that menu could not be dragged at all.
	 *
	 * Read off its own pointer: the gesture is cleared before the hand-over,
	 * so that a dialog opened from it does not inherit the gesture, and
	 * pressed_ is empty by then.
	 */
	bool synthizing_for(QObject *object) const
	{
		return synthizing_ && object == synthizing_widget_.data();
	}

	QPointer<QAbstractScrollArea> page_;
	QPointer<QWidget> pressed_;
	/* The control a synthesised click is being delivered to. Outlives the
	 * gesture, which is cleared before the hand-over. */
	QPointer<QWidget> synthizing_widget_;
	QPoint origin_;
	int from_x_ = 0;
	int from_y_ = 0;
	int axis_ = -1;
	/* How much of a scroll bar one pixel of finger travel covers. */
	double unit_ = 1.0;
	bool panning_ = false;
	bool deferred_ = false;
	bool moved_ = false;
	bool from_touch_ = false;
	bool synthizing_ = false;
};

/*
 * What a long press on a page of text opens, and what follows it.
 *
 * The word under the finger is selected, and the platform draws the rest of
 * it: the band, the handles at its ends, the bar that carries copy and select
 * all. The press has to be turned into a selection here - the page takes the
 * touch so that a drag scrolls rather than selects, and a platform that never
 * sees a press never selects on it - but everything after that is its own.
 */
class TextSelection : public QObject
{
public:
	static TextSelection &instance()
	{
		static TextSelection selection;
		return selection;
	}

	/*
	 * The page a press belongs to, if it is one that is read rather than
	 * written in. A page of links is left out: its lines are read where
	 * they stand, and a finger that lands on one is usually on its way to
	 * somewhere else.
	 */
	static QWidget *page_of(QWidget *widget)
	{
		for (QWidget *w = widget; w; w = w->parentWidget()) {
			if (qobject_cast<QTextBrowser *>(w))
				return nullptr;

			if (auto *plain = qobject_cast<QPlainTextEdit *>(w))
				return plain->isReadOnly() ? w : nullptr;

			if (auto *edit = qobject_cast<QTextEdit *>(w))
				return edit->isReadOnly() ? w : nullptr;

			if (w->isWindow())
				break;
		}

		return nullptr;
	}

	static QWidget *viewport_of(QWidget *view)
	{
		if (auto *area = qobject_cast<QAbstractScrollArea *>(view))
			return area->viewport();

		return nullptr;
	}

	bool select_word(QWidget *view, const QPoint &global)
	{
		QWidget *viewport = viewport_of(view);
		if (!viewport)
			return false;

		QTextCursor cursor = cursor_at(view,
			viewport->mapFromGlobal(global));
		if (cursor.isNull())
			return false;

		cursor.select(QTextCursor::WordUnderCursor);

		view_ = view;
		sel_start_ = cursor.selectionStart();
		sel_end_ = cursor.selectionEnd();
		set_cursor(view, cursor);

		haptic_tick();

		/*
		 * The bar over the words is the platform's own, made from the
		 * selection just set: it carries Copy and Select All already. A menu
		 * of our own on top of it was a second copy of the same two entries,
		 * and the first press anywhere went to closing it instead of to the
		 * page - a selection took two presses to put away.
		 */
		return true;
	}

	/* A finger that selected a word and has not been lifted carries the far
	 * end of the selection with it: the platform's handles are drawn but do
	 * not answer on this page, and the press that made the selection is the
	 * one gesture that can take more than the word it landed on. */
	void extend_to(QWidget *view, const QPoint &position)
	{
		QWidget *current = view_.data();
		if (!current || current != view || sel_start_ < 0)
			return;

		const QTextCursor at = cursor_at(current, position);
		if (at.isNull())
			return;

		const int fixed = at.position() < sel_start_ ? sel_end_ : sel_start_;

		QTextCursor cursor = text_cursor(current);
		cursor.setPosition(fixed, QTextCursor::MoveAnchor);
		cursor.setPosition(at.position(), QTextCursor::KeepAnchor);
		set_cursor(current, cursor);
	}

	/* A tap on the page, or a press somewhere else: the selection is done
	 * with. */
	void forget()
	{
		if (QWidget *view = view_.data()) {
			QTextCursor cursor = text_cursor(view);
			if (cursor.hasSelection()) {
				cursor.clearSelection();
				set_cursor(view, cursor);
			}
		}

		view_ = nullptr;
		sel_start_ = -1;
		sel_end_ = -1;
	}

	/* Whether a press at this point of the page's viewport lands within the
	 * passage that is selected.
	 *
	 * A press beside the passage is the gesture that dismisses it; one that
	 * lands inside is a press on the selection itself - a finger steadying
	 * the page, or reaching for what it holds - and taking the selection
	 * away then is not what was asked for.
	 *
	 * The band the words occupy, not the position a press resolves to: a
	 * press on the empty right of the last line resolves to that line's end,
	 * which is where the selection ends as well, so every press beside the
	 * last word would have read as a press on it.
	 */
	bool holds(QWidget *view, const QPoint &press) const
	{
		if (!view || sel_start_ < 0)
			return false;

		QTextCursor first = text_cursor(view);
		QTextCursor last = text_cursor(view);
		if (first.isNull() || last.isNull())
			return false;

		first.setPosition(sel_start_);
		last.setPosition(sel_end_);

		QRect head;
		QRect tail;
		if (auto *plain = qobject_cast<QPlainTextEdit *>(view)) {
			head = plain->cursorRect(first);
			tail = plain->cursorRect(last);
		} else if (auto *edit = qobject_cast<QTextEdit *>(view)) {
			head = edit->cursorRect(first);
			tail = edit->cursorRect(last);
		} else {
			return false;
		}

		/* What is selected is a word, so both ends are on one line. */
		return head.united(tail).contains(press);
	}

private:
	static QTextCursor cursor_at(QWidget *view, const QPoint &position)
	{
		if (auto *plain = qobject_cast<QPlainTextEdit *>(view))
			return plain->cursorForPosition(position);

		if (auto *edit = qobject_cast<QTextEdit *>(view))
			return edit->cursorForPosition(position);

		return QTextCursor();
	}

	static QTextCursor text_cursor(QWidget *view)
	{
		if (auto *plain = qobject_cast<QPlainTextEdit *>(view))
			return plain->textCursor();

		if (auto *edit = qobject_cast<QTextEdit *>(view))
			return edit->textCursor();

		return QTextCursor();
	}

	static void set_cursor(QWidget *view, const QTextCursor &cursor)
	{
		if (auto *plain = qobject_cast<QPlainTextEdit *>(view))
			plain->setTextCursor(cursor);
		else if (auto *edit = qobject_cast<QTextEdit *>(view))
			edit->setTextCursor(cursor);
	}

	QPointer<QWidget> view_;
	/* Where the passage under the selection starts and ends, in the page's
	 * own positions. A press outside it is a press beside the selection. */
	int sel_start_ = -1;
	int sel_end_ = -1;
};

/*
 * A finger on a page of text.
 *
 * The page is read, and the gesture is a scroll far more often than it is a
 * selection: a drag moves the text under the finger, a press that stays put
 * selects the word under it, and a drag that begins on one of the marks
 * carries the selection on. The touch is answered here rather than left to the
 * text control, which would take the drag for a selection of everything it
 * crossed - and rather than left to the synthesised mouse, which never arrives
 * once the page has agreed to take the touch.
 */
class TextPageTouch : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		auto *viewport = qobject_cast<QWidget *>(object);
		if (!viewport)
			return false;

		QWidget *view = page_of(viewport);
		if (!view)
			return false;

		switch (event->type()) {
		case QEvent::TouchBegin:
			return begin(view, viewport, event);

		case QEvent::TouchUpdate:
			return follow(view, event);

		case QEvent::TouchEnd:
		case QEvent::TouchCancel:
			return end(event);

		default:
			return false;
		}
	}

private:
	static QWidget *page_of(QWidget *viewport)
	{
		QWidget *parent = viewport->parentWidget();
		if (!parent)
			return nullptr;

		return TextSelection::page_of(parent) == parent ? parent : nullptr;
	}

	static QPoint point_of(QEvent *event)
	{
		auto *touch = static_cast<QTouchEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		const QList<QTouchEvent::TouchPoint> points = touch->points();
		if (points.isEmpty())
			return QPoint();
		return points.first().position().toPoint();
#else
		const QList<QTouchEvent::TouchPoint> points = touch->touchPoints();
		if (points.isEmpty())
			return QPoint();
		return points.first().pos().toPoint();
#endif
	}

	bool begin(QWidget *view, QWidget *viewport, QEvent *event)
	{
		const QPoint at = point_of(event);

		/*
		 * A press beside the selected passage is a press elsewhere: the
		 * selection is done with. One that lands on the passage itself is
		 * not - a finger steadying the page, or reaching along the words it
		 * holds, would otherwise lose them before it could move.
		 *
		 * A press held in place selects the word under it a moment later,
		 * so a word pressed without a selection standing is lost to no one.
		 */
		if (!TextSelection::instance().holds(view, at))
			TextSelection::instance().forget();

		tracking_ = true;
		panning_ = false;
		chosen_ = false;
		held_ = view;
		origin_ = at;

		if (auto *area = qobject_cast<QAbstractScrollArea *>(view)) {
			from_x_ = area->horizontalScrollBar()->value();
			from_y_ = area->verticalScrollBar()->value();
		}

		/*
		 * A press that stays put selects the word under it.
		 *
		 * The platform's own long press would do it, with its handles and
		 * its bar - except that it does not: what the app is given is a
		 * touch, taken here so that a drag moves the text rather than
		 * selecting everything it crossed, and a touch the platform never
		 * sees a press in is never a press it selects on. Nothing came of
		 * waiting for it, so the wait is made here and the word is taken
		 * by this page.
		 *
		 * A press that goes somewhere first is a scroll and the wait is
		 * dropped; so is one that ends before the wait is over.
		 */
		const int token = ++token_;
		const QPoint global = viewport->mapToGlobal(at);

		QTimer::singleShot(HoldMs, this, [this, token, view, global]() {
			if (token != token_ || panning_ || !tracking_)
				return;

			/* The press turned into a selection: the page is dragged no
			 * further by the finger that made it. */
			chosen_ = TextSelection::instance().select_word(view, global);
		});

		return true;
	}

	bool follow(QWidget *view, QEvent *event)
	{
		if (!tracking_)
			return false;

		const QPoint at = point_of(event);

		/* The word has been taken already; what is left of the gesture is
		 * how far along the words the selection should run. */
		if (chosen_) {
			TextSelection::instance().extend_to(view, at);
			return true;
		}

		const QPoint delta = at - origin_;

		/* A finger that has moved is not a press, even before it has moved
		 * far enough to move the page. */
		if (delta.manhattanLength() > 6)
			token_++;

		if (!panning_ && delta.manhattanLength() < PanScrollFilter::DragDistance)
			return true;

		panning_ = true;

		auto *area = qobject_cast<QAbstractScrollArea *>(view);
		if (!area)
			return true;

		const bool down = qAbs(delta.y()) >= qAbs(delta.x());

		/*
		 * A page of plain text counts in lines rather than in pixels: a
		 * bar moved by the distance the finger travelled moves a line for
		 * every pixel, and the log is at its end before the hand has
		 * moved across it.
		 */
		if (down) {
			int step = delta.y();

			if (auto *plain = qobject_cast<QPlainTextEdit *>(view)) {
				const int line = plain->fontMetrics().lineSpacing();
				if (line > 0)
					step = delta.y() / line;
			}

			area->verticalScrollBar()->setValue(from_y_ - step);
		} else if (area->horizontalScrollBar()->maximum() > 0) {
			area->horizontalScrollBar()->setValue(from_x_ - delta.x());
		}

		return true;
	}

	bool end(QEvent *event)
	{
		if (!tracking_)
			return false;

		tracking_ = false;
		token_++;

		const bool was_panning = panning_;
		const bool was_chosen = chosen_;

		panning_ = false;
		chosen_ = false;

		/* A press beside the passage takes it away, and taking the finger
		 * off changed nothing: lifting is how a press ends, not a press of
		 * its own, and a finger that never left the selection did not point
		 * anywhere else with it.
		 *
		 * The press that made the selection is not one of them either - the
		 * finger is still down when it is made. */
		QWidget *const page = held_.data();
		const bool beside = !was_panning && !was_chosen
			&& event->type() == QEvent::TouchEnd
			&& !TextSelection::instance().holds(page, origin_);

		if (beside) {
			TextSelection::instance().forget();

			/* The selection the platform made is let go as well: its
			 * handles and its bar stay over the page until the text
			 * control is told that nothing is selected any more. */
			if (page) {
				QTextCursor cursor;
				if (auto *plain = qobject_cast<QPlainTextEdit *>(page))
					cursor = plain->textCursor();
				else if (auto *edit = qobject_cast<QTextEdit *>(page))
					cursor = edit->textCursor();

				if (cursor.hasSelection()) {
					cursor.clearSelection();

					if (auto *plain = qobject_cast<QPlainTextEdit *>(page))
						plain->setTextCursor(cursor);
					else if (auto *edit = qobject_cast<QTextEdit *>(page))
						edit->setTextCursor(cursor);
				}
			}
		}

		return true;
	}

	enum { HoldMs = 700 };

	QPointer<QWidget> held_;
	QPoint origin_;
	int from_x_ = 0;
	int from_y_ = 0;
	int token_ = 0;
	bool tracking_ = false;
	bool panning_ = false;
	bool chosen_ = false;
};

/* Installed on every page of text that is opened, once. */
TextPageTouch text_page_touch;

void attach_text_page(QWidget *view)
{
	if (!view || view->property("pv_text_attached").toBool())
		return;

	QWidget *viewport = TextSelection::viewport_of(view);
	if (!viewport)
		return;

	view->setProperty("pv_text_attached", true);

	/*
	 * The page takes the touch itself. A widget that does not take it is
	 * handed a mouse in its place, and the text control takes that mouse
	 * for a selection of everything the drag crossed.
	 */
	viewport->setAttribute(Qt::WA_AcceptTouchEvents, true);
	viewport->installEventFilter(&text_page_touch);
}

/*
 * A tooltip on a screen with no pointer.
 *
 * A tooltip waits for the pointer to rest on a control, and a touch screen has
 * no pointer to rest: everything the bar and the pages explain about
 * themselves stays out of reach. A press that stays where it landed for half a
 * second asks for the same hint, which is shown beside the finger and taken
 * away on its own.
 *
 * A page of text is not answered here: its press is a selection, and it is
 * made by the page itself.
 */
class TouchHintFilter : public QObject
{
public:
	/* The filter that moves a page; asked whether one is being carried,
	 * because it swallows the moves that would have said so. */
	void watch(const PanScrollFilter *pan) { pan_ = pan; }

	bool eventFilter(QObject *object, QEvent *event) override
	{
		/*
		 * When a pop-up last handled an event; see begin(). A running
		 * clock and not a wall-clock time: the guard stands for "a
		 * moment ago", and the system clock being set must neither
		 * stretch it nor cut it short.
		 */
		if (QApplication::activePopupWidget())
			menu_event_.start();

		/*
		 * The end of a gesture may arrive as a touch or as the mouse the
		 * window makes of one, and either way it ends the wait. It may be
		 * handed to the window rather than to the control, so it is
		 * answered before anything is asked of the receiver.
		 */
		switch (event->type()) {
		/*
		 * A tooltip of Qt's own waits for a pointer to rest on a control.
		 * A finger that has just swiped a bar leaves the pointer where it
		 * came to rest, and the hint then comes down on a button that was
		 * only passed over. There is no pointer here to rest: the hint is
		 * asked for by holding a finger on something, below.
		 */
		case QEvent::ToolTip:
			return true;

		/*
		 * A gesture that is being carried is a swipe, and the hint is not
		 * due for it.
		 *
		 * The move that would say so does not always arrive: a page with a
		 * scroller of its own never turns its touches into a mouse, so the
		 * drag is seen as TouchUpdate and nothing else. The wait would then
		 * run out while the finger is still on the glass, and the hint
		 * would come down in the middle of the swipe.
		 */
		case QEvent::TouchUpdate:
			if (target_ && moved_away(*static_cast<QTouchEvent *>(event)))
				cancel();
			return false;

		case QEvent::MouseButtonRelease:
		case QEvent::TouchEnd:
		case QEvent::TouchCancel:
			cancel();
			return false;
		default:
			break;
		}

		auto *widget = qobject_cast<QWidget *>(object);
		if (!widget)
			return false;

		switch (event->type()) {
		case QEvent::MouseButtonPress:
			return begin(widget, static_cast<QMouseEvent *>(event));

		case QEvent::MouseMove:
			if (target_ && (static_cast<QMouseEvent *>(event)
					->globalPosition().toPoint() - press_).manhattanLength()
					> PanScrollFilter::DragDistance)
				cancel();
			return false;

		default:
			return false;
		}
	}

private:
	bool begin(QWidget *widget, QMouseEvent *event)
	{
		cancel();

		if (event->button() != Qt::LeftButton)
			return false;

		/*
		 * A press anywhere that is not the page a selection was made on
		 * is a press beside that selection: it is done with. This is the
		 * one filter every press goes through, and the page itself only
		 * hears about the presses that land on it.
		 */
		if (!TextSelection::page_of(widget))
			TextSelection::instance().forget();

		/* The trace uses the same gesture for the menu a right click
		 * opens; a hint over it would only get in the way. */
		if (qobject_cast<pv::views::trace::ViewWidget *>(widget))
			return false;

		/* A page of text answers a long press by selecting the word under
		 * it: a hint beside that would only be in the way. */
		if (TextSelection::page_of(widget))
			return false;

		/* A page that follows the finger through a scroller is dragged far
		 * more often than it is pressed, and the press that starts the drag
		 * would bring the hint up while the page is still moving. */
		for (QWidget *w = widget; w; w = w->parentWidget()) {
			if (auto *area = qobject_cast<QAbstractScrollArea *>(w)) {
				if (QScroller::hasScroller(area->viewport()))
					return false;
				break;
			}
		}

		/* A menu that is up is what is being looked at. */
		if (QWidget *popup = QApplication::activePopupWidget();
			popup && popup->isVisible())
			return false;

		/*
		 * A press that comes right after a pop-up has closed is left over
		 * from the touch that closed it: the release that picked the entry
		 * is handed to the window under the finger again as a press of its
		 * own, and no release follows it. That is not a finger resting on
		 * the control - the hint it would bring down, the name of the
		 * toolbar button whose list was just used, comes down on top of
		 * what the entry opened and stays there.
		 */
		if (menu_event_.isValid() && menu_event_.elapsed() < 600)
			return false;

		const QString hint = hint_for(widget);
		if (hint.isEmpty())
			return false;

		const int token = ++token_;

		target_ = widget;
		hint_ = hint;
		press_ = event->globalPosition().toPoint();

		const QPoint at = press_;
		QPointer<QWidget> held(widget);

		QTimer::singleShot(550, this, [this, token, at, hint]() {
			if (token != token_)
				return;

			/* The finger went somewhere and took the page with it. The
			 * wait is meant for a finger that stays put. */
			if (pan_ && pan_->panning())
				return;

			/* A menu that came down under the finger - the one the press
			 * opened - is what is being read now. */
			if (QWidget *popup = QApplication::activePopupWidget();
				popup && popup->isVisible())
				return;

			QToolTip::showText(at, hint);
		});

		return false;
	}

	/*
	 * What a control explains about itself.
	 *
	 * A button of the bar carries its text and its hint on the action it
	 * stands for, not on itself: read from the widget alone, every one of
	 * them is silent, and a finger that rests on the bar learns nothing.
	 */
	static QString hint_for(QWidget *widget)
	{
		if (!widget->toolTip().isEmpty())
			return widget->toolTip();

		if (auto *button = qobject_cast<QToolButton *>(widget)) {
			const QAction *action = button->defaultAction();
			if (!action)
				return QString();

			if (!action->toolTip().isEmpty())
				return action->toolTip();

			return action->text().remove(QLatin1Char('&'));
		}

		return QString();
	}

	/*
	 * Whether the finger has left the control it came down on.
	 *
	 * A touch reports its points in the coordinates of the widget that
	 * receives it, and the press was recorded in screen coordinates; the
	 * two are brought together here so that the distance means the same
	 * thing for either kind of event.
	 */
	bool moved_away(const QTouchEvent &event) const
	{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		const QList<QTouchEvent::TouchPoint> points = event.points();
		const QPointF at = points.isEmpty() ? QPointF()
			: points.first().globalPosition();
#else
		const QList<QTouchEvent::TouchPoint> points = event.touchPoints();
		const QPointF at = points.isEmpty() ? QPointF()
			: points.first().screenPos();
#endif
		if (points.isEmpty())
			return true;

		return (at.toPoint() - press_).manhattanLength()
			> PanScrollFilter::DragDistance;
	}

	void cancel()
	{
		token_++;
		target_ = nullptr;
		hint_.clear();
	}

	QPointer<QWidget> target_;
	QPoint press_;
	QString hint_;
	int token_ = 0;
	/* Started when a pop-up last handled an event; see begin(). */
	QElapsedTimer menu_event_;
	const PanScrollFilter *pan_ = nullptr;
};

/*
 * A page of text is read, not edited.
 *
 * A label and a page of credits are selectable by default - a drag across one
 * of them selects the passage it crossed, and a passage of text is exactly
 * what the platform floats its copy bar over. Neither is a field a value is
 * typed into, and a finger that lands on one is usually on its way somewhere
 * else. The fields that do take typing keep their selection.
 */
/*
 * A number field holds something that is typed rather than copied, and the
 * platform answers a selection in one by drawing its handles where the arrows
 * beside the field are: tapping them put a pair of marks on a control that has
 * no words to carry. These hints are read by the Android input context before
 * it draws anything, so nothing is drawn at all.
 */
static void no_text_handles(QLineEdit *edit)
{
	if (!edit)
		return;

	edit->setInputMethodHints(edit->inputMethodHints()
		| Qt::ImhNoTextHandles | Qt::ImhNoEditMenu);
}

class TextPageFilter : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		/*
		 * A spin box selects its number when it takes the focus, and the
		 * band stays painted over a field whose number is not something to
		 * copy. The focus stays; the selection does not. It is answered
		 * here rather than where the dialogs are dressed because the same
		 * fields sit in popups, which are not dialogs.
		 */
		if (event->type() == QEvent::FocusIn) {
			if (auto *edit = qobject_cast<QLineEdit *>(object)) {
				QWidget *owner = edit->parentWidget();

				if (qobject_cast<QAbstractSpinBox *>(owner)
					|| qobject_cast<QComboBox *>(owner)) {
					edit->setContextMenuPolicy(Qt::NoContextMenu);
					no_text_handles(edit);
					QTimer::singleShot(0, edit,
						[edit]() { edit->deselect(); });
				}
			}

			return false;
		}

		if (event->type() != QEvent::Show && event->type() != QEvent::Polish)
			return false;

		if (auto *browser = qobject_cast<QTextBrowser *>(object)) {
			if (browser->textInteractionFlags() != Qt::NoTextInteraction)
				browser->setTextInteractionFlags(Qt::NoTextInteraction);
			return false;
		}

		if (auto *label = qobject_cast<QLabel *>(object)) {
			const Qt::TextInteractionFlags flags = label->textInteractionFlags();
			const Qt::TextInteractionFlags selectable =
				Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard;

			if (flags & selectable)
				label->setTextInteractionFlags(
					(flags & ~selectable) | Qt::LinksAccessibleByMouse);
			return false;
		}

		if (auto *spin = qobject_cast<QAbstractSpinBox *>(object))
			no_text_handles(spin->findChild<QLineEdit *>());
		else if (auto *combo = qobject_cast<QComboBox *>(object))
			no_text_handles(combo->lineEdit());

		/*
		 * A page of a log keeps its selection: the marks at the ends of one
		 * are what it is carried on by, and a page that shows what happened
		 * is exactly what someone wants to quote from.
		 *
		 * The page answers its own gestures - a drag moves the text, a
		 * press that stays put selects the word under it - so it takes the
		 * touch before the text control can turn a drag into a selection of
		 * everything it crossed.
		 */
		/*
		 * A list that drops out of a combo box is a list on a phone too:
		 * it is swiped far more often than it is tapped, and the row under
		 * the pointer a finger leaves behind stays lit after the list has
		 * been swiped away from it. It gets the same treatment as the
		 * lists in the menus: no pointer mark of its own.
		 */
		if (auto *view = qobject_cast<QAbstractItemView *>(object)) {
			QWidget *holder = view->window();
			const bool popup = holder && holder != view
				&& holder->windowFlags().testFlag(Qt::Popup);

			if (popup && !view->property("pv_popup_hover").toBool()) {
				view->setProperty("pv_popup_hover", true);
				view->setMouseTracking(false);
				view->setAttribute(Qt::WA_Hover, false);
				view->viewport()->setAttribute(Qt::WA_Hover, false);

				QObject::connect(view->verticalScrollBar(),
					&QScrollBar::valueChanged, view, [view]() {
						QEvent leave(QEvent::Leave);
						QApplication::sendEvent(view->viewport(), &leave);
						view->viewport()->setAttribute(
							Qt::WA_UnderMouse, false);
						view->viewport()->update();
					});
			}

			return false;
		}

		if (auto *plain = qobject_cast<QPlainTextEdit *>(object)) {
			if (plain->isReadOnly())
				attach_text_page(plain);
			return false;
		}

		if (auto *edit = qobject_cast<QTextEdit *>(object)) {
			if (edit->isReadOnly())
				attach_text_page(edit);
			return false;
		}

		return false;
	}
};

/*
 * Fills the window of a dialog.
 *
 * The dialog is a view inside the activity rather than a window of the
 * system, and no frame of a window manager stands behind it: whatever its
 * widgets leave uncovered - the band above the pages, the margin around
 * them - shows the waveform that is still drawn underneath. The colour a
 * desktop would put there is painted first, before anything else in the
 * dialog is drawn.
 */
class DialogBackground : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() != QEvent::Paint)
			return false;

		auto *widget = qobject_cast<QWidget *>(object);
		if (!widget)
			return false;

		QColor background = widget->palette().color(QPalette::Window);
		background.setAlpha(255);

		QPainter painter(widget);
		painter.fillRect(widget->rect(), background);

		/*
		 * A desktop puts a frame around a dialog because the window manager
		 * draws one. Here the dialog is a view inside the activity and
		 * nothing is behind it, so the edge it would have had is drawn by
		 * the dialog itself: one pixel, lighter than the page on a dark
		 * theme and darker on a light one.
		 */
		QColor edge = background.lightness() < 128
			? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 40);
		painter.setPen(QPen(edge, 1));
		painter.setBrush(Qt::NoBrush);
		painter.drawRect(widget->rect().adjusted(0, 0, -1, -1));

		return false;
	}
};

/*
 * Everything that decides how much room a dialog asks for.
 *
 * It has to happen before the dialog is laid out for the first time. Given a
 * font and margins once it is already on screen, a dialog keeps painting the
 * geometry it was measured with while the clicks land in the one it was
 * given, and only a relayout - dragging a scroll bar, say - puts the two back
 * together. That is a dialog whose buttons look placed but take no press.
 */
/*
 * Puts the name of a dialog in the band the dialog keeps for it.
 *
 * Some dialogs end up with a strip of their own along the top - the room a
 * window gives its frame - and the page starts below it. The name written into
 * the page leaves that strip empty above the first line, which reads as a part
 * that was cut off; written into the strip, the dialog looks like what it is.
 */
void settle_title(QDialog *dialog)
{
	auto *title = dialog->findChild<QLabel *>(
		QStringLiteral("pv_dialog_title"));
	if (!title)
		return;

	const int band = dialog->contentsRect().top();
	if (band < android::dp(20)) {
		if (title->property("pv_title_band").toBool()) {
			title->setGeometry(0, 0, dialog->width(), 0);
			title->hide();
		}
		return;
	}

	if (!title->property("pv_title_band").toBool()) {
		if (auto *layout = qobject_cast<QBoxLayout *>(dialog->layout())) {
			layout->removeWidget(title);

			title->setContentsMargins(android::dp(9), 0, android::dp(9), 0);
			title->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
			title->setAttribute(Qt::WA_TransparentForMouseEvents);
			title->setProperty("pv_title_band", true);

			layout->invalidate();
			layout->activate();
		}
	}

	title->setGeometry(0, 0, dialog->width(), band);
	title->show();
	title->raise();
}

void dress_dialog(QDialog *dialog)
{
	if (dialog->property("pv_dressed").toBool())
		return;

	dialog->setProperty("pv_dressed", true);

	/* Nothing behind the window paints the surface it is given, so the
	 * dialog is filled with the colour a desktop would put there. */
	static DialogBackground background;
	dialog->installEventFilter(&background);

	/*
	 * A window keeps its content out of the display's cutout and its
	 * gesture areas, and every window is given that room as a margin around
	 * its contents. A dialog is placed in the middle of the screen, where
	 * there is no cutout to keep out of, but the margin is taken off the
	 * room the page is laid out in all the same: the page then asks for the
	 * width it wants, the window is that width, and what is left for the
	 * page is the width minus the margins - the right edge of the page is
	 * cut off, and a band of nothing sits beside it.
	 */
	dialog->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);

	/*
	 * The screen is scaled down before Qt sees it, and every point of text
	 * with it. A dialog is read rather than operated, and at a third of a
	 * finger's width the words stop being legible; the font is given back
	 * the difference here.
	 */
	/*
	 * The desktop sets its pages in nine point, and the page is laid out for
	 * exactly that: a label a third wider than it was written for takes the
	 * room the controls needed, and the columns come out wrong. The style
	 * puts the platform's own size back whenever it is applied, so it is put
	 * right here, on the dialog, after the style has had its turn.
	 */
	QFont dialog_font = dialog->font();
	dialog_font.setPointSize(15);
	dialog->setFont(dialog_font);

	/*
	 * A form keeps the layout the desktop gives it: a label on the left, its
	 * field filling the rest. The style writes its own defaults into the form
	 * when it is applied, which happens after the page was built, so the
	 * fields are told to grow once more here, and a row is allowed to fold
	 * rather than run past the right edge of a narrow dialog.
	 */
	for (QFormLayout *form : dialog->findChildren<QFormLayout *>()) {
		form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
		form->setRowWrapPolicy(QFormLayout::WrapLongRows);
	}

	/*
	 * A group holds a page of rows and takes the width of that page. Left to
	 * its own size hint it wraps the widest row and the rest of the page is
	 * empty beside it - the two pages of a dialog then come out at different
	 * widths, which reads as one of them being broken.
	 */
	for (QGroupBox *group : dialog->findChildren<QGroupBox *>())
		group->setSizePolicy(QSizePolicy::Expanding,
			group->sizePolicy().verticalPolicy());

	/*
	 * A view inside the dialog - the file chooser above all - measures itself
	 * from its contents, and growing it from the outside leaves the raster
	 * engine with nothing to composite. Its own layout already answers the
	 * screen, so its pictures are left alone.
	 */
	const bool has_view = !dialog->findChildren<QAbstractItemView *>().isEmpty();

	/*
	 * The words are what decides how wide a page has to be. A label that
	 * runs on one line is a line the page cannot fold, and the controls
	 * beside it are pushed past the right edge. Given a fold, the row fits
	 * whatever width it is handed.
	 */
	const QList<QLabel *> labels = dialog->findChildren<QLabel *>();
	for (QLabel *label : labels) {
		const QPixmap pixmap = label->pixmap();
		if (!pixmap.isNull()) {
			if (has_view)
				continue;

			/* An emblem drawn at its own size covers half of a phone screen
			 * and leaves no room for the words beside it. */
			label->setPixmap(pixmap.scaled(android::dp(64),
				android::dp(64), Qt::KeepAspectRatio,
				Qt::SmoothTransformation));
			label->setFixedSize(label->pixmap().size());
			continue;
		}

		if (label->text().isEmpty())
			continue;

		if (!has_view) {
			/*
			 * A message carries a style sheet of its own, which the dialog's
			 * font cannot reach, and that style sheet is set after the text:
			 * the document stays measured for the size it had before, and
			 * the part that no longer fits is cut off. Both go together -
			 * the sheet is cleared so the dialog's font applies, and the
			 * text is set again so it is measured for that font.
			 */
			label->setStyleSheet(QString());
			label->setFont(dialog->font());
			label->setText(label->text());
		}

		/* Rich text brings its own line breaks, and wrapping it takes the
		 * paragraphs away. A table is the exception: it measures itself from
		 * its widest row and never folds. A plain label in a form is given
		 * its whole line instead: a fold there breaks the words in half
		 * while the row next to them is empty. */
		if (label->text().contains(QLatin1String("<table")))
			label->setWordWrap(true);
		else if (!label->text().contains(QLatin1Char('<')))
			label->setWordWrap(!has_view);
	}

	/*
	 * The name of the dialog is written on the frame of the window, and a
	 * window here has no frame: the name is written into the dialog itself,
	 * where the frame would have put it.
	 */
	if (!dialog->windowTitle().isEmpty()) {
		QLabel *title = new QLabel(dialog->windowTitle(), dialog);
		title->setObjectName(QStringLiteral("pv_dialog_title"));

		QFont title_font = dialog->font();
		title_font.setPointSizeF(dialog->font().pointSizeF() * 1.35);
		title_font.setBold(true);
		title->setFont(title_font);

		/*
		 * Some dialogs keep a band of their own along the top - the room a
		 * window would give its frame - and the page starts below it. The
		 * name belongs in that band rather than under it: written into the
		 * page, it leaves the band empty above the first line, which reads
		 * as a strip that was cut off.
		 */
		const int band = dialog->contentsRect().top();

		if (band >= android::dp(20)) {
			title->setContentsMargins(android::dp(9), 0,
				android::dp(9), 0);
			title->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
			title->setAttribute(Qt::WA_TransparentForMouseEvents);
			title->setGeometry(0, 0, dialog->width(), band);
			title->show();
			title->raise();
		} else if (auto *layout =
				qobject_cast<QVBoxLayout *>(dialog->layout())) {
			title->setContentsMargins(android::dp(9), android::dp(9),
				android::dp(9), android::dp(4));
			layout->insertWidget(0, title);
		} else {
			title->deleteLater();
		}
	}

	if (!has_view) {
		/* The wrap changes what the layout is worth; it has to be measured
		 * again, or the labels keep the height they had before and the text
		 * is squeezed out of them. */
		if (QLayout *dialog_layout = dialog->layout()) {
			dialog_layout->invalidate();
			dialog_layout->activate();
		}
		dialog->adjustSize();
	}

	/*
	 * The dialog was measured in the font it had before this point, and the
	 * size every page inside it keeps was worked out from that measure. A
	 * row of boxes that came out a little too wide for the room it was
	 * given is drawn with its last box against the frame and the space it
	 * still wanted left as a band beside it - which reads as a column that
	 * was cut off. The pages are measured again in the font they are read
	 * in.
	 */
	for (QWidget *child : dialog->findChildren<QWidget *>()) {
		if (QLayout *child_layout = child->layout())
			child_layout->invalidate();
	}
}

/*
 * Puts a dialog over the middle of the window it belongs to, which is the
 * whole screen here.
 *
 * The window is placed on the screen while it still has the size it asked
 * for, and that size is not the one it ends up with: it is grown to hold the
 * page, and grown again when the content settles. Moved only once, it keeps
 * the corner it was placed at and hangs below the middle.
 */
void center_dialog(QDialog *dialog)
{
	const QWidget *owner = g_page ? g_page->window() : nullptr;
	QRect frame = owner ? owner->frameGeometry() : QRect();

	if (!frame.isValid()) {
		if (QScreen *screen = dialog->screen())
			frame = screen->availableGeometry();
	}

	if (frame.isValid()) {
		dialog->move(frame.center().x() - dialog->width() / 2,
			frame.center().y() - dialog->height() / 2);
	}
}

} // namespace

/* A control that opened something has to come back up: the release that
 * would have lifted it went to the thing it opened, and a touch screen never
 * moves the pointer away. */
void clear_pressed_controls(QWidget *window)
{
	if (!window)
		return;

	for (QAbstractButton *button : window->findChildren<QAbstractButton *>()) {
		button->setDown(false);
		if (button->underMouse()) {
			QEvent leave(QEvent::Leave);
			QApplication::sendEvent(button, &leave);
		}
		button->update();
	}
}

/*
 * Lets the Android UI thread go on with what it is doing.
 *
 * The first frame of a new top-level window is drawn before this thread
 * returns from the call that showed it: the expose is flushed on the spot,
 * the paint makes the GL context current, and the context waits for the
 * Android UI thread to hand it the surface the window is to be drawn on
 * (QAndroidPlatformOpenGLWindow::eglSurface() creates the surface and then
 * waits on a condition for the UI thread to report it ready).
 *
 * The UI thread can be waiting for this thread at that very moment. An
 * accessibility query, or the input method reading an editor out, is handed
 * over with a blocking queued call - Qt::BlockingQueuedConnection - and the
 * UI thread sits in it until the Qt thread has run it. Neither thread can
 * move: the Qt thread waits for the UI thread to create the surface, the UI
 * thread waits for the Qt thread to answer. That is the deadlock Qt's
 * Android plugin keeps the "deadlock protector" for, and it is fatal when it
 * is met from the wrong side: QAndroidPlatformOpenGLWindow::eglSurface()
 * finds the protector already taken by the UI thread and calls qFatal()
 * (QTBUG-142460, QTBUG-141579, QTBUG-141782; HONOR Magic 5 Pro dies on
 * every toolbar menu or dialog when an accessibility service is running).
 *
 * The call the UI thread is waiting for is a posted event of the MetaCall
 * kind sitting in this thread's queue. Delivering those before the window
 * is shown (its Show event, sent by QWidgetPrivate::show_helper() before
 * show_sys()) and again when the first expose of the window is about to be
 * handled, lets the UI thread finish the call and drop the protector, so
 * that the protector is free and the UI thread is free to create the
 * surface when the paint asks for it.
 *
 * This covers the calls that were already waiting; a call that arrives
 * while the frame is being drawn is still a race. The accessibility side
 * of it is taken out at the same time, in PulseViewActivity.onCreate().
 */
void let_ui_thread_go()
{
	/* Running posted calls can raise events that bring a window of their
	 * own; a second pass from inside this one would run them again. */
	static bool in_pass = false;

	if (in_pass)
		return;

	in_pass = true;
	QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
	in_pass = false;
}

void prepare_dialog(QObject *receiver, QEvent *event)
{
	/*
	 * A window that is about to come up gets a surface of its own, made by
	 * the Android UI thread. Let that thread go first: whatever blocked
	 * call of its is waiting for this thread is run here - see
	 * let_ui_thread_go(). The Show event comes before the window is
	 * shown; the expose comes when the paint is already on its way to the
	 * GL context.
	 */
	if (event->type() == QEvent::Show) {
		if (auto *widget = qobject_cast<QWidget *>(receiver);
			widget && widget->isWindow()) {
			if (QWindow *handle = widget->windowHandle())
				handle->setProperty("pv_surface_pending", true);

			let_ui_thread_go();
		}
	} else if (event->type() == QEvent::Expose) {
		if (auto *handle = qobject_cast<QWindow *>(receiver);
			handle && handle->property("pv_surface_pending").toBool()) {
			handle->setProperty("pv_surface_pending", false);
			let_ui_thread_go();
		}
	}

	/* The theme moved, and the bars follow it. */
	if (event->type() == QEvent::ApplicationPaletteChange) {
		GlobalSettings settings;
		send_bar_tone(settings.current_theme_is_dark());

		return;
	}

	/* The frame a new window is asked for before its surface exists. */
	if (event->type() == QEvent::UpdateRequest) {
		prime_window(qobject_cast<QWidget *>(receiver));

		return;
	}

	/*
	 * How big a control is has to be settled before the layout runs, not
	 * after: told once it is on screen, the dialog paints the geometry it was
	 * measured with and takes clicks in the one it was given.
	 */
	if (event->type() == QEvent::Polish) {
		if (auto *dialog = qobject_cast<QDialog *>(receiver);
			dialog && dialog->isWindow())
			dress_dialog(dialog);

		return;
	}

	/*
	 * A dialog is still being resized after it has been shown - by its own
	 * content settling, and by the style it is drawn in - so it is kept in
	 * the middle for as long as it lives rather than placed once.
	 */
	if (event->type() == QEvent::Resize) {
		if (auto *dialog = qobject_cast<QDialog *>(receiver);
			dialog && dialog->isWindow()) {
			settle_title(dialog);

			if (dialog->property("pv_center").toBool())
				center_dialog(dialog);
		}

		return;
	}

	/*
	 * A tap leaves the pointer where the finger was, and the release that
	 * would have lifted the control under it went to the dialog instead:
	 * the button that opened the dialog stays sunk, and the one under the
	 * finger stays high-lighted, because on a touch screen nothing ever
	 * moves the pointer away again. Both are put back when the dialog
	 * closes.
	 */
	/*
	 * A tap leaves the pointer over the button it pressed, and a style that
	 * draws the pointer's presence draws the button as still pressed. The
	 * mouse a finger produces is a stand-in: once the tap is over, the
	 * pointer it left behind means nothing, and the button is told the
	 * pointer has gone.
	 */
	if (event->type() == QEvent::MouseButtonRelease) {
		auto *button = qobject_cast<QAbstractButton *>(receiver);
		auto *mouse = static_cast<QMouseEvent *>(event);

		if (button && mouse->source() == Qt::MouseEventSynthesizedByQt) {
			QTimer::singleShot(300, button, [button]() {
				if (!button->isDown() && button->underMouse()) {
					QEvent leave(QEvent::Leave);
					QApplication::sendEvent(button, &leave);

					/*
					 * A QToolButton repaints itself on a leave only when it
					 * is auto-raised. The buttons put on the bar as widgets
					 * are not, so the hover the tap painted would sit there
					 * until something else happened to redraw the button -
					 * the "Start" button still looking pressed after the
					 * finger that stopped a capture had gone.
					 */
					button->update();
				}
			});
		}
	}

	if (event->type() == QEvent::Hide) {
		auto *closed = qobject_cast<QWidget *>(receiver);
		const bool popup = closed
			&& closed->windowFlags().testFlag(Qt::Popup);

		auto *dialog = qobject_cast<QDialog *>(receiver);
		const bool dialog_closed = dialog && dialog->isWindow();

		if (popup || dialog_closed) {
			QWidget *owner = closed && closed->parentWidget()
				? closed->parentWidget()->window() : nullptr;

			if (!owner && g_page)
				owner = g_page->window();

			if (!owner)
				owner = QApplication::activeWindow();

			clear_pressed_controls(owner);
		}

		return;
	}

	if (event->type() != QEvent::Show)
		return;

	/*
	 * A dock is closed and raised from its title bar, and the two buttons
	 * there are sized for a mouse: one is a hairline wide, and the other
	 * tears the dock off its place, which on a phone is a window with
	 * nothing to drag it back by.
	 *
	 * The bar is replaced by one of this platform's own: a title and a close
	 * button the size of a fingertip. The stock bar is measured by the style
	 * and cannot be made taller than it says, so a button big enough to hit
	 * would hang off its edge.
	 */
	if (auto *dock = qobject_cast<QDockWidget *>(receiver)) {
		/*
		 * The dock the window is made of has no title bar to begin with -
		 * the bar along its top is the tool bar - and one put there would
		 * take the room the tool bar needs.
		 */
		const bool main_view =
			dock->findChild<pv::toolbars::MainBar *>() != nullptr;

		if (!main_view && !dock->property("pv_touch_title").toBool()) {
			dock->setProperty("pv_touch_title", true);
			dock->setFeatures(dock->features() & ~QDockWidget::DockWidgetFloatable);

			auto *bar = new QWidget(dock);
			bar->setObjectName(QStringLiteral("pv_dock_title"));

			auto *row = new QHBoxLayout(bar);
			row->setContentsMargins(android::dp(10), android::dp(1),
				android::dp(3), android::dp(1));
			row->setSpacing(android::dp(2));

			auto *title = new QLabel(dock->windowTitle(), bar);
			title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			title->setTextInteractionFlags(Qt::NoTextInteraction);

			QFont title_font = title->font();
			title_font.setBold(true);
			title->setFont(title_font);

			auto *close = new QToolButton(bar);
			close->setObjectName(QStringLiteral("pv_dock_close"));
			close->setAutoRaise(true);
			close->setFocusPolicy(Qt::NoFocus);
			close->setIcon(dock->style()->standardIcon(
				QStyle::SP_TitleBarCloseButton, nullptr, dock));
			close->setIconSize(QSize(android::dp(16), android::dp(16)));
			close->setFixedSize(android::dp(36), android::dp(32));
			close->setToolTip(QObject::tr("Close"));

			row->addWidget(title, 1);

			row->addWidget(close);

			/*
			 * The window keeps a table of the docks it opened, and its slot
			 * for a dock being closed finds the dock by walking up from the
			 * sender - this button. Closing the dock here instead would
			 * leave the bar's button pressed and the entry in that table,
			 * so the next tap on it would find a dock that is already shut.
			 */
			const bool wired = QObject::connect(close, SIGNAL(clicked()),
				dock->window(), SLOT(on_sub_window_close_clicked()));

			if (!wired)
				QObject::connect(close, &QToolButton::clicked, dock,
					&QDockWidget::close);

			QObject::connect(dock, &QDockWidget::windowTitleChanged,
				title, &QLabel::setText);

			dock->setTitleBarWidget(bar);
		}
	}

	/* Every area that scrolls is given a finger as it appears, not only the
	 * ones inside dialogs. */
	if (auto *area = qobject_cast<QAbstractScrollArea *>(receiver))
		enable_touch_scrolling(area);

	auto *dialog = qobject_cast<QDialog *>(receiver);
	if (!dialog || !dialog->isWindow())
		return;

	/* A dialog that came up without being polished is dressed here, before
	 * anything is measured. */
	dress_dialog(dialog);

	/* Bounded, never stretched: the dialog keeps the size its content asks
	 * for, and only gives way where the screen has less to offer. */
	QScreen *dialog_screen = dialog->screen();
	if (dialog_screen) {
		const QRect available = dialog_screen->availableGeometry();
		const int widest = available.width() * 92 / 100;
		const int tallest = available.height() * 94 / 100;

		if (dialog->width() > widest || dialog->height() > tallest) {
			/*
			 * A page pins itself to the size its content asks for, and the
			 * dialog inherits that as a floor: asked to shrink it stays put
			 * and hangs off both edges of the screen. The floors that no
			 * longer fit are released, and the pages scroll instead.
			 */
			const QSize ceiling(widest, tallest);
			for (QWidget *child : dialog->findChildren<QWidget *>()) {
				const QSize floor = child->minimumSize();
				if (floor.width() > ceiling.width()
					|| floor.height() > ceiling.height())
					child->setMinimumSize(QSize(0, 0));
			}

			if (QLayout *dialog_layout = dialog->layout())
				dialog_layout->setSizeConstraint(QLayout::SetNoConstraint);

			dialog->setMinimumSize(QSize(0, 0));
			dialog->resize(qMin(dialog->width(), widest),
				qMin(dialog->height(), tallest));
		}
	}

	/*
	 * The page list takes the share of the dialog the desktop gives it, about
	 * a sixth. Left to its own hint it takes whatever its longest row needs,
	 * and the rows take more of a narrow dialog than of a wide one: the list
	 * comes out half again as wide and the page beside it is squeezed.
	 */
	for (QListWidget *list : dialog->findChildren<QListWidget *>()) {
		if (list->count() >= 5)
			list->setFixedWidth(dialog->width() * 16 / 100);
	}

	/*
	 * A window on a desktop is closed from its title bar; a phone has no such
	 * bar, so a dialog that brings no button of its own has no way out at all.
	 * One is added rather than leaving the user to the back gesture, which
	 * Qt does not route to a dialog.
	 */
	const QList<QPushButton *> buttons = dialog->findChildren<QPushButton *>();
	const bool has_box = !dialog->findChildren<QDialogButtonBox *>().isEmpty();
	const bool has_button = std::any_of(buttons.begin(), buttons.end(),
		[](QPushButton *button) { return !button->text().isEmpty(); });

	if (!has_box && !has_button) {
		if (auto *layout = qobject_cast<QVBoxLayout *>(dialog->layout())) {
			/*
			 * Named by the button box rather than written out here: the
			 * name a button carries is the one the platform's own theme
			 * gives it, in the language the phone is set to. A name typed
			 * into this file is a name in one language only.
			 *
			 * The margins come from the style rather than from a number
			 * here. This dialog's layout has none of its own - the page
			 * above the button is meant to reach the frame - while every
			 * dialog that brings its own button box is laid out with the
			 * style's margins; a button placed by a number of its own lands
			 * a few pixels away from all of them, which is what it then
			 * reads as - a button that does not line up with the rest of
			 * the application.
			 */
			QStyle *style = dialog->style();
			const int right = style->pixelMetric(
				QStyle::PM_LayoutRightMargin, nullptr, dialog);
			const int bottom = style->pixelMetric(
				QStyle::PM_LayoutBottomMargin, nullptr, dialog);

			auto *row = new QHBoxLayout();
			row->setContentsMargins(0, 0, right, bottom);
			row->setSpacing(0);
			row->addStretch(1);

			auto *box = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
			QObject::connect(box, &QDialogButtonBox::rejected, dialog,
				&QDialog::reject);
			row->addWidget(box);

			layout->addLayout(row);
		}
	}

	/* The geometry the dialog was measured with is what it has to be drawn
	 * with, too; the layout is settled once more before that happens. */
	if (QLayout *dialog_layout = dialog->layout())
		dialog_layout->activate();

	/*
	 * The size the dialog settles on is the one the page has to be laid out
	 * for, and the page was measured before that. A layout that has run
	 * once at another size keeps the places it gave its rows, so it runs
	 * again here, at the size the dialog ended up with.
	 */
	QTimer::singleShot(0, dialog, [dialog]() {
		if (QLayout *layout = dialog->layout()) {
			layout->invalidate();
			layout->activate();
		}

		settle_title(dialog);
		dialog->update();
	});

	/* From here on every change of size brings it back to the middle. */
	dialog->setProperty("pv_center", true);
	center_dialog(dialog);

	/* The page was laid out after it had been painted once: the part that
	 * moved kept the pixels it had where it used to be. */
	dialog->update();
}

bool panel_placement(QMainWindow *, QDockWidget *)
{
	/* The panels take the right edge the desktop gives them; the window is
	 * wide enough for it once the screen has been scaled back. */
	return false;
}

void update_session_strip(QTabWidget *tabs)
{
	/* The strip is kept: it names the session that is on show and carries
	 * the button that opens a second one, and what it takes in height is
	 * less than what is lost without it. */
	(void)tabs;
}

void apply_platform_font()
{
	/*
	 * The screen is scaled back before Qt sees it, and the pages are laid out
	 * for the desktop's nine point text; at the platform's own size the words
	 * come out larger than the page was measured for. Fifteen point is that
	 * nine divided by the scale, and it is set at the end of a theme pass -
	 * the one place it is not reset a frame later.
	 */
	QFont font = QApplication::font();
	font.setPointSize(15);
	QApplication::setFont(font);

	/*
	 * The bar is set a size down from the pages, as it is on the desk: its
	 * labels sit under their icons, and at the size a dialog uses the row
	 * grows taller than the waveform it is above.
	 */
	for (QWidget *widget : QApplication::allWidgets()) {
		auto *bar = qobject_cast<QToolBar *>(widget);
		if (!bar)
			continue;

		QFont bar_font = bar->font();
		bar_font.setPointSize(12);
		bar->setFont(bar_font);
	}

	/*
	 * A form's fields fill the column beside their labels. The style writes
	 * its own policy into every form it is installed over, which leaves the
	 * boxes at the width of their own text with the rest of the row empty
	 * beside them; the policy is put back here, after the style has had it.
	 */
	for (QWidget *top : QApplication::topLevelWidgets()) {
		for (QFormLayout *form : top->findChildren<QFormLayout *>())
			form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
	}
}

namespace {

/*
 * Keeps the page the bar sits on the size of the bar.
 *
 * The bar is measured while its buttons are still being added, and again
 * when the theme gives them another icon size; the page it is put on has to
 * follow both, or it clips the bar or leaves a band of empty window above
 * it.
 */
class BarPageKeeper : public QObject
{
public:
	BarPageKeeper(QScrollArea *page, QToolBar *bar) :
		page_(page), bar_(bar)
	{
	}

	bool eventFilter(QObject *, QEvent *event) override
	{
		switch (event->type()) {
		case QEvent::Resize:
		case QEvent::Show:
		case QEvent::LayoutRequest:
		case QEvent::StyleChange:
			reflow();
			break;

		default:
			break;
		}

		return false;
	}

	void reflow()
	{
		if (!page_ || !bar_ || reflowing_)
			return;

		reflowing_ = true;

		const QSize wanted = bar_->sizeHint();

		if (wanted.height() > 0 && page_->height() != wanted.height())
			page_->setFixedHeight(wanted.height());

		if (wanted.width() > 0 && bar_->minimumWidth() != wanted.width())
			bar_->setMinimumWidth(wanted.width());

		/* The overflow button belongs to a bar that is narrower than its
		 * content; this one never is, and the button would sit on top of
		 * the last icon. */
		for (QToolButton *button : bar_->findChildren<QToolButton *>())
			if (button->objectName() == QLatin1String("qt_toolbar_ext_button"))
				button->hide();

		reflowing_ = false;
	}

private:
	QPointer<QScrollArea> page_;
	QPointer<QToolBar> bar_;
	bool reflowing_ = false;
};

} // namespace

void place_bars(QMainWindow *window)
{
	if (!window)
		return;

	QToolBar *bar = window->findChild<QToolBar *>();
	if (!bar || bar->property("pv_scrolled_bar").toBool())
		return;

	/*
	 * The bar is wider than the screen, and the desktop's answer - the
	 * buttons that no longer fit going into a menu at the end - hides half
	 * of them behind one small target. The bar keeps its width here and the
	 * page it sits on moves instead: the icons are slid left and right with
	 * a finger, and every one of them stays a button of its own.
	 */
	auto *page = new QScrollArea(window);
	page->setObjectName(QStringLiteral("bar_page"));
	page->setProperty("pv_bar_page", true);
	page->setFrameShape(QFrame::NoFrame);
	page->setWidgetResizable(true);
	page->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	page->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	page->setFocusPolicy(Qt::NoFocus);
	page->viewport()->setAutoFillBackground(false);

	bar->setProperty("pv_scrolled_bar", true);
	bar->setMovable(false);
	bar->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	window->removeToolBar(bar);
	page->setWidget(bar);

	auto *keeper = new BarPageKeeper(page, bar);
	bar->installEventFilter(keeper);
	bar->show();

	page->setFixedHeight(qMax(bar->sizeHint().height(), bar->minimumSizeHint().height()));

	window->setMenuWidget(page);

	/* Measured once more when the event loop first runs: the font the bar
	 * was given when it was built is not the one it ends up with. */
	QTimer::singleShot(0, keeper, [keeper]() { keeper->reflow(); });
}

/*
 * A finger on the page behind an open pop-up puts the pop-up away, and that
 * is the whole of what it does.
 *
 * A mouse does this by itself: Qt closes the pop-up on the press outside and
 * swallows it. A finger arrives as a touch, which that path does not watch,
 * so the first tap only turns into the mouse event that closes the pop-up and
 * the menu has to be dismissed twice - or the tap lands on the control
 * underneath while the pop-up is still open.
 */
namespace {

/* A pop-up is a window of its own that is not a plain window: a menu, a
 * list dropped from a combo box, the bubble a settings panel hangs in. */
bool is_popup_window(const QWidget *w)
{
	return w->isWindow()
		&& (w->windowFlags() & Qt::WindowType_Mask) == Qt::Popup;
}

/*
 * Whether one pop-up was opened from inside another.
 *
 * A list dropped from a combo box has the combo box as its parent, and the
 * parent chain runs on from there into the panel the combo box sits in. The
 * walk does not stop at the list's own window: that is the whole point.
 */
bool opened_from(const QWidget *window, const QWidget *outer)
{
	for (const QWidget *w = window->parentWidget(); w; w = w->parentWidget())
		if (w == outer)
			return true;

	return false;
}

} // namespace

bool consume_event(QObject *receiver, QEvent *event)
{
	/*
	 * A long press on a field asks the platform for the cut/copy bar, and
	 * that bar comes down over the dialog from nowhere - most visibly when
	 * the arrows beside a number are tapped. The field keeps its text and
	 * its cursor; the bar is dropped.
	 */
	if (event->type() == QEvent::ContextMenu) {
		auto *widget = qobject_cast<QWidget *>(receiver);

		if (widget && (qobject_cast<QLineEdit *>(widget)
			|| qobject_cast<QTextEdit *>(widget)
			|| qobject_cast<QPlainTextEdit *>(widget)))
			return true;

		return false;
	}

	QPoint at;
	bool have_point = false;

	if (event->type() == QEvent::TouchBegin) {
		const auto *touch = static_cast<QTouchEvent *>(event);
		const QList<QTouchEvent::TouchPoint> points = touch->points();

		if (!points.isEmpty()) {
			at = points.first().globalPosition().toPoint();
			have_point = true;
		}
	} else if (event->type() == QEvent::MouseButtonPress) {
		/*
		 * A widget that does not take touches is handed a mouse in their
		 * place, and most of the window is such a widget: the list has to
		 * answer this as well, or a tap on the page beside it does nothing.
		 */
		const auto *mouse = static_cast<QMouseEvent *>(event);

		if (mouse->button() == Qt::LeftButton) {
			at = mouse->globalPosition().toPoint();
			have_point = true;
		}
	}

	if (!have_point)
		return false;

	/*
	 * Which pop-up is the one on top is not what Qt says it is.
	 *
	 * QApplication::activePopupWidget() keeps naming the decoder panel's
	 * bubble for as long as a list dropped from a combo box inside it is
	 * open: the list never reaches the top of the pop-up stack on this
	 * platform. A tap on the panel behind the list then counts as a tap
	 * inside the pop-up and is let through untouched - the list stays up
	 * over the control that was aimed at, and the control underneath takes
	 * the tap - while a tap beyond the bubble puts the bubble away, list
	 * and all.
	 *
	 * The pop-up windows are therefore looked at directly: every visible
	 * top-level window of the pop-up kind, and of those the innermost - the
	 * list hangs off the combo box inside the bubble, so it is the one on
	 * top - is the one that a finger outside of it puts away.
	 */
	QWidget *top = nullptr;

	for (QWidget *w : QApplication::topLevelWidgets()) {
		if (!is_popup_window(w) || !w->isVisible())
			continue;

		if (!top || opened_from(w, top))
			top = w;
	}

	if (!top)
		return false;

	/* A few pixels of slack: a menu's window carries a margin of its own,
	 * and the edge of an entry is not the edge of the page. */
	const QRect bounds = QRect(top->mapToGlobal(QPoint(0, 0)),
		top->size()).adjusted(-4, -4, 4, 4);

	if (bounds.contains(at))
		return false;

	top->close();

	return true;
}

/*
 * The back key.
 *
 * Android hands a back press to the activity first, and the activity takes
 * it before Qt sees it (PulseViewActivity.dispatchKeyEvent) and asks here,
 * on the thread that owns the windows, what the press means.
 *
 * Qt's own answer to a back key that nobody wanted is to move the task to
 * the back: the application is not closed then, it keeps running out of
 * sight, and on the phones this was tried on the window that came back was
 * a white page that never drew again. What a back press does here is what
 * it does everywhere else instead: it puts away what is in front - a list
 * dropped from a control, a menu, a bubble, a dialog - and with nothing in
 * front it closes the window, which saves the session and ends the process.
 */

/* The pop-up on top: the innermost of the visible pop-up windows, the same
 * one a finger outside of them puts away (see consume_event()). */
QWidget *top_popup_window()
{
	QWidget *top = nullptr;

	for (QWidget *w : QApplication::topLevelWidgets()) {
		if (!is_popup_window(w) || !w->isVisible())
			continue;

		if (!top || opened_from(w, top))
			top = w;
	}

	return top;
}

/* The dialog in front: the one that holds the window modal when there is
 * one, the active window next, and any dialog that is up as the last
 * resort. */
QWidget *front_dialog()
{
	QWidget *active = QApplication::activeModalWidget();
	if (!active)
		active = QApplication::activeWindow();

	if (active && active->isVisible() && qobject_cast<QDialog *>(active))
		return active;

	for (QWidget *w : QApplication::topLevelWidgets())
		if (w->isVisible() && qobject_cast<QDialog *>(w))
			return w;

	return nullptr;
}

void back_pressed()
{
	if (QWidget *popup = top_popup_window()) {
		qDebug() << "back: closing the pop-up" << popup;
		popup->close();
		return;
	}

	if (QWidget *dialog = front_dialog()) {
		qDebug() << "back: closing the dialog" << dialog;
		dialog->close();
		return;
	}

	QWidget *window = g_page ? g_page->window() : nullptr;
	qDebug() << "back: closing the window" << window;

	if (window)
		window->close();
}

/* Called on the activity's UI thread: the windows live on Qt's own thread,
 * so the decision is taken there. */
void back_requested()
{
	QMetaObject::invokeMethod(qApp, []() { back_pressed(); },
		Qt::QueuedConnection);
}

/*
 * A board plugged in or pulled out while the application runs.
 *
 * The system reports both to a receiver in the Java layer, which only counts
 * them: the device list belongs to the thread that owns the window, and the
 * broadcast arrives on the framework's main thread. The counter is read here,
 * on the thread that may act on it, and a change is answered with the same
 * rescan a device arriving would have caused.
 */
void watch_usb_hotplug(QWidget *window)
{
	static QPointer<QWidget> owner;
	static bool started = false;
	static int last_generation = -1;

	owner = window;

	if (started)
		return;

	started = true;

	auto *timer = new QTimer(qApp);
	timer->setInterval(700);

	QObject::connect(timer, &QTimer::timeout, qApp, []() {
		const int generation = android_usb_hotplug_generation();

		if (last_generation < 0) {
			last_generation = generation;
			return;
		}

		if (generation == last_generation)
			return;

		last_generation = generation;

		if (!owner)
			return;

		if (auto *bar = owner->findChild<pv::toolbars::MainBar *>())
			QMetaObject::invokeMethod(bar, "device_attached", Qt::QueuedConnection);
	});

	timer->start();
}

/*
 * The strip between two panels.
 *
 * The size of that strip is not a stylesheet's to give: the window reads it
 * from the style once, while it lays its panels out, and no rule applied to
 * the window afterwards is ever asked again. What the style says is a
 * desktop's number - a few pixels - which a finger cannot find and, having
 * found it, cannot hold.
 *
 * The strip is therefore taken over here. A press within a fingertip's reach
 * of the edge of a panel is a press on that edge, and the panel is given the
 * size the drag asks for; the window still does the laying out. The press is
 * taken so that the panel under it does not also answer it.
 */
class SeparatorGrab : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		switch (event->type()) {
		case QEvent::MouseButtonPress:
			if (static_cast<QMouseEvent *>(event)->button()
					!= Qt::LeftButton)
				return false;
			return begin(object,
				static_cast<QMouseEvent *>(event)->globalPosition().toPoint());

		case QEvent::TouchBegin:
			return begin(object, first_touch(event));

		case QEvent::MouseMove:
			if (!dock_)
				return false;
			return drag(static_cast<QMouseEvent *>(event)
				->globalPosition().toPoint());

		case QEvent::TouchUpdate:
			if (!dock_)
				return false;
			return drag(first_touch(event));

		case QEvent::MouseButtonRelease:
		case QEvent::TouchEnd:
		case QEvent::TouchCancel:
			if (!dock_)
				return false;
			reset();
			return true;

		default:
			return false;
		}
	}

private:
	static QPoint first_touch(QEvent *event)
	{
		auto *touch = static_cast<QTouchEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		const QList<QTouchEvent::TouchPoint> points = touch->points();
		return points.isEmpty() ? QPoint()
			: points.first().globalPosition().toPoint();
#else
		const QList<QTouchEvent::TouchPoint> points = touch->touchPoints();
		return points.isEmpty() ? QPoint()
			: points.first().screenPos().toPoint();
#endif
	}

	bool begin(QObject *object, const QPoint &global)
	{
		reset();

		auto *widget = qobject_cast<QWidget *>(object);
		if (!widget)
			return false;

		/* A button on the edge of a panel is a button: its press belongs to
		 * it, and taking it for the edge would make the button dead. */
		for (QWidget *w = widget; w && w != w->window(); w = w->parentWidget())
			if (qobject_cast<QAbstractButton *>(w))
				return false;

		auto *window = qobject_cast<QMainWindow *>(widget->window());
		if (!window)
			window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
		if (!window)
			return false;

		/* A dialog on top of the window is not the window's panels. */
		if (QApplication::activeModalWidget())
			return false;

		const QPoint at = window->mapFromGlobal(global);
		const int reach = android::dp(16);
		const int edge = android::dp(48);

		QDockWidget *found = nullptr;
		int distance = reach + 1;
		bool horizontal = true;
		bool grows = true;
		int start = 0;

		/* The nearest panel edge that has something beside it: an edge
		 * along the border of the window has nothing to move. */
		for (QDockWidget *dock : window->findChildren<QDockWidget *>()) {
			if (dock->isFloating() || !dock->isVisible())
				continue;

			/*
			 * A panel that was taken out of the layout is still a child
			 * and can still be visible in the moment before it is
			 * hidden. It has no edge to move, and handing it to
			 * resizeDocks() is refused with a warning and does nothing.
			 */
			if (window->dockWidgetArea(dock) == Qt::NoDockWidgetArea)
				continue;

			const QRect rect = dock->geometry();
			if (rect.width() < edge || rect.height() < edge)
				continue;

			const bool beside = at.y() >= rect.top() - reach
				&& at.y() <= rect.bottom() + reach;
			const bool above = at.x() >= rect.left() - reach
				&& at.x() <= rect.right() + reach;

			if (beside && rect.left() >= edge) {
				const int d = qAbs(at.x() - rect.left());
				if (d <= reach && d < distance) {
					found = dock;
					horizontal = true;
					/* Held by its left edge, the panel grows as the
					 * finger goes left. */
					grows = false;
					start = rect.width();
					distance = d;
				}
			}

			if (beside && rect.right() <= window->width() - edge) {
				const int d = qAbs(at.x() - rect.right());
				if (d <= reach && d < distance) {
					found = dock;
					horizontal = true;
					grows = true;
					start = rect.width();
					distance = d;
				}
			}

			if (above && rect.top() >= edge) {
				const int d = qAbs(at.y() - rect.top());
				if (d <= reach && d < distance) {
					found = dock;
					horizontal = false;
					grows = false;
					start = rect.height();
					distance = d;
				}
			}

			if (above && rect.bottom() <= window->height() - edge) {
				const int d = qAbs(at.y() - rect.bottom());
				if (d <= reach && d < distance) {
					found = dock;
					horizontal = false;
					grows = true;
					start = rect.height();
					distance = d;
				}
			}
		}

		if (!found)
			return false;

		dock_ = found;
		window_ = window;
		horizontal_ = horizontal;
		grows_ = grows;
		start_ = start;
		origin_ = global;

		return true;
	}

	bool drag(const QPoint &global)
	{
		QDockWidget *dock = dock_.data();
		QMainWindow *window = window_.data();
		if (!dock || !window)
			return false;

		/*
		 * The panel can leave the layout while the finger is still down -
		 * closing the decoder dock takes it out, and the gesture that was
		 * grabbing its edge outlives it. resizeDocks() answers a panel
		 * that is no longer in the layout with a warning and no change, so
		 * the gesture is dropped instead.
		 */
		if (window->dockWidgetArea(dock) == Qt::NoDockWidgetArea) {
			reset();
			return false;
		}

		const QPoint delta = global - origin_;
		const int moved = horizontal_ ? delta.x() : delta.y();
		const int size = qMax(android::dp(72),
			start_ + (grows_ ? moved : -moved));

		window->resizeDocks(QList<QDockWidget *>() << dock,
			QList<int>() << size, horizontal_
				? Qt::Horizontal : Qt::Vertical);

		return true;
	}

	void reset()
	{
		dock_ = nullptr;
		window_ = nullptr;
	}

	QPointer<QDockWidget> dock_;
	QPointer<QMainWindow> window_;
	QPoint origin_;
	int start_ = 0;
	bool horizontal_ = true;
	bool grows_ = true;
};

/*
 * How a capture answers to the application leaving the screen.
 *
 * The screen is held on while a capture runs: the display turning itself
 * off after its idle time would otherwise put the whole application into
 * the background in the middle of a capture somebody is only waiting for.
 *
 * And a capture that does end up in the background - the home button,
 * another application, the screen turned off by the button - is stopped
 * there. Nothing keeps a capture alive while the application is out of
 * sight: the system is free to freeze or to kill the process, and a usb
 * transfer frozen between the phone and the board is a capture that
 * fails, or hangs, with no telling what came of it. Stopped while the
 * application still has its thread, the data taken so far is kept and is
 * on show again when the application is brought back, with the button
 * saying start as after any capture that has finished.
 */
void watch_capture_state(QWidget *window)
{
	/*
	 * Every page of the window has a bar of its own and a session of its
	 * own, and pages come and go while the window stays: a page is taken
	 * up when its bar appears and let go of on its own when the page
	 * closes. What the handlers below need is only the pages that are
	 * capturing now, and that is read off the list at the moment it is
	 * asked: the list holds the sessions through QPointers, never bare
	 * ones, because a page can be closed - its bar and its session
	 * destroyed - while the window lives on.
	 */
	auto capturing_pages = std::make_shared<QList<QPointer<Session>>>();

	auto *watch = new QTimer(window);
	watch->setInterval(250);
	QObject::connect(watch, &QTimer::timeout, window,
		[window, capturing_pages]() {
			const QList<pv::toolbars::MainBar *> bars =
				window->findChildren<pv::toolbars::MainBar *>();

			for (pv::toolbars::MainBar *bar : bars) {
				if (bar->property("pv_capture_watched").toBool())
					continue;

				bar->setProperty("pv_capture_watched", true);
				Session *const session = &bar->session();
				capturing_pages->append(session);

				/* The screen is held on while any page captures. */
				QObject::connect(session, &Session::capture_state_changed,
					window, [capturing_pages](int) {
						bool any = false;
						for (const QPointer<Session> &s : *capturing_pages) {
							if (s && s->get_capture_state() != Session::Stopped)
								any = true;
						}

						QJniObject::callStaticMethod<void>(
							"com/weactstudio/u3logicanalyzer/PulseViewActivity",
							"setCaptureRunning", "(Z)V",
							jboolean(any));
					});

				/*
				 * The session is this connection's context: it is
				 * dropped together with the page, and the list only
				 * keeps a QPointer to it, which goes null as well.
				 */
				QObject::connect(qGuiApp,
					&QGuiApplication::applicationStateChanged, session,
					[capturing_pages](Qt::ApplicationState state) {
						if (state == Qt::ApplicationActive)
							return;

						for (const QPointer<Session> &s : *capturing_pages) {
							if (!s ||
									s->get_capture_state() == Session::Stopped)
								continue;

							qDebug() << "capture stopped: the application went to the background";
							s->stop_capture();
						}
					});
			}
		});
	watch->start();
}

void install_window_hooks(QMainWindow *window)
{
	if (!window)
		return;

	::pv_set_pointer_window(window);

	/*
	 * The window draws behind the system bars: they turn transparent and
	 * the content flows underneath them into the area the insets leave.
	 *
	 * Qt does that by itself for a window that carries
	 * Qt::ExpandedClientAreaHint: whenever it puts the window's system UI
	 * in order (QAndroidPlatformWindow::updateSystemUiVisibility) it asks
	 * for the expanded area - showExpanded() - instead of the plain one,
	 * showNormal(). Without the hint the two of us take turns: the bars
	 * turn transparent here, and Qt puts them back a moment later.
	 */
	window->setWindowFlag(Qt::ExpandedClientAreaHint, true);

	/*
	 * The page lays itself out in the area the system bars leave over. Qt
	 * asks the window for that area - the safe area margins - and applies
	 * it as the page's own margins, laying the page out again whenever it
	 * changes.
	 *
	 * It also changes while the application is out of sight: on the way to
	 * the recent tasks the window moves and the bars go away, and Qt is
	 * told they leave no room at all. The page is laid out again for that,
	 * unseen, and on the way back the answer does not always arrive in
	 * time: the layout or its drawing stays as it was, and the page is
	 * drawn over the whole screen with its toolbar behind the status bar.
	 *
	 * So the page takes the margins itself: the area is read from the
	 * window and applied here, and an answer without a top - the one given
	 * while the window is out of sight - is left out.
	 */
	window->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
	auto *margins_watch = new QTimer(window);
	margins_watch->setInterval(250);
	QObject::connect(margins_watch, &QTimer::timeout, window, [window]() {
		QWindow *handle = window->windowHandle();
		if (!handle)
			return;
		const QMargins margins = handle->safeAreaMargins();
		if (margins.top() <= 0)
			return;
		if (window->contentsMargins() != margins)
			window->setContentsMargins(margins);
	});
	margins_watch->start();

	/*
	 * Every press in the application is watched: a page moves with the
	 * finger that lands on one of its controls, and a press that stays put
	 * asks for the hint the control carries.
	 */
	static PanScrollFilter pan_filter;
	static TouchHintFilter hint_filter;
	static TextPageFilter text_filter;
	static SeparatorGrab separator_grab;
	hint_filter.watch(&pan_filter);
	qApp->installEventFilter(&pan_filter);
	qApp->installEventFilter(&hint_filter);
	qApp->installEventFilter(&text_filter);
	/* Installed last, so that it sees a press on the edge of a panel
	 * before the filter that pans pages takes it for a drag. */
	qApp->installEventFilter(&separator_grab);

	/*
	 * A splitter between two widgets of a page keeps a finger's width.
	 *
	 * This one does reach the handles: a splitter's own style is asked for
	 * the width, not the width of a strip the window lays out around it.
	 * The strip between two panels is another matter - see the grab that
	 * handles it, below.
	 */
	window->setStyleSheet(QStringLiteral(
		"QSplitter::handle { width: %1px; height: %1px; }")
		.arg(android::dp(12)));

	g_page = window->centralWidget();
	if (!g_page)
		g_page = window;

	/*
	 * The window draws behind the system bars, so the band they sit on
	 * carries the tone of the page underneath, and the icons have to be told
	 * which one that is: light icons read on a dark page and vanish on a
	 * light one.
	 */
	GlobalSettings settings;
	send_bar_tone(settings.current_theme_is_dark());

	/* The size the pages are laid out for; the theme sets it again after
	 * every pass, which is when a style has put its own back. */
	apply_platform_font();

	/*
	 * Qt draws a pointer icon of its own for a mouse, in a place of its own
	 * choosing. A touch screen has no pointer to begin with, and this
	 * platform draws the only arrow there is.
	 */
	QGuiApplication::setOverrideCursor(Qt::BlankCursor);

	QTimer::singleShot(0, window, []() { ui_ready = true; });

	/*
	 * The activity lays its splash cover over the window while Qt is
	 * starting. The first expose of the window is the moment to let it go:
	 * the activity fades it out, so that the page comes up behind it instead
	 * of flashing in its place.
	 */
	auto *splash_watch = new QTimer(window);
	splash_watch->setInterval(40);
	QObject::connect(splash_watch, &QTimer::timeout, window,
		[splash_watch, window]() {
			QWindow *handle = window->windowHandle();
			if (handle && handle->isExposed()) {
				splash_watch->stop();
				QJniObject::callStaticMethod<void>(
					"com/weactstudio/u3logicanalyzer/PulseViewActivity",
					"hideSplash", "(I)V", jint(300));
			}
		});
	splash_watch->start();

	/* The window is up and laid out by now; a dialog asked for on the
	 * command line is opened on top of it. */
	QTimer::singleShot(2500, window, [window]() { open_auto_dialog(window); });

	watch_usb_hotplug(window);
	watch_capture_state(window);
}

bool panels_ready()
{
	return ui_ready;
}

bool skip_layout_restore()
{
	/* The geometry that was saved belongs to a desktop window; restored onto
	 * a phone it is wider than the screen, and the panels it reopens are
	 * where the desktop left them. */
	return true;
}

bool skip_memory_check()
{
	/* A phone reports a restricted /proc/meminfo; the number says nothing
	 * about what the process can actually use. */
	return true;
}

bool device_memory(uint64_t *total, uint64_t *available)
{
	/*
	 * What the activity manager reports is what the phone's own memory
	 * management goes by: totalMem is the memory the device has and
	 * availMem what the system can still hand out, the reclaimable pages
	 * included. There is no other way to ask - a phone's /proc/meminfo
	 * does not say what a process can have.
	 */
	const jlong size = QJniObject::callStaticMethod<jlong>(
		"com/weactstudio/u3logicanalyzer/PulseViewActivity",
		"getTotalMemory", "()J");
	if (size <= 0)
		return false;

	if (total)
		*total = (uint64_t)size;

	if (available) {
		const jlong free_size = QJniObject::callStaticMethod<jlong>(
			"com/weactstudio/u3logicanalyzer/PulseViewActivity",
			"getAvailableMemory", "()J");
		*available = free_size > 0 ? (uint64_t)free_size : 0;
	}

	return true;
}

bool skip_udev_check()
{
	/* udev is a Linux desktop rule; the phone has no rules file to install. */
	return true;
}

void install_device_transport()
{
	pv::install_android_usb_bridge();
}

namespace {

/* A file out of the package, copied where Python can open it.
 *
 * The asset is read by hand rather than with QFile::copy: the source lives in
 * the APK, behind a file engine that answers reads and listings but does not
 * take part in a filesystem-level copy. */
bool copy_out(const QString &from, const QString &to)
{
	QFile source(from);
	if (!source.open(QIODevice::ReadOnly)) {
		qWarning() << "decoders: cannot read" << from;
		return false;
	}

	QFile target(to);
	if (!target.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		qWarning() << "decoders: cannot write" << to;
		return false;
	}

	while (!source.atEnd()) {
		const QByteArray block = source.read(1 << 16);
		if (block.isEmpty())
			break;
		if (target.write(block) != block.size()) {
			qWarning() << "decoders: short write on" << to;
			return false;
		}
	}

	return true;
}

bool copy_tree(const QString &from, const QString &to)
{
	if (!QDir().mkpath(to)) {
		qWarning() << "decoders: cannot create" << to;
		return false;
	}

	const QDir source(from);
	const QFileInfoList entries = source.entryInfoList(
		QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
	if (entries.isEmpty()) {
		qWarning() << "decoders: nothing to copy from" << from;
		return false;
	}

	bool complete = true;
	for (const QFileInfo &entry : entries) {
		const QString target = to + QLatin1Char('/') + entry.fileName();
		if (entry.isDir()) {
			if (!QDir().mkpath(target))
				complete = false;
			else
				complete = copy_tree(entry.filePath(), target) && complete;
		} else {
			complete = copy_out(entry.filePath(), target) && complete;
		}
	}

	return complete;
}

} // namespace

/*
 * Answers a press on one of the file buttons with the scrolling list.
 *
 * The button keeps its menu so that the arrow beside its label is drawn - it
 * is the same arrow the help button carries - but a press would open that
 * menu, which is the long one this list exists to replace. The press and the
 * release are both taken here and the list is opened on the release, so the
 * finger that opened it is not also the finger that picks an entry.
 */
class ListMenuFilter : public QObject
{
public:
	ListMenuFilter(QWidget *anchor, QMenu *menu) :
		anchor_(anchor), menu_(menu)
	{
	}

	bool eventFilter(QObject *, QEvent *event) override
	{
		switch (event->type()) {
		/*
		 * A press - and the press of a tap that came so soon after the
		 * one before it that Qt counts it as a double click.
		 *
		 * Such a press is delivered as a double click only, never as a
		 * press of its own; a button left to itself answers it with
		 * mousePressEvent all the same, and a tool button whose menu is
		 * its popup mode - these two are - opens its own menu from
		 * there: the long menu, cut off at the bottom, that this filter
		 * exists to replace. The tap that puts the list away is a press
		 * on the list, and the tap that follows it is quick enough to be
		 * that second click; so tapping the button again and again ended
		 * with the long menu on screen. The double click is taken here
		 * like the press it stands for.
		 */
		case QEvent::MouseButtonPress:
		case QEvent::MouseButtonDblClick:
			if (auto *button = qobject_cast<QAbstractButton *>(anchor_))
				button->setDown(true);
			return true;

		case QEvent::MouseButtonRelease:
			if (auto *button = qobject_cast<QAbstractButton *>(anchor_))
				button->setDown(false);

			/*
			 * A list is put away by a press on the page beside it (or
			 * on the button it came from), and the release of that
			 * same finger follows a moment later, on the button. It
			 * is not a tap on the button: were it taken for one, the
			 * list would open again straight away and a tap on the
			 * button could never put the list away.
			 *
			 * The clock is this button's own - started by its list
			 * as it goes off the screen - and it is a running clock:
			 * the other button's list closing, or the system clock
			 * being set, must not swallow a tap here.
			 */
			if (closed_.isValid() && closed_.elapsed() < 600)
				return true;

			show_action_list(anchor_, menu_, &closed_);
			return true;

		default:
			return false;
		}
	}

private:
	QWidget *anchor_;
	QMenu *menu_;
	/* Started when the list of this button last went off the screen. */
	QElapsedTimer closed_;
};

/*
 * The same menu, as a drop-down that scrolls.
 *
 * A menu grows downwards from the button until it runs out of screen, and the
 * formats and sessions it lists are more than a phone has room for: the last
 * entries are simply off the edge. This one is a pop-up of its own - the list
 * a combo box opens - with a bar at its side, scrolled by a finger, and a tap
 * picks an entry out of it.
 */
/*
 * A list in a menu that forgets the row the finger left behind.
 *
 * The pointer a press leaves stays where the finger landed, and the view goes
 * on believing it rests on that row: after the list has been swiped away from
 * under it, the row that happens to sit at that height now is lit as though
 * the finger were over it - a decoder nobody pointed at. Nothing is under the
 * finger once the list has moved, so the view is told the pointer has gone.
 */
class MenuList : public QListWidget
{
public:
	explicit MenuList(QWidget *parent) : QListWidget(parent)
	{
		/*
		 * Nothing on this list is highlighted by being pointed at or
		 * pressed.
		 *
		 * A list in a menu is swiped far more often than it is tapped,
		 * and the mark that a press or a pointer leaves is read as an
		 * entry that has been chosen - the entry that happens to sit at
		 * that height after the list has moved, which is not the one the
		 * finger was on. So the press is remembered here and nowhere
		 * else, and what it does is drawn by this class for as long as
		 * the finger is down.
		 */
		setMouseTracking(false);
		viewport()->setAttribute(Qt::WA_Hover, false);
		setSelectionMode(QAbstractItemView::NoSelection);
		setFocusPolicy(Qt::NoFocus);
	}

protected:
	void paintEvent(QPaintEvent *event) override
	{
		QListWidget::paintEvent(event);

		if (down_row_ < 0)
			return;

		const QModelIndex index = model()->index(down_row_, 0);
		if (!index.isValid())
			return;

		QColor tint = palette().color(QPalette::Highlight);
		tint.setAlpha(52);

		QPainter painter(viewport());
		painter.fillRect(visualRect(index), tint);
	}

	void mousePressEvent(QMouseEvent *event) override
	{
		const QModelIndex index = indexAt(event->position().toPoint());

		down_row_ = index.isValid() ? index.row() : -1;
		down_at_ = event->position().toPoint();

		viewport()->update();
	}

	void mouseMoveEvent(QMouseEvent *) override
	{
		/* A finger moves the list; it does not point at a row. */
	}

	void mouseReleaseEvent(QMouseEvent *event) override
	{
		const int row = down_row_;
		down_row_ = -1;
		viewport()->update();

		if (row < 0)
			return;

		const QPoint at = event->position().toPoint();

		/*
		 * A finger that has travelled is a swipe. What the list happens
		 * to show under it now is not the entry it came down on, and a
		 * menu entry is worth more than a guess.
		 */
		if ((at - down_at_).manhattanLength() > PanScrollFilter::DragDistance)
			return;

		if (indexAt(at).row() != row)
			return;

		QListWidgetItem *entry = item(row);
		if (!entry || !(entry->flags() & Qt::ItemIsEnabled))
			return;

		Q_EMIT itemClicked(entry);
	}

	void scrollContentsBy(int dx, int dy) override
	{
		QListWidget::scrollContentsBy(dx, dy);

		/* The row the finger is over is no longer the row it came down
		 * on; nothing of the press is left behind. The pointer went with
		 * the content, so the page is told it is not being pointed at. */
		viewport()->setAttribute(Qt::WA_UnderMouse, false);

		if (down_row_ >= 0) {
			down_row_ = -1;
			viewport()->update();
		}
	}

	void leaveEvent(QEvent *event) override
	{
		QListWidget::leaveEvent(event);

		if (down_row_ >= 0) {
			down_row_ = -1;
			viewport()->update();
		}
	}

private:
	int down_row_ = -1;
	QPoint down_at_;
};

void show_action_list(QWidget *anchor, QMenu *menu, QElapsedTimer *closed_at)
{
	if (!anchor || !menu)
		return;

	/* The menu may fill itself in when it is about to be shown - the export
	 * list adds the entry that copies a capture into a session of its own. */
	QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);

	/*
	 * The entries are put in a list that scrolls, and the list in a menu.
	 *
	 * A menu itself cannot scroll: it grows downwards until it runs out of
	 * screen and the last entries are simply off the edge. A list of its
	 * own, in a menu, keeps both - the dismissal that a menu already has for
	 * a tap on the page beside it, and a bar to reach the rest of the
	 * entries with.
	 */
	QMenu popup(anchor);

	/*
	 * The moment it goes away, whatever took it away: the press of a
	 * finger on the page beside it, an entry picked, or the page itself
	 * closing. A release that belongs to that press is told from it.
	 */
	QObject::connect(&popup, &QMenu::aboutToHide, &popup,
		[closed_at]() {
			if (closed_at)
				closed_at->start();
		});

	auto *list = new MenuList(&popup);
	list->setFrameShape(QFrame::NoFrame);
	list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	list->setSelectionMode(QAbstractItemView::SingleSelection);
	list->setIconSize(QSize(android::dp(18), android::dp(18)));

	const int row = QFontMetrics(QApplication::font()).height() + android::dp(10);

	QHash<QListWidgetItem *, QAction *> entries;

	for (QAction *action : menu->actions()) {
		if (action->isSeparator()) {
			auto *line = new QListWidgetItem(list);
			line->setFlags(Qt::NoItemFlags);
			line->setSizeHint(QSize(0, 1));
			continue;
		}

		auto *item = new QListWidgetItem(action->icon(),
			action->text().remove(QLatin1Char('&')), list);
		item->setSizeHint(QSize(0, row));
		item->setFlags(action->isEnabled()
			? (Qt::ItemIsEnabled | Qt::ItemIsSelectable) : Qt::NoItemFlags);

		if (action->isCheckable())
			item->setCheckState(action->isChecked() ? Qt::Checked : Qt::Unchecked);

		entries.insert(item, action);
	}

	QObject::connect(list, &QListWidget::itemClicked, &popup,
		[&popup, &entries](QListWidgetItem *item) {
			auto entry = entries.constFind(item);
			if (entry == entries.constEnd())
				return;

			QAction *action = entry.value();
			popup.close();
			action->trigger();
		});

	/* A finger drags the list; a tap picks out of it. */
	QScroller::grabGesture(list->viewport(), QScroller::TouchGesture);
	QScroller::grabGesture(list->viewport(), QScroller::LeftMouseButtonGesture);
	if (QScroller *scroller = QScroller::scroller(list->viewport())) {
		QScrollerProperties properties = scroller->scrollerProperties();
		properties.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0.0);
		properties.setScrollMetric(QScrollerProperties::AxisLockThreshold, 0.5);
		properties.setScrollMetric(QScrollerProperties::HorizontalOvershootPolicy,
			QScrollerProperties::OvershootAlwaysOff);
		scroller->setScrollerProperties(properties);
	}

	/* As wide as the longest entry, and no wider than the screen. */
	QFontMetrics metrics(QApplication::font());
	int widest = 0;
	for (QAction *action : menu->actions())
		if (!action->isSeparator())
			widest = qMax(widest, metrics.horizontalAdvance(
				action->text().remove(QLatin1Char('&'))));

	const QRect area = anchor->screen() ? anchor->screen()->availableGeometry()
		: QRect();
	const int padding = android::dp(18) + android::dp(16) + android::dp(30);
	const int roomy = area.isValid() ? area.width() * 8 / 10 : 900;
	const int width = qMin(qMax(widest + padding, android::dp(300)), roomy);

	const int rows = qMax(1, list->count());
	const int tallest = area.isValid() ? area.height() * 6 / 10 : rows * row;
	list->setMinimumWidth(width);
	list->setMinimumHeight(qMin(rows * row, tallest));

	auto *holder = new QWidgetAction(&popup);
	holder->setDefaultWidget(list);
	popup.addAction(holder);

	popup.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
}

/*
 * The documents and the translations the package carries.
 *
 * They live inside the APK, where nothing outside the application can reach
 * them: the guide is opened from a copy in the application's own directory,
 * and the translations are handed to Qt from there because it only reads them
 * from a directory.
 */
QString unpack_asset(const QString &asset, const QString &folder,
	const QString &name)
{
	const QString root = QStandardPaths::writableLocation(
		QStandardPaths::AppDataLocation) + QLatin1Char('/') + folder;

	if (!QDir().mkpath(root))
		return QString();

	const QString target = root + QLatin1Char('/') + name;

	if (QFile::exists(target) && QFileInfo(target).size() > 0)
		return target;

	if (!QFile::exists(asset))
		return QString();

	if (!copy_out(asset, target))
		return QString();

	return target;
}

bool open_bundled_document(const QString &name)
{
	const QString path = unpack_asset(QStringLiteral("assets:/doc/") + name,
		QStringLiteral("doc"), name);

	if (path.isEmpty())
		return false;

	/* The viewer is another application, and it is handed a content:// URI
	 * built by the provider the manifest declares. */
	return QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

QString translations_directory()
{
	static QString directory;

	if (!directory.isEmpty())
		return directory;

	const QString root = QStandardPaths::writableLocation(
		QStandardPaths::AppDataLocation) + QStringLiteral("/translations");

	if (!QDir().mkpath(root))
		return QString();

	const QStringList names = QDir(QStringLiteral("assets:/translations"))
		.entryList(QDir::Files);

	if (names.isEmpty())
		return QString();

	for (const QString &name : names) {
		const QString target = root + QLatin1Char('/') + name;

		if (!QFile::exists(target) || QFileInfo(target).size() == 0)
			copy_out(QStringLiteral("assets:/translations/") + name, target);
	}

	directory = root;

	return directory;
}

void haptic_tick()
{
	/* One tick from the Java side, which owns the window the system gives
	 * its feedback to. */
	QJniObject::callStaticMethod<void>(
		"com/weactstudio/u3logicanalyzer/Haptics", "tick", "()V");
}

bool window_masks_supported()
{
	/* The platform plugin answers a request for a window shape with a
	 * warning and does nothing. */
	return false;
}

bool prepare_decoders()
{
	/*
	 * The decoders are Python, and the interpreter is linked into
	 * libsigrokdecode; what the binary cannot carry is the standard library
	 * the interpreter reads at start and the scripts the decoders are
	 * written in. Both travel in the package and are unpacked once into the
	 * directory the app owns, on the first run.
	 */
	static int prepared = -1;
	if (prepared >= 0)
		return prepared == 1;
	prepared = 0;

	const QString root = QStandardPaths::writableLocation(
		QStandardPaths::AppDataLocation) + QStringLiteral("/python");
	const QString archive = root + QStringLiteral("/python313.zip");
	const QString decoders = root + QStringLiteral("/decoders");
	const QString unpacked_id = root + QStringLiteral("/decoders.id");
	const QString asset_archive = QStringLiteral("assets:/python/python313.zip");
	const QString asset_id = QStringLiteral("assets:/python/decoders.id");

	if (!QDir().mkpath(root)) {
		qWarning() << "decoders: cannot create" << root;
		return false;
	}

	/*
	 * An update brings a new library and new scripts, and what an earlier
	 * run unpacked is then out of date.
	 *
	 * The archive says which library it is by its size, and that is enough
	 * for the library. The scripts cannot be told apart that way: an update
	 * usually replaces them and leaves the library untouched, so the
	 * archive beside them keeps its size and nothing would be unpacked
	 * again. The package carries a digest of the scripts instead - the
	 * build writes it, see script/android/make-python-runtime.py - and the
	 * copy unpacked last run has the digest it came from written beside it.
	 */
	const qint64 packaged = QFile(asset_archive).size();

	QByteArray packaged_id;
	{
		QFile file(asset_id);
		if (file.open(QIODevice::ReadOnly))
			packaged_id = file.readAll().trimmed();
	}

	QByteArray unpacked;
	{
		QFile file(unpacked_id);
		if (file.open(QIODevice::ReadOnly))
			unpacked = file.readAll().trimmed();
	}

	bool library_is_new = false;
	if (QFile::exists(archive) && QFile(archive).size() != packaged)
		library_is_new = true;

	/*
	 * A digest that is missing on either side is a package from before the
	 * digest was written, or an unpacking from before it: there is nothing
	 * to compare, and the scripts are taken again so that the pair ends up
	 * complete. A package that carries no digest at all is a decoder set
	 * that does not need this, and it is left alone.
	 */
	bool scripts_are_new = false;
	if (!packaged_id.isEmpty() && packaged_id != unpacked)
		scripts_are_new = true;

	if (library_is_new || scripts_are_new) {
		QFile::remove(archive);
		QDir(decoders).removeRecursively();
	}

	if (!QFile::exists(archive) && !copy_out(asset_archive, archive)) {
		qWarning() << "decoders: the package carries no standard library";
		return false;
	}

	/* One decoder stands for the unpacking: the directory may exist from a
	 * first run that was interrupted, and a half-copied library is worse
	 * than none. */
	const QString probe = decoders + QStringLiteral("/uart/__init__.py");
	if (!QFile::exists(probe) && !copy_tree(
		QStringLiteral("assets:/python/decoders"), decoders)) {
		qWarning() << "decoders: the package carries no decoder scripts";
		return false;
	}

	if (!QFile::exists(probe)) {
		qWarning() << "decoders: the decoder scripts did not unpack";
		return false;
	}

	/*
	 * The digest of the scripts that are now in place is written beside
	 * them, so the next start can tell whether the package brought a new
	 * set. A copy that could not be written only costs one more unpacking.
	 */
	if (!packaged_id.isEmpty() && packaged_id != unpacked) {
		QFile file(unpacked_id);
		if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
			file.write(packaged_id + '\n');
		else
			qWarning() << "decoders: cannot write" << unpacked_id;
	}

	/* The interpreter reads both from the environment: the archive is a
	 * search path of its own, and libsigrokdecode looks for the scripts in
	 * the directory named here. Bytecode is left out: it would be written
	 * beside the scripts for no gain, and the archive cannot hold any. */
	qputenv("PYTHONPATH", archive.toUtf8());
	qputenv("PYTHONDONTWRITEBYTECODE", "1");
	qputenv("SIGROKDECODE_DIR", decoders.toUtf8());

	prepared = 1;

	return true;
}

/*
 * The phone's file dialogs hand out content:// URIs - a document in some
 * provider's store, not a path in a filesystem. libsigrok opens session
 * files with its own file calls, and a URI means nothing to them: saving to
 * one ended in "generic/unspecified error", with an empty document left
 * behind, and opening one failed the same way.
 *
 * Qt installs a file engine for the scheme, so QFile can read and write the
 * document through the provider. The content is carried across that bridge:
 * copied out into the cache for reading, and written to a local file whose
 * content is copied over the document once the writer is done.
 */

void note_language(const QString &language)
{
	QJniObject::callStaticMethod<void>(
		"com/weactstudio/u3logicanalyzer/MousePointerView",
		"setUiLanguage", "(Ljava/lang/String;)V",
		QJniObject::fromString(language).object<jstring>());
}

void request_usb_permissions()
{
	QJniObject::callStaticMethod<jboolean>(
		"org/sigrok/androidutils/UsbSupplicant", "askAgain", "()Z");
}

bool is_content_uri(const QString &path)
{
	return path.startsWith(QLatin1String("content://"));
}

namespace {

/* The stand-ins are named after what they are for: a read copy handed back
 * by the loader is deleted at once, but one kept by a session that plays its
 * input file again lives as long as the session does, and one whose load
 * failed is never handed back at all. The sweep tells the leftovers apart. */
const char ReadCopyPrefix[] = "open-";
const char WriteCopyPrefix[] = "save-";

/* Older than this a read copy is taken for a leftover of an earlier run. */
const qint64 ReadCopyLifetimeSecs = 24 * 60 * 60;

QString content_cache_directory()
{
	QString dir = QStandardPaths::writableLocation(
		QStandardPaths::CacheLocation);
	if (dir.isEmpty())
		dir = QDir::tempPath();
	QDir().mkpath(dir);

	return dir;
}

QString content_temp_file(const char *prefix, const QString &suffix)
{
	return content_cache_directory() + QLatin1Char('/')
		+ QLatin1String(prefix)
		+ QUuid::createUuid().toString(QUuid::WithoutBraces)
		+ (suffix.isEmpty() ? QStringLiteral(".tmp") : suffix);
}

void sweep_read_copies()
{
	const QDir dir(content_cache_directory());
	const QDateTime limit = QDateTime::currentDateTime()
		.addSecs(-ReadCopyLifetimeSecs);

	const QFileInfoList old = dir.entryInfoList(
		QStringList() << (QLatin1String(ReadCopyPrefix) + QLatin1Char('*')),
		QDir::Files);
	for (const QFileInfo &entry : old)
		if (entry.lastModified() < limit)
			QFile::remove(entry.absoluteFilePath());
}

} // namespace

QString local_copy_for_reading(const QString &path)
{
	if (!is_content_uri(path))
		return path;

	sweep_read_copies();

	QFile in(path);
	if (!in.open(QIODevice::ReadOnly)) {
		qWarning() << "content: cannot open" << path << in.errorString();
		return QString();
	}

	/* Keep the extension of the document: the format is guessed from it. */
	QString suffix;
	const QString name = QFileInfo(path).fileName();
	const int dot = name.lastIndexOf(QLatin1Char('.'));
	if (dot >= 0)
		suffix = name.mid(dot);

	const QString local = content_temp_file(ReadCopyPrefix, suffix);

	QFile out(local);
	if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		qWarning() << "content: cannot write" << local << out.errorString();
		return QString();
	}

	while (!in.atEnd()) {
		const QByteArray block = in.read(1 << 16);
		if (block.isEmpty())
			break;
		if (out.write(block) != block.size()) {
			qWarning() << "content: short write" << local;
			out.close();
			QFile::remove(local);
			return QString();
		}
	}

	out.close();
	in.close();

	return local;
}

QString local_file_for_writing(const QString &path)
{
	if (!is_content_uri(path))
		return path;

	return content_temp_file(WriteCopyPrefix, QStringLiteral(".out"));
}

bool finish_content_write(const QString &path, const QString &local)
{
	if (!is_content_uri(path))
		return true;

	QFile in(local);
	if (!in.open(QIODevice::ReadOnly)) {
		qWarning() << "content: cannot read back" << local;
		return false;
	}

	QFile out(path);
	if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		qWarning() << "content: cannot write" << path << out.errorString();
		return false;
	}

	while (!in.atEnd()) {
		const QByteArray block = in.read(1 << 16);
		if (block.isEmpty())
			break;
		if (out.write(block) != block.size()) {
			qWarning() << "content: short write to" << path;
			return false;
		}
	}

	out.close();
	in.close();

	QFile::remove(local);

	return true;
}

void drop_local_file(const QString &local)
{
	if (!local.isEmpty())
		QFile::remove(local);
}

} // namespace platform

namespace toolbars {

/*
 * The bar keeps the layout it was filled with, but the targets in it were
 * sized for a mouse: the icons grow to what a finger can aim at, and every
 * button is held to a height rather than a width, so that a button that no
 * longer fits still moves into the overflow menu whole.
 */
void MainBar::apply_platform_layout()
{
	/*
	 * The bar carries the same text as the pages it opens. It took its font
	 * when it was built, which was before the application was given the size
	 * the pages are laid out for, so it has to be told again here.
	 */
	QFont bar_font = font();
	bar_font.setPointSize(15);
	setFont(bar_font);

	/* 22dp of icon is what a finger can aim at; the desktop's 28 logical
	 * pixels is a third of that once the screen has been scaled back. */
	setIconSize(QSize(android::dp(22), android::dp(22)));

	const QList<QToolButton *> buttons = findChildren<QToolButton *>();
	for (QToolButton *button : buttons) {
		/*
		 * The bar on the desktop puts the icon over its label, and the
		 * buttons here keep that shape: set beside it, every button becomes a
		 * long strip and the bar reads as a row of links rather than the tool
		 * bar the pages are made for.
		 */
		button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
		/* Height only: a minimum width stops the tool bar from measuring its
		 * own overflow, and the buttons that do not fit are cut off instead
		 * of moving into the menu at the end. */
		button->setMinimumHeight(android::dp(40));

		/*
		 * A drop-down is opened by the button itself. The arrow beside the
		 * label is a mark rather than a target: it is a third of a finger
		 * wide, and a tap aimed at the icon is a tap at the button. The two
		 * that carry the file menus are left out here and given a list of
		 * their own further down.
		 *
		 * The button that names the device is left out as well: its click is
		 * already wired to open the list (DeviceToolButton::on_button_clicked).
		 * With the press opening the menu too, the menu came up, the release
		 * that found it open closed it again - and that same release, arriving
		 * while the window was being hidden, also clicked the button and opened
		 * the menu once more. The two chased each other for good: the bar
		 * answered nothing after that.
		 */
		if (button->menu() && button != open_button_ && button != save_button_
			&& button != &device_selector_) {
			button->setPopupMode(QToolButton::InstantPopup);

			/*
			 * On a desk the main part of a tool button runs its default
			 * action and the arrow beside it opens the menu. A finger
			 * has no such arrow to aim at: every tap is a tap at the
			 * button, and a tap that the touch delivered in a different
			 * order than a mouse click - the menu opening on the "hover"
			 * a finger starts with, the press of that same tap arriving
			 * after it - was taken for a click. The button of the decoded
			 * results, whose default action opens the tabular view,
			 * opened it by itself after a tap or two; the file buttons
			 * opened their dialogs the same way.
			 *
			 * So the action is let go here: a tap opens the menu, and what
			 * the menu holds is what runs. The label and the icon go back
			 * on the button, because dropping the action takes them with
			 * it.
			 */
			if (QAction *action = button->defaultAction()) {
				const QString label = button->text();
				const QIcon icon = button->icon();

				button->setDefaultAction(nullptr);
				button->setText(label);
				button->setIcon(icon);

				/*
				 * Once the action is gone the hint a long press
				 * brings down is read from the button's own tooltip
				 * (TouchHintFilter::hint_for()). The action of the
				 * decoded results carries none, and its text used
				 * to stand in for it - the label does so now.
				 */
				if (button->toolTip().isEmpty())
					button->setToolTip(label);
			}
		}

		/*
		 * A finger leaves the focus behind it: the ring it draws reads as a
		 * button left pressed, and on a touch screen nothing moves the focus
		 * away again. The bar is reached by finger, so it takes no focus.
		 */
		button->setFocusPolicy(Qt::NoFocus);
	}

	/*
	 * The two file menus are longer than the screen: they are shown as a
	 * list of their own, with a bar to scroll it, rather than as a menu that
	 * runs off the bottom edge.
	 */
	for (QToolButton *button : {open_button_, save_button_}) {
		if (!button || !button->menu() || button->property("pv_list_menu").toBool())
			continue;

		button->setProperty("pv_list_menu", true);

		QMenu *menu = button->menu();

		/*
		 * The button no longer runs its action by itself: the action is
		 * still what the entry in the list does, but a tap on the button
		 * opens the list. The label and the icon are taken over here,
		 * because dropping the action takes them with it.
		 */
		if (QAction *action = button->defaultAction()) {
			/* Dropping the action must not take the label written for the
			 * bar with it: that one has no mnemonic in it. */
			const QString label = button->text();
			const QIcon icon = button->icon();

			button->setDefaultAction(nullptr);
			button->setText(label);
			button->setIcon(icon);
		}

		/*
		 * The menu stays attached: it is what draws the small arrow beside
		 * the label, the way the help button carries one. The press is
		 * answered with the list instead of that menu, so the arrow leads
		 * to a list that scrolls.
		 */
		button->setPopupMode(QToolButton::InstantPopup);
		button->installEventFilter(new platform::ListMenuFilter(button, menu));
	}

	/* The bar keeps the rows the desktop gives it: a menu that pads its items
	 * differently is a menu that no longer matches the one on the desk. */
}

} // namespace toolbars
} // namespace pv

/*
 * The back key, from PulseViewActivity: the activity answers the key before
 * Qt's input code sees it and calls this (see dispatchKeyEvent there).
 */
extern "C" JNIEXPORT void JNICALL
Java_com_weactstudio_u3logicanalyzer_PulseViewActivity_nativeBackPressed(
	JNIEnv *, jclass)
{
	pv::platform::back_requested();
}
