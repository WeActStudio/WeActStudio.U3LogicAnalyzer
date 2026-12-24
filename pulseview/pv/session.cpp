/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2012-14 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#include <cassert>
#include <memory>
#include <mutex>
#include <stdexcept>

#include <sys/stat.h>

#include <QDebug>
#include <QTimer>
#include <QDir>
#include <QFileInfo>
#include <QApplication>
#include <QCoreApplication>
#include <QEventLoop>

#include "devicemanager.hpp"
#include "globalsettings.hpp"
#include "logging.hpp"
#include "mainwindow.hpp"
#include "platform_hooks.hpp"

#include <pv/dialogs/decoder_channel_dialog.hpp>
#include "session.hpp"
#include "util.hpp"

#include "data/analog.hpp"
#include "data/analogsegment.hpp"
#include "data/decode/decoder.hpp"
#include "data/logic.hpp"
#include "data/logicsegment.hpp"
#include "data/mathsignal.hpp"
#include "data/signalbase.hpp"

#include "devices/hardwaredevice.hpp"
#include "devices/inputfile.hpp"
#include "devices/sessionfile.hpp"

#include "toolbars/mainbar.hpp"

#include "views/trace/analogsignal.hpp"
#include "views/trace/decodetrace.hpp"
#include "views/trace/logicsignal.hpp"
#include "views/trace/signal.hpp"
#include "views/trace/view.hpp"
#include <libsigrokcxx/libsigrokcxx.hpp>
#include <libsigrok/host_feed_profile.h>
#include <fstream>
using namespace std;
#ifdef ENABLE_FLOW
#include <gstreamermm.h>
#include <libsigrokflow/libsigrokflow.hpp>
#endif

#ifdef ENABLE_DECODE
#include <libsigrokdecode/libsigrokdecode.h>
#include "data/decodesignal.hpp"
#endif

using std::bad_alloc;
using std::dynamic_pointer_cast;
using std::find_if;
using std::function;
using std::list;
using std::lock_guard;
using std::make_pair;
using std::make_shared;
using std::map;
using std::max;
using std::move;
using std::mutex;
using std::pair;
using std::recursive_mutex;
using std::runtime_error;
using std::shared_ptr;
using std::string;
#ifdef ENABLE_FLOW
using std::unique_lock;
#endif
using std::unique_ptr;
using std::vector;

using sigrok::Analog;
using sigrok::Channel;
using sigrok::ConfigKey;
using sigrok::DatafeedCallbackFunction;
using sigrok::Error;
using sigrok::InputFormat;
using sigrok::Logic;
using sigrok::Meta;
using sigrok::Packet;
using sigrok::Session;

using Glib::VariantBase;

#ifdef ENABLE_FLOW
using Gst::Bus;
using Gst::ElementFactory;
using Gst::Pipeline;
#endif

using pv::data::SignalGroup;
using pv::util::Timestamp;
using pv::views::trace::Signal;
using pv::views::trace::AnalogSignal;
using pv::views::trace::LogicSignal;
using namespace pv::util;
volatile int done_;

/*
 * How often the memory that is left is looked at, in packets, and how much of
 * it has to be there for a capture to carry on. A capture is held in memory
 * in full, so running the machine out of memory makes it swap and the window
 * stop responding long before anything actually fails.
 */
static const int MemoryCheckInterval = 64;
static const uint64_t MemoryStopThreshold = 512ULL * 1024 * 1024;

/*
 * How long a repeated acquisition on an FX2 board waits before its next
 * frame, in ms. See Session::on_notify_acq_done().
 */
static const int RepeatRestartMs = 120;

