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

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <QDateTime>
#include "signal.hpp"
#include "view.hpp"
#include "viewitempaintparams.hpp"
#include "viewport.hpp"

#include <pv/session.hpp>

#include <QPainterPath>
#include <QMouseEvent>
#include <QFormLayout>
#include <QLabel>
#include <QStringList>
#include "pv/widgets/popup.hpp"
#include <QNativeGestureEvent>
#include <QScreen>
#include <QWindow>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QInputDevice>
#endif

#include <QDebug>

using std::abs;
using std::back_inserter;
using std::copy;
using std::dynamic_pointer_cast;
using std::none_of; // NOLINT. Used in assert()s.
using std::shared_ptr;
using std::stable_sort;
using std::vector;
extern QPoint pos_;
namespace pv {
namespace views {
namespace trace {
const QColor LightBlue = QColor(17, 133, 209, 200);
const QColor Gray = QColor(200, 200, 200, 200);
const QColor Orange = QColor(238, 178, 17, 255);

/* The touch points of an event, and where one of them is: Qt 6 asks for
 * points() and position(), Qt 5 has neither of the two. */
static QList<QTouchEvent::TouchPoint> touch_points(const QTouchEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	return event->points();
#else
	return event->touchPoints();
#endif
}

static QPointF touch_point_position(const QTouchEvent::TouchPoint &point)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	return point.position();
#else
	return point.pos();
#endif
}

/* Qt 6 reports the state as QEventPoint::State, Qt 5 as
 * Qt::TouchPointState. The values are the same, the types are not, and
 * comparing the two makes the compiler warn; an int compares cleanly
 * with the Qt::TouchPoint* constants on both. */
static int touch_point_state(const QTouchEvent::TouchPoint &point)
{
	return static_cast<int>(point.state());
}

/* One wheel notch, in the eighths of a degree Qt counts in. */
static constexpr int kWheelNotch = 120;

/* Two-finger vertical scrolling: the share of the viewport height that
 * one wheel notch moves the channels. Proportional to the viewport so
 * the same gesture scrolls the same amount of the view on every screen
 * size and density. */
static constexpr double kTouchScrollPerNotch = 1.0 / 24.0;
Viewport::Viewport(View &parent) :
	ViewWidget(parent),
	pinch_zoom_active_(false)
{
	setAutoFillBackground(true);
	setBackgroundRole(QPalette::Base);

	// Set up settings and event handlers
	GlobalSettings settings;
	allow_vertical_dragging_ = settings.value(GlobalSettings::Key_View_AllowVerticalDragging).toBool();

	GlobalSettings::add_change_handler(this);
}

Viewport::~Viewport()
{
	GlobalSettings::remove_change_handler(this);
}

shared_ptr<ViewItem> Viewport::get_mouse_over_item(const QPoint &pt)
{
	const ViewItemPaintParams pp(rect(), view_.scale(), view_.offset());
	const vector< shared_ptr<ViewItem> > items(this->items());
	for (auto i = items.rbegin(); i != items.rend(); i++)
		if ((*i)->enabled() && (*i)->hit_box_rect(pp).contains(pt))
			return *i;
	return nullptr;
}

void Viewport::item_hover(const shared_ptr<ViewItem> &item, QPoint pos)
{
	if (item && item->is_draggable(pos))
		setCursor(dynamic_pointer_cast<ViewItem>(item) ?
			Qt::SizeHorCursor : Qt::SizeVerCursor);
	else
		unsetCursor();
}

shared_ptr<ViewItem> Viewport::marker_at(const QPoint &pt)
{
	const vector< shared_ptr<TimeItem> > items(view_.time_items());

	/* The one drawn on top is the one the finger can see. */
	for (auto i = items.rbegin(); i != items.rend(); i++) {
		if (!(*i)->enabled())
			continue;

		if ((*i)->hit_box_rect(
				ViewItemPaintParams(rect(), view_.scale(), view_.offset()))
				.contains(pt))
			return *i;
	}

	return nullptr;
}

void Viewport::drag()
{
	drag_offset_ = view_.offset();

	if (allow_vertical_dragging_)
		drag_v_offset_ = view_.owner_visual_v_offset();
}

void Viewport::drag_by(const QPoint &delta)
{
	if (drag_offset_ == boost::none)
		return;

	view_.set_scale_offset(view_.scale(),
		(*drag_offset_ - delta.x() * view_.scale()));

	if (allow_vertical_dragging_)
		view_.set_v_offset(-drag_v_offset_ - delta.y());

	bezier_start_ = QPointF(0,0);
}

void Viewport::drag_by_vertical(const QPoint &delta)
{
	if (drag_offset_ == boost::none || !allow_vertical_dragging_)
		return;

	view_.set_v_offset(-drag_v_offset_ - delta.y());
	bezier_start_ = QPointF(0,0);
}

void Viewport::drag_release()
{
	drag_offset_ = boost::none;
}

vector< shared_ptr<ViewItem> > Viewport::items()
{
	vector< shared_ptr<ViewItem> > items;
	const vector< shared_ptr<ViewItem> > view_items(
		view_.list_by_type<ViewItem>());
	copy(view_items.begin(), view_items.end(), back_inserter(items));
	const vector< shared_ptr<TimeItem> > time_items(view_.time_items());
	copy(time_items.begin(), time_items.end(), back_inserter(items));
	return items;
}

bool Viewport::touch_event(QTouchEvent *event)
{
	const QList<QTouchEvent::TouchPoint> touchPoints = touch_points(event);

	/*
	 * A finger that comes down on a mark carries that mark.
	 *
	 * A mark is a line a few pixels wide, and a hand travels a little
	 * sideways while it goes up or down: the press was taken for a drag of
	 * the page, and the traces scrolled under the finger while the mark it
	 * meant to move stayed put. The mark takes the gesture instead, and the
	 * page keeps still until the finger is lifted.
	 */
	if (touchPoints.count() == 1) {
		const QTouchEvent::TouchPoint &point = touchPoints.first();
		const QPointF position = touch_point_position(point);

		if (touch_point_state(point) == Qt::TouchPointPressed) {
			touch_marker_ = marker_at(position.toPoint());
			if (touch_marker_)
				view_.grab_marker(touch_marker_);
		}

		if (touch_marker_) {
			if (touch_point_state(point) == Qt::TouchPointReleased) {
				view_.grab_marker(nullptr);
				touch_marker_ = nullptr;
			} else if (touch_point_state(point) == Qt::TouchPointMoved) {
				/* The mark follows the finger across the capture, and
				 * nothing else moves with it. */
				view_.move_grabbed_marker(position.x());
			}

			return true;
		}
	}

	/*
	 * A finger has no scroll wheel and no middle button, so one finger
	 * drags the page - along the time axis, or down the channels - while
	 * two pinch the scale.
	 */
	if (touchPoints.count() == 1) {
		const QTouchEvent::TouchPoint &point = touchPoints.first();
		const QPointF position = touch_point_position(point);

		switch (touch_point_state(point)) {
		case Qt::TouchPointPressed:
			touch_drag_point_ = position;
			touch_dragging_ = true;
			touch_axis_ = -1;
			break;

		case Qt::TouchPointMoved:
			if (touch_dragging_) {
				const QPointF delta = position - touch_drag_point_;

				/*
				 * A finger never travels along one axis only, and the
				 * few pixels of drift it carries while the trace is
				 * panned would drag the channels with it. The gesture
				 * picks an axis once, and keeps it until the finger is
				 * lifted.
				 */
				if (touch_axis_ < 0) {
					if (qAbs(delta.x()) < 4.0 && qAbs(delta.y()) < 4.0)
						break;

					if (qAbs(delta.y()) > qAbs(delta.x())) {
						/* The setting that allows vertical dragging
						 * speaks for the finger too: turned off, a
						 * vertical drag moves nothing at all. */
						touch_axis_ = allow_vertical_dragging_ ? 1 : 2;
					} else {
						touch_axis_ = 0;
					}
				}

				if (touch_axis_ == 2)
					break;

				if (touch_axis_ == 1) {
					if (qAbs(delta.y()) < 1.0)
						break;

					/* The channels follow the finger: it drags the page
					 * rather than the scroll bar. */
					view_.set_v_offset(-view_.owner_visual_v_offset()
						- qRound(delta.y()));
				} else {
					if (qAbs(delta.x()) < 1.0)
						break;

					/* The page follows the finger up to its ends and no
					 * further: dragged past the last sample, the trace
					 * would leave the screen empty beside the capture. */
					const double span = view_.scale() * view_.viewport_width();
					const double last = view_.current_max_offset_ - span;
					double offset = (double)(view_.offset()
						- delta.x() * view_.scale());

					offset = std::max(0.0, std::min(last > 0.0 ? last : 0.0, offset));

					view_.set_scale_offset(view_.scale(), offset);
				}

				touch_drag_point_ = position;
			}
			break;

		case Qt::TouchPointReleased:
			touch_dragging_ = false;
			touch_axis_ = -1;
			break;

		default:
			break;
		}

		return true;
	}

	touch_dragging_ = false;
	touch_axis_ = -1;

	if (touchPoints.count() != 2) {
		pinch_zoom_active_ = false;
		return false;
	}
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	if (event->device()->type() == QInputDevice::DeviceType::TouchPad) {
#else
	if (event->device()->type() == QTouchDevice::TouchPad) {
#endif
		return false;
	}

	const QTouchEvent::TouchPoint &touchPoint0 = touchPoints.first();
	const QTouchEvent::TouchPoint &touchPoint1 = touchPoints.last();

	if (!pinch_zoom_active_ ||
	    (event->touchPointStates() & Qt::TouchPointPressed)) {
		pinch_offset0_ = (view_.offset() + view_.scale() * touch_point_position(touchPoint0).x()).convert_to<double>();
		pinch_offset1_ = (view_.offset() + view_.scale() * touch_point_position(touchPoint1).x()).convert_to<double>();
		pinch_zoom_active_ = true;
	}

	double w = touch_point_position(touchPoint1).x() - touch_point_position(touchPoint0).x();
	if (abs(w) >= 1.0) {
		const double scale =
			fabs((pinch_offset1_ - pinch_offset0_) / w);
		double offset = pinch_offset0_ - touch_point_position(touchPoint0).x() * scale;
		if (scale > 0)
			view_.set_scale_offset(scale, offset);
	}

	if (event->touchPointStates() & Qt::TouchPointReleased) {
		pinch_zoom_active_ = false;

		if (touch_point_state(touchPoint0) == Qt::TouchPointReleased) {
			// Primary touch released
			drag_release();
		} else {
			// Update the mouse down fields so that continued
			// dragging with the primary touch will work correctly
			mouse_down_point_ = touch_point_position(touchPoint0).toPoint();
			drag();
		}
	}

	return true;
}

void CalcVertexes(double startX, double startY, double endX, double endY, double& x1, double& y1, double& x2, double& y2)
{
    double arrowLength = 7;  
    double arrowDegrees = 0.5;  
    double angle = atan2(endY - startY, endX - startX) + 3.1415926;
    x1 = endX + arrowLength * cos(angle - arrowDegrees);
    y1 = endY + arrowLength * sin(angle - arrowDegrees);
    x2 = endX + arrowLength * cos(angle + arrowDegrees);
    y2 = endY + arrowLength * sin(angle + arrowDegrees);
}

void Viewport::paintEvent(QPaintEvent*)
{
    typedef void (ViewItem::*LayerPaintFunc)(
        QPainter &p, ViewItemPaintParams &pp);
    LayerPaintFunc layer_paint_funcs[] = {
        &ViewItem::paint_back, &ViewItem::paint_mid,
        &ViewItem::paint_fore, nullptr};
    vector< shared_ptr<ViewItem> > row_items(view_.list_by_type<ViewItem>());
    assert(none_of(row_items.begin(), row_items.end(),
        [](const shared_ptr<ViewItem> &r) { return !r; }));
    stable_sort(row_items.begin(), row_items.end(),
        [](const shared_ptr<ViewItem> &a, const shared_ptr<ViewItem> &b) {
            return a->drag_point(QRect()).y() < b->drag_point(QRect()).y(); });
    const vector< shared_ptr<TimeItem> > time_items(view_.time_items());
    assert(none_of(time_items.begin(), time_items.end(),
        [](const shared_ptr<TimeItem> &t) { return !t; }));

    QPainter p(this);
	
    // Disable antialiasing for high‑DPI displays
    bool use_antialiasing =
        window()->windowHandle()->screen()->devicePixelRatio() < 2.0;
    p.setRenderHint(QPainter::Antialiasing, use_antialiasing);

    for (LayerPaintFunc *paint_func = layer_paint_funcs;
            *paint_func; paint_func++) {
        ViewItemPaintParams time_pp(rect(), view_.scale(), view_.offset());
        for (const shared_ptr<TimeItem>& t : time_items)
            (t.get()->*(*paint_func))(p, time_pp);
        
        ViewItemPaintParams row_pp(rect(), view_.scale(), view_.offset());
        for (const shared_ptr<ViewItem>& r : row_items)
            (r.get()->*(*paint_func))(p, row_pp);
    }

	GlobalSettings settings;
	QColor color_show = settings.current_theme_is_dark() ? Qt::yellow : Qt::red;

    if (bezier_start_ !=  QPointF(0,0) && bezier_end_ != QPointF(0,0)) {
        p.setRenderHint(QPainter::Antialiasing);

        p.setPen(QPen(color_show, 1));
        p.drawEllipse(bezier_start_, 2, 2);
        p.drawEllipse(bezier_end_, 2, 2);

        QPointF midPoint((bezier_start_.x() + bezier_end_.x()) / 2,
                         (bezier_start_.y() + bezier_end_.y()) / 2);
        double dx = bezier_end_.x() - bezier_start_.x();
        double dy = bezier_end_.y() - bezier_start_.y();
        double distance = qMin(qAbs(dx), qAbs(dy)) / 2.0;
        double len = std::sqrt(dx*dx + dy*dy);

        if(len > 1e-9) // Guard against division by zero
        {
            QPointF controlPoint1(midPoint.x() - dy / len * distance,
                                  midPoint.y() + dx / len * distance);
            QPointF controlPoint2(midPoint.x() + dy / len * distance,
                                  midPoint.y() - dx / len * distance);

            QPainterPath path;
            path.moveTo(bezier_start_);
            path.cubicTo(controlPoint1, controlPoint2, bezier_end_);
            p.setPen(QPen(color_show, 1.5));
            p.drawPath(path);
        }

        int typical_width = p.boundingRect(0, 0, INT_MAX, INT_MAX,
            Qt::AlignLeft | Qt::AlignTop, bezier_width_).width();
        typical_width = typical_width + 50;
        const double width = this->width();
        const double height = view_.viewport()->height();
        const double left = view_.hover_point().x();
        const double top = view_.hover_point().y();
        const double right = left + typical_width;
        const double bottom = top + 20;
        QPointF org_pos = QPointF(right > width ? left - typical_width : left,
                                   bottom > height ? top - 20 : top);
        QRectF measure_rect = QRectF(org_pos.x(), org_pos.y(), (double)typical_width, 20.0);

        p.setPen(Qt::NoPen);
        p.setBrush(settings.current_theme_is_dark() ? LightBlue : Gray);
        p.drawRect(measure_rect);
        p.setPen(settings.current_theme_is_dark() ? Orange : Qt::black);
        p.drawText(measure_rect, Qt::AlignRight | Qt::AlignVCenter,
            tr("Width: ") + bezier_width_);
    }
    else if (measure_end_ != QPointF(0,0)) {
        p.setPen(QPen(color_show, 1));
        QLineF l1(measure_start_, measure_end_);
        p.drawLine(l1);

        double x1, y1, x2, y2;
        CalcVertexes(measure_start_.x(), measure_start_.y(), measure_end_.x(), measure_end_.y(), x1, y1, x2, y2);
        p.drawLine(measure_end_.x(), measure_end_.y(), x1, y1);
        p.drawLine(measure_end_.x(), measure_end_.y(), x2, y2);
        CalcVertexes(measure_end_.x(), measure_end_.y(), measure_start_.x(), measure_start_.y(), x1, y1, x2, y2);
        p.drawLine(measure_start_.x(), measure_start_.y(), x1, y1);
        p.drawLine(measure_start_.x(), measure_start_.y(), x2, y2);

        int typical_width = p.boundingRect(0, 0, INT_MAX, INT_MAX,
            Qt::AlignLeft | Qt::AlignTop, width_).width();
        typical_width = std::max(typical_width, p.boundingRect(0, 0, INT_MAX, INT_MAX,
            Qt::AlignLeft | Qt::AlignTop, period_).width());
        typical_width = std::max(typical_width, p.boundingRect(0, 0, INT_MAX, INT_MAX,
            Qt::AlignLeft | Qt::AlignTop, freq_).width());
        typical_width = std::max(typical_width, p.boundingRect(0, 0, INT_MAX, INT_MAX,
            Qt::AlignLeft | Qt::AlignTop, duty_cycle_).width());
        typical_width = typical_width + 100;

        const double width = this->width();
        const double height = view_.viewport()->height();
        const double left = view_.hover_point().x();
        const double top = view_.hover_point().y();
        const double right = left + typical_width;
        const double bottom = top + 80;
        QPointF org_pos = QPointF(right > width ? left - typical_width : left,
                                   bottom > height ? top - 80 : top);

        QRectF measure_rect = QRectF(org_pos.x(), org_pos.y(), (double)typical_width, 80.0);
        QRectF measure1_rect = QRectF(org_pos.x(), org_pos.y(), (double)typical_width, 20.0);
        QRectF measure2_rect = QRectF(org_pos.x(), org_pos.y() + 20, (double)typical_width, 20.0);
        QRectF measure3_rect = QRectF(org_pos.x(), org_pos.y() + 40, (double)typical_width, 20.0);
        QRectF measure4_rect = QRectF(org_pos.x(), org_pos.y() + 60, (double)typical_width, 20.0);

        p.setBrush(color_show);
        p.drawEllipse(measure_mid_, 2, 2);
        p.setPen(Qt::NoPen);
        p.setBrush(settings.current_theme_is_dark() ? LightBlue : Gray);
        p.drawRect(measure_rect);
        p.setPen(settings.current_theme_is_dark() ? Orange : Qt::black);
        p.drawText(measure1_rect, Qt::AlignRight | Qt::AlignVCenter, tr("Width: ") + width_ + " ");
        p.drawText(measure2_rect, Qt::AlignRight | Qt::AlignVCenter, tr("Period: ") + period_ + " ");
        p.drawText(measure3_rect, Qt::AlignRight | Qt::AlignVCenter, tr("Frequency: ") + freq_ + " ");
        p.drawText(measure4_rect, Qt::AlignRight | Qt::AlignVCenter, tr("Duty Cycle: ") + duty_cycle_ + " ");
    }

    if (!memory_note_.isEmpty()) {
        QFont note_font = font();
        note_font.setPointSizeF(note_font.pointSizeF() * 0.85);
        p.setFont(note_font);
        p.setPen(memory_note_over_
            ? QColor(0xC0, 0x30, 0x30)
            : (settings.current_theme_is_dark() ? QColor(0xB4, 0xB4, 0xB4)
                                                : QColor(0x60, 0x60, 0x60)));

        p.drawText(memory_note_geometry(),
                   Qt::AlignRight | Qt::AlignVCenter, memory_note_);
    }

    p.end(); // Call end() only once, at the end of the function
}

void Viewport::mouseDoubleClickEvent(QMouseEvent *event)
{
	assert(event);

	// if (event->buttons() & Qt::LeftButton)
	// 	view_.zoom(2.0, event->x());
	// else if (event->buttons() & Qt::RightButton)
	// 	view_.zoom(-2.0, event->x());
	bezier_start_ = QPointF(0,0);
	add_rule_flag(event);
}

void Viewport::set_memory_note(const QString &text, bool over,
		const QStringList &labels, const QStringList &values)
{
	if (memory_note_ == text && memory_note_over_ == over &&
			memory_note_labels_ == labels &&
			memory_note_values_ == values)
		return;

	memory_note_ = text;
	memory_note_over_ = over;
	memory_note_labels_ = labels;
	memory_note_values_ = values;
	update();
}

QRect Viewport::memory_note_geometry() const
{
	if (memory_note_.isEmpty())
		return QRect();

	QFont note_font = font();
	note_font.setPointSizeF(note_font.pointSizeF() * 0.85);
	const QFontMetrics metrics(note_font);
	const int note_width = metrics.boundingRect(memory_note_).width();
	const int note_height = metrics.height();

	return QRect(width() - note_width - 8, height() - note_height - 5,
		note_width, note_height);
}

bool Viewport::memory_note_contains(const QPoint &pos) const
{
	return !memory_note_labels_.isEmpty() &&
		memory_note_geometry().contains(pos);
}

void Viewport::show_memory_note_popup()
{
	using pv::widgets::Popup;

	if (memory_note_labels_.isEmpty())
		return;

	/*
	 * The same bubble a channel label opens: a Popup with a form in it,
	 * anchored above the note since the note sits in the lower right
	 * corner. A fresh one per click, so it always shows the numbers of
	 * the window that has just gone by.
	 */
	/*
	 * One bubble at a time: a second click replaces the first rather than
	 * stacking another on top of it.
	 */
	const QList<Popup *> open = findChildren<Popup *>(QString(),
		Qt::FindDirectChildrenOnly);
	for (Popup *old : open)
		old->close();

	Popup *const popup = new Popup(this);

	/*
	 * Android adds the inset of the system bars on that side to the
	 * contents margins of a window, and the left inset went on top of the
	 * bubble's own margin: the form was handed that much less than it
	 * asked for and the value column was cut short at the end. The dialogs
	 * and the bubble of the tab bar turn the insets off the same way.
	 */
	popup->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);

	const QRect note = memory_note_geometry();
	popup->set_position(mapToGlobal(QPoint(note.center().x(), note.top())),
		Popup::Top);

	/*
	 * The width each label's words take is told to the labels: a value is
	 * not cut off at the end, and one that does not fit the screen even so
	 * is wrapped rather than cut. The metrics of the phone's font run a
	 * little short of what is painted, so a glyph of slack goes on top.
	 */
	const QFontMetrics metrics(popup->font());
	const QMargins frame = popup->contentsMargins();
	const QScreen *const screen = this->screen();
	const int gap = metrics.horizontalAdvance(QLatin1String("  "));
	const int cap = screen ? screen->availableGeometry().width() * 9 / 10 : 1200;
	const int room = qMax(200, cap - frame.left() - frame.right() - gap * 4);

	QFormLayout *const form = new QFormLayout();
	form->setSizeConstraint(QLayout::SetMinAndMaxSize);
	for (int i = 0;
			i < memory_note_labels_.size() && i < memory_note_values_.size();
			i++) {
		const QString name = memory_note_labels_.at(i);
		const QString text = memory_note_values_.at(i);

		QLabel *const label = new QLabel(name, popup);
		QLabel *const value = new QLabel(text, popup);
		value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		value->setTextInteractionFlags(Qt::TextSelectableByMouse);

		const int w = metrics.horizontalAdvance(name) + gap
			+ metrics.horizontalAdvance(text);
		label->setMinimumWidth(metrics.horizontalAdvance(name) + gap);
		if (w > room) {
			value->setWordWrap(true);
			value->setFixedWidth(qMax(40, room
				- metrics.horizontalAdvance(name) - gap));
		} else {
			value->setMinimumWidth(metrics.horizontalAdvance(text)
				+ gap + metrics.height());
		}

		form->addRow(label, value);
	}
	popup->setLayout(form);

	connect(popup, SIGNAL(closed()), popup, SLOT(deleteLater()));
	popup->show();
}

void Viewport::wheelEvent(QWheelEvent *event)
{
	assert(event);

	const QPoint angle_delta = event->angleDelta();
	const QPoint pixel_delta = event->pixelDelta();

	/*
	 * A touchpad does not turn a wheel. Two fingers sliding arrive with
	 * pixel deltas, and a pinch arrives as the control key plus a wheel
	 * event; reading both as wheel turns would move the wave when the hand
	 * means to magnify it. The mouse keeps the mapping it always had: a
	 * bare wheel zooms, the control key zooms as well, and the shift key
	 * scrolls the channels. The old control key scroll is what a pinch now
	 * needs, hence the move to shift.
	 */
	const bool touchpad = !pixel_delta.isNull();

	if (touchpad && !(event->modifiers() & Qt::ControlModifier)) {
		const double scale = view_.scale();

		view_.set_scale_offset(scale,
			view_.offset() - pixel_delta.x() * scale);

		/* Two fingers sliding up or down scroll the channels; across, they
		 * move through time (the line above). The vertical step is a fixed
		 * share of the viewport height per wheel notch (the Android bridge
		 * sends one notch, 120 eighths of a degree, as the pixel delta of a
		 * two-finger slide), so the gesture carries the same distance on
		 * every screen size and density. A desktop touchpad reports its
		 * pixel delta in pixels and scrolls at the matching slow rate. */
		if (pixel_delta.y() != 0) {
			const double per_pixel = height() * kTouchScrollPerNotch / kWheelNotch;
			view_.set_v_offset(-view_.owner_visual_v_offset()
				- qRound(pixel_delta.y() * per_pixel));
		}
	} else if (angle_delta.y() != 0) {
		const int delta = angle_delta.y();

		if (event->modifiers() & Qt::ShiftModifier) {
			// The shift key scrolls the channels up and down
			view_.set_v_offset(-view_.owner_visual_v_offset() -
				(delta * height()) / (8 * 120));
		} else {
			// Vertical scrolling is interpreted as zooming in/out
			double steps = delta / 250.0;
			double scale = view_.scale() * pow(2.0, -steps);
			const int cursor_x = static_cast<int>(event->position().x());
			pv::util::Timestamp cursor_offset = view_.offset() + view_.scale() * cursor_x;
			pv::util::Timestamp new_scale = std::max(std::min(scale, view_.current_max_scale_), 1e-12);
			pv::util::Timestamp new_offset = cursor_offset - new_scale * cursor_x;
			new_offset = std::max(0.00, std::min((double)(view_.current_max_offset_ - new_scale * view_.viewport_width()), (double)new_offset));

			// if ((double)new_offset + new_scale * view_.viewport_width() > view_.current_max_offset_){
			// 	new_offset = view_.current_max_offset_ - new_scale * view_.viewport_width();
			// }
			// if (new_offset < 0){
			// 	new_offset = 0;
			// }
			view_.set_scale_offset((double)new_scale, new_offset);
		}
	} else if (angle_delta.x() != 0) {
		// Horizontal scrolling is interpreted as moving left/right
		const int delta = angle_delta.x();
		view_.set_scale_offset(view_.scale(),
			delta * view_.scale() + view_.offset());
	}
	if (bezier_start_ != QPointF(0,0)) {
		float new_point_x = view_.update_bezier_start();
		bezier_start_.setX(new_point_x);
		bezier_end_ = view_.hover_point();
		SetMeasurePoint(QPointF(0, 0), QPointF(0, 0), QPointF(0, 0));
	} else {
		view_.renew_measure();
	}

	event->accept();
}

bool Viewport::event(QEvent *event)
{
	if (event->type() == QEvent::NativeGesture) {
		QNativeGestureEvent *gesture =
			static_cast<QNativeGestureEvent *>(event);

		if (gesture->gestureType() == Qt::ZoomNativeGesture) {
			/*
			 * The system reports a fraction of the current scale, while
			 * View::zoom takes steps of 1.2 per unit. Converting one into
			 * the other keeps a pinch and a wheel turn agreeing on what a
			 * given amount of magnification means.
			 */
			const double factor = 1.0 + gesture->value();

			if (factor > 0.0) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
				const int x = (int)gesture->position().x();
#else
				const int x = gesture->pos().x();
#endif
				view_.zoom(std::log(factor) / std::log(1.2), x);
			}

			return true;
		}
	}

