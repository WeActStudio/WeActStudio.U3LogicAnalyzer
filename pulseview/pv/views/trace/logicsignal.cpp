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

#include <extdef.h>

#include <cassert>
#include <cmath>

#include <algorithm>
#include <QDateTime>
#include <QApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QToolBar>

#include "logicsignal.hpp"
#include "view.hpp"

#include <pv/data/logic.hpp>
#include <pv/data/logicsegment.hpp>
#include <pv/data/signalbase.hpp>
#include <pv/devicemanager.hpp>
#include <pv/devices/device.hpp>
#include <pv/globalsettings.hpp>
#include <pv/session.hpp>
#include <pv/util.hpp>
#include <functional>
#include <pv/views/trace/ruler.hpp>
#include <libsigrokcxx/libsigrokcxx.hpp>

using std::deque;
using std::max;
using std::make_pair;
using std::min;
using std::none_of;
using std::out_of_range;
using std::pair;
using std::shared_ptr;
using std::vector;

using sigrok::ConfigKey;
using sigrok::Capability;
using sigrok::Trigger;
using sigrok::TriggerMatch;
using sigrok::TriggerMatchType;

using pv::data::LogicSegment;

namespace pv {
namespace views {
namespace trace {

const float LogicSignal::Oversampling = 200.0f;

QColor LogicSignal::TriggerMarkerBackgroundColor = QColor(0xED, 0xD4, 0x00);
const int LogicSignal::TriggerMarkerPadding = 2;
const char* LogicSignal::TriggerMarkerIcons[8] = {
	nullptr,
	":/icons/trigger-marker-low.svg",
	":/icons/trigger-marker-high.svg",
	":/icons/trigger-marker-rising.svg",
	":/icons/trigger-marker-falling.svg",
	":/icons/trigger-marker-change.svg",
	nullptr,
	nullptr
};

QCache<QString, const QIcon> LogicSignal::icon_cache_;
QCache<QString, const QPixmap> LogicSignal::pixmap_cache_;

LogicSignal::LogicSignal(pv::Session &session, shared_ptr<data::SignalBase> base) :
	Signal(session, base),
	trigger_types_(get_trigger_types()),
	trigger_none_(nullptr),
	trigger_rising_(nullptr),
	trigger_high_(nullptr),
	trigger_falling_(nullptr),
	trigger_low_(nullptr),
	trigger_change_(nullptr)
{
	signal_height_ = 2 * QFontMetrics(QApplication::font()).height();
	base_->height_ = signal_height();
	GlobalSettings settings;
	signal_height_ = settings.value(GlobalSettings::Key_View_DefaultLogicHeight).toInt();
	show_sampling_points_ =
		settings.value(GlobalSettings::Key_View_ShowSamplingPoints).toBool();
	fill_high_areas_ =
		settings.value(GlobalSettings::Key_View_FillSignalHighAreas).toBool();
	high_fill_color_ = QColor::fromRgba(settings.value(
		GlobalSettings::Key_View_FillSignalHighAreaColor).value<uint32_t>());

	refresh_theme_colors();

	update_logic_level_offsets();

	/* Populate this channel's trigger setting with whatever we
	 * find in the current session trigger, if anything. */
	trigger_match_ = nullptr;
	if (shared_ptr<Trigger> trigger = session_.session()->trigger())
		for (auto stage : trigger->stages())
			for (auto match : stage->matches())
				if (match->channel() == base_->channel())
					trigger_match_ = match->type();
	connect(base.get(), SIGNAL(set_none_trigger()), this, SLOT(on_set_none_trigger()));
}

std::map<QString, QVariant> LogicSignal::save_settings() const
{
	std::map<QString, QVariant> result;

	result["trace_height"] = signal_height_;

	/*
	 * The trigger condition is not saved here: it belongs to the session, is
	 * written there as soon as it changes, and a copy per view would let two
	 * views of one channel disagree about it.
	 */
	return result;
}

void LogicSignal::refresh_theme_colors()
{
    GlobalSettings settings;
    /*
     * The traces are drawn on the palette, so they have to follow the
     * theme that was applied rather than the stored setting. The two
     * are not the same for as long as the settings dialog is open, and
     * the setting can be put back without the theme being applied
     * again, which used to leave the traces in the colors of the theme
     * that was not displayed.
     */
    if (settings.current_theme_is_dark()){
        EdgeColor = QColor(0xFF, 0xFB, 0xF0);
        HighColor = QColor(0xFF, 0xFB, 0xF0);
        LowColor = QColor(0xFF, 0xFB, 0xF0);
        SamplingPointColor = QColor(0xFF, 0xFF, 0xF0);
    }else{
        EdgeColor = QColor(0x00, 0x00, 0x00);
        HighColor = QColor(0x00, 0x00, 0x00);
        LowColor = QColor(0x00, 0x00, 0x00);
        SamplingPointColor = QColor(0x77, 0x77, 0x77);
    }
    EdgeColor.setAlpha(255);
    HighColor.setAlpha(255);
    LowColor.setAlpha(255);
    SamplingPointColor.setAlpha(255);
}

void LogicSignal::refresh_trigger_icons()
{
	GlobalSettings settings;
	const char *suffix = settings.current_theme_is_dark() ? "" : "-normal";

	const struct { QAction *action; const char *name; } entries[] = {
		{trigger_none_, "none"},
		{trigger_rising_, "rising"},
		{trigger_high_, "high"},
		{trigger_falling_, "falling"},
		{trigger_low_, "low"},
		{trigger_change_, "change"},
	};

	for (const auto &entry : entries) {
		if (!entry.action)
			continue;
		const QByteArray path =
			QString(":/icons/trigger-%1%2.svg").arg(entry.name, suffix).toUtf8();
		entry.action->setIcon(*get_icon(path.constData()));
	}
}

int LogicSignal::signal_height()
{
	const int signal_margin =
		QFontMetrics(QApplication::font()).height() / 2;
	return signal_height_ + 2 * signal_margin;
}

void LogicSignal::restore_settings(std::map<QString, QVariant> settings)
{
	auto entry = settings.find("trace_height");
	if (entry != settings.end()) {
		const int old_height = signal_height_;
		signal_height_ = settings["trace_height"].toInt();
		if (signal_height_ >= 5 && signal_height_ <= 50){
			restore_signal_height_ = signal_height_;
		}
		else{
			signal_height_ = 2 * QFontMetrics(QApplication::font()).height();
			base_->height_ = signal_height();
		}
		owner_->view()->update_restore_logic_height(restore_signal_height_);
		if ((signal_height_ != old_height) && owner_) {
			update_logic_level_offsets();

			// Call order is important, otherwise the lazy event handler won't work
			owner_->extents_changed(false, true);
			owner_->row_item_appearance_changed(false, true);
		}
	}else{
		signal_height_ = 2 * QFontMetrics(QApplication::font()).height();
		base_->height_ = signal_height();
	}
	
	/*
	 * The condition lives in the session now. A file written by an older
	 * version has it under this view instead, so that is the fallback; the
	 * next save writes it to the new place and the old key ages out on its
	 * own, with no migration step to run.
	 */
	QString trigger_type = base_ ? base_->trigger_type() : QString();
	entry = settings.find("trigger_type");
	if (entry != settings.end() && trigger_type.isEmpty())
		trigger_type = settings["trigger_type"].toString();

	if (!trigger_type.isEmpty()) {
		TriggerMatchType * trigger_ptr =  nullptr;
		if (trigger_type == "low")
			trigger_match_ = TriggerMatchType::ZERO;
		else if (trigger_type == "high")
			trigger_match_ = TriggerMatchType::ONE;
		else if (trigger_type == "raising")
			trigger_match_ = TriggerMatchType::RISING;
		else if (trigger_type == "falling")
			trigger_match_ = TriggerMatchType::FALLING;
		else if (trigger_type == "change")
			trigger_match_ = TriggerMatchType::EDGE;
		else
			trigger_match_ = nullptr;

		if (base_)
			base_->set_trigger_type(trigger_match_ ? trigger_type : QString());
		modify_trigger();
	}
}

void LogicSignal::on_set_none_trigger()
{
	for (auto& trigger : trigger_selected_map_){
		if (trigger.first == "none")
			trigger.second = true;
		else
			trigger.second = false;
	}
	trigger_match_ = nullptr;
	if (base_)
		base_->set_trigger_type(QString());
	modify_trigger();
}

pair<int, int> LogicSignal::v_extents() const
{
	const int signal_margin =
		QFontMetrics(QApplication::font()).height() / 2;
	return make_pair(-signal_height_ - signal_margin, signal_margin);
}

void LogicSignal::paint_mid(QPainter &p, ViewItemPaintParams &pp)
{
	QLineF *line;

	vector< pair<int64_t, bool> > edges;

	assert(base_);
	assert(owner_);

	const int y = get_visual_y();

	if (!base_->enabled())
		return;

	const float low_offset = y + low_level_offset_;
	const float high_offset = y + high_level_offset_;
	const float fill_height = low_offset - high_offset;

	shared_ptr<LogicSegment> segment = get_logic_segment_to_paint();
	if (!segment || (segment->get_sample_count() == 0))
		return;

	double samplerate = segment->samplerate();

	// Show sample rate as 1Hz when it is unknown
	if (samplerate == 0.0)
		samplerate = 1.0;

	const double pixels_offset = pp.pixels_offset();
	const pv::util::Timestamp& start_time = segment->start_time();
	const int64_t last_sample = (int64_t)segment->get_sample_count() - 1;
	const double samples_per_pixel = samplerate * pp.scale();
	const double pixels_per_sample = 1 / samples_per_pixel;
	const pv::util::Timestamp start = samplerate * (pp.offset() - start_time);
	const pv::util::Timestamp end = start + samples_per_pixel * pp.width();

	const int64_t start_sample = min(max(floor(start).convert_to<int64_t>(),
		(int64_t)0), last_sample);
	const uint64_t end_sample = min(max(ceil(end).convert_to<int64_t>(),
		(int64_t)0), last_sample);

	segment->get_subsampled_edges(edges, start_sample, end_sample,
		samples_per_pixel / Oversampling, base_->logic_bit_index());
	/*
	 * Every step below works with at least two edges; a segment without
	 * samples in this range has none. Painting has nothing to do then, and
	 * nothing has been allocated yet at this point.
	 */
	if (edges.size() < 2)
		return;

	const float first_sample_x =
		pp.left() + (edges.front().first / samples_per_pixel - pixels_offset);
	const float last_sample_x =
		pp.left() + (edges.back().first / samples_per_pixel - pixels_offset);

	// Check whether we need to paint the sampling points
	const bool show_sampling_points = show_sampling_points_ && (samples_per_pixel < 0.25);
	vector<QRectF> sampling_points;
	float sampling_point_x = first_sample_x;
	int64_t sampling_point_sample = start_sample;
	const int w = 2;

	if (show_sampling_points)
		sampling_points.reserve(end_sample - start_sample + 1);

	vector<QRectF> high_rects;
	float rising_edge_x;
	bool rising_edge_seen = false;

	// Paint the edges
	const unsigned int edge_count = edges.size() - 2;
	QLineF *const edge_lines = new QLineF[edge_count];
	line = edge_lines;

	if (edges.front().second) {
		// Beginning of trace is high
		rising_edge_x = first_sample_x;
		rising_edge_seen = true;
	}

	for (auto i = edges.cbegin() + 1; i != edges.cend() - 1; i++) {
		// Note: multiple edges occupying a single pixel are represented by an edge
		// with undefined logic level. This means that only the first falling edge
		// after a rising edge corresponds to said rising edge - and vice versa. If
		// more edges with the same logic level follow, they denote multiple edges.

		const float x = pp.left() + ((*i).first / samples_per_pixel - pixels_offset);
		*line++ = QLineF(x, high_offset, x, low_offset);

		if (fill_high_areas_) {
			// Any edge terminates a high area
			if (rising_edge_seen) {
				const int width = x - rising_edge_x;
				if (width > 0)
					high_rects.emplace_back(rising_edge_x, high_offset, width, fill_height);
				rising_edge_seen = false;
			}

			// Only rising edges start high areas
			if ((*i).second) {
				rising_edge_x = x;
				rising_edge_seen = true;
			}
		}

		if (show_sampling_points)
			while (sampling_point_sample < (*i).first) {
				const float y = (*i).second ? low_offset : high_offset;
				sampling_points.emplace_back(
					QRectF(sampling_point_x - (w / 2), y - (w / 2), w, w));
				sampling_point_sample++;
				sampling_point_x += pixels_per_sample;
			};
	}

	// Calculate the sample points from the last edge to the end of the trace
	if (show_sampling_points)
		while ((uint64_t)sampling_point_sample <= end_sample) {
			// Signal changed after the last edge, so the level is inverted
			const float y = (edges.cend() - 1)->second ? high_offset : low_offset;
			sampling_points.emplace_back(
				QRectF(sampling_point_x - (w / 2), y - (w / 2), w, w));
			sampling_point_sample++;
			sampling_point_x += pixels_per_sample;
		};

	if (fill_high_areas_) {
		// Add last high rectangle if the signal is still high at the end of the trace
		if (rising_edge_seen && (edges.cend() - 1)->second)
			high_rects.emplace_back(rising_edge_x, high_offset,
				last_sample_x - rising_edge_x, signal_height_);

		p.setPen(high_fill_color_);
		p.setBrush(high_fill_color_);
		p.drawRects((const QRectF*)(high_rects.data()), high_rects.size());
	}

	p.setPen(EdgeColor);
	p.drawLines(edge_lines, edge_count);
	delete[] edge_lines;

	// Paint the caps
	const unsigned int max_cap_line_count = edges.size();
	QLineF *const cap_lines = new QLineF[max_cap_line_count];

	p.setPen(HighColor);
	paint_caps(p, cap_lines, edges, true, samples_per_pixel,
		pixels_offset, pp.left(), high_offset);
	p.setPen(LowColor);
	paint_caps(p, cap_lines, edges, false, samples_per_pixel,
		pixels_offset, pp.left(), low_offset);

	delete[] cap_lines;

	// Paint the sampling points
	if (show_sampling_points) {
		p.setPen(SamplingPointColor);
		p.drawRects(sampling_points.data(), sampling_points.size());
	}
}

void LogicSignal::paint_fore(QPainter &p, ViewItemPaintParams &pp)
{
	if (base_->enabled()) {
		if (trigger_match_) {
			// Draw the trigger marker
			const int y = get_visual_y();

			for (int32_t type_id : trigger_types_) {
				const TriggerMatchType *const type =
					TriggerMatchType::get(type_id);
				if (trigger_match_ != type || type_id < 0 ||
					(size_t)type_id >= countof(TriggerMarkerIcons) ||
					!TriggerMarkerIcons[type_id])
					continue;

				const QPixmap *const pixmap = get_pixmap(
					TriggerMarkerIcons[type_id]);
				if (!pixmap)
					continue;

				const float pad = TriggerMarkerPadding - 0.5f;
				const QSize size = pixmap->size();
				const QPoint point(
					pp.right() - size.width() - pad * 2,
					y - (signal_height_ + size.height()) / 2);

				p.setPen(QPen(TriggerMarkerBackgroundColor.darker()));
				p.setBrush(TriggerMarkerBackgroundColor);
				p.drawRoundedRect(QRectF(point, size).adjusted(
					-pad, -pad, pad, pad), pad, pad);
				p.drawPixmap(point, *pixmap);

				break;
			}
		}

		if (show_hover_marker_)
			paint_hover_marker(p);
	}
}

vector<LogicSegment::EdgePair> LogicSignal::get_nearest_level_changes(uint64_t sample_pos)
{
	assert(base_);
	assert(owner_);

	if (sample_pos == 0)
		return vector<LogicSegment::EdgePair>();

	shared_ptr<LogicSegment> segment = get_logic_segment_to_paint();
	if (!segment || (segment->get_sample_count() == 0))
		return vector<LogicSegment::EdgePair>();

	const View *view = owner_->view();
	assert(view);
	const double samples_per_pixel = base_->get_samplerate() * view->scale();

	vector<LogicSegment::EdgePair> edges;

	segment->get_surrounding_edges(edges, sample_pos,
		samples_per_pixel / Oversampling, base_->index());

	if (edges.empty())
		return vector<LogicSegment::EdgePair>();

	return edges;
}

void LogicSignal::paint_caps(QPainter &p, QLineF *const lines,
	vector< pair<int64_t, bool> > &edges, bool level,
	double samples_per_pixel, double pixels_offset, float x_offset,
	float y_offset)
{
	QLineF *line = lines;

	for (auto i = edges.begin(); i != (edges.end() - 1); i++)
		if ((*i).second == level) {
			*line++ = QLineF(
				((*i).first / samples_per_pixel -
					pixels_offset) + x_offset, y_offset,
				((*(i+1)).first / samples_per_pixel -
					pixels_offset) + x_offset, y_offset);
		}

	p.drawLines(lines, line - lines);
}

shared_ptr<pv::data::LogicSegment> LogicSignal::get_logic_segment_to_paint() const
{
    shared_ptr<pv::data::LogicSegment> segment;

    auto logic_data = base_->logic_data();
    if (!logic_data) {
        return segment;
    }

    const vector< shared_ptr<pv::data::Segment> > segments =
        logic_data->segments();

    if (!segments.empty()) {
        if (segment_display_mode_ == ShowLastSegmentOnly) {
            auto last_seg = segments.back();
            segment = dynamic_pointer_cast<pv::data::LogicSegment>(last_seg);
        }

        if ((segment_display_mode_ == ShowSingleSegmentOnly) ||
            (segment_display_mode_ == ShowLastCompleteSegmentOnly)) {
            try {
                auto seg = segments.at(current_segment_);
                segment = dynamic_pointer_cast<pv::data::LogicSegment>(seg);
            } catch (out_of_range&) {
                // qDebug() << "Current logic segment out of range for signal" << base_->name() << ":" << current_segment_;
            }
        }
    }

    return segment;
}

void LogicSignal::init_trigger_actions(QWidget *parent)
{
	GlobalSettings settings;
	const char *path;

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-none.svg";
	}
	else
		path = ":/icons/trigger-none-normal.svg";
	trigger_none_ = new QAction(*get_icon(path),
		tr("No trigger"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_none_, "none"));
	trigger_selected_map_.insert(std::make_pair("none", false));
	trigger_none_->setCheckable(true);
	connect(trigger_none_, SIGNAL(triggered()), this, SLOT(on_trigger()));

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-rising.svg";
	}
	else
		path = ":/icons/trigger-rising-normal.svg";
	trigger_rising_ = new QAction(*get_icon(path),
		tr("Trigger on rising edge"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_rising_, "raising"));
	trigger_selected_map_.insert(std::make_pair("raising", false));
	trigger_rising_->setCheckable(true);
	connect(trigger_rising_, SIGNAL(triggered()), this, SLOT(on_trigger()));

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-high.svg";
	}
	else
		path = ":/icons/trigger-high-normal.svg";
	trigger_high_ = new QAction(*get_icon(path),
		tr("Trigger on high level"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_high_, "high"));
	trigger_selected_map_.insert(std::make_pair("high", false));
	trigger_high_->setCheckable(true);
	connect(trigger_high_, SIGNAL(triggered()), this, SLOT(on_trigger()));

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-falling.svg";
	}
	else
		path = ":/icons/trigger-falling-normal.svg";
	trigger_falling_ = new QAction(*get_icon(path),
		tr("Trigger on falling edge"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_falling_, "falling"));
	trigger_selected_map_.insert(std::make_pair("falling", false));
	trigger_falling_->setCheckable(true);
	connect(trigger_falling_, SIGNAL(triggered()), this, SLOT(on_trigger()));

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-low.svg";
	}
	else
		path = ":/icons/trigger-low-normal.svg";
	trigger_low_ = new QAction(*get_icon(path),
		tr("Trigger on low level"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_low_, "low"));
	trigger_selected_map_.insert(std::make_pair("low", false));
	trigger_low_->setCheckable(true);
	connect(trigger_low_, SIGNAL(triggered()), this, SLOT(on_trigger()));

	if(settings.current_theme_is_dark())
	{
		path = ":/icons/trigger-change.svg";
	}
	else
		path = ":/icons/trigger-change-normal.svg";
	trigger_change_ = new QAction(*get_icon(path),
		tr("Trigger on rising or falling edge"), parent);
	trigger_action_map_.insert(std::make_pair(trigger_change_, "change"));
	trigger_selected_map_.insert(std::make_pair("change", false));
	trigger_change_->setCheckable(true);
	connect(trigger_change_, SIGNAL(triggered()), this, SLOT(on_trigger()));
}