namespace pv {

shared_ptr<sigrok::Context> Session::sr_context;

/* Every page of the run gets its own, starting at zero. */
static int next_session_id()
{
	static int next = 0;
	return next++;
}

Session::Session(DeviceManager &device_manager, QString name) :
	id_(next_session_id()),
	shutting_down_(false),
	device_manager_(&device_manager),
	default_name_(name),
	name_(name),
	capture_state_(Stopped),
	cur_samplerate_(0),
	data_saved_(true)
{
	// Use this name also for the QObject instance
	setObjectName(name_);
	done_ = 0;
	out_of_memory_ = false;
	memory_check_countdown_ = 0;
	is_first_trigger_ = false;
	link_stop_reported_ = false;
	connect(this, SIGNAL(notify_acq_done()), this, SLOT(on_notify_acq_done()));
	/*
	 * The memory check runs on the thread that receives the data, so this
	 * is a queued connection and on_show_Error() ends up on the GUI thread,
	 * where stopping the capture is safe.
	 */
	connect(this, SIGNAL(memory_exhausted()), this, SLOT(on_show_Error()));

	refilter_timer_.setSingleShot(true);
	/* Long enough to step a spin box from 0 to 100 without rebuilding
	 * between the steps, short enough that the change feels immediate. */
	refilter_timer_.setInterval(500);
	connect(&refilter_timer_, SIGNAL(timeout()), this, SLOT(on_refilter_timeout()));
}

Session::~Session()
{
	shutting_down_ = true;

	// Stop and join to the thread
	stop_capture();

	for (SignalGroup* group : signal_groups_) {
		group->clear();
		delete group;
	}
	out_of_memory_ = false;

	if (!content_copy_.isEmpty()) {
		pv::platform::drop_local_file(content_copy_);
		content_copy_.clear();
	}
}

void Session::update_device_manager(DeviceManager *device_manager)
{
	device_manager_ = device_manager;

	/*
	 * The bar caches the manager for its device selector. A scan replaces
	 * that object, and a bar still holding the old one reads freed memory
	 * the next time it builds its menu.
	 */
	if (main_bar_)
		main_bar_->update_device_manager(device_manager);
}

DeviceManager& Session::device_manager()
{
	return *device_manager_;
}

int Session::id() const
{
	return id_;
}

DeviceManager* Session::device_manager_ptr()
{
	return device_manager_;
}

const DeviceManager& Session::device_manager() const
{
	return *device_manager_;
}

shared_ptr<sigrok::Session> Session::session() const
{
	if (!device_)
		return shared_ptr<sigrok::Session>();
	return device_->session();
}

shared_ptr<devices::Device> Session::device() const
{
	return device_;
}

QString Session::name() const
{
	return name_;
}

void Session::set_name(QString name)
{
	if (default_name_.isEmpty())
		default_name_ = name;

	name_ = name;

	// Use this name also for the QObject instance
	setObjectName(name_);

	name_changed();
}

void Session::apply_filter_widths(const shared_ptr<data::LogicSegment> &segment)
{
	if (!segment || !logic_data_)
		return;

	const unsigned int channels = min<unsigned int>(logic_data_->num_channels(),
		SR_LOGIC_FILTER_MAX_CHANNELS);
	std::array<uint8_t, SR_LOGIC_FILTER_MAX_CHANNELS> widths{};

	for (const shared_ptr<data::SignalBase> &sig : signalbases_) {
		/*
		 * Only the channels the device samples have a width to give. A
		 * decoder or a generated signal answers with index 0 like any
		 * other, and letting one of them in would clear the width of D0
		 * as soon as a decoder exists.
		 */
		if (!sig || sig->type() != data::SignalBase::LogicChannel ||
				sig->is_generated() || sig->index() >= channels)
			continue;
		widths[sig->index()] = (uint8_t)sig->filter_samples();
	}

	segment->set_filter_widths(widths.data(), channels);
}

void Session::apply_channel_filters()
{
	if (!logic_data_)
		return;

	const unsigned int channels = min<unsigned int>(logic_data_->num_channels(),
		SR_LOGIC_FILTER_MAX_CHANNELS);
	std::array<uint8_t, SR_LOGIC_FILTER_MAX_CHANNELS> widths{};

	for (const shared_ptr<data::SignalBase> &sig : signalbases_) {
		/* Only the sampled channels carry a width; see apply_filter_widths(). */
		if (!sig || sig->type() != data::SignalBase::LogicChannel ||
				sig->is_generated() || sig->index() >= channels)
			continue;
		widths[sig->index()] = (uint8_t)sig->filter_samples();
	}

	/*
	 * A rebuild reports once per slice of the capture, which is far more often
	 * than a number on screen can change usefully: each report re-lays out the
	 * cover text and repaints the whole cover, and that cost was what made the
	 * rebuild slower than it was before there was any cover at all. Reports
	 * inside this window are dropped; the bar still arrives at 100.
	 */
	auto last_report = std::make_shared<QElapsedTimer>();
	last_report->start();

	{
		lock_guard<recursive_mutex> lock(data_mutex_);

		const auto segments = logic_data_->logic_segments();
		const int total = segments.empty() ? 1 : (int)segments.size();
		int index = 0;

		for (const shared_ptr<data::LogicSegment> &segment : segments) {
			/*
			 * Every segment counts for an equal share: a width change
			 * rebuilds all of them, and reporting each one 0..100 would
			 * make the bar run backwards at every segment boundary.
			 */
			const int slot = index++;
			segment->set_progress_callback([this, slot, total, last_report](int percent) {
				const int overall = (slot * 100 + percent) / total;

				if (overall < 100 && last_report->elapsed() < 80)
					return;
				last_report->restart();

				Q_EMIT filter_rebuild_progress(overall);

				/*
				 * The rebuild holds the segment lock, and only this thread
				 * can let the cover repaint itself. Input is excluded so a
				 * click cannot start something that would take the same
				 * lock from underneath the rebuild.
				 */
				QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
			});

			segment->set_filter_widths(widths.data(), channels);
		}
	}

	/*
	 * The trigger is judged inside libsigrok, before any sample reaches this
	 * layer, so the widths have to go down as well. A device that does not
	 * offer the option keeps judging the raw signal; that is a difference in
	 * the trigger only, so it is a debug note rather than an error.
	 */
	const shared_ptr<devices::Device> dev = device();

	if (!dev || !dev->device() || using_file_device())
		return;

	try {
		if (!dev->device()->config_check(sigrok::ConfigKey::LOGIC_FILTER,
				sigrok::Capability::SET))
			return;

		QStringList fields;

		/*
		 * The board may be in a narrower mode than the data was captured
		 * in, and it rejects more widths than it has channels. Send only as
		 * many as it knows about.
		 */
		unsigned int send = channels;
		const size_t present = dev->device()->channels().size();

		if (present && present < send)
			send = (unsigned int)present;

		for (unsigned int i = 0; i < send; i++)
			fields << QString::number(widths[i]);

		dev->device()->config_set(sigrok::ConfigKey::LOGIC_FILTER,
			Glib::Variant<Glib::ustring>::create(
				fields.join(',').toStdString()));
	} catch (const std::exception &error) {
		/*
		 * Wide on purpose: a device that is not open yet answers some of
		 * these calls by throwing, and none of them is worth taking the
		 * page down for. The trigger falls back to the raw signal.
		 */
		qDebug() << "Could not hand the filter widths to the device:"
				 << error.what();
	}

	/*
	 * Whether the driver hands out the filtered stream or the raw one. The
	 * filter runs on both sides of the setting; the difference is which of
	 * the two the session ends up storing.
	 */
	try {
		if (dev->device()->config_check(sigrok::ConfigKey::FILTER_OUTPUT,
				sigrok::Capability::SET))
			dev->device()->config_set(sigrok::ConfigKey::FILTER_OUTPUT,
				Glib::Variant<bool>::create(capture_filtered_));
	} catch (const std::exception &error) {
		qDebug() << "Could not set the filter output:"
				 << error.what();
	}
}

bool Session::capture_filtered() const
{
	return capture_filtered_;
}

void Session::schedule_refilter()
{
	/*
	 * Restart, not start: a change that arrives while the wait is running
	 * has to push the rebuild out again, or a panel still being edited
	 * would get rebuilt underneath the values it is about to apply.
	 */
	refilter_timer_.stop();
	refilter_timer_.start();
}

void Session::on_refilter_timeout()
{
	/*
	 * The panel stays open while a capture runs, so the value can change with
	 * the data thread appending to the very segments this would rebuild. The
	 * rebuild takes the segment lock, which stops the reader - and on this
	 * hardware a reader that stops loses samples. Wait for the capture to end
	 * instead of taking the samples down with it.
	 */
	if (get_capture_state() != Stopped) {
		refilter_timer_.start();
		return;
	}

	refilter();
}

void Session::refilter()
{
	/*
	 * A capture stored already filtered cannot be re-filtered: the widths it
	 * was taken with are part of the samples. A new width is what the next
	 * capture runs with, so there is nothing to rebuild and no cover to put
	 * up here - the value is handed over when the next capture starts.
	 */
	if (capture_filtered_)
		return;

	const vector< shared_ptr<data::SignalBase> > signals = signalbases_;
	vector< shared_ptr<data::DecodeSignal> > decoders;

	/*
	 * Down first: a decoder thread reads the segment, and the segments are
	 * about to be rewritten underneath it.
	 */
	for (const shared_ptr<data::SignalBase> &sig : signals) {
		if (!sig || !sig->is_decode_signal())
			continue;

		shared_ptr<data::DecodeSignal> decode_signal =
			dynamic_pointer_cast<data::DecodeSignal>(sig);

		if (decode_signal) {
			decode_signal->reset_decode();
			decoders.push_back(decode_signal);
		}
	}

	/*
	 * The views are frozen while the cover is up: they are hidden by it, and
	 * letting a full repaint run per report is what turned a two second
	 * rebuild into half a minute on its own.
	 */
	for (const shared_ptr<views::ViewBase> &view : views_) {
		if (view)
			view->setUpdatesEnabled(false);
	}

	Q_EMIT filter_rebuild_started();

	apply_channel_filters();

	Q_EMIT filter_rebuild_finished();

	/*
	 * Redrawn rather than updated: the channel panel is a Qt::Popup window,
	 * and the main window does not repaint while one is up, so an update()
	 * alone would sit in the queue until the panel was closed.
	 */
	for (const shared_ptr<views::ViewBase> &view : views_) {
		if (!view)
			continue;

		view->setUpdatesEnabled(true);
		view->repaint();
		view->update();
	}

	for (const shared_ptr<data::DecodeSignal> &decode_signal : decoders)
		decode_signal->restart_from_scratch();
}
void Session::restart_decoding()
{
	/*
	 * No lock held across this: reset_decode() joins the decoder thread, and
	 * holding the data lock while waiting for a thread that reads the data
	 * would be waiting on ourselves. The list is copied so a signal added
	 * meanwhile does not invalidate the walk.
	 */
	const vector< shared_ptr<data::SignalBase> > signals = signalbases_;

	for (const shared_ptr<data::SignalBase> &sig : signals) {
		if (!sig || !sig->is_decode_signal())
			continue;

		const shared_ptr<data::DecodeSignal> decode_signal =
			dynamic_pointer_cast<data::DecodeSignal>(sig);

		if (decode_signal) {
			/*
			 * The decoder thread reads the input segment, so it has to be
			 * gone before the segments change under it. Same order the
			 * capture restart path uses.
			 */
			decode_signal->restart_from_scratch();
		}
	}
}

QString Session::save_path() const
{
	return save_path_;
}

void Session::set_save_path(QString path)
{
	save_path_ = path;
}

const vector< shared_ptr<views::ViewBase> > Session::views() const
{
	return views_;
}

shared_ptr<views::ViewBase> Session::main_view() const
{
	return main_view_;
}

void Session::set_main_bar(shared_ptr<pv::toolbars::MainBar> main_bar)
{
	main_bar_ = main_bar;
}

shared_ptr<pv::toolbars::MainBar> Session::main_bar() const
{
	return main_bar_;
}

bool Session::data_saved() const
{
	return data_saved_;
}

bool Session::data_held() const
{
	return data_held_;
}

bool Session::can_export_capture() const
{
	/* A repeated acquisition is still going between its runs: it reads Stopped
	 * there, and a copy would stop the loop and take the run it landed in. */
	return data_held_ && (capture_state_ == Stopped) && !is_repeat_acquisition_;
}


void Session::save_setup(QSettings &settings) const
{
	int i;
	int decode_signal_count = 0;
	int gen_signal_count = 0;

	// Save sample count and sample rate from MainBar
	if (main_bar_) {
		main_bar_->save_setup(settings);
	}

	// Save channels and decoders
	for (const shared_ptr<data::SignalBase>& base : signalbases_) {
#ifdef ENABLE_DECODE
		if (base->is_decode_signal()) {
			settings.beginGroup("decode_signal" + QString::number(decode_signal_count++));
			base->save_settings(settings);
			settings.endGroup();
		} else
#endif
		if (base->is_generated()) {
			settings.beginGroup("generated_signal" + QString::number(gen_signal_count++));
			settings.setValue("type", base->type());
			base->save_settings(settings);
			settings.endGroup();
		} else {
			settings.beginGroup(base->internal_name());
			base->save_settings(settings);
			settings.endGroup();
		}
	}

	settings.setValue("decode_signals", decode_signal_count);
	settings.setValue("generated_signals", gen_signal_count);

	// Save view states and their signal settings
	// Note: main_view must be saved as view0
	i = 0;
	settings.beginGroup("view" + QString::number(i++));
	main_view_->save_settings(settings);
	settings.endGroup();

	for (const shared_ptr<views::ViewBase>& view : views_) {
		if (view != main_view_) {
			settings.beginGroup("view" + QString::number(i++));
			settings.setValue("type", view->get_type());
			view->save_settings(settings);
			settings.endGroup();
		}
	}

	settings.setValue("views", i);

	int view_id = 0;
	i = 0;
	for (const shared_ptr<views::ViewBase>& vb : views_) {
		shared_ptr<views::trace::View> tv = dynamic_pointer_cast<views::trace::View>(vb);
		if (tv) {
			for (const shared_ptr<views::trace::TimeItem>& time_item : tv->time_items()) {

				const shared_ptr<views::trace::Flag> flag =
					dynamic_pointer_cast<views::trace::Flag>(time_item);
				if (flag) {
					if (!flag->enabled())
						continue;

					settings.beginGroup("meta_obj" + QString::number(i++));
					settings.setValue("type", "time_marker");
					settings.setValue("assoc_view", view_id);
					GlobalSettings::store_timestamp(settings, "time", flag->time());
					settings.setValue("text", flag->get_text());
					settings.endGroup();
				}
			}

			if (tv->cursors_shown()) {
				settings.beginGroup("meta_obj" + QString::number(i++));
				settings.setValue("type", "selection");
				settings.setValue("assoc_view", view_id);
				const shared_ptr<views::trace::CursorPair> cp = tv->cursors();
				GlobalSettings::store_timestamp(settings, "start_time", cp->first()->time());
				GlobalSettings::store_timestamp(settings, "end_time", cp->second()->time());
				settings.endGroup();
			}
		}

		view_id++;
	}
	settings.setValue("meta_objs", i);
}

void Session::save_settings(QSettings &settings) const
{
	map<string, string> dev_info;
	list<string> key_list;

	if (device_) {
		shared_ptr<devices::HardwareDevice> hw_device =
			dynamic_pointer_cast< devices::HardwareDevice >(device_);

		if (hw_device) {
			/*
			 * One kind of hardware, whatever the driver behind it is: what
			 * tells the devices apart is the information saved below, not
			 * which model this session happens to be on.
			 */
			settings.setValue("device_type", "hardware");
			settings.beginGroup("device");

			key_list.emplace_back("vendor");
			key_list.emplace_back("model");
			key_list.emplace_back("version");
			key_list.emplace_back("serial_num");
			key_list.emplace_back("connection_id");

			dev_info = device_manager_.load()->get_device_info(device_);

			for (string& key : key_list) {
				if (dev_info.count(key))
					settings.setValue(QString::fromUtf8(key.c_str()),
							QString::fromUtf8(dev_info.at(key).c_str()));
				else
					settings.remove(QString::fromUtf8(key.c_str()));
			}

			settings.endGroup();
		}
#if 0
		// Having saved the data to srzip overrides the current device. This is
		// a crappy hack around the fact that saving e.g. an imported file to
		// srzip would require changing the underlying libsigrok device
		if (!save_path_.isEmpty()) {
			QFileInfo fi = QFileInfo(QDir(save_path_), name_);
			settings.setValue("device_type", "sessionfile");
			settings.beginGroup("device");
			settings.setValue("filename", fi.absoluteFilePath());
			settings.endGroup();
		} else {
			shared_ptr<devices::SessionFile> sessionfile_device =
				dynamic_pointer_cast<devices::SessionFile>(device_);

			if (sessionfile_device) {
				settings.setValue("device_type", "sessionfile");
				settings.beginGroup("device");
				settings.setValue("filename", QString::fromStdString(
					sessionfile_device->full_name()));
				settings.endGroup();
			}

			shared_ptr<devices::InputFile> inputfile_device =
				dynamic_pointer_cast<devices::InputFile>(device_);

			if (inputfile_device) {
				settings.setValue("device_type", "inputfile");
				settings.beginGroup("device");
				inputfile_device->save_meta_to_settings(settings);
				settings.endGroup();
			}
		}
#endif
		save_setup(settings);
	}
}

void Session::restore_setup(QSettings &settings)
{
#if 1
	// Restore sample count and sample rate to MainBar
	if (main_bar_) {
		main_bar_->restore_setup(settings);
	}

	/*
	 * The group a channel was saved under: its name is the first one it had,
	 * so a channel that has been renamed since is looked for by its index.
	 */
	auto channel_group = [&settings](const shared_ptr<data::SignalBase> &base) {
		const QStringList groups = settings.childGroups();
		if (groups.contains(base->internal_name()))
			return base->internal_name();
		const QString prefix =
			(base->type() == data::SignalBase::AnalogChannel) ? "A" : "D";
		const QString fallback = prefix + QString::number(base->index());
		return groups.contains(fallback) ? fallback : QString();
	};

	// Restore channels
	for (shared_ptr<data::SignalBase> base : signalbases_) {
		/*
		 * A decoder and a generated signal are not among the D0..D15
		 * entries - each is restored from a group of its own further down.
		 * They answer with an internal name all the same, usually that of
		 * the first channel, and letting them be restored here turns each
		 * of them into another copy of it: that is where the extra D0s
		 * came from when a setup was opened after one that had decoders.
		 */
		if (base->is_decode_signal() || base->is_generated())
			continue;

		const QString group_key = channel_group(base);
		if (group_key.isEmpty())
			continue;

		settings.beginGroup(group_key);
		base->restore_settings(settings);
		settings.endGroup();
	}

	for (shared_ptr<data::SignalBase> base : signalbases_) {
		if (!base->enabled() && !base->is_generated()) {
			for (shared_ptr<views::ViewBase>& viewbase : views_) {
				viewbase->remove_signalbase(base);
			}
		}
	}

	// Restore generated signals
	int gen_signal_count = settings.value("generated_signals").toInt();

	for (int i = 0; i < gen_signal_count; i++) {
		settings.beginGroup("generated_signal" + QString::number(i));
		SignalBase::ChannelType type = (SignalBase::ChannelType)settings.value("type").toInt();
		shared_ptr<data::SignalBase> signal;

		switch (type) {
			case SignalBase::MathChannel:
				signal = make_shared<data::MathSignal>(*this);
				break;
			case SignalBase::DecodeChannel:
				signal = make_shared<data::DecodeSignal>(*this);
				break;
			default:
				qWarning() << tr("Can't restore generated signal of unknown type %1 (%2)") \
				.arg((int)type) \
				.arg(settings.value("name").toString());
				break;
		}
		if (signal) {
			add_generated_signal(signal);
			signal->restore_settings(settings);
		}
		settings.endGroup();
	}

	// Restore decoders
#if 1
	int decode_signal_count = settings.value("decode_signals").toInt();
	for (int i = 0; i < decode_signal_count; i++) {
		settings.beginGroup("decode_signal" + QString::number(i));
		shared_ptr<data::DecodeSignal> signal = add_decode_signal();
		signal->restore_settings(settings);
		settings.endGroup();
	}

	/*
	 * A decoder writes its own labels onto the channels it is bound to while
	 * it is put back, and the last one to claim a channel leaves its label
	 * there. The names the page had are put back after them, so that a page
	 * comes back as it was left rather than wearing the label of whichever
	 * decoder happened to be restored last.
	 */
	for (shared_ptr<data::SignalBase> base : signalbases_) {
		if (base->is_decode_signal() || base->is_generated())
			continue;

		const QString group_key = channel_group(base);
		if (group_key.isEmpty())
			continue;

		settings.beginGroup(group_key);
		if (settings.contains("name"))
			base->set_name(settings.value("name").toString());
		settings.endGroup();
	}
#endif

	// Restore views
	int views = settings.value("views").toInt();

	for (int i = 0; i < views; i++) {
		settings.beginGroup("view" + QString::number(i));
		if (i > 0) {
			views::ViewType type = (views::ViewType)settings.value("type").toInt();
			if (type != views::ViewTypeDecoderBinary && type != views::ViewTypeTabularDecoder)
				add_view(type, this);
			views_.back()->restore_settings(settings);
		} else
			main_view_->restore_settings(settings);

		settings.endGroup();
	}

	// Restore meta objects like markers and cursors
	int meta_objs = settings.value("meta_objs").toInt();

	for (int i = 0; i < meta_objs; i++) {
		settings.beginGroup("meta_obj" + QString::number(i));

		shared_ptr<views::ViewBase> vb;
		shared_ptr<views::trace::View> tv;
		if (settings.contains("assoc_view"))
			vb = views_.at(settings.value("assoc_view").toInt());

		if (vb)
			tv = dynamic_pointer_cast<views::trace::View>(vb);

		const QString type = settings.value("type").toString();

		if ((type == "time_marker") && tv) {
			Timestamp ts = GlobalSettings::restore_timestamp(settings, "time");
			shared_ptr<views::trace::Flag> flag = tv->add_flag(ts);
			flag->set_text(settings.value("text").toString());
		}

		if ((type == "selection") && tv) {
			Timestamp start = GlobalSettings::restore_timestamp(settings, "start_time");
			Timestamp end = GlobalSettings::restore_timestamp(settings, "end_time");
			tv->set_cursors(start, end);
			tv->show_cursors();
		}

		settings.endGroup();
	}
#endif

	/*
	 * The widths came back with the channels, but the segments and the
	 * device only learn about them here: by now the segments exist and the
	 * board may just have been bound.
	 */
	apply_channel_filters();
}

void Session::restore_settings(QSettings &settings)
{
	shared_ptr<devices::Device> device;

	const QString device_type = settings.value("device_type").toString();

	if (device_type == "hardware") {
		map<string, string> dev_info;
		list<string> key_list;

		settings.beginGroup("device");
		key_list.emplace_back("vendor");
		key_list.emplace_back("model");
		key_list.emplace_back("version");
		key_list.emplace_back("serial_num");
		key_list.emplace_back("connection_id");

		for (string key : key_list) {
			const QString k = QString::fromStdString(key);
			if (!settings.contains(k))
				continue;

			const string value = settings.value(k).toString().toStdString();
			if (!value.empty())
				dev_info.insert(make_pair(key, value));
		}
		settings.endGroup();

		/*
		 * The board this page was on: a WeAct one by the serial number that
		 * is its own, any other by the port it sits in. A page whose board
		 * is not here gets none - another board of the same model must not
		 * stand in for it.
		 */
		if (dev_info.count("model") > 0)
			device = device_manager_.load()->find_saved_device(dev_info);

		/*
		 * A page that already holds a board keeps it. What is being restored
		 * here is the setup that goes with the page, not which board it is
		 * on: the board it holds was chosen in this window, and taking it
		 * away would leave two pages on one board - the saved one is a fact
		 * about the last run, not an instruction to move.
		 */
		if (device && !device_) {
			qDebug() << "Restoring the saved device";
			set_device(device);
		} else if (device) {
			qDebug() << "Keeping the board this page is already on";
		}

		/*
		 * The saved setup belongs to a WCH device: its sample rate and
		 * sample count are that device's, and the tool bar has to keep
		 * quoting what the device in use is really doing - the zoom and
		 * pan limits are derived from those numbers. Applying them to
		 * other hardware would leave the view scaled to a sample rate
		 * the device never got.
		 */
		bool is_wch = false;
		if (device_) {
			const shared_ptr<devices::HardwareDevice> hw_dev =
				dynamic_pointer_cast<devices::HardwareDevice>(device_);
			if (hw_dev && get_wch_device_type_by_driver(
					hw_dev->hardware_device()->driver()->name()) !=
					WchDeviceType::None)
				is_wch = true;
		}

		if (is_wch)
			restore_setup(settings);
	}
#if 0
	QString filename;
	if ((device_type == "sessionfile") || (device_type == "inputfile")) {
		if (device_type == "sessionfile") {
			settings.beginGroup("device");
			filename = settings.value("filename").toString();
			settings.endGroup();

			if (QFileInfo(filename).isReadable())
				device = make_shared<devices::SessionFile>(device_manager_.context(),
					filename.toStdString());
		}

		if (device_type == "inputfile") {
			settings.beginGroup("device");
			device = make_shared<devices::InputFile>(device_manager_.context(),
				settings);
			settings.endGroup();
		}


		if (device) {
			set_device(device);
			restore_setup(settings);

			start_capture([](QString infoMessage) {
				// TODO Emulate noquote()
				qDebug() << "Session error:" << infoMessage; });

			set_name(QString::fromStdString(
				dynamic_pointer_cast<devices::File>(device)->display_name(device_manager_)));

			if (!filename.isEmpty()) {
				// Only set the save path if we load an srzip file
				if (device_type == "sessionfile")
					set_save_path(QFileInfo(filename).absolutePath());

				set_name(QFileInfo(filename).fileName());
			}
		}
	}
#endif
}

void Session::on_show_Error()
{
	out_of_memory_ = true;
	switch (get_capture_state()) {
		case Session::Stopped:	
			break;
		case Session::AwaitingTrigger:
		case Session::Running:
			stop_capture();
			break;
	}
	mainwindow_show_error(tr("Out of memory, acquisition stopped."));
}

void Session::on_info_received()
{
	mainwindow_show_info(tr("this feature is currently not supported."));
}

void Session::on_renew_last_decoder_name(QString name)
{
	decoder_name_last_ = name;
}

void Session::select_device(shared_ptr<devices::Device> device)
{
	try {
		if (device){
			set_device(device);
		}
		else {
			set_default_device();
		}
	} catch (const QString &e) {
		// MainWindow::show_session_error(tr("Failed to select device"), e);
	}
}

void Session::set_device(shared_ptr<devices::Device> device)
{
	assert(device);

	/*
	 * The board in hand until the new one is open. A device that refuses to
	 * open used to leave the page with none at all: no port to know it by,
	 * so the next pass could not hand it back and the list it feeds went
	 * empty for good.
	 */
	const shared_ptr<devices::Device> previous = device_;

	device_open_failed_ = false;

	// Ensure we are not capturing before setting the device
	stop_capture();
	if (device_)
		device_->close();
	device_.reset();
	/* The data is gone with the device: nothing is held, and nothing is
	 * waiting to be saved. */
	data_held_ = false;
	data_saved_ = true;

	// Revert name back to default name (e.g. "Session 1") as the data is gone
	name_ = default_name_;
	name_changed();
	save_path_.clear();

	/*
	 * A decoder renames the channel it reads after what it decodes - "TX
	 * (D0)" for D0 - and that name lives on the signal. The signals go
	 * away with the data below, but the name stays on the channel of the
	 * device, which outlives them: put the original names back first, so
	 * the device does not come back wearing the name of a decoder that is
	 * no longer there.
	 */
	for (const shared_ptr<data::SignalBase>& s : signalbases_)
		if (!s->internal_name().isEmpty() &&
			(s->name() != s->internal_name()))
			s->set_name(s->internal_name());

	/*
	 * A decoder reads signals and keeps hold of them. It is taken down
	 * first, through the normal removal path: the signals and the views
	 * it is attached to are cleared just below, and a decoder left in the
	 * list would be handed to them a second time - which is what moving a
	 * session from the demo device to a board used to do.
	 */
#ifdef ENABLE_DECODE
	if (!decode_signal_map_.empty()) {
		vector< shared_ptr<data::DecodeSignal> > decoders;
		decoders.reserve(decode_signal_map_.size());
		for (auto& entry : decode_signal_map_)
			decoders.push_back(entry.first);

		for (auto& decoder : decoders)
			remove_decode_signal(decoder);
	}
#endif

	// Remove all stored data and reset all views
	for (shared_ptr<views::ViewBase> view : views_) {
#ifdef ENABLE_DECODE
		/* The decoders are gone by now; the signals they read are next. */
		view->clear_decode_signals();
#endif
		view->clear_signalbases();
		view->reset_view_state();
	}

	for (SignalGroup* group : signal_groups_) {
		group->clear();
		delete group;
	}
	signal_groups_.clear();

	for (const shared_ptr<data::SignalData>& d : all_signal_data_)
		d->clear();

	all_signal_data_.clear();
	signalbases_.clear();
	cur_logic_segment_.reset();
	
	for (auto& entry : cur_analog_segments_) {
		shared_ptr<sigrok::Channel>(entry.first).reset();
		shared_ptr<data::AnalogSegment>(entry.second).reset();
	}
	logic_data_.reset();

	signals_changed();

	device_ = move(device);

	/* Remember the log line so the message below can tell the driver's
	 * own line from the ones the device scan wrote before it. */
	const QString prior_log = logging.last_sr_message();

	try {
		device_->open();
	} catch (const QString &) {
		/*
		 * A driver names the reason in its log line - an access failure is
		 * what a device held by another program looks like - while the
		 * exception itself only carries a generic error code.
		 */
		const bool is_hw_device =
			dynamic_pointer_cast<devices::HardwareDevice>(device_) != nullptr;

		/* Back to the board the page had: nothing was opened, so the page
		 * stays where it was and the next pass can hand it this one. */
		device_ = previous;
		device_open_failed_ = true;

		if (is_hw_device && !shutting_down_) {
			QString detail = logging.last_sr_message();
			if (detail == prior_log)
				detail.clear();

			QString message = detail.contains("ACCESS") ?
				tr("The device is already in use, or this user has no "
				   "access to it. Close the program that holds it, then "
				   "try again.") :
				tr("The device could not be opened.");
			if (!detail.isEmpty())
				message += "\n\n" + detail;
			MainWindow::show_session_error(tr("Failed to open device"),
				message, main_bar_.get());
		}
	}
	
	/*
	 * The board put back above is closed: no data feed until a pass opens it
	 * again. Its channels do come back, so the page looks like the board it
	 * is instead of an empty trace.
	 */
	if (device_open_failed_)
	{
		if (device_)
			update_signals();
	}
	else if (device_) {
		device_->session()->add_datafeed_callback([=]
			(shared_ptr<sigrok::Device> device, shared_ptr<Packet> packet) {
				data_feed_in(device, packet);
			});

		update_signals();
	}
	device_changed();
}

bool Session::adopt_device_instance(shared_ptr<devices::Device> device)
{
	assert(device);

	if (!device_)
		return false;

	const shared_ptr<sigrok::Device> old_sr_dev = device_->device();
	const shared_ptr<sigrok::Device> new_sr_dev = device->device();
	if (!old_sr_dev || !new_sr_dev)
		return false;

	/*
	 * Every signal has to find the channel it stands for in the instance
	 * that is coming in, or the session would keep channels that belong to
	 * a device it no longer holds: the data feed looks a signal up by the
	 * channel the sample came from. Anything that does not line up means
	 * this is not the same board after all, and the caller has to do a
	 * real switch.
	 */
	const vector< shared_ptr<Channel> > new_channels = new_sr_dev->channels();
	vector< pair< shared_ptr<data::SignalBase>, shared_ptr<Channel> > > rebind;

	for (const shared_ptr<data::SignalBase>& s : signalbases_) {
		const shared_ptr<Channel> old_channel = s->channel();
		if (!old_channel)
			continue;

		const auto iter = find_if(new_channels.begin(), new_channels.end(),
			[&](const shared_ptr<Channel>& ch) {
				return (ch->index() == old_channel->index()) &&
					(ch->type() == old_channel->type()); });

		if (iter == new_channels.end())
			return false;

		rebind.emplace_back(s, *iter);
	}

	/*
	 * Rebuilding the page strips the label a decoder put on a channel
	 * ("RX (D0)" back to "D0"), and the channel keeps the decoder. Keep
	 * the names across the swap so a rescan leaves them as they were.
	 */
	vector<QString> saved_names;
	for (const shared_ptr<data::SignalBase>& s : signalbases_)
		saved_names.push_back(s->name());

	stop_capture();

	/* The instance that is being left, kept in case the new one will not
	 * open: the page has to go on being the board it was. */
	const shared_ptr<devices::Device> previous = device_;

	try {
		device_->close();
	} catch (const sigrok::Error &e) {
		qWarning() << "Error closing the previous device:" << e.what();
	} catch (const QString &msg) {
		qWarning() << "Error closing the previous device:" << msg;
	} catch (...) {
		/* A closed device answers with a bug error, which is of no
		 * consequence here: it is being replaced anyway. */
	}

	device_.reset();
	device_ = move(device);

	try {
		const shared_ptr<devices::HardwareDevice> opened =
			dynamic_pointer_cast<devices::HardwareDevice>(device_);
		if (!opened || !opened->is_open())
			device_->open();
	} catch (const QString &) {
		/*
		 * The board it had, back: it is closed, but the page keeps the
		 * port it is known by, so the pass that finds the board again can
		 * hand it over - and the device list keeps its entry until then.
		 */
		device_ = previous;
		return false;
	}

	device_->session()->add_datafeed_callback([=]
		(shared_ptr<sigrok::Device> device, shared_ptr<Packet> packet) {
			data_feed_in(device, packet);
		});

	/* Enabled is a property of the channel, so it moves with the signal. */
	for (auto& entry : rebind) {
		entry.second->set_enabled(entry.first->channel()->enabled());
		entry.first->set_channel(entry.second);
	}

	/*
	 * No device_changed() here: that is what a session says when the board
	 * in it was replaced, and it makes the tool bar build the device page
	 * again - which drops the triggers and the decoder labels. Nothing of
	 * the sort happened: this is the same board, and the only thing that
	 * changed is the object standing for it. Whoever took it over tells
	 * the tool bar what to refresh.
	 */

	for (size_t i = 0; i < signalbases_.size() && i < saved_names.size(); i++)
		if (signalbases_[i]->name() != saved_names[i])
			signalbases_[i]->set_name(saved_names[i]);

	return true;
}

bool Session::reopen_device()
{
	if (!device_)
		return false;

	const shared_ptr<devices::HardwareDevice> hw =
		dynamic_pointer_cast<devices::HardwareDevice>(device_);

	/* Only a board can sit there closed: a file device is opened by the
	 * path it was loaded from and never by a scan. */
	if (!hw)
		return true;
	if (hw->is_open())
		return true;

	try {
		device_->open();
	} catch (const sigrok::Error &e) {
		qWarning() << "Error opening the device again:" << e.what();
		return false;
	} catch (const QString &msg) {
		qWarning() << "Error opening the device again:" << msg;
		return false;
	}

	device_->session()->add_datafeed_callback([=]
		(shared_ptr<sigrok::Device> device, shared_ptr<Packet> packet) {
			data_feed_in(device, packet);
		});

	/* The board is open again, so the last failure is no longer true. */
	device_open_failed_ = false;

	return true;
}

void Session::set_default_device()
{
	shared_ptr<devices::Device> default_device = NULL;
	const list< shared_ptr<devices::HardwareDevice> > &devices =
		device_manager_.load()->devices();
	if (!devices.empty()) {
		default_device = devices.front();

		for (auto dev : devices) {
			WchDeviceType dev_type = get_wch_device_type_by_driver(
				dev->hardware_device()->driver()->name());
			if (dev_type == WchDeviceType::CH569) {
				default_device = dev;
				break;
			} else if (dev_type == WchDeviceType::CH32H417 && default_device == devices.front()) {
				default_device = dev;
			}
		}

		/* Any other device is real hardware and beats the demo device. */
		if (string(devices.front()->hardware_device()->driver()->name()) == "demo" &&
			default_device == devices.front()) {
			for (auto dev : devices) {
				if (string(dev->hardware_device()->driver()->name()) != "demo") {
					default_device = dev;
					break;
				}
			}
		}
	}
	if (default_device != NULL){
      set_device(default_device);
    }
}	

bool Session::using_file_device() const
{
	shared_ptr<devices::SessionFile> sessionfile_device =
		dynamic_pointer_cast<devices::SessionFile>(device_);

	shared_ptr<devices::InputFile> inputfile_device =
		dynamic_pointer_cast<devices::InputFile>(device_);

	return (sessionfile_device || inputfile_device);
}

/**
 * Convert generic options to data types that are specific to InputFormat.
 *
 * @param[in] user_spec Vector of tokenized words, string format.
 * @param[in] fmt_opts Input format's options, result of InputFormat::options().
 *
 * @return Map of options suitable for InputFormat::create_input().
 */
map<string, Glib::VariantBase>
Session::input_format_options(vector<string> user_spec,
		map<string, shared_ptr<Option>> fmt_opts)
{
	map<string, Glib::VariantBase> result;

	for (auto& entry : user_spec) {
		/*
		 * Split key=value specs. Accept entries without separator
		 * (for simplified boolean specifications).
		 */
		string key, val;
		size_t pos = entry.find("=");
		if (pos == std::string::npos) {
			key = entry;
			val = "";
		} else {
			key = entry.substr(0, pos);
			val = entry.substr(pos + 1);
		}

		/*
		 * Skip user specifications that are not a member of the
		 * format's set of supported options. Have the text input
		 * spec converted to the required input format specific
		 * data type.
		 */
		auto found = fmt_opts.find(key);
		if (found == fmt_opts.end()) {
			qCritical() << "Supplied input option" << QString::fromStdString(key) <<
				"is not a valid option for this input module, it will be ignored!";
			continue;
		}

		shared_ptr<Option> opt = found->second;
		result[key] = opt->parse_string(val);
	}

	return result;
}

void Session::load_init_file(const string &file_name,
	const string &format, const string &setup_file_name)
{
	shared_ptr<InputFormat> input_format;
	map<string, Glib::VariantBase> input_opts;

	if (!format.empty()) {
		const map<string, shared_ptr<InputFormat> > formats =
			device_manager_.load()->context()->input_formats();
		auto user_opts = pv::util::split_string(format, ":");
		string user_name = user_opts.front();
		user_opts.erase(user_opts.begin());
		const auto iter = find_if(formats.begin(), formats.end(),
			[=](const pair<string, shared_ptr<InputFormat> > f) {
				return f.first == user_name; });
		if (iter == formats.end()) {
			MainWindow::show_session_error(tr("Error"),
				tr("Unexpected input format: %1").arg(QString::fromStdString(format)),
				main_bar_.get());
			return;
		}
		input_format = (*iter).second;
		input_opts = input_format_options(user_opts,
			input_format->options());
	}

	load_file(QString::fromStdString(file_name), QString::fromStdString(setup_file_name),
		input_format, input_opts);
}

void Session::load_file(QString file_name, QString setup_file_name,
	shared_ptr<sigrok::InputFormat> format, const map<string, Glib::VariantBase> &options)
{	
	const QString errorMessage(
		QString("Failed to load file %1").arg(file_name));

	/*
	 * Whatever copy the previous content:// document was read through is
	 * done with: this load replaces the session's source, so the copy is
	 * dropped here whether the new file is a document or a plain path.
	 */
	if (!content_copy_.isEmpty()) {
		pv::platform::drop_local_file(content_copy_);
		content_copy_.clear();
	}

	/*
	 * A document the phone's file dialog handed over is a content:// URI;
	 * the libraries open a path. The content is copied out to a local file
	 * first, and everything below reads that copy. A plain path is its own
	 * copy and goes through unchanged.
	 */
	const bool content = pv::platform::is_content_uri(file_name);
	QString local_file = pv::platform::local_copy_for_reading(file_name);
	/* True only for a copy made out of a content URI; a plain path is its
	 * own file and is never handed back. */
	const bool local_copy = content && !local_file.isEmpty();
	if (local_file.isEmpty())
		local_file = file_name;

	// In the absence of a caller's format spec, try to auto detect.
	// Assume "sigrok session file" upon lookup miss.
	if (!format)
		format = device_manager_.load()->context()->input_format_match(local_file.toStdString());
	try {
		if (format)
			set_device(shared_ptr<devices::Device>(
				new devices::InputFile(
					device_manager_.load()->context(),
					local_file.toStdString(),
					format, options)));
		else
			set_device(shared_ptr<devices::Device>(
				new devices::SessionFile(
					device_manager_.load()->context(),
					local_file.toStdString())));
	} catch (Error& e) {
		MainWindow::show_session_error(tr("Failed to load %1").arg(file_name),
			e.what(), main_bar_.get());
		set_default_device();
		main_bar_->update_device_list();
		if (local_copy)
			pv::platform::drop_local_file(local_file);
		return;
	}

	// Use the input file with .pvs extension if no setup file was given
	// (a content:// document has no name beside it to look for one under)
	if (!content) {
		if (setup_file_name.isEmpty()) {
			setup_file_name = file_name;
			setup_file_name.truncate(setup_file_name.lastIndexOf('.'));
			setup_file_name.append(".pvs");
		}

		if (QFileInfo::exists(setup_file_name) && QFileInfo(setup_file_name).isReadable()) {
			QSettings settings_storage(setup_file_name, QSettings::IniFormat);
			restore_setup(settings_storage);
		}
	}

	main_bar_->update_device_list();

	start_capture([&, errorMessage](QString infoMessage) {
		MainWindow::show_session_error(errorMessage, infoMessage,
			main_bar_.get()); });

	// Only set save path if we loaded an srzip file
	if (dynamic_pointer_cast<devices::SessionFile>(device_))
		set_save_path(content ? file_name
			: QFileInfo(file_name).absolutePath());

	/* The session is called after the capture, not after the suffix of the
	 * file it came from. */
	set_name(QFileInfo(file_name).fileName());

	/*
	 * The copy the content URI came through serves the session to its end:
	 * a session file is opened again when the capture is run again, and an
	 * input format re-reads its file on every replay. It is dropped when
	 * the session is destroyed, or when another file takes its place.
	 */
	if (local_copy)
		content_copy_ = local_file;
}

Session::capture_state Session::get_capture_state() const
{
	lock_guard<mutex> lock(sampling_mutex_);
	return capture_state_;
}

void Session::start_capture(function<void (const QString)> error_handler)
{
	if (!device_) {
		// error_handler(tr("No active device set, can't start acquisition."));
		mainwindow_show_error(tr("No active device set, can't start acquisition."));
		return;
	}

	/*
	 * A board that was pulled while its page kept it - the replacement could
	 * not be opened, or a pass has yet to hand it back - is closed here.
	 * Opening it again makes Run work instead of failing inside the driver.
	 */
	if (!reopen_device()) {
		mainwindow_show_error(tr("The device could not be opened."));
		return;
	}
	
	link_stop_reported_ = false;
	stop_capture();

	// Check that at least one channel is enabled
	const shared_ptr<sigrok::Device> sr_dev = device_->device();
	if (sr_dev) {
		const auto channels = sr_dev->channels();
		if (!any_of(channels.begin(), channels.end(),
			[](shared_ptr<Channel> channel) {
				return channel->enabled(); })) {
			// error_handler(tr("No channels enabled."));
			mainwindow_show_error(tr("No channels enabled."));
			return;
		}
	}

	// for (const shared_ptr<views::ViewBase>& vb : views_) {
	// 	shared_ptr<views::trace::View> tv = dynamic_pointer_cast<views::trace::View>(vb);
	// 	if (tv) {
	// 		if(device_->session()->trigger())
	// 			tv->set_segment_display_mode(views::trace::Trace::ShowLastCompleteSegmentOnly);
	// 		else
	// 			tv->set_segment_display_mode(views::trace::Trace::ShowLastSegmentOnly);
	// 	}
	// }

	// Clear signal data
	if(device_->session()->trigger() == nullptr)
	{
		for (const shared_ptr<data::SignalData>& d : all_signal_data_)
			d->clear();
		trigger_list_.clear();
		/*
		 * The data is gone, so the segments start over at id 0 and the
		 * counter that is indexed by that id has to start over with them.
		 * Keeping the old id would make the next segment look like one that
		 * is already there, so the vector would not be grown for it and the
		 * by-id lookups further down would address an entry that is not
		 * there.
		 */
		segment_sample_count_.clear();
		highest_segment_id_ = -1;

		/*
		 * The data a saved file holds has just been thrown away and the
		 * next capture is about to take its place: the page is no longer
		 * that file. Forget where it was saved, so Save asks for a name
		 * again instead of writing the new capture over the old file, and
		 * give the tab the board's name back that it carried before the
		 * save. A file page is left alone: its save path is the file it
		 * was loaded from, which a reload does not change.
		 */
		if (!using_file_device() && !save_path_.isEmpty()) {
			save_path_.clear();
			if (device_) {
				const QString board = QString::fromStdString(
					device_->display_name(device_manager()));
				if (!board.isEmpty())
					set_name(board);
			}
		}
	}

	is_first_trigger_ = true;

	/*
	 * The name is left alone. It used to be reset to the default here,
	 * because a capture starts by throwing the last one away - but the
	 * tab now carries the board the session is on, and renaming it at
	 * every start made the strip say "Session 1" the moment Run was
	 * pressed.
	 */

	// if (sampling_thread_.joinable()) {
	// 	sampling_thread_.join();
	// }

	get_repeat_acquisition(is_repeat_acquisition_);

	/*
	 * The widths go down once more here, right before the acquisition
	 * starts: a board that was rebound since they were last set would
	 * otherwise judge the trigger on the raw signal while the screen shows
	 * the filtered one.
	 */
	{
		/*
		 * A capture that stores the filter's output keeps no raw stream,
		 * which is what the setting is for. A file has no such option: what
		 * it holds is what it holds.
		 */
		GlobalSettings settings;
		capture_filtered_ = !using_file_device() &&
			settings.value(GlobalSettings::Key_General_KeepFilteredOnly).toBool();
	}

	apply_channel_filters();

	// if (is_repeat_acquisition_){
	// 	if (main_bar_->get_sample_count_index() < 3)
	// 		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	// }
	
	if (!pre_trigger_ptr_ && is_repeat_acquisition_)
		pre_trigger_ptr_ = device_->session()->trigger();
	
	// Begin the session
	sampling_thread_ = std::thread(&Session::sample_thread_proc, this, error_handler);
}

void Session::stop_capture()
{
	if (pre_trigger_ptr_ != nullptr && is_repeat_acquisition_){
		device_->session()->set_trigger(pre_trigger_ptr_);
		pre_trigger_ptr_ = nullptr;
	}
	is_repeat_acquisition_ = false;

	if (get_capture_state() != Stopped){
		device_->stop();
	}
	// Check that sampling stopped
	if (sampling_thread_.joinable())
		sampling_thread_.join();
}

void Session::register_view(shared_ptr<views::ViewBase> view)
{
	if (views_.empty())
		main_view_ = view;

	views_.push_back(view);

	// Add all device signals
	update_signals();

	// Add all other signals
	vector< shared_ptr<data::SignalBase> > view_signalbases = view->signalbases();

	for (const shared_ptr<data::SignalBase>& signalbase : signalbases_) {
		const int sb_exists = count_if(
			view_signalbases.cbegin(), view_signalbases.cend(),
			[=](const shared_ptr<data::SignalBase> &sb) {
				return sb == signalbase;
			});

		// Add the signal to the view if it doesn't have it yet
		if (!sb_exists)
			switch (signalbase->type()) {
			case data::SignalBase::AnalogChannel:
			case data::SignalBase::LogicChannel:
			case data::SignalBase::MathChannel:
				view->add_signalbase(signalbase);
				break;
			case data::SignalBase::DecodeChannel:
#ifdef ENABLE_DECODE
				view->add_decode_signal(dynamic_pointer_cast<data::DecodeSignal>(signalbase));
#endif
				break;
			}
	}

	signals_changed();
}

void Session::deregister_view(shared_ptr<views::ViewBase> view)
{
	views_.erase(std::remove_if(views_.begin(), views_.end(),
		[=](shared_ptr<views::ViewBase> v) { return v == view; }),
		views_.end());

	if (views_.empty()) {
		main_view_.reset();

		// Without a view there can be no main bar
		main_bar_.reset();
	}
}

bool Session::has_view(shared_ptr<views::ViewBase> view)
{
	for (shared_ptr<views::ViewBase>& v : views_)
		if (v == view)
			return true;

	return false;
}

double Session::get_samplerate() const
{
	double samplerate = 0.0;
	for (const shared_ptr<pv::data::SignalData>& d : all_signal_data_) {
		assert(d);
		const vector< shared_ptr<pv::data::Segment> > segments =
			d->segments();
		for (const shared_ptr<pv::data::Segment>& s : segments){
			if (s && s.use_count() > 0) {
                samplerate = max(samplerate, s->samplerate());
            }
		}
	}
	// If there is no sample rate given we use samples as unit
	if (samplerate == 0.0)
		samplerate = 1.0;

	return samplerate;
}

double Session::device_samplerate() const
{
	if (cur_samplerate_)
		return (double)cur_samplerate_;

	/*
	 * Nothing captured yet: ask the device, which has been configured with a
	 * rate as soon as it is bound. A board that cannot answer leaves it
	 * unknown rather than pretending to run at some rate.
	 */
	if (!device_ || using_file_device())
		return 0.0;

	try {
		const uint64_t rate =
			device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);

		return rate ? (double)rate : 0.0;
	} catch (const Error &) {
		return 0.0;
	}
}

