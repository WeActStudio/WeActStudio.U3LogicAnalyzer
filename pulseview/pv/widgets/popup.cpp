/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2013 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#include <QApplication>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QScreen>
#else
#include <QDesktopWidget>
#endif
#include <QLineEdit>
#include <QScrollBar>
#include <QStyle>
#include <QtGui>

#include "popup.hpp"

#include "pv/platform_hooks.hpp"

using std::max;
using std::min;

namespace pv {
namespace widgets {

const unsigned int Popup::ArrowLength = 10;
const unsigned int Popup::ArrowOverlap = 3;
const unsigned int Popup::MarginWidth = 6;


QWidthAdjustingScrollArea::QWidthAdjustingScrollArea(QWidget* parent) :
	QScrollArea(parent)
{
}

void QWidthAdjustingScrollArea::setWidget(QWidget* w)
{
	QScrollArea::setWidget(w);
	// It happens that QScrollArea already filters widget events,
	// but that's an implementation detail that we shouldn't rely on.
	w->installEventFilter(this);
}

bool QWidthAdjustingScrollArea::eventFilter(QObject* obj, QEvent* ev)
{
	if (obj == widget() && ev->type() == QEvent::Resize) {
		if (widget()->height() > height())
			setMinimumWidth(widget()->width() + qApp->style()->pixelMetric(QStyle::PM_ScrollBarExtent));
		else
			setMinimumWidth(widget()->width());
	}

	return QScrollArea::eventFilter(obj, ev);
}


Popup::Popup(QWidget *parent) :
	QWidget(parent, Qt::Popup | Qt::FramelessWindowHint),
	point_(),
	pos_(Left),
	embedded_(false)
{
	/*
	 * A window that cannot be cut to a shape is made transparent instead:
	 * the margin and the arrow are then simply not painted, and the frame
	 * the shape would have left behind is what the user sees.
	 */
	if (!pv::platform::window_masks_supported())
		setAttribute(Qt::WA_TranslucentBackground, true);
}

const QPoint& Popup::point() const
{
	return point_;
}

Popup::Position Popup::position() const
{
	return pos_;
}

void Popup::set_position(const QPoint point, Position pos)
{
	point_ = point, pos_ = pos;
	setContentsMargins(
		MarginWidth + ((pos == Right) ? ArrowLength : 0),
		MarginWidth + ((pos == Bottom) ? ArrowLength : 0),
		MarginWidth + ((pos == Left) ? ArrowLength : 0),
		MarginWidth + ((pos == Top) ? ArrowLength : 0));
}

void Popup::set_embedded(bool embedded)
{
	embedded_ = embedded;

	/*
	 * A bubble floating in its own window has nothing behind it to show, so
	 * its background is left transparent and the bubble is what fills it.
	 *
	 * A page inside a dialog does have something behind it, and that
	 * something has to be shown: the transparency is turned off, and the
	 * page fills itself in the colour of the window it is in - see
	 * paintEvent. Both are needed. Without the fill the page is a hole in
	 * the dialog, with whatever the page is drawn over showing through it.
	 */
	if (embedded_) {
		setAttribute(Qt::WA_TranslucentBackground, false);
		setAutoFillBackground(true);
	}
}

bool Popup::eventFilter(QObject *obj, QEvent *event)
{
	QKeyEvent *keyEvent;

	(void)obj;

	if (event->type() == QEvent::KeyPress) {
		keyEvent = static_cast<QKeyEvent*>(event);
		if (keyEvent->key() == Qt::Key_Enter ||
		    keyEvent->key() == Qt::Key_Return) {
			// close();
			return true;
		}
	}

	return false;
}

void Popup::show()
{
	QLineEdit* le;

	QWidget::show();

	// We want to close the popup when the Enter key was
	// pressed and the first editable widget had focus.
	if ((le = this->findChild<QLineEdit*>())) {

		// For combo boxes we need to hook into the parent of
		// the line edit (i.e. the QComboBox). For edit boxes
		// we hook into the widget directly.
		if (le->parent()->metaObject()->className() ==
				this->metaObject()->className())
			le->installEventFilter(this);
		else
			le->parent()->installEventFilter(this);

		le->selectAll();
		le->setFocus();
	}
}

bool Popup::space_for_arrow() const
{
	// Check if there is room for the arrow
	switch (pos_) {
	case Right:
		if (point_.x() > x())
			return false;
		return true;

	case Bottom:
		if (point_.y() > y())
			return false;
		return true;

	case Left:
		if (point_.x() < (x() + width()))
			return false;
		return true;

	case Top:
		if (point_.y() < (y() + height()))
			return false;
		return true;
	}

	return true;
}

QPolygon Popup::arrow_polygon() const
{
	QPolygon poly;

	const QPoint p = mapFromGlobal(point_);
	const int l = ArrowLength + ArrowOverlap;

	switch (pos_) {
	case Right:
		poly << QPoint(p.x() + l, p.y() - l);
		break;

	case Bottom:
		poly << QPoint(p.x() - l, p.y() + l);
		break;

	case Left:
	case Top:
		poly << QPoint(p.x() - l, p.y() - l);
		break;
	}

	poly << p;

	switch (pos_) {
	case Right:
	case Bottom:
		poly << QPoint(p.x() + l, p.y() + l);
		break;

	case Left:
		poly << QPoint(p.x() - l, p.y() + l);
		break;

	case Top:
		poly << QPoint(p.x() + l, p.y() - l);
		break;
	}

	return poly;
}

QRegion Popup::arrow_region() const
{
	return QRegion(arrow_polygon());
}

QRect Popup::bubble_rect() const
{
	return QRect(
		QPoint((pos_ == Right) ? ArrowLength : 0,
			(pos_ == Bottom) ? ArrowLength : 0),
		QSize(width() - ((pos_ == Left || pos_ == Right) ?
				ArrowLength : 0),
			height() - ((pos_ == Top || pos_ == Bottom) ?
				ArrowLength : 0)));
}

QRegion Popup::bubble_region() const
{
	QRect rect(bubble_rect());
	rect = rect.adjusted(0, 0, 10, 0);
	const unsigned int r = MarginWidth;
	const unsigned int d = 2 * r;
	return QRegion(rect.adjusted(r, 0, -r, 0)).united(
		QRegion(rect.adjusted(0, r, 0, -r))).united(
		QRegion(rect.left(), rect.top(), d, d,
			QRegion::Ellipse)).united(
		QRegion(rect.right() - d, rect.top(), d, d,
			QRegion::Ellipse)).united(
		QRegion(rect.left(), rect.bottom() - d, d, d,
			QRegion::Ellipse)).united(
		QRegion(rect.right() - d, rect.bottom() - d, d, d,
			QRegion::Ellipse));
}

QRegion Popup::popup_region() const
{
	if (space_for_arrow())
		return arrow_region().united(bubble_region());
	else
		return bubble_region();
}

void Popup::reposition_widget()
{
	if (embedded_)
		return;

	QPoint o;

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
	const QRect screen_rect = QApplication::screenAt(point_)->availableGeometry();
#else
	const QRect screen_rect = QApplication::desktop()->availableGeometry(
		QApplication::desktop()->screenNumber(point_));
#endif

	if (pos_ == Right || pos_ == Left)
		o.ry() = -height() / 2;
	else
		o.rx() = -width() / 2;

	if (pos_ == Left)
		o.rx() = -width();
	else if (pos_ == Top)
		o.ry() = -height();

	o += point_;
	move(max(min(o.x(), screen_rect.right() - width()),
			screen_rect.left()),
		max(min(o.y(), screen_rect.bottom() - height()),
			screen_rect.top()));
}

void Popup::closeEvent(QCloseEvent*)
{
	closed();
}

void Popup::paintEvent(QPaintEvent*)
{
	/*
	 * A popup that hangs in a window of its own is a bubble: it is drawn as
	 * one, with the rounded corners and the arrow it is anchored by, and on
	 * a platform that cannot shape a window the parts outside that shape
	 * show as the window's own background.
	 *
	 * Embedded, none of that belongs. The bubble is not floating over
	 * anything - it is a page inside a dialog that has a background of its
	 * own - so the rounded box it draws is a second surface a shade off the
	 * one around it, its corner a corner where no corner belongs, and its
	 * edge stopping short of the dialog's edge the reason a band of bare
	 * window shows along the side of the content.
	 *
	 * What is painted instead is the colour of the window the page ended up
	 * in. It is taken from that window rather than from the page's own
	 * palette, because the page was built for the main window and carries
	 * its colours, and because the tool bar it is built under carries a
	 * style sheet: a palette handed to it there is put back by the style.
	 * Read from the window at paint time, the colour is whatever the dialog
	 * is drawn in, and the two cannot drift apart.
	 */
	if (embedded_) {
		QWidget *frame = window();

		if (frame && frame != this) {
			QPainter painter(this);
			painter.fillRect(rect(),
				frame->palette().color(QPalette::Window));
		}

		return;
	}

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);