const vector<int32_t> LogicSignal::get_trigger_types() const
{
	// We may not be associated with a device
	if (!session_.device())
		return vector<int32_t>();

	const auto sr_dev = session_.device()->device();
	if (sr_dev->config_check(ConfigKey::TRIGGER_MATCH, Capability::LIST)) {
		const Glib::VariantContainerBase gvar =
			sr_dev->config_list(ConfigKey::TRIGGER_MATCH);

		vector<int32_t> ttypes;

		for (unsigned int i = 0; i < gvar.get_n_children(); i++) {
			Glib::VariantBase tmp_vb;
			gvar.get_child(tmp_vb, i);

			Glib::Variant<int32_t> tmp_v =
				Glib::VariantBase::cast_dynamic< Glib::Variant<int32_t> >(tmp_vb);

			ttypes.push_back(tmp_v.get());
		}

		return ttypes;
	} else {
		return vector<int32_t>();
	}
}

QAction* LogicSignal::action_from_trigger_type(const TriggerMatchType *type)
{
	QAction *action;

	action = trigger_none_;
	if (type) {
		switch (type->id()) {
		case SR_TRIGGER_ZERO:
			action = trigger_low_;
			break;
		case SR_TRIGGER_ONE:
			action = trigger_high_;
			break;
		case SR_TRIGGER_RISING:
			action = trigger_rising_;
			break;
		case SR_TRIGGER_FALLING:
			action = trigger_falling_;
			break;
		case SR_TRIGGER_EDGE:
			action = trigger_change_;
			break;
		default:
			assert(false);
		}
	}
	return action;
}