uint32_t Session::get_highest_segment_id() const
{
	lock_guard<recursive_mutex> lock(data_mutex_);
	return highest_segment_id_;
}

uint64_t Session::get_segment_sample_count(uint32_t segment_id) const
{
	/*
	 * The vector is written by the sampling thread when a segment is added
	 * or grows, so it is read under the same lock to keep a resize from
	 * happening while the bounds and the element are being looked at.
	 */
	lock_guard<recursive_mutex> lock(data_mutex_);
	if (segment_id < segment_sample_count_.size())
		return segment_sample_count_[segment_id];
	else
		return 0;
}

vector<util::Timestamp> Session::get_triggers(uint32_t segment_id) const
{
	// Written by the sampling thread on every trigger, see above.
	lock_guard<recursive_mutex> lock(data_mutex_);
	vector<util::Timestamp> result;

	for (const pair<uint32_t, util::Timestamp>& entry : trigger_list_)
		if (entry.first == segment_id)
			result.push_back(entry.second);

	return result;
}

const vector< shared_ptr<data::SignalBase> > Session::signalbases() const
{
	return signalbases_;
}

uint32_t Session::get_signal_count(data::SignalBase::ChannelType type) const
{
	return count_if(signalbases_.begin(), signalbases_.end(),
		[=] (shared_ptr<SignalBase> sb) { return sb->type() == type; });
}

