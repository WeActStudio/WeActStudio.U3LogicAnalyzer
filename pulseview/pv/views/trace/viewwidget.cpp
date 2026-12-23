/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2014 Joel Holdsworth <joel@airwebreathe.org.uk>
 * Copyright (C) 2026 Q2H2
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

#include <QApplication>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QTimer>
#include <QTouchEvent>
#include <unistd.h>
#include "tracetreeitem.hpp"
#include "view.hpp"
#include "viewwidget.hpp"
#include <pv/platform_hooks.hpp>
#include <QDateTime>
using std::any_of;
using std::shared_ptr;
using std::vector;

namespace pv {
namespace views {
namespace trace {

ViewWidget::ViewWidget(View &parent) :
	QWidget(&parent),
	view_(parent),
	item_dragging_(false)
{
	setFocusPolicy(Qt::ClickFocus);
	setAttribute(Qt::WA_AcceptTouchEvents, true);
	setMouseTracking(true);
}

void ViewWidget::clear_selection()
{
	const auto items = this->items();
	for (auto &i : items)
		i->select(false);
}

void ViewWidget::item_hover(const shared_ptr<ViewItem> &item, QPoint pos)
{
	(void)item;
	(void)pos;
}

void ViewWidget::item_clicked(const shared_ptr<ViewItem> &item)
{
	(void)item;
}

bool ViewWidget::accept_drag() const
{
	const vector< shared_ptr<TimeItem> > items(view_.time_items());
	const vector< shared_ptr<TraceTreeItem> > trace_tree_items(
		view_.list_by_type<TraceTreeItem>());

	const bool any_row_items_selected = any_of(
		trace_tree_items.begin(), trace_tree_items.end(),
		[](const shared_ptr<TraceTreeItem> &r) { return r->selected(); });

	const bool any_time_items_selected = any_of(items.begin(), items.end(),
		[](const shared_ptr<TimeItem> &i) { return i->selected(); });

	if (any_row_items_selected && !any_time_items_selected) {
		// Check all the drag items share a common owner
		TraceTreeItemOwner *item_owner = nullptr;
		for (const shared_ptr<TraceTreeItem>& r : trace_tree_items)
			if (r->dragging()) {
				if (!item_owner)
					item_owner = r->owner();
				else if (item_owner != r->owner())
					return false;
			}

		return true;
	} else if (any_time_items_selected && !any_row_items_selected) {
		return true;
	}

	// A background drag is beginning
	return true;
}

bool ViewWidget::mouse_down() const
{
	return mouse_down_point_.x() != INT_MIN &&
		mouse_down_point_.y() != INT_MIN;
}

void ViewWidget::drag_items(const QPoint &delta)
{
	bool item_dragged = false;

	// Drag the row items
	const vector< shared_ptr<ViewItem> > row_items(
		view_.list_by_type<ViewItem>());
	for (const shared_ptr<ViewItem>& r : row_items)
		if (r->dragging()) {
			r->drag_by(delta);

			// Ensure the trace is selected
			r->select();

			item_dragged = true;
		}

	// If an item is being dragged, update the stacking
	TraceTreeItemOwner *item_owner = nullptr;
	const vector< shared_ptr<TraceTreeItem> > trace_tree_items(
		view_.list_by_type<TraceTreeItem>());
	for (const shared_ptr<TraceTreeItem>& i : trace_tree_items)
		if (i->dragging())
			item_owner = i->owner();
	if (item_owner) {
		item_owner->restack_items();
		for (shared_ptr<TraceTreeItem> i : trace_tree_items)
			i->animate_to_layout_v_offset();
	}

	// Drag the time items
	const vector< shared_ptr<TimeItem> > items(view_.time_items());
	for (auto &i : items){
		if (i->dragging()) {
			i->drag_by(delta);
			item_dragged = true;
		}
	}
	if (!item_dragged) {
		if (new_offset_ >= 0 && (new_offset_ + view_.scale() * view_.viewport_width()) <= view_.current_max_offset_) {
			drag_by(delta);
		} else {
			// set_offset() alone would move the time axis but leave the
			// horizontal scroll bar where it was; only set_scale_offset()
			// refreshes it.
			const double pinned_offset = (new_offset_ < 0) ? 0.0 :
				view_.current_max_offset_ - view_.scale() * view_.viewport_width();
			view_.set_scale_offset(view_.scale(), pinned_offset);

			// The time axis is pinned at this end, but the rows still follow
			// the pointer vertically.
			drag_by_vertical(delta);
		}
	}
}

void ViewWidget::drag()
{
}

void ViewWidget::drag_by(const QPoint &delta)
{
	(void)delta;
}

void ViewWidget::drag_by_vertical(const QPoint &delta)
{
	(void)delta;
}

void ViewWidget::drag_release()
{
}

void ViewWidget::mouse_left_press_event(QMouseEvent *event)
{
	(void)event;

	const bool ctrl_pressed =
		QApplication::keyboardModifiers() & Qt::ControlModifier;

	// Clear selection if control is not pressed and this item is unselected
	if ((!mouse_down_item_ || !mouse_down_item_->selected()) &&
		!ctrl_pressed)
		clear_selection();
	// Set the signal selection state if the item has been clicked
	if (mouse_down_item_ && mouse_down_item_->is_selectable(event->pos())) {
		if (ctrl_pressed)
			mouse_down_item_->select(!mouse_down_item_->selected());
		else
			mouse_down_item_->select(true);
	}

	// Save the offsets of any signals which will be dragged
	bool item_dragged = false;
	const auto items = this->items();
	for (auto &i : items)
		if (i->selected() && i->is_draggable(event->pos())) {
			item_dragged = true;
			i->drag();
		}

	// Do the background drag
	if (!item_dragged)
		drag();

	selection_changed();
}

void ViewWidget::mouse_left_release_event(QMouseEvent *event)
{
	assert(event);

	auto items = this->items();
	const bool ctrl_pressed =
		QApplication::keyboardModifiers() & Qt::ControlModifier;

	// Unselect everything if control is not pressed
	const shared_ptr<ViewItem> mouse_over =
		get_mouse_over_item(event->pos());

	for (auto &i : items)
		i->drag_release();

	if (item_dragging_)
		view_.restack_all_trace_tree_items();
	else {
		if (!ctrl_pressed) {
			for (shared_ptr<ViewItem> i : items)
				if (mouse_down_item_ != i)
					i->select(false);

			if (mouse_down_item_)
				item_clicked(mouse_down_item_);
		}
	}

	item_dragging_ = false;
}

bool ViewWidget::touch_event(QTouchEvent *event)
{
	(void)event;

	return false;
}

namespace {
/* How long a finger has to stay put before the menu it asks for opens.
 *
 * Shorter than the platform's own long press: that one is timed for a control
 * that shows the press while it waits, and here the wait is spent on a view
 * that looks exactly as it did before the finger came down. A press that is
 * meant as a click is over in about a fifth of a second, and lifting the
 * finger takes the question back, so the wait only has to be longer than a
 * tap and short enough to feel like one gesture. */
const int LongPressMs = 350;

/* How far it may drift in the meantime and still be a press. */
const int TouchDragTolerance = 6;

/*
 * Watches the end of every gesture in the application.
 *
 * A press that stays put asks for a menu, and the answer is due a second
 * later - but the end of that press is not always handed back to the part of
 * the view that was pressed. A tap on a channel head arrives as a touch, is
 * ignored by the widget - the head follows the mouse the window makes of it -
 * and the release then belongs to the window rather than to the head. The
 * timer kept running, and the menu it opens came down a second *after* the
 * finger had left: what reads as "a tap opens the menu, only late".
 *
 * The end of a gesture is therefore taken from wherever it is reported. A
 * press only ever asks for the menu while a finger is on the glass, so any
 * release, any cancelled touch, any lost grab answers it.
 */
class HoldWatch : public QObject
{
public:
	static HoldWatch &instance()
	{
		static HoldWatch watch;
		return watch;
	}