const TriggerMatchType *LogicSignal::trigger_type_from_action(QAction *action)
{
	if (action == trigger_low_)
		return TriggerMatchType::ZERO;
	else if (action == trigger_high_)
		return TriggerMatchType::ONE;
	else if (action == trigger_rising_)
		return TriggerMatchType::RISING;
	else if (action == trigger_falling_)
		return TriggerMatchType::FALLING;
	else if (action == trigger_change_)
		return TriggerMatchType::EDGE;
	else
		return nullptr;
}

void LogicSignal::populate_popup_form(QWidget *parent, QFormLayout *form)
{
	Signal::populate_popup_form(parent, form);

	signal_height_sb_ = new QSpinBox(parent);
	signal_height_sb_->setRange(5, 50);
	signal_height_sb_->setSingleStep(5);
	signal_height_sb_->setSuffix(tr(" pixels"));
	signal_height_sb_->setValue(signal_height_);
	connect(signal_height_sb_, SIGNAL(valueChanged(int)),
		this, SLOT(on_signal_height_changed(int)));
	form->addRow(tr("Trace height"), signal_height_sb_);

	/*
	 * Glitch filter. The sample count is what gets stored; the time next to
	 * it is only a translation for the rate in use, so the two are always
	 * shown together rather than in one field that changes meaning.
	 */
	filter_samples_sb_ = new QSpinBox(parent);
	filter_samples_sb_->setRange(0, 100);
	filter_samples_sb_->setSingleStep(1);
	filter_samples_sb_->setSuffix(tr(" samples"));
	filter_samples_sb_->setValue((int)base_->filter_samples());
	filter_samples_sb_->setToolTip(util::wrap_tooltip_text(tr(
		"Pulses of this many samples or shorter are suppressed. "
		"Edges keep their position.")));

	filter_time_label_ = new QLabel(filter_time_text(filter_samples_sb_->value()),
		parent);

	QWidget *filter_row = new QWidget(parent);
	QHBoxLayout *filter_layout = new QHBoxLayout(filter_row);
	filter_layout->setContentsMargins(0, 0, 0, 0);
	filter_layout->addWidget(filter_samples_sb_);
	filter_layout->addWidget(filter_time_label_);
	filter_layout->addStretch();
	form->addRow(tr("Filter"), filter_row);

	connect(filter_samples_sb_, SIGNAL(valueChanged(int)),
		this, SLOT(on_filter_samples_changed(int)));

	/*
	 * A width change re-filters the data that is already there, which would
	 * compete with a running capture for the segment lock. Colours are free
	 * to change at any time because they only affect drawing.
	 */
	if (session_.get_capture_state() != Session::Stopped) {
		filter_samples_sb_->setEnabled(false);
		filter_time_label_->setEnabled(false);
	}

	/*
	 * A capture stored already filtered keeps the widths it was taken with,
	 * so a new value does not reach the samples on screen - it is what the
	 * next capture is filtered with. The field stays editable: the panel is
	 * where a capture is prepared.
	 */
	if (session_.capture_filtered())
		filter_samples_sb_->setToolTip(util::wrap_tooltip_text(tr(
			"Pulses of this many samples or shorter are suppressed, for the "
			"next capture. The data on screen keeps the widths it was taken "
			"with.")));

	// Trigger settings
	const vector<int32_t> trig_types = get_trigger_types();

	if (!trig_types.empty()) {
		trigger_bar_ = new QToolBar(parent);
		/*
		 * The style draws the checked state of a flat tool button as little
		 * more than a hairline outline, which is easy to miss among six
		 * identical-looking icons. Paint it explicitly instead: a translucent
		 * fill plus a solid border, in the highlight colour of the dialog's
		 * own palette so it fits whichever theme is in use. The icons stay
		 * fully visible because the fill is translucent, not opaque.
		 */
		trigger_bar_->setObjectName(QStringLiteral("trigger_button_bar"));
		const QColor highlight =
			parent->palette().color(QPalette::Highlight);
		QColor checked_fill = highlight;
		checked_fill.setAlpha(80);
		QColor hover_fill = highlight;
		hover_fill.setAlpha(40);
		trigger_bar_->setStyleSheet(
			QStringLiteral(
				"QToolBar#trigger_button_bar {"
				"    border: none;"
				"    spacing: 2px;"
				"}"
				"QToolBar#trigger_button_bar QToolButton {"
				"    padding: 2px;"
				"    border: 1px solid transparent;"
				"    border-radius: 3px;"
				"}"
				"QToolBar#trigger_button_bar QToolButton:hover {"
				"    background-color: rgba(%5, %6, %7, %8);"
				"}"
				"QToolBar#trigger_button_bar QToolButton:checked,"
				"QToolBar#trigger_button_bar QToolButton:pressed {"
				"    background-color: rgba(%1, %2, %3, %4);"
				"    border: 1px solid %9;"
				"}")
				.arg(checked_fill.red()).arg(checked_fill.green())
				.arg(checked_fill.blue()).arg(checked_fill.alpha())
				.arg(hover_fill.red()).arg(hover_fill.green())
				.arg(hover_fill.blue()).arg(hover_fill.alpha())
				.arg(highlight.name()));
		init_trigger_actions(trigger_bar_);
		trigger_bar_->addAction(trigger_none_);
		trigger_none_->setChecked(!trigger_match_);

		for (auto type_id : trig_types) {
			const TriggerMatchType *const type =
				TriggerMatchType::get(type_id);
			QAction *const action = action_from_trigger_type(type);
			trigger_bar_->addAction(action);
			action->setChecked(trigger_match_ == type);
		}

		// Only allow triggers to be changed when we're stopped
		if (session_.get_capture_state() != Session::Stopped)
			for (QAction* action : trigger_bar_->findChildren<QAction*>())  // clazy:exclude=range-loop
				action->setEnabled(false);

		form->addRow(tr("Trigger"), trigger_bar_);
	}
}