uint32_t Session::get_next_signal_index(data::SignalBase::ChannelType type)
{
	next_index_list_[type]++;
	return next_index_list_[type];
}

void Session::add_generated_signal(shared_ptr<data::SignalBase> signal)
{
	signalbases_.push_back(signal);

	for (shared_ptr<views::ViewBase>& view : views_)
		view->add_signalbase(signal);

	update_signals();
}

void Session::remove_generated_signal(shared_ptr<data::SignalBase> signal)
{
	if (shutting_down_)
		return;

	signalbases_.erase(std::remove_if(signalbases_.begin(), signalbases_.end(),
		[=](shared_ptr<data::SignalBase> s) { return s == signal; }),
		signalbases_.end());

	for (shared_ptr<views::ViewBase>& view : views_)
		view->remove_signalbase(signal);

	update_signals();
}

#if 1
shared_ptr<data::DecodeSignal> Session::add_decode_signal()
{
	shared_ptr<data::DecodeSignal> signal;

	try {
		// Create the decode signal
		signal = make_shared<data::DecodeSignal>(*this);

		signalbases_.push_back(signal);

		// Add the decode signal to all views
		for (shared_ptr<views::ViewBase>& view : views_)
			view->add_decode_signal(signal);
	} catch (runtime_error& e) {
		remove_decode_signal(signal);
		return nullptr;
	}
	signals_changed();
	decode_signal_map_.insert(pair<shared_ptr<data::DecodeSignal>, QString>(signal, decoder_name_last_));
	return signal;
}

