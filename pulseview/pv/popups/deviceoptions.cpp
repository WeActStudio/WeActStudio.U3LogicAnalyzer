/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#include "deviceoptions.hpp"

#include <QFormLayout>
#include <QScreen>
#include <QScrollArea>
#include <QListWidget>

#include <pv/prop/property.hpp>

#include <libsigrokcxx/libsigrokcxx.hpp>

using std::shared_ptr;

using sigrok::Device;

namespace pv {
namespace popups {

DeviceOptions::DeviceOptions(shared_ptr<Device> device, QWidget *parent) :
	Popup(parent),
	device_(device),
	layout_(this),
	binding_(device)
{
	setLayout(&layout_);

	/*
	 * The options of a board are taller than a phone in landscape, and the
	 * pop-up has no frame of its own to scroll: the last channel of the
	 * list simply fell off the screen. The form is put on a page that
	 * scrolls, and the page is capped to what the screen can show.
	 */
	scroll_ = new QScrollArea(this);
	scroll_->setFrameShape(QFrame::NoFrame);
	scroll_->setWidgetResizable(true);
	scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	scroll_->setWidget(binding_.get_property_form(this, true));

	layout_.addWidget(scroll_);
}

pv::binding::Device& DeviceOptions::binding()
{
	return binding_;
}

void DeviceOptions::show()
{
	// Update device config widgets with the current values supplied by the
	// driver before actually showing the popup dialog
	binding_.update_property_widgets();

	if (QScreen *screen = this->screen()) {
		const QRect available = screen->availableGeometry();
		const int tallest = available.height() * 7 / 10;

		/* The bubble keeps a margin and the arrow outside the page. */
		scroll_->setMaximumHeight(qMax(120, tallest - 32));
	}

	Popup::show();
}

} // namespace popups
} // namespace pv