	void follow(ViewWidget *widget)
	{
		if (!watched_.contains(widget))
			watched_.append(widget);

		if (!installed_) {
			installed_ = true;
			qApp->installEventFilter(this);
		}
	}

	bool eventFilter(QObject *object, QEvent *event) override
	{
		switch (event->type()) {
		case QEvent::TouchEnd:
		case QEvent::TouchCancel:
		{
			/*
			 * This filter runs on qApp, so it sees the end of a touch
			 * before the widget that is about to answer it does. A
			 * widget the touch ends on answers it in touch_release(),
			 * and that answer needs the pending flag still standing:
			 * it is how the gesture is known to have been a tap, and
			 * clearing it here first turned every tap into nothing.
			 *
			 * Only the widgets the touch did not end on are answered
			 * here - the ones that were pressed and never told.
			 */
			const QList< QPointer<ViewWidget> > watched = watched_;
			for (const QPointer<ViewWidget> &widget : watched)
				if (widget && widget.data() != object)
					widget->end_touch_hold();
			break;
		}

		case QEvent::MouseButtonRelease:
		case QEvent::UngrabMouse:
		case QEvent::WindowDeactivate:
		{
			const QList< QPointer<ViewWidget> > watched = watched_;
			for (const QPointer<ViewWidget> &widget : watched)
				if (widget)
					widget->end_touch_hold();
			break;
		}

		default:
			break;
		}

		return false;
	}

private:
	QList< QPointer<ViewWidget> > watched_;
	bool installed_ = false;
};
}

/*
 * A finger held in place stands for the right button.
 *
 * The menus of the trace - what to rename a channel to, where to put a
 * marker - hang off the right button on a desktop, and a phone has no such
 * button. The menu is opened while the finger is still down, the way a long
 * press answers everywhere else: waiting for it to lift gave no sign of when
 * that was due, and half a second of holding looked exactly like not having
 * held long enough.
 */
void ViewWidget::touch_press(const QPointF &pos)
{
	/*
	 * A bubble that is already open - the options of the channel, the name
	 * of a marker - is that item's menu. A second one on top of it answers
	 * nothing, and the two of them together read as one menu opened over
	 * another.
	 */
	if (QWidget *popup = QApplication::activePopupWidget()) {
		if (popup->isVisible()) {
			end_touch_hold();
			return;
		}
	}

	touch_press_point_ = pos;
	touch_hold_pending_ = true;
	touch_active_ = true;
	touch_moved_ = false;
	touch_hold_fired_ = false;

	HoldWatch::instance().follow(this);

	const int token = ++touch_token_;

	QTimer::singleShot(touch_hold_ms(), this, [this, token]() {
		if (token != touch_token_)
			return;

		/* One menu for one press. */
		end_touch_hold();
		touch_hold_fired_ = true;

		/* The menu is due now: a phone answers the held finger with a
		 * tick, so the press is known to have been long enough before
		 * the menu covers what it was on. */
		pv::platform::haptic_tick();

		const QPoint at = touch_press_point_.toPoint();
		QContextMenuEvent event(QContextMenuEvent::Mouse, at, mapToGlobal(at));
		QApplication::sendEvent(this, &event);
	});
}

void ViewWidget::end_touch_hold()
{
	touch_hold_pending_ = false;
	touch_token_++;
}

int ViewWidget::touch_hold_ms() const
{
	return LongPressMs;
}

void ViewWidget::touch_move(const QPointF &pos)
{
	if ((pos - touch_press_point_).manhattanLength() <= TouchDragTolerance)
		return;

	touch_moved_ = true;

	/* A finger that is going somewhere is dragging the view, not asking for
	 * the menu. */
	end_touch_hold();

	/*
	 * A menu that is already down is taken away as well.
	 *
	 * The press opens it while the finger is still on the glass, and a
	 * finger that goes on to drag a marker is a finger that did not mean to
	 * open anything. Left behind, the menu keeps the window's grabs: the
	 * next tap goes to it rather than to the button under it, and the bar
	 * looks dead until the menu is dismissed.
	 */
	if (auto *popup = QApplication::activePopupWidget(); popup && popup->isVisible())
		popup->close();
}

void ViewWidget::touch_release(const QPointF &pos)
{
	(void)pos;

	/*
	 * A tap on the view is a click, and the view never receives one.
	 *
	 * The widget takes touches, so the platform hands it a touch and not
	 * the mouse it would have made of one. Qt makes that mouse only for a
	 * touch nobody wanted, and this one is answered here - the hold above
	 * uses it - so nothing downstream ever sees a press. What a tap is
	 * meant for is a click on whatever is under it: a row of a decoder
	 * opens and closes on one, a channel is selected on one.
	 *
	 * So the tap is turned into the press and release it stands for, once
	 * it is known to be a tap: no travel beyond the tolerance, and no menu
	 * opened by holding. A press that was held asks for the menu on its
	 * own, and one that moved has dragged the view.
	 */
	const bool was_tap = !touch_moved_ && !touch_hold_fired_
		&& touch_active_;

	touch_active_ = false;

	end_touch_hold();

	if (!was_tap)
		return;

	/*
	 * The press made here is a click, not a finger: it is not watched for
	 * a hold of its own, and the release made below is not either. Without
	 * the guard the pair would be taken for another tap and answered with
	 * another pair.
	 */
	static bool synthesizing = false;
	if (synthesizing)
		return;

	synthesizing = true;

	const QPoint at = touch_press_point_.toPoint();

	QMouseEvent press(QEvent::MouseButtonPress, at, mapToGlobal(at),
		Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(this, &press);

	QMouseEvent release(QEvent::MouseButtonRelease, at, mapToGlobal(at),
		Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(this, &release);

	synthesizing = false;
}

void ViewWidget::touch_cancel()
{
	touch_active_ = false;
	touch_moved_ = false;
	touch_hold_fired_ = false;
	end_touch_hold();
}

bool ViewWidget::event(QEvent *event)
{
	switch (event->type()) {
	case QEvent::TouchBegin:
	case QEvent::TouchUpdate:
	case QEvent::TouchEnd:
	case QEvent::TouchCancel:
	{
		auto *touch = static_cast<QTouchEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		const QList<QTouchEvent::TouchPoint> points = touch->points();
		const QPointF at = points.isEmpty() ? QPointF()
			: points.first().position();
#else
		const QList<QTouchEvent::TouchPoint> points = touch->touchPoints();
		const QPointF at = points.isEmpty() ? QPointF()
			: points.first().pos();
#endif
		if (event->type() == QEvent::TouchBegin)
			touch_press(at);
		else if (event->type() == QEvent::TouchUpdate)
			touch_move(at);
		else if (event->type() == QEvent::TouchEnd)
			touch_release(at);
		else
			touch_cancel();

		if (touch_event(touch))
			return true;
		break;
	}

	default:
		break;
	}

	return QWidget::event(event);
}

void ViewWidget::mousePressEvent(QMouseEvent *event)
{
	assert(event);

	if (event->button() & Qt::LeftButton) {
		if (event->modifiers() & Qt::ShiftModifier)
			view_.show_cursors(false);

		mouse_down_point_ = event->pos();
		mouse_down_offset_ = view_.offset() + event->pos().x() * view_.scale();
		mouse_down_item_ = get_mouse_over_item(event->pos());
		mouse_left_press_event(event);
	}

	/* Don't forward right click events as they will open context menus when
	 * used on trace labels. Those menus prevent ViewWidget::mouseReleaseEvent()
	 * to be triggered upon button release, making mouse_down_item_
	 * hold the last reference to a view item that might have been deleted
	 * from the context menu, preventing it from being freed as intended.
	 * TODO Remove this once context menus are handled separately
	 */
	if (event->button() & Qt::RightButton)
		mouse_down_point_ = event->pos();
}

void ViewWidget::mouseReleaseEvent(QMouseEvent *event)
{
	assert(event);

	/*
	 * The mouse a touch screen produces ends where the finger lifts, and
	 * that is the end of the press as well: a menu due to open on it is not
	 * wanted any more.
	 */
	end_touch_hold();

	if (event->button() & Qt::LeftButton)
		mouse_left_release_event(event);

	mouse_down_point_ = QPoint(INT_MIN, INT_MIN);
	mouse_down_item_ = nullptr;
}

void ViewWidget::keyReleaseEvent(QKeyEvent *event)
{
	// Update mouse_modifiers_ also if modifiers change, but pointer doesn't move
	if ((mouse_point_.x() >= 0) && (mouse_point_.y() >= 0)) // mouse is inside
		mouse_modifiers_ = event->modifiers();
	update();

	/*
	 * A key this widget has no use for is handed on. It arrives accepted, so
	 * a handler that leaves it alone has to say so; left accepted, it stops
	 * at this widget - and the platform's back key is turned into "close
	 * the window" only when nothing on its way took it. With the trace's
	 * header holding the focus, that was every press of back.
	 */
	event->ignore();
}

void ViewWidget::keyPressEvent(QKeyEvent *event)
{
	// Update mouse_modifiers_ also if modifiers change, but pointer doesn't move
	if ((mouse_point_.x() >= 0) && (mouse_point_.y() >= 0)) // mouse is inside
		mouse_modifiers_ = event->modifiers();
	update();

	/* See keyReleaseEvent(): nothing here used the key, so it goes on. */
	event->ignore();
}

void ViewWidget::mouseMoveEvent(QMouseEvent *event)
{
	assert(event);
	mouse_point_ = event->pos();
	mouse_modifiers_ = event->modifiers();

	if (!event->buttons())
		item_hover(get_mouse_over_item(event->pos()), event->pos());
	if (event->buttons() & Qt::LeftButton) {
		/* Whatever the finger is doing, it is not resting on a channel
		 * head any more. Only a gesture that is really on the glass is
		 * followed here: a mouse dragged across the view has no press
		 * point of its own here, and the one left over from an earlier
		 * touch would close an open pop-up as the pointer went by. */
		if (touch_active_)
			touch_move(event->pos());

		if (event->modifiers() & Qt::ShiftModifier) {
			// Cursor drag
			pv::util::Timestamp current_offset = view_.offset() + event->pos().x() * view_.scale();
			const int drag_distance = qAbs(current_offset.convert_to<double>() -
				mouse_down_offset_.convert_to<double>()) / view_.scale();

			if (drag_distance > QApplication::startDragDistance()) {
				view_.show_cursors(true);
				view_.set_cursors(mouse_down_offset_, current_offset);
			} else
				view_.show_cursors(false);
		} else {
			if (!item_dragging_) {				
				if ((event->pos() - mouse_down_point_).manhattanLength() <
					QApplication::startDragDistance())
					return;
				if (!accept_drag())
					return;

				item_dragging_ = true;
			}
			// Do the drag
			QPoint pos = event->pos() - mouse_down_point_;
			new_offset_ = (double)view_.offset() - pos.x() * view_.scale();
			drag_items(pos);
		}
	}
	// Force a repaint of the widget to update highlighted parts
	update();
}

void ViewWidget::leaveEvent(QEvent*)
{
	bool cursor_above_widget = rect().contains(mapFromGlobal(QCursor::pos()));

	// We receive leaveEvent also when the widget loses focus even when
	// the mouse cursor hasn't moved at all - e.g. when the popup shows.
	// However, we don't want to reset mouse_position_ when the mouse is
	// still above this widget as doing so would break the context menu
	if (!cursor_above_widget)
		mouse_point_ = QPoint(INT_MIN, INT_MIN);

	mouse_modifiers_ = Qt::NoModifier;
	item_hover(nullptr, QPoint());

	update();
}

} // namespace trace
} // namespace views
} // namespace pv