void Session::remove_decode_signal(shared_ptr<data::DecodeSignal> signal)
{
	if (shutting_down_)
		return;

	// Restore original signal names, but only if no other decoder still uses them
	for (const auto& ch : signal->get_channels()) {
		if (!ch.assigned_signal || ch.assigned_signal->internal_name().isEmpty())
			continue;

		// Check if any other DecodeSignal still references this signal
		bool still_used = false;
		for (const auto& sb : signalbases_) {
			if (sb.get() == signal.get() || !sb->is_decode_signal())
				continue;
			auto other = dynamic_pointer_cast<data::DecodeSignal>(sb);
			if (!other) continue;
			for (const auto& other_ch : other->get_channels()) {
				if (other_ch.assigned_signal == ch.assigned_signal) {
					still_used = true;
					break;
				}
			}
			if (still_used) break;
		}

		if (!still_used) {
			std::const_pointer_cast<data::SignalBase>(ch.assigned_signal)
				->set_name(ch.assigned_signal->internal_name());
		}
	}

	signalbases_.erase(std::remove_if(signalbases_.begin(), signalbases_.end(),
		[=](shared_ptr<data::SignalBase> s) { return s == signal; }),
		signalbases_.end());

	for (shared_ptr<views::ViewBase>& view : views_)
		view->remove_decode_signal(signal);
	decode_signal_map_.erase(signal);
	signals_changed();
}

void Session::create_demo_uart_decoder()
{
	const srd_decoder* uart_decoder = nullptr;
	for (GSList* li = (GSList*)srd_decoder_list(); li; li = li->next) {
		const srd_decoder* d = (srd_decoder*)li->data;
		if (strcmp(d->id, "uart") == 0) {
			uart_decoder = d;
			break;
		}
	}

	if (!uart_decoder) {
		qDebug() << "UART decoder not found";
		return;
	}

	if (views_.empty()) {
		qDebug() << "Views not ready, cannot create decoder";
		return;
	}

	shared_ptr<data::DecodeSignal> signal = add_decode_signal();
	if (!signal) {
		return;
	}

	signal->stack_decoder(uart_decoder, false);

	// Auto-assign TX→D0, RX→D1 for demo device
	// Use assign_signal_no_decode to avoid premature begin_decode()
	{
		shared_ptr<data::SignalBase> d0, d1;
		for (const shared_ptr<data::SignalBase>& sb : signalbases_) {
			if (sb->internal_name() == "D0") d0 = sb;
			if (sb->internal_name() == "D1") d1 = sb;
		}
		const auto channels = signal->get_channels();
		for (const auto& ch : channels) {
			QString ch_name = ch.name.toLower();
			if (ch_name.contains("tx") && d0)
				signal->assign_signal_no_decode(ch.id, d0);
			else if (ch_name.contains("rx") && d1)
				signal->assign_signal_no_decode(ch.id, d1);
		}
	}

	// Set baudrate=115200
	for (GSList* l = uart_decoder->options; l; l = l->next) {
		const srd_decoder_option* opt = (srd_decoder_option*)l->data;
		if (strcmp(opt->id, "baudrate") == 0) {
			GVariant* baud_value = nullptr;
			if (g_variant_is_of_type(opt->def, G_VARIANT_TYPE_UINT64)) {
				baud_value = g_variant_new_uint64(115200);
			} else if (g_variant_is_of_type(opt->def, G_VARIANT_TYPE_UINT32)) {
				baud_value = g_variant_new_uint32(115200);
			} else if (g_variant_is_of_type(opt->def, G_VARIANT_TYPE_INT64)) {
				baud_value = g_variant_new_int64(115200);
			} else if (g_variant_is_of_type(opt->def, G_VARIANT_TYPE_INT32)) {
				baud_value = g_variant_new_int32(115200);
			} else {
				qDebug() << "Unknown baudrate type, using default";
				continue;
			}
			if (baud_value && !signal->decoder_stack().empty()) {
				signal->decoder_stack().back()->set_option("baudrate", baud_value);
			}
			break;
		}
	}

	// Set data_format to ascii
	for (GSList* l = uart_decoder->options; l; l = l->next) {
		const srd_decoder_option* opt = (srd_decoder_option*)l->data;
		if (strcmp(opt->id, "format") == 0) {
			GVariant* format_value = g_variant_new_string("ascii");
			if (format_value && !signal->decoder_stack().empty()) {
				signal->decoder_stack().back()->set_option("format", format_value);
			}
			break;
		}
	}

	// All configuration done, start decode once
	signal->begin_decode();
}
#endif