QString LogicSignal::filter_time_text(int samples) const
{
	if (samples <= 0)
		return QStringLiteral("—");

	/*
	 * The device knows its rate before anything has been captured, and a file
	 * carries it in its segments. get_samplerate() is the fallback for a file;
	 * it answers 1 when there is no rate at all, which has to be treated as
	 * unknown rather than turned into a time.
	 */
	double rate = session_.device_samplerate();

	if (rate <= 0.0)
		rate = session_.get_samplerate();
	if (rate <= 1.0)
		return QStringLiteral("—");

	const double seconds = samples / rate;
	double value;
	const char *unit;

	if (seconds < 1e-6) {
		value = seconds * 1e9;
		unit = "ns";
	} else if (seconds < 1e-3) {
		value = seconds * 1e6;
		unit = "µs";
	} else {
		value = seconds * 1e3;
		unit = "ms";
	}

	/*
	 * 'g' renders 1000 as "1e+03", which no one reads as a time. Keep it
	 * plain, with only as many decimals as the number needs.
	 */
	const int decimals = value >= 100.0 ? 0 : (value >= 10.0 ? 1 : 2);
	QString number = QString::number(value, 'f', decimals);

	while (number.endsWith('0'))
		number.chop(1);
	if (number.endsWith('.'))
		number.chop(1);

	return QString("%1 %2").arg(number).arg(QLatin1String(unit));
}