	/*
	 * Back through ViewWidget rather than straight to QWidget: it is the one
	 * that hands touch events to touch_event(), and going around it would
	 * drop every touch a screen sends.
	 */
	if (event->type() == QEvent::TouchBegin ||
		event->type() == QEvent::TouchUpdate ||
		event->type() == QEvent::TouchEnd ||
		event->type() == QEvent::TouchCancel) {
		QTouchEvent *touch = static_cast<QTouchEvent *>(event);
		const QList<QTouchEvent::TouchPoint> points = touch_points(touch);
		const QPointF at = points.isEmpty() ? QPointF()
			: touch_point_position(points.first());

		/* Held in place, a finger stands for the right button; the menu it
		 * opens is the one the desktop opens there. */
		if (event->type() == QEvent::TouchBegin)
			touch_press(at);
		else if (event->type() == QEvent::TouchUpdate)
			touch_move(at);
		else if (event->type() == QEvent::TouchEnd)
			touch_release(at);

		if (event->type() == QEvent::TouchCancel) {
			touch_cancel();
			if (touch_marker_) {
				view_.grab_marker(nullptr);
				touch_marker_ = nullptr;
			}
			touch_dragging_ = false;
			touch_axis_ = -1;
			pinch_zoom_active_ = false;
			return true;
		}

		if (touch_event(touch))
			return true;
	}

	return ViewWidget::event(event);
}

void Viewport::on_setting_changed(const QString &key, const QVariant &value)
{
	if (key == GlobalSettings::Key_View_AllowVerticalDragging)
		allow_vertical_dragging_ = value.toBool();
	// allow_vertical_dragging_ = false;
}

void Viewport::SetMeasurePoint(QPointF q1, QPointF q2, QPointF q3)
{
	measure_start_ = q1;
	measure_mid_ = q2;
	measure_end_ = q3;
}


} // namespace trace
} // namespace views
} // namespace pv