bool Session::all_segments_complete(uint32_t segment_id) const
{
	bool all_complete = true;

	for (const shared_ptr<data::SignalBase>& base : signalbases_)
		if (!base->segment_is_complete(segment_id))
			all_complete = false;

	return all_complete;
}

MetadataObjManager* Session::metadata_obj_manager()
{
	return &metadata_obj_manager_;
}

void Session::set_capture_state(capture_state state)
{
	if (state == capture_state_) {
		return;
	}

	if (state == Running)
		acq_time_.restart();
	if (state == Stopped)
		qDebug("Acquisition took %.2f s", acq_time_.elapsed() / 1000.);

	{
		lock_guard<mutex> lock(sampling_mutex_);
		capture_state_ = state;
	}

	capture_state_changed(state);
}

void Session::update_signals()
{
	if (!device_) {
		signalbases_.clear();
		logic_data_.reset();
		for (shared_ptr<views::ViewBase>& view : views_) {
			view->clear_signalbases();
#ifdef ENABLE_DECODE
			view->clear_decode_signals();
#endif
		}
		return;
	}

	lock_guard<recursive_mutex> lock(data_mutex_);

	const shared_ptr<sigrok::Device> sr_dev = device_->device();
	if (!sr_dev) {
		signalbases_.clear();
		logic_data_.reset();
		for (shared_ptr<views::ViewBase>& view : views_) {
			view->clear_signalbases();
#ifdef ENABLE_DECODE
			view->clear_decode_signals();
#endif
		}
		return;
	}

	/*
	 * A file brings the channels it holds with it, while the count the
	 * tool bar was last left at belongs to the hardware. Taking it over
	 * for a file would claim channels the file has no samples for.
	 */
	const bool from_file = using_file_device();

	// Detect what data types we will receive
	auto channels = sr_dev->channels();
	unsigned int logic_channel_count = count_if(
		channels.begin(), channels.end(),
		[] (shared_ptr<Channel> channel) {
			return channel->type() == sigrok::ChannelType::LOGIC; });
	if (!from_file)
		logic_channel_count = main_bar_->get_channel_number();
	logic_channel_count_ = logic_channel_count;
	// Create a common data container for the logic signalbases
	{
		lock_guard<recursive_mutex> data_lock(data_mutex_);

		if (logic_channel_count == 0) {
			logic_data_.reset();
		} else if (!logic_data_) {
			// No existing logic data, create new one
			logic_data_.reset(new data::Logic(logic_channel_count));
			assert(logic_data_);
			for (auto& sb : signalbases_) {
				if (sb->type() == data::SignalBase::LogicChannel)
					sb->set_data(logic_data_);
			}
			for (auto it = all_signal_data_.begin(); it != all_signal_data_.end(); ) {
				if (dynamic_pointer_cast<data::Logic>(*it))
					it = all_signal_data_.erase(it);
				else
					++it;
			}
			all_signal_data_.insert(logic_data_);
		} else if (logic_data_->num_channels() != logic_channel_count) {
			if (logic_channel_count > logic_data_->num_channels()) {
				logic_data_->set_num_channels(logic_channel_count);
			}
		}
	}

	/*
	 * A file names the channels it was captured with and leaves the rest
	 * of them disabled, so those are the ones a signal is made for. A
	 * file that enables none of them is taken as it stands, rather than
	 * ending up with nothing to show at all.
	 */
	bool file_picks_channels = from_file && any_of(
		channels.begin(), channels.end(),
		[] (shared_ptr<Channel> channel) { return channel->enabled(); });

	// Create signalbases if necessary
	for (auto channel : sr_dev->channels()) {
		if (file_picks_channels && !channel->enabled())
			continue;

		// Try to find the channel in the list of existing signalbases
		const auto iter = find_if(signalbases_.cbegin(), signalbases_.cend(),
			[=](const shared_ptr<SignalBase> &sb) { return sb->channel() == channel; });

		// Not found, let's make a signalbase for it
		if (iter == signalbases_.cend()) {
			shared_ptr<SignalBase> signalbase;
			switch(channel->type()->id()) {
			case SR_CHANNEL_LOGIC:
				signalbase = make_shared<data::SignalBase>(channel, data::SignalBase::LogicChannel);
				signalbases_.push_back(signalbase);

				all_signal_data_.insert(logic_data_);
				signalbase->set_data(logic_data_);

				connect(this, SIGNAL(capture_state_changed(int)),
					signalbase.get(), SLOT(on_capture_state_changed(int)));
				
				break;

			case SR_CHANNEL_ANALOG:
				signalbase = make_shared<data::SignalBase>(channel, data::SignalBase::AnalogChannel);
				signalbases_.push_back(signalbase);

				shared_ptr<data::Analog> data(new data::Analog());
				all_signal_data_.insert(data);
				signalbase->set_data(data);

				connect(this, SIGNAL(capture_state_changed(int)),
					signalbase.get(), SLOT(on_capture_state_changed(int)));
				break;
			}
		}
	}

	// Create and assign default signal groups if needed
	if (signal_groups_.empty()) {
		for (auto& entry : sr_dev->channel_groups()) {
			const shared_ptr<sigrok::ChannelGroup>& group = entry.second;

			if (group->channels().size() <= 1)
				continue;

			SignalGroup* sg = new SignalGroup(QString::fromStdString(entry.first));
			for (const shared_ptr<sigrok::Channel>& channel : group->channels()) {
				for (shared_ptr<data::SignalBase> s : signalbases_) {
					if (s->channel() == channel) {
						sg->append_signal(s);
						break;
					}
				}
			}
			signal_groups_.emplace_back(sg);
		}
	}

	// Update all views
	for (shared_ptr<views::ViewBase>& viewbase : views_) {
		vector< shared_ptr<SignalBase> > view_signalbases =
				viewbase->signalbases();

		// Add all non-decode signalbases that don't yet exist in the view
		for (shared_ptr<SignalBase>& session_sb : signalbases_) {
			if (session_sb->type() == SignalBase::DecodeChannel)
				continue;

			if (!session_sb->enabled())
				continue;

			const auto iter = find_if(view_signalbases.cbegin(), view_signalbases.cend(),
				[=](const shared_ptr<SignalBase> &sb) { return sb == session_sb; });

			if (iter == view_signalbases.cend())
				viewbase->add_signalbase(session_sb);
		}

		// Remove all non-decode signalbases that no longer exist
		for (shared_ptr<SignalBase>& view_sb : view_signalbases) {
			if (view_sb->type() == SignalBase::DecodeChannel)
				continue;

			const auto iter = find_if(signalbases_.cbegin(), signalbases_.cend(),
				[=](const shared_ptr<SignalBase> &sb) {	return sb == view_sb; });

			if (iter == signalbases_.cend())
				viewbase->remove_signalbase(view_sb);
		}
	}

#ifdef ENABLE_DECODE
	/*
	 * A channel mode change disables the signals the narrower capture has
	 * no room for (D8..D15 after switching to 8 channels).  Decoder
	 * channels bound to them have to lose the binding, otherwise the
	 * decoder would read a bit that is not in the sample.
	 */
	for (const shared_ptr<SignalBase>& sb : signalbases_) {
		if (!sb->is_decode_signal())
			continue;
		auto ds = dynamic_pointer_cast<data::DecodeSignal>(sb);
		if (ds)
			ds->drop_unavailable_channels();
	}
#endif

	signals_changed();
}

shared_ptr<data::SignalBase> Session::signalbase_from_channel(
	shared_ptr<sigrok::Channel> channel) const
{
	for (shared_ptr<data::SignalBase> sig : signalbases_) {
		assert(sig);
		if (sig->channel() == channel)
			return sig;
	}
	return shared_ptr<data::SignalBase>();
}

/*
 * The text of a failed step is the name of its error code - "generic/
 * unspecified error" for SR_ERR - while what went wrong is in the lines
 * libsigrok logged just before. They go under the code, so the dialog says
 * which step refused instead of only that one did.
 */
static QString error_with_sr_log(const sigrok::Error &e)
{
	QString text = QString::fromUtf8(e.what());
	for (const QString &line : logging.last_sr_messages()) {
		if (!line.isEmpty() && !text.contains(line))
			text += "\n" + line;
	}
	return text;
}

void Session::sample_thread_proc(function<void (const QString)> error_handler)
{
	assert(error_handler);
#ifdef ENABLE_FLOW
	pipeline_ = Pipeline::create();

	source_ = ElementFactory::create_element("filesrc", "source");
	sink_ = RefPtr<AppSink>::cast_dynamic(ElementFactory::create_element("appsink", "sink"));

	pipeline_->add(source_)->add(sink_);
	source_->link(sink_);

	source_->set_property("location", Glib::ustring("/tmp/dummy_binary"));

	sink_->set_property("emit-signals", TRUE);
	sink_->signal_new_sample().connect(sigc::mem_fun(*this, &Session::on_gst_new_sample));

	// Get the bus from the pipeline and add a bus watch to the default main context
	RefPtr<Bus> bus = pipeline_->get_bus();
	bus->add_watch(sigc::mem_fun(this, &Session::on_gst_bus_message));

	// Start pipeline and Wait until it finished processing
	pipeline_done_interrupt_ = false;
	pipeline_->set_state(Gst::STATE_PLAYING);

	unique_lock<mutex> pipeline_done_lock_(pipeline_done_mutex_);
	pipeline_done_cond_.wait(pipeline_done_lock_);

	// Let the pipeline free all resources
	pipeline_->set_state(Gst::STATE_NULL);

#else
	if (!device_)
		return;

	try {
		cur_samplerate_ = device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);
	} catch (Error& e) {
		cur_samplerate_ = 0;
	}

	out_of_memory_ = false;

	{
		lock_guard<recursive_mutex> lock(data_mutex_);
		cur_logic_segment_.reset();
		cur_analog_segments_.clear();
		if(device_->session()->trigger() == nullptr)
			for (shared_ptr<data::SignalBase> sb : signalbases_)
				sb->clear_sample_data();
		// Read by the GUI through get_highest_segment_id().
		highest_segment_id_ = -1;
		/*
		 * The counts and the trigger marks belong to the capture before: the
		 * page reads them while this one is being armed, and would take the
		 * old totals for the new capture's (a full bar at the first look).
		 */
		segment_sample_count_.clear();
		trigger_list_.clear();
	}
	frame_began_ = false;

	try {
		device_->start();
	} catch (Error& e) {
		mainwindow_show_error(error_with_sr_log(e));
		is_repeat_acquisition_ = false;
		{
			/*
			 * Deliberately not done through set_capture_state(): that one
			 * would emit a Running state to the GUI on the way to the
			 * Stopped state set below. The lock is taken anyway, the state
			 * is read under it.
			 */
			lock_guard<mutex> lock(sampling_mutex_);
			capture_state_ = Running;
		}
		goto Stopped;
	}

	set_capture_state(device_->session()->trigger() ?
		AwaitingTrigger : Running);

	try {
		device_->run();	
	} catch (Error& e) {
		mainwindow_show_error(error_with_sr_log(e));
		is_repeat_acquisition_ = false;
		goto Stopped;
	} catch (QString& e) {
		mainwindow_show_error(e);
		is_repeat_acquisition_ = false;
		goto Stopped;
	}

	Stopped:
	/*
	 * Ask before the state change is announced: a capture the driver
	 * stopped because of the link ends a repeated acquisition too, and
	 * the run/stop button has to show "Start" instead of staying on
	 * "Stop" for a repeat that is not going to happen.
	 *
	 * If the driver stopped the capture because of the link, tell the user
	 * why. Anything the host simply could not consume is reported as
	 * LinkStopReason::None and stays silent.
	 */
	if (report_link_stop_reason() != LinkStopReason::None)
		is_repeat_acquisition_ = false;

	/*
	 * What the capture left behind is held from here on, before the state
	 * change is announced: the window offers a copy of it on the tab of
	 * the page, and that has to see the data already there.
	 */
	if (!dynamic_pointer_cast<devices::File>(device_)) {
		data_saved_ = false;
		data_held_ = true;
	}

	set_capture_state(Stopped);

	// Confirm that SR_DF_END was received
	if (cur_logic_segment_)
		qDebug() << "WARNING: SR_DF_END was not received.";