void LogicSignal::on_filter_samples_changed(int samples)
{
	if (filter_time_label_)
		filter_time_label_->setText(filter_time_text(samples));

	if (!base_)
		return;

	/* Typing a value and then typing it back leaves nothing to rebuild. */
	if (base_->filter_samples() == (unsigned int)samples)
		return;

	/*
	 * The value is stored right away so that closing the panel and reopening
	 * it shows what was typed. Only the rebuild waits: a spin box stepped
	 * from 0 to 100 fires this once per step, and each rebuild walks the
	 * whole capture. The wait lives in the session so that changes made to
	 * several channels still become a single rebuild.
	 */
	base_->set_filter_samples((unsigned int)samples);
	session_.schedule_refilter();
}

void LogicSignal::modify_trigger()
{
	auto trigger = session_.session()->trigger();
	auto new_trigger = session_.device_manager().context()->create_trigger("pulseview");

	if (trigger) {
		for (auto stage : trigger->stages()) {
			const auto &matches = stage->matches();
			if (none_of(matches.begin(), matches.end(),
			    [&](shared_ptr<TriggerMatch> match) {
					return match->channel() != base_->channel(); }))
				continue;

			auto new_stage = new_trigger->add_stage();
			for (auto match : stage->matches()) {
				if (match->channel() == base_->channel())
					continue;
				new_stage->add_match(match->channel(), match->type());
			}
		}
	}

	if (trigger_match_) {
		// Until we can let the user decide how to group trigger matches
		// into stages, put all of the matches into a single stage --
		// most devices only support a single trigger stage.
		if (new_trigger->stages().empty())
			new_trigger->add_stage();

		new_trigger->stages().back()->add_match(base_->channel(),
			trigger_match_);
	}

	session_.session()->set_trigger(
		new_trigger->stages().empty() ? nullptr : new_trigger);

	if (owner_)
		owner_->row_item_appearance_changed(false, true);
}