	const QColor outline_color(QApplication::palette().color(
		QPalette::Dark));

	// Draw the bubble
	const QRegion b = bubble_region();
	const QRegion bubble_outline = QRegion(rect()).subtracted(
		b.translated(1, 0).intersected(b.translated(0, 1).intersected(
		b.translated(-1, 0).intersected(b.translated(0, -1)))));

	const bool masked = pv::platform::window_masks_supported();

	if (!masked) {
		/*
		 * No window shape to cut here, so the bubble is drawn as what it
		 * is - a rounded box with the arrow it hangs by - and the rest of
		 * the window stays empty. The outline is the stroke of that same
		 * shape, so it follows the arrow as closely as it follows the
		 * corners instead of being computed from a rectangle.
		 */
		QPainterPath bubble;
		bubble.addRoundedRect(QRectF(bubble_rect()),
			MarginWidth, MarginWidth);

		if (space_for_arrow()) {
			QPainterPath arrow;
			arrow.addPolygon(QPolygonF(arrow_polygon()));
			bubble = bubble.united(arrow);
		}

		painter.setPen(Qt::NoPen);
		painter.fillPath(bubble,
			QApplication::palette().brush(QPalette::Window));

		QPainterPathStroker stroker;
		stroker.setWidth(1);
		painter.fillPath(stroker.createStroke(bubble).subtracted(bubble),
			outline_color);

		return;
	}

	painter.setPen(Qt::NoPen);
	painter.setBrush(QApplication::palette().brush(QPalette::Window));
	painter.drawRect(rect());

	// Draw the arrow
	if (!space_for_arrow())
		return;

	const QPoint ArrowOffsets[] = {
		QPoint(1, 0), QPoint(0, -1), QPoint(-1, 0), QPoint(0, 1)};

	const QRegion a(arrow_region());
	const QRegion arrow_outline = a.subtracted(
		a.translated(ArrowOffsets[pos_]));

	painter.setClipRegion(bubble_outline.subtracted(a).united(arrow_outline));
	painter.setBrush(outline_color);
	painter.drawRect(rect());
}

void Popup::resizeEvent(QResizeEvent*)
{
	if (embedded_)
		return;

	reposition_widget();

	if (pv::platform::window_masks_supported())
		setMask(popup_region());
}

void Popup::mouseReleaseEvent(QMouseEvent *event)
{
	assert(event);

	// We need our own out-of-bounds click handler because QWidget counts
	// the drop-shadow region as inside the widget
	// if (!bubble_rect().contains(event->pos()))
	// 	close();
}

void Popup::showEvent(QShowEvent*)
{
	reposition_widget();
}

} // namespace widgets
} // namespace pv