#endif

	// Optimize memory usage
	free_unused_memory();

	if (is_repeat_acquisition_)
		notify_acq_done();
}

void Session::on_notify_acq_done()
{
	/*
	 * Decide before the join: the next run is only wanted while the flag
	 * still holds. A Stop pressed while this event was queued has cleared
	 * it, and starting anyway - or joining a sampling thread that a new run
	 * has already replaced - is what left the button stuck on Stop.
	 */
	if (!is_repeat_acquisition_ || link_stop_reported_)
		return;

	if (sampling_thread_.joinable())
		sampling_thread_.join();

	/* The flag can be cleared again while the join above waits. */
	if (!is_repeat_acquisition_ || link_stop_reported_)
		return;

	/*
	 * An FX2 board (fx2lafw) does not take the start request that comes
	 * the instant after the transfers of the previous frame were cancelled:
	 * the request times out and the repeat ends in "capture failed". With a
	 * short gap in between the board takes it as it should. The delay is
	 * for that driver alone; every other one starts straight away, as it
	 * always did.
	 */
	bool fx2 = false;
	if (const shared_ptr<devices::HardwareDevice> hw =
			dynamic_pointer_cast<devices::HardwareDevice>(device_)) {
		const shared_ptr<sigrok::HardwareDevice> sr = hw->hardware_device();
		fx2 = sr && sr->driver() && sr->driver()->name() == "fx2lafw";
	}

	auto restart = [this]() {
		if (!is_repeat_acquisition_ || link_stop_reported_)
			return;

		start_capture([&](QString message) {
			qDebug() << "Capture failed";
		});
	};

	if (fx2)
		QTimer::singleShot(RepeatRestartMs, this, restart);
	else
		restart();
}

void Session::free_unused_memory()
{
	/*
	 * The containers walked here are filled by the sampling thread, so the
	 * lock has to be held: without it this can iterate a vector or a set
	 * that is being reallocated underneath it.
	 */
	lock_guard<recursive_mutex> lock(data_mutex_);
	for (const shared_ptr<data::SignalData>& data : all_signal_data_) {
		const vector< shared_ptr<data::Segment> > segments = data->segments();

		for (const shared_ptr<data::Segment>& segment : segments)
			segment->free_unused_memory();
	}
}

void Session::signal_new_segment()
{
	// Grows the counters that the GUI reads, see get_segment_sample_count().
	lock_guard<recursive_mutex> lock(data_mutex_);

	int new_segment_id = 0;

	if ((cur_logic_segment_ != nullptr) || !cur_analog_segments_.empty()) {

		// Determine new frame/segment number, assuming that all
		// signals have the same number of frames/segments
		if (cur_logic_segment_) {
			new_segment_id = logic_data_->get_segment_count() - 1;
		} else {
			shared_ptr<sigrok::Channel> any_channel =
				(*cur_analog_segments_.begin()).first;

			shared_ptr<data::SignalBase> base = signalbase_from_channel(any_channel);
			assert(base);

			shared_ptr<data::Analog> data(base->analog_data());
			assert(data);

			new_segment_id = data->get_segment_count() - 1;
		}
	}

	if (new_segment_id > highest_segment_id_) {
		highest_segment_id_ = new_segment_id;
		/*
		 * The vector is indexed by segment id, so it has to be grown far
		 * enough to reach that id, and not just by one element: a trigger
		 * clears it while the segments themselves are kept, so the ids that
		 * follow carry on where the ones before left off.
		 */
		if (segment_sample_count_.size() <=
		    static_cast<size_t>(highest_segment_id_))
			segment_sample_count_.resize(
				static_cast<size_t>(highest_segment_id_) + 1, 0);
		new_segment(highest_segment_id_);
	}
}

void Session::signal_segment_completed()
{
	int segment_id = 0;

	for (const shared_ptr<data::SignalBase>& signalbase : signalbases_) {
		// We only care about analog and logic channels, not derived ones
		if (signalbase->type() == data::SignalBase::AnalogChannel) {
			segment_id = signalbase->analog_data()->get_segment_count() - 1;
			break;
		}

		if (signalbase->type() == data::SignalBase::LogicChannel) {
			segment_id = signalbase->logic_data()->get_segment_count() - 1;
			break;
		}
	}

	if (segment_id >= 0)
		segment_completed(segment_id);
}

#ifdef ENABLE_FLOW
bool Session::on_gst_bus_message(const Glib::RefPtr<Gst::Bus>& bus, const Glib::RefPtr<Gst::Message>& message)
{
	(void)bus;

	if ((message->get_source() == pipeline_) && \
		((message->get_message_type() == Gst::MESSAGE_EOS)))
		pipeline_done_cond_.notify_one();

	// TODO Also evaluate MESSAGE_STREAM_STATUS to receive error notifications

	return true;
}

Gst::FlowReturn Session::on_gst_new_sample()
{
	RefPtr<Gst::Sample> sample = sink_->pull_sample();
	RefPtr<Gst::Buffer> buf = sample->get_buffer();

	for (uint32_t block_id = 0; block_id < buf->n_memory(); block_id++) {
		RefPtr<Gst::Memory> buf_mem = buf->get_memory(block_id);
		Gst::MapInfo mapinfo;
		buf_mem->map(mapinfo, Gst::MAP_READ);

		shared_ptr<sigrok::Packet> logic_packet =
			sr_context->create_logic_packet(mapinfo.get_data(), buf->get_size(), 1);

		try {
			feed_in_logic(dynamic_pointer_cast<sigrok::Logic>(logic_packet->payload()));
		} catch (bad_alloc&) {
			out_of_memory_ = true;
			device_->stop();
			buf_mem->unmap(mapinfo);
			return Gst::FLOW_ERROR;
		}

		buf_mem->unmap(mapinfo);
	}

	return Gst::FLOW_OK;
}
#endif

void Session::feed_in_header()
{
	// Nothing to do here for now
}

void Session::feed_in_meta(shared_ptr<Meta> meta)
{
	for (auto& entry : meta->config()) {
		switch (entry.first->id()) {
		case SR_CONF_SAMPLERATE:
			cur_samplerate_ = g_variant_get_uint64(entry.second.gobj());
			break;
		default:
			qDebug() << "Received meta data key" << entry.first->id() << ", ignoring.";
			break;
		}
	}

	signals_changed();
}

void Session::feed_in_trigger(uint64_t trigger_offs)
{
	/*
	 * Read the sample rate before taking the lock: the call goes out to the
	 * device, and waiting for the answer with the lock held would block the
	 * GUI and the memory cleanup for as long as the device takes to reply.
	 */
	const uint64_t samplerate =
		device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);

	/*
	 * Written by this thread, read by the GUI through get_triggers(),
	 * get_segment_sample_count() and get_highest_segment_id().
	 *
	 * The segments themselves are kept across a trigger, so their ids carry
	 * on where they left off; the counter is grown far enough to reach them
	 * again in signal_new_segment(). The highest id is deliberately left
	 * alone here: the trigger is placed in the segment it landed in, which
	 * is the one that id names.
	 */
	lock_guard<recursive_mutex> lock(data_mutex_);

	trigger_list_.clear();
	segment_sample_count_.clear();

	/*
	 * The segment the trigger landed in is kept, and the samples after
	 * the trigger go into it. The counter has to reach that id again as
	 * soon as they come in: this driver sends the pre-trigger window
	 * before it announces the trigger, so the segment already exists
	 * here and no new one is made for these samples - signal_new_segment()
	 * would not grow the vector for them. Left empty, every read stays 0
	 * for the rest of the capture.
	 */
	if (highest_segment_id_ >= 0)
		segment_sample_count_.resize(
			static_cast<size_t>(highest_segment_id_) + 1, 0);

	// The channel containing most samples should be most accurate
	uint64_t sample_count = 0;
	cur_samplerate_ = samplerate;
	/*
	 * A trigger that arrives before any sample of this capture has been fed
	 * finds the segments still holding the capture before: those samples are
	 * no part of where this trigger sits. With no pre-trigger data there is
	 * nothing of this capture to count yet, and the trigger is at its start.
	 *
	 * (is_first_trigger_ is set in start_capture() before the sampling
	 * thread is started and only that thread clears it afterwards, so it
	 * reads true here exactly when no sample of this capture has come in.)
	 */
	if (!is_first_trigger_) {
		for (const shared_ptr<pv::data::SignalData>& d : all_signal_data_) {
			assert(d);
			uint64_t temp_count = 0;

			const vector< shared_ptr<pv::data::Segment> > segments =
				d->segments();
			for (const shared_ptr<pv::data::Segment> &s : segments)
				temp_count += s->get_sample_count();

			if (temp_count > sample_count)
				sample_count = temp_count;
		}
	}

	uint32_t segment_id = 0;  // Default segment when no frames are used

	// If a frame began, we'd ideally be able to use the highest segment ID for
	// the trigger. However, as new segments are only created when logic or
	// analog data comes in, this doesn't work if the trigger appears right
	// after the beginning of the frame, before any sample data.
	// For this reason, we use highest segment ID + 1 if no sample data came in
	// yet and the highest segment ID otherwise.
	if (frame_began_) {
		segment_id = highest_segment_id_;
		if (!cur_logic_segment_ && (cur_analog_segments_.size() == 0))
			segment_id++;
	}
	// TODO Create timestamp from segment start time + segment's current sample count
	util::Timestamp timestamp = (double)(sample_count + trigger_offs) / cur_samplerate_;
	trigger_list_.emplace_back(segment_id, timestamp);
	/*
	 * A trigger at the very first sample, with an empty pre-trigger window,
	 * arrives before any sample of this capture: no segment exists yet and
	 * highest_segment_id_ is still -1 from start_capture(). A view compares
	 * the id with the segment it shows (0) and would drop the marker; the
	 * trigger sits at the start of segment 0 then, the same id that was
	 * recorded in trigger_list_ above.
	 */
	trigger_event(highest_segment_id_ >= 0 ? highest_segment_id_
		: static_cast<int>(segment_id), timestamp);
}

void Session::feed_in_frame_begin()
{
	frame_began_ = true;
}

void Session::feed_in_frame_end()
{
	if (!frame_began_)
		return;
	{
		lock_guard<recursive_mutex> lock(data_mutex_);

		if (cur_logic_segment_)
			cur_logic_segment_->set_complete();

		for (auto& entry : cur_analog_segments_) {
			shared_ptr<data::AnalogSegment> segment = entry.second;
			segment->set_complete();
		}

		cur_logic_segment_.reset();
		cur_analog_segments_.clear();
	}

	frame_began_ = false;

	signal_segment_completed();
}

/*
 * A capture the driver stopped because of the link deserves a warning: the
 * samples that are missing leave no trace in the data, the waveform just
 * shows glitches where two pieces were glued together, so the user has to be
 * told to pick a different sample rate. A device that fell silent early is
 * reported the same way -- most often the link is at fault there too.
 *
 * The driver has already stopped the acquisition by the time this runs, it
 * aborts as soon as it sees the problem.
 */
