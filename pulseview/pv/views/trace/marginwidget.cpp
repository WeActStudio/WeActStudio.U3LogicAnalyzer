/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnalyzer is based on PulseView.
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

#include <QMenu>
#include <QMouseEvent>

#include "view.hpp"

#include "marginwidget.hpp"

#include <pv/widgets/popup.hpp>

using std::shared_ptr;

namespace pv {
namespace views {
namespace trace {

MarginWidget::MarginWidget(View &parent) :
	ViewWidget(parent)
{
	/*
	 * A margin that is not filled at all shows whatever the backing
	 * store happens to hold in its place, because the paint events of
	 * the subclasses only draw the ticks, the labels and the like. With
	 * the light theme that leftover was close enough to white not to be
	 * noticed, but with the dark theme the ruler and the channel labels
	 * came out as a band of a grey that belongs to no widget on screen.
	 * Fill with the color of the trace area, which is the surface these
	 * margins sit next to.
	 */
	setAutoFillBackground(true);
	setBackgroundRole(QPalette::Base);
}

void MarginWidget::item_clicked(const shared_ptr<ViewItem> &item)
{
	if (item && item->enabled())
		show_popup(item);
}

void MarginWidget::show_popup(const shared_ptr<ViewItem> &item)
{
	pv::widgets::Popup *const p = item->create_popup(this);

	connect(p, SIGNAL(closed()), this, SLOT(on_popup_closed()));

	if (p)
		p->show();
}

void MarginWidget::contextMenuEvent(QContextMenuEvent *event)
{
	event->setAccepted(false);

	const shared_ptr<ViewItem> r = get_mouse_over_item(mouse_point_);
	if (!r)
		return;

	QMenu *menu = r->create_header_context_menu(this);
	if (menu) {
		event->setAccepted(true);
		menu->popup(event->globalPos());
	}
}

void MarginWidget::keyPressEvent(QKeyEvent *event)
{
	assert(event);

	const bool remove = event->key() == Qt::Key_Delete;

	if (remove) {
		const auto items = this->items();
		for (auto &i : items)
			if (i->selected())
				i->delete_pressed();
	}

	/* Brings the modifiers up to date and, for every key that was not used
	 * here, leaves the key to travel on - see ViewWidget::keyPressEvent(). */
	ViewWidget::keyPressEvent(event);

	if (remove)
		event->accept();
}

void MarginWidget::on_popup_closed()
{
	bool cursor_above_widget = rect().contains(mapFromGlobal(QCursor::pos()));

	if (!cursor_above_widget)
		mouse_point_ = QPoint(INT_MIN, INT_MIN);

	update();
}


} // namespace trace
} // namespace views
} // namespace pv
