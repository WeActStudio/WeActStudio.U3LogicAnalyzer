/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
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

#ifndef PULSEVIEW_PV_VIEWS_TRACE_VIEWPORT_HPP
#define PULSEVIEW_PV_VIEWS_TRACE_VIEWPORT_HPP

#include <boost/optional.hpp>

#include <QPoint>
#include <QTimer>
#include <QTouchEvent>

/* QWidget before glib/Qt-unrelated headers: macOS defines a 'signals' macro
 * in sys/signal.h (pulled in transitively) that breaks Q_SIGNALS. */
#include "viewwidget.hpp"

#include <pv/globalsettings.hpp>

#include "pv/util.hpp"

#if defined(Q_OS_MAC) || defined(__APPLE__)
# ifdef add_rule
#  undef add_rule
# endif
# ifdef delete_rule
#  undef delete_rule
# endif
#endif

using std::shared_ptr;
using std::vector;

class QPainter;
class QPaintEvent;
class Session;

namespace pv {
namespace views {
namespace trace {

class View;

class Viewport : public ViewWidget, public GlobalSettingsInterface
{
	Q_OBJECT

Q_SIGNALS:
	void add_rule_flag(QMouseEvent *event);

public:
	explicit Viewport(View &parent);
	~Viewport();

	/**
	 * Gets the first view item which has a hit-box that contains @c pt .
	 * @param pt the point to search with.
	 * @return the view item that has been found, or and empty
	 *   @c shared_ptr if no item was found.
	 */
	shared_ptr<ViewItem> get_mouse_over_item(const QPoint &pt);
	void SetMeasurePoint(QPointF q1, QPointF q2, QPointF q3);
	
private:
	/**
	 * Indicates when a view item is being hovered over.
	 * @param item The item that is being hovered over, or @c nullptr
	 * if no view item is being hovered over.
	 */
	void item_hover(const shared_ptr<ViewItem> &item, QPoint pos);

	/**
	 * The mark a finger has come down on, if it landed on one.
	 *
	 * A mark is what the trace is read with, and a press on it means to
	 * carry it; the page would otherwise take the gesture for a drag of
	 * its own and scroll the traces under a finger that was moving the
	 * mark.
	 */
	shared_ptr<ViewItem> marker_at(const QPoint &pt);

	/**
	 * Sets this item into the dragged state.
	 */
	void drag();

	/**
	 * Drag the background by the delta offset.
	 * @param delta the drag offset in pixels.
	 */
	void drag_by(const QPoint &delta);

	/**
	 * Drag the background vertically only.
	 * @param delta the drag offset in pixels.
	 */
	void drag_by_vertical(const QPoint &delta);

	/**
	 * Sets this item into the un-dragged state.
	 */
	void drag_release();

	/**
	 * Gets the items in the view widget.
	 */
	vector< shared_ptr<ViewItem> > items();

	/**
	 * Handles touch begin update and end events.
	 * @param e the event that triggered this handler.
	 */
	bool touch_event(QTouchEvent *event);

	void paintEvent(QPaintEvent *event);

	void mouseDoubleClickEvent(QMouseEvent *event);

	void wheelEvent(QWheelEvent *event);

public:
	/**
	 * Shows what the capture as configured would cost in memory, in the
	 * lower right corner. \a over marks it as more than the machine has
	 * free; the note informs and never stops a capture, because a signal
	 * that holds its level needs far less than the worst case it names.
	 */
	void set_memory_note(const QString &text, bool over,
		const QStringList &labels = QStringList(),
		const QStringList &values = QStringList());

	/*
	 * True when a click at \a pos lands on the memory note. The note is
	 * painted text, not a widget, so the view asks this before it treats
	 * the press as a click into the trace.
	 */
	bool memory_note_contains(const QPoint &pos) const;

	/*
	 * The details behind the note - the driver's last statistics window
	 * and the memory figures - as a bubble like the one a channel label
	 * opens, anchored above the note.
	 */
	void show_memory_note_popup();

private:
	/**
	 * Catches the system's own trackpad gestures, which arrive as native
	 * gesture events rather than as wheel events.
	 */
	bool event(QEvent *event);

	void on_setting_changed(const QString &key, const QVariant &value);
private:
	boost::optional<pv::util::Timestamp> drag_offset_;
	int drag_v_offset_;
	bool allow_vertical_dragging_;

	double pinch_offset0_;
	double pinch_offset1_;
	bool pinch_zoom_active_;
	QPointF touch_drag_point_;
	bool touch_dragging_ = false;
	/* The mark the finger is carrying, if the press landed on one. */
	shared_ptr<ViewItem> touch_marker_;
	/* Which way the finger decided to go: -1 until it has moved far enough
	 * to tell, then 0 across the time axis, 1 down the channels, and 2 for
	 * a vertical drag that the settings do not allow. */
	int touch_axis_ = -1;
	QPointF measure_start_, measure_mid_, measure_end_;

	/*
	 * Where the note is painted: the lower right corner, in the font the
	 * paint lays it out with. Worked out from the text whenever it is
	 * asked, so a click that lands between a new note and the repaint that
	 * shows it is still judged against the note that is on screen.
	 */
	QRect memory_note_geometry() const;

	QString memory_note_;
	bool memory_note_over_ = false;
	QStringList memory_note_labels_, memory_note_values_;
	

public:
	QString width_;
	QString period_;
	QString freq_;
	QString duty_cycle_;
	QPointF bezier_start_, bezier_end_;
	QString bezier_width_;
};

} // namespace trace
} // namespace views
} // namespace pv

#endif // PULSEVIEW_PV_VIEWS_TRACE_VIEWPORT_HPP