LinkStopReason Session::report_link_stop_reason()
{
	if (!device_ || !device_->device())
		return LinkStopReason::None;

	uint64_t reason = 0;
	try {
		reason = device_->read_config<uint64_t>(ConfigKey::LINK_STOP_REASON);
	} catch (Error& e) {
		qDebug() << "Link stop reason check failed:" << e.what();
		return LinkStopReason::None;
	}

	qDebug() << "Link stop reason:" << (qulonglong)reason;

	if (reason == static_cast<uint64_t>(LinkStopReason::None))
		return LinkStopReason::None;

	uint64_t configured = 0;
	try {
		configured = device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);
	} catch (Error& e) {
		return LinkStopReason::None;
	}

	/*
	 * What the driver counted as delivered: 0 for a driver that keeps no
	 * count, or for a board that went away before one could be taken.
	 */
	uint64_t delivered = 0;
	try {
		delivered = device_->read_config<uint64_t>(ConfigKey::LINK_RATE);
	} catch (Error& e) {
		delivered = 0;
	}

	qDebug() << "Driver stopped the capture at" << configured << "Hz,"
		<< "reason" << (qulonglong)reason
		<< ", delivered" << (qulonglong)delivered << "B/s";

	/*
	 * Remember the stop: the message box runs its own event loop, and a
	 * repeated acquisition must not be restarted while it is open.
	 */
	link_stop_reported_ = true;

	sample_rate_too_low(configured, reason, delivered);

	return static_cast<LinkStopReason>(reason);
}

void Session::feed_in_logic(shared_ptr<sigrok::Logic> logic)
{
	if (logic->data_length() == 0) {
		qDebug() << "WARNING: Received logic packet with 0 samples.";
		return;
	}

	/*
	 * The whole capture is held in memory, so a long one at a high sample
	 * rate can use up everything the machine has. Once that happens the
	 * system starts swapping, the window stops responding and the capture
	 * is unusable anyway, so it is worth stopping before it gets there.
	 * The check is spread over several packets so that the system call
	 * stays out of the hot path.
	 */
	if (--memory_check_countdown_ <= 0) {
		memory_check_countdown_ = MemoryCheckInterval;

		if (out_of_memory_)
			return;

		const uint64_t available = pv::util::available_memory();
		if (available > 0 && available < MemoryStopThreshold) {
			qDebug() << "Only" << (qulonglong)available
				 << "bytes of memory left, stopping the capture.";
			out_of_memory_ = true;
			Q_EMIT memory_exhausted();
			return;
		}

		/*
		 * A phone's memory does not show in what is left of the system's:
		 * swapped out, the capture reads as healthy long after it has
		 * outgrown what the phone lets a process hold, and the system
		 * then ends it. What a capture may take is known here - the
		 * sample count selector is sized on the same figure - so the
		 * process is stopped once what it holds walks past it, with one
		 * MemoryStopThreshold on top left to the window itself.
		 */
		const uint64_t budget = pv::util::capture_memory_budget();
		if (budget > 0 &&
				pv::util::process_memory() > budget + MemoryStopThreshold) {
			qDebug() << "The process holds"
				 << (qulonglong)pv::util::process_memory()
				 << "bytes, more than the capture is allowed; stopping.";
			out_of_memory_ = true;
			Q_EMIT memory_exhausted();
			return;
		}
	}

	if (logic->unit_size() > 8)
		throw QString(tr("Can't handle more than 64 logic channels."));
		
	if (!cur_samplerate_) {
		try {
			cur_samplerate_ = device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);
		} catch (Error& e) {
			// Do nothing
		}
	}

	lock_guard<recursive_mutex> lock(data_mutex_);

	if(device_->session()->trigger() && is_first_trigger_)
	{
		for (const shared_ptr<data::SignalData>& d : all_signal_data_)
			d->clear();

		for (shared_ptr<data::SignalBase> sb : signalbases_)
			sb->clear_sample_data();

		is_first_trigger_ = false;
	}

	if (!logic_data_) {
		// The only reason logic_data_ would not have been created is
		// if it was not possible to determine the signals when the
		// device was created.
		update_signals();
	}
	if (!cur_logic_segment_) {
		// This could be the first packet after a trigger
		set_capture_state(Running);

		// Create a new data segment
		cur_logic_segment_ = make_shared<data::LogicSegment>(
			*logic_data_, logic_data_->get_segment_count(),
			logic->unit_size() , cur_samplerate_,
			main_bar_->get_sample_count());
		logic_data_->push_segment(cur_logic_segment_);
		if (using_file_device()) {
			/*
			 * What the segment is told is how wide a sample in the file
			 * is, which is every channel the file holds and not only the
			 * ones given a signal: the ones that are shown are addressed
			 * by their bit, and D5 of an eight channel file still sits in
			 * the sixth bit of a one byte sample.
			 */
			logic_channel_count_ = logic_data_->num_channels();
		} else if (!is_wch_device(main_bar_->get_vendorName()) && main_bar_->get_vendorName() != "demo") {
			logic_channel_count_ = 16;
		} else {
			logic_channel_count_ = main_bar_->get_channel_number();
		}
		cur_logic_segment_->set_channel_numner(logic_channel_count_);
		cur_logic_segment_->set_input_filtered(capture_filtered_);
		apply_filter_widths(cur_logic_segment_);
		signal_new_segment();
		connect(cur_logic_segment_.get(), SIGNAL(memoryError()), this, SLOT(on_show_Error()));
	}
	cur_logic_segment_->append_payload(logic);
	/*
	 * Both bounds are checked rather than trusted: the id and the vector are
	 * grown together in signal_new_segment(), and an index past the end of
	 * the vector would corrupt the heap instead of failing loudly.
	 */
	{
		// Read by the GUI through get_segment_sample_count().
		lock_guard<recursive_mutex> lock(data_mutex_);
		if (highest_segment_id_ >= 0 &&
		    static_cast<size_t>(highest_segment_id_) < segment_sample_count_.size())
			segment_sample_count_[highest_segment_id_] =
				max(segment_sample_count_[highest_segment_id_],
					cur_logic_segment_->get_sample_count());
	}

	/*
	 * Everything connected to data_received() runs here, on the driver's
	 * read thread, and so is part of the feed time the driver measures.
	 */
	{
		const gint64 start = g_get_monotonic_time();
		data_received();
		sr_host_feed_add(SR_HOST_FEED_RECEIVED,
			g_get_monotonic_time() - start);
	}
}

void Session::feed_in_analog(shared_ptr<sigrok::Analog> analog)
{
	if (analog->num_samples() == 0) {
		qDebug() << "WARNING: Received analog packet with 0 samples.";
		return;
	}

	if (!cur_samplerate_)
		try {
			cur_samplerate_ = device_->read_config<uint64_t>(ConfigKey::SAMPLERATE);
		} catch (Error& e) {
			// Do nothing
		}

	lock_guard<recursive_mutex> lock(data_mutex_);

	const vector<shared_ptr<Channel>> channels = analog->channels();
	bool sweep_beginning = false;

	unique_ptr<float[]> data(new float[analog->num_samples() * channels.size()]);
	analog->get_data_as_float(data.get());

	if (signalbases_.empty())
		update_signals();

	float *channel_data = data.get();

	for (auto& channel : channels) {
		shared_ptr<data::AnalogSegment> segment;

		// Try to get the segment of the channel
		const map< shared_ptr<Channel>, shared_ptr<data::AnalogSegment> >::
			iterator iter = cur_analog_segments_.find(channel);
		if (iter != cur_analog_segments_.end())
			segment = (*iter).second;
		else {
			// If no segment was found, this means we haven't
			// created one yet. i.e. this is the first packet
			// in the sweep containing this segment.
			sweep_beginning = true;

			// Find the analog data associated with the channel
			shared_ptr<data::SignalBase> base = signalbase_from_channel(channel);
			assert(base);

			shared_ptr<data::Analog> data(base->analog_data());
			assert(data);

			// Create a segment, keep it in the maps of channels
			segment = make_shared<data::AnalogSegment>(
				*data, data->get_segment_count(), cur_samplerate_);
			cur_analog_segments_[channel] = segment;

			// Push the segment into the analog data.
			data->push_segment(segment);

			signal_new_segment();
		}

		assert(segment);

		// Append the samples in the segment
		segment->append_interleaved_samples(channel_data++, analog->num_samples(),
			channels.size());

		{
			// Read by the GUI through get_segment_sample_count().
			lock_guard<recursive_mutex> lock(data_mutex_);
			if (highest_segment_id_ >= 0 &&
			    static_cast<size_t>(highest_segment_id_) < segment_sample_count_.size())
				segment_sample_count_[highest_segment_id_] =
					max(segment_sample_count_[highest_segment_id_],
						segment->get_sample_count());
		}
	}

	if (sweep_beginning) {
		// This could be the first packet after a trigger
		set_capture_state(Running);
	}

	data_received();
}
void Session::device_detached()
{
	// set_capture_state(Stopped);
	// stop_capture();
	main_bar_->reset_device_selector();
}

void Session::data_feed_in(shared_ptr<sigrok::Device> device,
	shared_ptr<Packet> packet)
{
	(void)device;
	assert(device);
	assert(packet);

	uint64_t trigger_offs = 0;
	if (out_of_memory_)
		return;
	switch (packet->type()->id()) {
	case SR_DF_HEADER:
		feed_in_header();
		break;

	case SR_DF_META:
		feed_in_meta(dynamic_pointer_cast<Meta>(packet->payload()));
		break;      

	case SR_DF_TRIGGER:
		trigger_offs = main_bar_->get_trigger_offset();
		feed_in_trigger(trigger_offs);
		break;

	case SR_DF_LOGIC:
		try {
			shared_ptr<Logic> logic = dynamic_pointer_cast<Logic>(packet->payload());
			feed_in_logic(logic);
		} catch (bad_alloc&) {
			/*
			 * Ran out of memory in the middle of the capture. Handled the
			 * same way as the analog case below rather than being swallowed:
			 * the capture has to be stopped, and the stop belongs on the
			 * GUI thread.
			 */
			out_of_memory_ = true;
			Q_EMIT memory_exhausted();
		}
		break;

	case SR_DF_ANALOG:
		try {
			feed_in_analog(dynamic_pointer_cast<Analog>(packet->payload()));
		} catch (bad_alloc&) {
			out_of_memory_ = true;
			device_->stop();
		}
		break;

	case SR_DF_FRAME_BEGIN:
		feed_in_frame_begin();
		break;

	case SR_DF_FRAME_END:
		feed_in_frame_end();
		break;

	case SR_DF_END:
		// Strictly speaking, this is performed when a frame end marker was
		// received, so there's no point doing this again. However, not all
		// devices use frames, and for those devices, we need to do it here.
		{
			lock_guard<recursive_mutex> lock(data_mutex_);

			if (cur_logic_segment_)
				cur_logic_segment_->set_complete();

			for (auto& entry : cur_analog_segments_) {
				shared_ptr<data::AnalogSegment> segment = entry.second;
				segment->set_complete();
			}

			cur_logic_segment_.reset();
			cur_analog_segments_.clear();
		}
		
		break;

	default:
		break;
	}
}

void Session::on_data_saved()
{
	data_saved_ = true;
}

#ifdef ENABLE_DECODE
void Session::on_new_decoders_selected(vector<const srd_decoder*> decoders)
{
	assert(decoders.size() > 0);

	shared_ptr<data::DecodeSignal> signal = add_decode_signal();

	if (signal)
		for (unsigned int i = 0; i < decoders.size(); i++) {
			const srd_decoder* d = decoders[i];
			signal->stack_decoder(d, false);  // Don't begin_decode yet; dialog will trigger it on OK
		}

	// Auto-open decoder configuration dialog
	if (signal) {
		qDebug() << "Session: creating DecoderChannelDialog";
		dialogs::DecoderChannelDialog dlg(*this, signal, decoders,
			QApplication::activeWindow());
		qDebug() << "Session: calling dlg.exec()";
		if (dlg.exec() == QDialog::Rejected) {
			qDebug() << "Session: dialog cancelled, removing decoder signal";
			remove_decode_signal(signal);
		}
		qDebug() << "Session: dlg.exec() returned, dialog about to be destroyed";
	}
}
#endif

} // namespace pv