const QIcon* LogicSignal::get_icon(const char *path)
{
	if (!icon_cache_.contains(path)) {
		const QIcon *icon = new QIcon(path);
		icon_cache_.insert(path, icon);
	}

	return icon_cache_.object(path);
}

const QPixmap* LogicSignal::get_pixmap(const char *path)
{
	if (!pixmap_cache_.contains(path)) {
		const QPixmap *pixmap = new QPixmap(path);
		pixmap_cache_.insert(path, pixmap);
	}

	return pixmap_cache_.object(path);
}

void LogicSignal::update_logic_level_offsets()
{
	low_level_offset_ = 0.5f;
	high_level_offset_ = low_level_offset_ - signal_height_;
}

void LogicSignal::on_setting_changed(const QString &key, const QVariant &value)
{
	Signal::on_setting_changed(key, value);

	if (key == GlobalSettings::Key_View_ShowSamplingPoints)
		show_sampling_points_ = value.toBool();

	if (key == GlobalSettings::Key_View_FillSignalHighAreas)
		fill_high_areas_ = value.toBool();

	if (key == GlobalSettings::Key_View_FillSignalHighAreaColor)
		high_fill_color_ = QColor::fromRgba(value.value<uint32_t>());

	if (key == GlobalSettings::Key_General_Theme)
	{
		refresh_theme_colors();
		refresh_trigger_icons();

		/*
		 * The colors of the traces and of the trigger icons have just
		 * changed, and both are picked while painting, so the area has
		 * to be painted again. Telling the view is not enough: what
		 * follows a theme change through it are the colors of the grid
		 * and of the cursors, which it knows about itself.
		 */
		if (owner_)
			owner_->row_item_appearance_changed(false, true);
	}
}

void LogicSignal::on_trigger()
{
	QAction *action;

	action_from_trigger_type(trigger_match_)->setChecked(false);
	action = (QAction *)sender();
	bool isChecked = trigger_selected_map_[ trigger_action_map_[action] ];
	trigger_selected_map_[ trigger_action_map_[action] ] = !isChecked;
	action->setChecked(true);
	trigger_match_ = trigger_type_from_action(action);

	/*
	 * The condition is stored on the session, and it is written down as soon
	 * as it changes: a session saved before the view is asked for its
	 * settings would otherwise keep whatever was there before.
	 */
	if (base_)
		base_->set_trigger_type(trigger_match_
			? trigger_keyword(action) : QString());

	modify_trigger();
}

QString LogicSignal::trigger_keyword(QAction *action) const
{
	if (!action || action == trigger_none_)
		return QString();
	if (action == trigger_low_)
		return QStringLiteral("low");
	if (action == trigger_high_)
		return QStringLiteral("high");
	if (action == trigger_rising_)
		return QStringLiteral("raising");
	if (action == trigger_falling_)
		return QStringLiteral("falling");
	if (action == trigger_change_)
		return QStringLiteral("change");
	return QString();
}

void LogicSignal::on_signal_height_changed(int height)
{
	const int min_height = 5;
	const int max_height = 50;
	signal_height_ = std::max(std::min(height, max_height), min_height);

	if (owner_) {
		update_logic_level_offsets();
		View *view = owner_->view();
		assert(view);
		base_->height_ = signal_height();
		view->update_header();
		// Call order is important, otherwise the lazy event handler won't work
		owner_->extents_changed(false, true);
		owner_->row_item_appearance_changed(false, true);
	}
}

} // namespace trace
} // namespace views
} // namespace pv
