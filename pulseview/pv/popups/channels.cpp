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

#include <map>

#include <QApplication>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QString>
#include <QRadioButton>
#include <QGroupBox>
#include <QStringList>
#include <QDebug>
#include <QTimer>
#include <QMessageBox>
#include <QDoubleSpinBox>
#include <QMap>
#include <cmath>

#include "channels.hpp"
#include <pv/session.hpp>
#include <pv/util.hpp>
#include <pv/binding/device.hpp>
#include <pv/data/logic.hpp>
#include <pv/data/logicsegment.hpp>
#include <pv/data/signalbase.hpp>
#include <pv/devices/device.hpp>
#include <pv/devices/hardwaredevice.hpp>
#include <pv/toolbars/mainbar.hpp>

using std::make_shared;
using std::map;
using std::shared_ptr;
using std::unordered_set;
using std::vector;

using pv::data::SignalBase;
using pv::data::Logic;
using pv::data::LogicSegment;

using sigrok::Channel;
using sigrok::ChannelGroup;
using sigrok::Device;

using namespace pv::util;

namespace pv {
namespace popups {

namespace {

/*
 * The setting is the level at the input, and the level on the input pins is
 * what the driver is given. Measured on this device: 1.0 V at the input
 * puts 0.6 V on the pins and 3.3 V at the input puts 1.5 V on them, so the
 * two are not a fixed ratio of one another. The levels in between follow
 * the line those two draw.
 */
double input_level_to_pin_level(double input)
{
	const double input_lo = 1.0, input_hi = 3.3;
	const double pin_lo = 0.6, pin_hi = 1.5;

	return pin_lo + (input - input_lo) *
		(pin_hi - pin_lo) / (input_hi - input_lo);
}

}   // namespace

Channels::Channels(Session &session, QString device_name, QWidget *parent) :
	Popup(parent),
	session_(session),
	device_name_(device_name),
	updating_channels_(false),
	device_mode_(DeviceMode::OTHER),
	is_usb2_(false),
	current_mode_(0),
	threshold_selector_1_(nullptr),
	threshold_selector_2_(nullptr),
	voltage_level_spinbox_(nullptr),
	mode_selector_(nullptr),
	adc_channel_selector_(nullptr),
	adc_precision_selector_(nullptr),
	adc_channel_label_(nullptr),
	adc_precision_label_(nullptr),
	threshold_label_(nullptr),
	device_name_label_(nullptr),
	serial_number_label_(nullptr),
	logic_props_box_(nullptr),
	analog_props_box_(nullptr),
	check_box_mapper_(this),
	channel_max_(16),
	skip_hardware_command_(false),
	pre_trigger_selector_(nullptr),
	is_weact_logic_v2_(false),
	model_()
{
	// Initialize the CH569 threshold mapping table
	threshold_value_map_ = {
		{0, 4.2f},
		{1, 3.5f},
		{2, 3.1f},
		{3, 2.0f},
		{4, 1.0f}
	};

	for (int i = 0; i < 4; ++i) {
		radioChannels[i] = nullptr;
	}

	setLayout(&layout_);

	/*
	 * The values take the width the page is given.
	 *
	 * The style may answer the form-layout question with "as wide as the
	 * hint", and then the row of channels keeps its own narrow width while
	 * the dialog around it is as wide as the page asks for: what is left
	 * over is a band of nothing down the right side, which reads as a piece
	 * that was cut off rather than as a margin.
	 */
	layout_.setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
	layout_.setRowWrapPolicy(QFormLayout::DontWrapRows);

	device_mode_ = determineDeviceMode();

	init_ui();

	/*
	 * Take the size the content asks for, so the popup grows with a large
	 * font or a different style instead of squeezing the "Use N channels"
	 * radios and the channel grid.
	 *
	 * A fixed height is worse than useless here: whatever it adds over the
	 * content is handed to the rows, and a device with only a few rows
	 * (fx2lafw) then gets rows so tall that each label sits well above the
	 * value it belongs to.
	 */
	layout_.activate();
	setMinimumSize(layout_.minimumSize());
}

QSize Channels::sizeHint() const
{
	/* The popup opens at the size its content needs. */
	return minimumSize();
}


Channels::DeviceMode Channels::determineDeviceMode() const
{
	WchDeviceType wch_type = get_wch_device_type(device_name_);

	if (wch_type == WchDeviceType::None) {
		return DeviceMode::OTHER;
	}

	bool is_usb2 = is_usb2_;

	if (wch_type == WchDeviceType::CH569) {
		return is_usb2 ? DeviceMode::CH569_USB2 : DeviceMode::CH569_USB3;
	}

	// The CH32H417 defaults to logic analyzer mode
	if (wch_type == WchDeviceType::CH32H417) {
		return is_usb2 ? DeviceMode::CH32H417_USB2_LOGIC : DeviceMode::CH32H417_USB3_LOGIC;
	}

	return DeviceMode::OTHER;
}

// ============================================================================
// UI initialization
// ============================================================================

void Channels::init_ui()
{
	const shared_ptr<sigrok::Device> device = session_.device()->device();
	assert(device);

	map<shared_ptr<Channel>, shared_ptr<SignalBase>> signal_map;
	unordered_set<shared_ptr<SignalBase>> sigs;

	/*
	 * A file was captured with the channels it enables and holds no
	 * samples for the rest of them, so those are left out instead of
	 * being offered as channels that cannot be shown. A device names
	 * every channel it has, so all of them stay listed for it.
	 */
	const bool from_file = session_.using_file_device();

	for (const shared_ptr<data::SignalBase>& b : session_.signalbases()) {
		if (from_file && !b->enabled())
			continue;
		sigs.insert(b);
	}
	for (const shared_ptr<SignalBase>& sig : sigs) {
		signal_map[sig->channel()] = sig;
	}

	layout_.setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
	
	if (device_mode_ != DeviceMode::OTHER) {

		model_ = device->model();
		is_weact_logic_v2_ = model_.find(util::WeActV2ModelName) != string::npos;
		
		/* The port is what tells two boards of one model apart, so it
		 * comes before the model that they share. */
		const string port = device->connection_id();
		if (!port.empty()) {
			port_label_ = new QLabel(QString::fromStdString(port));
			layout_.addRow(tr("Port:"), port_label_);
		}

		device_name_label_ = new QLabel();
		device_name_label_->setText(QString::fromStdString(model_));
		layout_.addRow(tr("Model:"), device_name_label_);
		
		serial_number_label_ = new QLabel();
		serial_number_label_->setText(QString::fromStdString(device->serial_number()));
		layout_.addRow(tr("SN:"), serial_number_label_);

		options_box_ = new QGroupBox(tr("Options"), this);
		options_box_->setAlignment(Qt::AlignHCenter);
		QFormLayout* options_layout = new QFormLayout();
		QVBoxLayout* vbox_layout = new QVBoxLayout();

		init_threshold_selectors(options_layout);
		init_channel_radios(vbox_layout);

		options_box_->setLayout(options_layout);
		options_layout->addRow(vbox_layout);
		layout_.addRow(options_box_);
	} else {
		init_other_ui();
	}

	for (auto& entry : device->channel_groups()) {
		const shared_ptr<ChannelGroup> group = entry.second;
		vector<shared_ptr<SignalBase>> group_sigs;
		for (auto& channel : group->channels()) {
			const auto iter = signal_map.find(channel);
			if (iter == signal_map.end())
				break;
			group_sigs.push_back((*iter).second);
			signal_map.erase(iter);
		}
		populate_group(group, group_sigs);
	}

	vector<shared_ptr<SignalBase>> global_analog_sigs, global_logic_sigs;
	for (auto& channel : device->channels()) {
		const auto iter = signal_map.find(channel);
		if (iter != signal_map.end()) {
			const shared_ptr<SignalBase> signal = (*iter).second;
			if (signal->type() == SignalBase::AnalogChannel)
				global_analog_sigs.push_back(signal);
			else
				global_logic_sigs.push_back(signal);
		}
	}

	populate_group(nullptr, global_logic_sigs);
	populate_group(nullptr, global_analog_sigs);

	/*
	 * mappedObject() is what Qt 5.15 and Qt 6 both carry; the older
	 * mapped(QWidget*) of Qt 5 is gone in Qt 6, where the mapper is a
	 * QtCore class and does not know about QWidget, and mappedWidget()
	 * never made it there.
	 */
	connect(&check_box_mapper_, SIGNAL(mappedObject(QObject*)),
		this, SLOT(on_channel_checked(QObject*)));

	init_channel_state();

	QWidget* bottom_spacer = new QWidget(this);
	bottom_spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	bottom_spacer->setFixedHeight(1);
	layout_.addRow(bottom_spacer);
}

void Channels::init_wch_ui()
{
	// The WCH device UI is created in populate_group
}

void Channels::init_other_ui()
{
	/*
	 * A device that is not a WCH one still has a model and usually a serial
	 * number, and how far its buffer reaches back before the trigger is
	 * worth setting for it as well. Everything that only makes sense for
	 * the WCH hardware - threshold levels, channel widths, ADC settings -
	 * stays out.
	 */
	if (session_.using_file_device() || !session_.device())
		return;

	const shared_ptr<sigrok::Device> device = session_.device()->device();
	if (!device)
		return;

	/* The port is what distinguishes two boards of one model, so it is
	 * shown for every device that names one, above the shared model. */
	const string port = device->connection_id();
	if (!port.empty()) {
		port_label_ = new QLabel(QString::fromStdString(port));
		layout_.addRow(tr("Port:"), port_label_);
	}

	const string model = device->model();
	if (!model.empty()) {
		device_name_label_ = new QLabel(QString::fromStdString(model));
		layout_.addRow(tr("Model:"), device_name_label_);
	}

	const string serial = device->serial_number();
	if (!serial.empty()) {
		serial_number_label_ = new QLabel(QString::fromStdString(serial));
		layout_.addRow(tr("SN:"), serial_number_label_);
	}

	/*
	 * Only a device that takes a capture ratio can place the trigger. The
	 * demo device reports one but generates its own signal, so the setting
	 * never reaches anything and is left out.
	 */
	bool can_pre_trigger = false;
	try {
		can_pre_trigger = device->config_check(
			sigrok::ConfigKey::CAPTURE_RATIO, sigrok::Capability::SET);
	} catch (sigrok::Error &error) {
		qDebug() << "Failed to check the capture ratio support:" << error.what();
	}

	const shared_ptr<devices::HardwareDevice> hw_device =
		std::dynamic_pointer_cast<devices::HardwareDevice>(session_.device());
	const bool is_demo = hw_device &&
		(hw_device->hardware_device()->driver()->name() == "demo");

	if (can_pre_trigger && !is_demo) {
		pre_trigger_selector_ = new QDoubleSpinBox();
		pre_trigger_selector_->setRange(0, 100);
		pre_trigger_selector_->setSingleStep(1);
		pre_trigger_selector_->setDecimals(0);
		pre_trigger_selector_->setSuffix("%");

		/*
		 * The driver is where the ratio lives and it outlives this page,
		 * which is rebuilt every time the device options are closed.
		 * Starting the box at zero made a ratio the user had set look
		 * like it had been dropped.
		 */
		guint64 ratio = 0;
		try {
			if (device->config_check(sigrok::ConfigKey::CAPTURE_RATIO,
					sigrok::Capability::GET))
				ratio = Glib::VariantBase::cast_dynamic<Glib::Variant<guint64>>(
					device->config_get(sigrok::ConfigKey::CAPTURE_RATIO)).get();
		} catch (sigrok::Error &error) {
			qDebug() << "Failed to read the capture ratio:" << error.what();
		}
		pre_trigger_selector_->setValue(ratio > 100 ? 100 : ratio);

		pre_trigger_selector_->setToolTip(util::wrap_tooltip_text(tr(
			"With a repeating signal the trigger point floats: this is a limit "
			"rather than a fixed place.")));
		connect(pre_trigger_selector_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
			this, &Channels::pre_trigger_changed);
		layout_.addRow(tr("Pre-trigger"), pre_trigger_selector_);
	}
}

void Channels::key_start_stop_toggled(bool enabled)
{
	/* Held until the page is closed.  Switching the poll on from inside the
	 * page would let a press fire a capture while the page is still up,
	 * which is not what the operator asked for by ticking the box. */
	key_enabled_ = enabled;
}

void Channels::show_key_enabled(bool enabled)
{
	key_enabled_ = enabled;

	if (!key_checkbox_)
		return;

	/* Blocked, because this is the stored value coming back rather than a
	 * press: the slot would take it for one. */
	QSignalBlocker blocker(key_checkbox_);
	key_checkbox_->setChecked(enabled);
}

void Channels::show_led_brightness(int level)
{
	if (!led_brightness_selector_)
		return;

	const int index = led_brightness_selector_->findData(level);
	if (index < 0)
		return;

	QSignalBlocker blocker(led_brightness_selector_);
	led_brightness_selector_->setCurrentIndex(index);
}

void Channels::led_brightness_changed(int index)
{
	const int level = led_brightness_selector_->itemData(index).toInt();

	/* Kept, applied and written out by the bar, the way the input level is. */
	if (session_.main_bar())
		session_.main_bar()->set_led_brightness(level);
}

void Channels::init_channel_state()
{
	updating_channels_ = true;

	/*
	 * A device outside the WCH family keeps the state of its channels in
	 * the driver, and that state is what the page has to show. Clearing
	 * the boxes first and switching everything on again would hand the
	 * device channels the user had turned off - and this page is rebuilt
	 * every time the device options are closed, so it happened on every
	 * visit.
	 */
	if (device_mode_ == DeviceMode::OTHER) {
		for (auto* cb : logic_checkboxes_) {
			auto it = checkbox_signal_map_.find(cb);
			const bool on = (it != checkbox_signal_map_.end()) &&
				it->second->channel() && it->second->channel()->enabled();
			cb->setChecked(on);
			if (it != checkbox_signal_map_.end())
				it->second->set_enabled(on);
		}
		updating_channels_ = false;
		return;
	}

	for (auto* cb : logic_checkboxes_) {
		cb->setChecked(false);
		auto it = checkbox_signal_map_.find(cb);
		if (it != checkbox_signal_map_.end()) {
			it->second->set_enabled(false);
		}
	}
	for (auto* cb : analog_checkboxes_) {
		cb->setChecked(false);
		auto it = checkbox_signal_map_.find(cb);
		if (it != checkbox_signal_map_.end()) {
			it->second->set_enabled(false);
		}
	}

	for (int i = 0; i < 4; ++i) {
		if (radioChannels[i] && radioChannels[i]->isChecked()) {
			channel_max_ = 16;
			updating_channels_ = false;
			channelSelect(i);
			updating_channels_ = true;
			break;
		}
	}

	updating_channels_ = false;
}

void Channels::init_channel_radios(QVBoxLayout* layout)
{
	QStringList channel_modes;
	bool is_ch32h417 = (device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	                 device_mode_ == DeviceMode::CH32H417_USB2_LOGIC ||
	                 device_mode_ == DeviceMode::CH32H417_ADC);

	if (is_ch32h417) {
		// CH32H417: the sample rates depend on the USB version
		if (device_mode_ == DeviceMode::CH32H417_USB2_LOGIC) {
			// CH32H417 USB 2.0: up to 40 MHz with 2/4/8 channels, up to 20 MHz with 16 channels
			channel_modes << tr("Use 2 channels (Max 40MHz)");
			channel_modes << tr("Use 4 channels (Max 40MHz)");
			channel_modes << tr("Use 8 channels (Max 40MHz)");
			channel_modes << tr("Use 16 channels (Max 20MHz)");
		} else {
			// CH32H417 USB 3.0: up to 200 MHz
			channel_modes << tr("Use 2 channels (Max 200MHz)");
			channel_modes << tr("Use 4 channels (Max 200MHz)");
			channel_modes << tr("Use 8 channels (Max 200MHz)");
			channel_modes << tr("Use 16 channels (Max 200MHz)");
		}
	} else if (device_mode_ == DeviceMode::CH569_USB3) {
		// CH569 USB3.0
		channel_modes << tr("Use 2 channels (Max 1GHz)");
		channel_modes << tr("Use 4 channels (Max 500MHz)");
		channel_modes << tr("Use 8 channels (Max 250MHz)");
		channel_modes << tr("Use 16 channels (Max 125MHz)");
	} else if (device_mode_ == DeviceMode::CH569_USB2) {
		 //TODO
		channel_modes << tr("Use 2 channels (Max 500MHz)");
		channel_modes << tr("Use 4 channels (Max 250MHz)");
		channel_modes << tr("Use 8 channels (Max 125MHz)");
		channel_modes << tr("Use 16 channels (Max 62.5MHz)");
	}

	for (int i = 0; i < channel_modes.size(); ++i) {
		radioChannels[i] = new QRadioButton(channel_modes[i]);
		layout->addWidget(radioChannels[i]);
		connect(radioChannels[i], &QRadioButton::clicked, this, [this, i]() {
			channelSelect(i);
		});
	}

	if (channel_modes.size() > 0) {
		radioChannels[channel_modes.size() - 1]->setChecked(true);
	}
}

void Channels::init_threshold_selectors(QFormLayout* layout)
{
	const shared_ptr<sigrok::Device> device = session_.device()->device();

	bool is_ch569 = (device_mode_ == DeviceMode::CH569_USB3 ||
	                 device_mode_ == DeviceMode::CH569_USB2);
	bool is_ch32h417 = (device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	                 device_mode_ == DeviceMode::CH32H417_USB2_LOGIC);
	
	layout->setLabelAlignment(Qt::AlignCenter | Qt::AlignVCenter);
	if (is_ch569) {
		// The CH569 has two threshold groups
		QStringList thresholds = {"0.5V", "0.8V", "0.9V", "1.3V", "1.6V"};

		threshold_selector_1_ = new QComboBox();
		threshold_selector_1_->setMinimumWidth(100);
		threshold_selector_1_->addItems(thresholds);
		threshold_selector_1_->setCurrentIndex(4);  // CH569 default 1.6 V
		connect(threshold_selector_1_, SIGNAL(currentIndexChanged(int)),
			this, SLOT(on_set_threshold_value_1(int)));
		layout->addRow(tr("Trigger Threshold(0~7 Channel)"), threshold_selector_1_);

		threshold_selector_2_ = new QComboBox();
		threshold_selector_2_->setMinimumWidth(100);
		threshold_selector_2_->addItems(thresholds);
		threshold_selector_2_->setCurrentIndex(4);
		connect(threshold_selector_2_, SIGNAL(currentIndexChanged(int)),
			this, SLOT(on_set_threshold_value_2(int)));
		layout->addRow(tr("Trigger Threshold(8~15 Channel)"), threshold_selector_2_);

		threshold_label_ = nullptr;
		adc_channel_selector_ = nullptr;
	} else if (is_ch32h417) {
		mode_selector_ = new QComboBox();
		mode_selector_->setMinimumWidth(100);
		mode_selector_->addItem(tr("Logic Analyzer"));
		for (auto& channel : device->channels()) {
			if (channel->type() == sigrok::ChannelType::ANALOG) {
				mode_selector_->addItem(tr("ADC"));
				break;
			}
		}
		connect(mode_selector_, SIGNAL(currentIndexChanged(int)),
			this, SLOT(on_mode_changed(int)));

		if(mode_selector_->count() > 1)
			layout->addRow(tr("Device Mode"), mode_selector_);

		voltage_level_spinbox_ = new QDoubleSpinBox();
		if(is_weact_logic_v2_)
		{
			voltage_level_spinbox_->setRange(1.0, 3.3);
			voltage_level_spinbox_->setValue(3.3);
		}
		else
		{
			voltage_level_spinbox_->setRange(0.8, 2.3);
			voltage_level_spinbox_->setValue(2.3);
		}
		voltage_level_spinbox_->setSingleStep(0.1);
		voltage_level_spinbox_->setDecimals(1);
		voltage_level_spinbox_->setSuffix("V");
		/*
		 * The level the threshold is set to has to go with the signal
		 * that is measured: the level of every sample is decided against
		 * it, so a signal that reaches further than the setting is read
		 * at the level of the setting, and one that does not reach it
		 * can be read as if it never changed.
		 */
		voltage_level_spinbox_->setToolTip(util::wrap_tooltip_text(tr(
			"Always match this to the level of the signal being measured, or "
			"the samples will be read at the wrong level.")));
		/*
		 * No style sheet here. A style sheet of its own hands a widget over
		 * to the style sheet style, which then measures and draws it instead
		 * of asking the style in use: a spin box that carried one stayed the
		 * height and kept the arrows of the desktop style no matter which
		 * style the application was set to. The style in use draws the spin
		 * box and its buttons on its own, so there is nothing to patch here.
		 * Its height comes from the style sheet of the tool bar, which is
		 * the ancestor that put it in the scope of a style sheet.
		 */
		connect(voltage_level_spinbox_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
			this, is_weact_logic_v2_? &Channels::on_input_level_changed : &Channels::on_voltage_level_changed);
		
		threshold_label_ = new QLabel();
		update_threshold_label(voltage_level_spinbox_->value());
		if(is_weact_logic_v2_)
			layout->addRow(threshold_label_);
		layout->addRow(is_weact_logic_v2_?tr("Input Level") :tr("Threshold Level"), voltage_level_spinbox_);

		pre_trigger_selector_ = new QDoubleSpinBox();
		pre_trigger_selector_->setRange(0, 100);
		pre_trigger_selector_->setSingleStep(1);
		pre_trigger_selector_->setDecimals(0);
		pre_trigger_selector_->setSuffix("%");
		/* See the note at the threshold spin box: no style sheet, so that the
		 * style that is in use draws this one as well. */
		connect(pre_trigger_selector_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
			this, &Channels::pre_trigger_changed);
		pre_trigger_selector_->setValue(0);
		pre_trigger_selector_->setToolTip(util::wrap_tooltip_text(tr(
			"With a repeating signal the trigger point floats: this is a limit "
			"rather than a fixed place.")));
		layout->addRow(tr("Pre-trigger"), pre_trigger_selector_);

		adc_channel_selector_ = new QComboBox();
		adc_channel_selector_->setMinimumWidth(100);
		adc_channel_selector_->addItem(tr("ADC Channel 0"));
		adc_channel_selector_->addItem(tr("ADC Channel 1"));
		adc_channel_selector_->setVisible(false);
		connect(adc_channel_selector_, SIGNAL(currentIndexChanged(int)),
			this, SLOT(on_adc_channel_changed(int)));
		adc_channel_label_ = new QLabel(tr("ADC Channel"));
		adc_channel_label_->setVisible(false);
		layout->addRow(adc_channel_label_, adc_channel_selector_);

		adc_precision_selector_ = new QComboBox();
		adc_precision_selector_->setMinimumWidth(100);
		adc_precision_selector_->addItem(tr("8-bit"));
		adc_precision_selector_->addItem(tr("10-bit"));
		adc_precision_selector_->setVisible(false);
		connect(adc_precision_selector_, SIGNAL(currentIndexChanged(int)),
			this, SLOT(on_adc_precision_changed(int)));
		adc_precision_label_ = new QLabel(tr("ADC Precision"));
		adc_precision_label_->setVisible(false);
		layout->addRow(adc_precision_label_, adc_precision_selector_);

		threshold_selector_1_ = nullptr;
		threshold_selector_2_ = nullptr;

		/*
		 * The key on the board, as a physical Start/Stop button.  Only this
		 * board carries one, and only firmware that reports it can act on
		 * it: getting the setting is how the driver says which of the two
		 * it is, so a firmware without the key leaves no option behind.
		 */
		if (is_weact_logic_v2_) {
			bool supported = false;

			/* Asking is how the driver says whether the firmware has the key
			 * at all. What it returns is the state this board was last told,
			 * not the one the user chose, so the box shows the bar's copy -
			 * the same split the brightness uses. */
			try {
				device->config_get(sigrok::ConfigKey::KEY_START_STOP);
				supported = true;
			} catch (sigrok::Error &error) {
				qDebug() << "This firmware has no key start/stop:" << error.what();
			}

			if (supported) {
				const bool enabled = session_.main_bar() ?
					session_.main_bar()->key_enabled() : false;
				key_checkbox_ = new QCheckBox(
					tr("Use board key for capture"));
				key_checkbox_->setChecked(enabled);
				key_enabled_ = enabled;
				key_checkbox_->setToolTip(util::wrap_tooltip_text(tr(
					"One short press starts a capture, another one ends it. "
					"Holding the key for two seconds still switches slots.")));
				connect(key_checkbox_, &QCheckBox::toggled,
					this, &Channels::key_start_stop_toggled);
			}

			/*
			 * Indicator level in five steps. Remembered per board and pushed
			 * again every time one is bound, so the choice follows the board
			 * rather than the page. Boards of the 0.1 generation have no
			 * controllable indicator and their firmware refuses the setting,
			 * which is how the row knows to stay out.
			 */
			bool led_supported = false;
			try {
				device->config_get(sigrok::ConfigKey::LED_BRIGHTNESS);
				led_supported = true;
			} catch (sigrok::Error &error) {
				qDebug() << "This firmware has no indicator brightness:" << error.what();
			}

			if (led_supported) {
				led_brightness_selector_ = new QComboBox();
				led_brightness_selector_->setMinimumWidth(100);
				led_brightness_selector_->addItem(tr("Dim"), 10);
				led_brightness_selector_->addItem(tr("Default"), 20);
				led_brightness_selector_->addItem(tr("Bright"), 40);
				led_brightness_selector_->addItem(tr("Brighter"), 70);
				led_brightness_selector_->addItem(tr("Maximum"), 100);

				/* Shown from the bar's copy, the way the input level is.  The
				 * device only ever holds what was last pushed to it, and that
				 * happens when a board is bound - reading it back would show the
				 * previous board's level in the gap before that. */
				const int level = session_.main_bar() ?
					session_.main_bar()->led_brightness() : 20;

				const int index = led_brightness_selector_->findData(level);
				led_brightness_selector_->setCurrentIndex(index >= 0 ? index : 1);

				connect(led_brightness_selector_,
					QOverload<int>::of(&QComboBox::currentIndexChanged),
					this, &Channels::led_brightness_changed);
			}

			/* The switch and how bright it makes the indicator: one row, and
			 * only for a board that has either of them. */
			if (key_checkbox_ || led_supported) {
				QHBoxLayout* key_row = new QHBoxLayout();
				key_row->setContentsMargins(0, 0, 0, 0);
				if (key_checkbox_)
					key_row->addWidget(key_checkbox_);
				if (led_supported) {
					led_brightness_label_ = new QLabel(tr("Indicator brightness"));
					key_row->addWidget(led_brightness_label_);
					key_row->addWidget(led_brightness_selector_);
				}
				key_row->addStretch();
				layout->addRow(key_row);
			}
		}
	}
}

// ============================================================================
// populate_group
// ============================================================================

void Channels::populate_group(shared_ptr<ChannelGroup> group,
	const vector<shared_ptr<SignalBase>> sigs)
{
	using pv::binding::Device;

	shared_ptr<Device> binding;
	if (group) {
		binding = make_shared<Device>(group);
	}

	bool is_logic_group = true;
	if (!sigs.empty()) {
		is_logic_group = (sigs[0]->type() == SignalBase::LogicChannel);
	}

	if ((device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	     device_mode_ == DeviceMode::CH32H417_USB2_LOGIC) && !is_logic_group) {
		QGridLayout* grid = nullptr;
		if (analog_props_box_) {
			QFormLayout* form = qobject_cast<QFormLayout*>(analog_props_box_->layout());
			if (form) {
				QLayoutItem* item = form->itemAt(0);
				if (item) {
					grid = qobject_cast<QGridLayout*>(item->layout());
				}
			}
		}

		int row = 0, col = 0;
		if (grid) {
			int count = grid->count();
			row = count / 8;
			col = count % 8;
		}

		for (const shared_ptr<SignalBase>& sig : sigs) {
			assert(sig);

			QCheckBox* checkbox = new QCheckBox(sig->internal_name());
			analog_checkboxes_.push_back(checkbox);

			/* QObject, so that the mapper emits mappedObject() on Qt 5
			 * as well, where a QWidget mapping emits mapped(QWidget*). */
			check_box_mapper_.setMapping(checkbox, static_cast<QObject*>(checkbox));
			connect(checkbox, SIGNAL(toggled(bool)), this, SLOT(checkbox_toggled(bool)));

			checkbox_signal_map_[checkbox] = sig;
		}

		if (!analog_props_box_) {
			QFormLayout* form_layout = new QFormLayout();
			grid = new QGridLayout();
			/* The row of channels keeps the width its boxes need and sits
			 * in the middle of the group: spread over a wide dialog, the
			 * boxes would drift apart with a board that has only two. */
			grid->setAlignment(Qt::AlignHCenter);
			form_layout->addRow(grid);

			analog_props_box_ = new QGroupBox(tr("Channels"), this);
			analog_props_box_->setAlignment(Qt::AlignHCenter);
			analog_props_box_->setLayout(form_layout);
			analog_props_box_->setVisible(false);
			layout_.addRow(analog_props_box_);
		}

		for (const shared_ptr<SignalBase>& sig : sigs) {
			for (auto* cb : analog_checkboxes_) {
				auto it = checkbox_signal_map_.find(cb);
				if (it != checkbox_signal_map_.end() && it->second == sig) {
					grid->addWidget(cb, row, col);
					if (++col >= 8) {
						col = 0;
						row++;
					}
					break;
				}
			}
		}

		return;
	}

	QHBoxLayout* group_layout = new QHBoxLayout();
	layout_.addRow(group_layout);

	if ((!sigs.empty() || (binding && !binding->properties().empty())) && group) {
		QLabel *label = new QLabel(
			QString("<h3>%1</h3>").arg(group->name().c_str()));
		group_label_map_[group] = label;
	}

	QFormLayout* form_layout = new QFormLayout();
	QGridLayout* grid = new QGridLayout();
	int row = 0, col = 0;

	for (const shared_ptr<SignalBase>& sig : sigs) {
		assert(sig);

		QCheckBox* checkbox = new QCheckBox(sig->internal_name());

		if (sig->type() == SignalBase::LogicChannel) {
			logic_checkboxes_.push_back(checkbox);
		} else if (sig->type() == SignalBase::AnalogChannel) {
			analog_checkboxes_.push_back(checkbox);
		}

		check_box_mapper_.setMapping(checkbox, static_cast<QObject*>(checkbox));
		connect(checkbox, SIGNAL(toggled(bool)), this, SLOT(checkbox_toggled(bool)));

		grid->addWidget(checkbox, row, col);
		checkbox_signal_map_[checkbox] = sig;

		if (++col >= 8 || &sig == &sigs.back()) {
			col = 0;
			row++;
		}
	}

	/*
	 * The row keeps the width its boxes add up to, and sits in the middle of
	 * the group around it.
	 *
	 * Neither the boxes nor the columns between them are stretched. Given
	 * more room than they need, a stretched column puts the difference
	 * between two channels and a stretched box puts it inside one; either
	 * way the last channel ends up with a channel's width of nothing beside
	 * it, which reads as a channel having been cut off. Centred, the row is
	 * as wide as its boxes and the room left over is the same on both sides
	 * - a margin rather than a missing channel.
	 */
	grid->setAlignment(Qt::AlignHCenter);

	form_layout->addRow(grid);

	if (sigs.empty()) {
		return;
	}

	QGroupBox* props_box = new QGroupBox(tr("Channels"), this);
	props_box->setAlignment(Qt::AlignHCenter);
	props_box->setLayout(form_layout);

	if ((device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	     device_mode_ == DeviceMode::CH32H417_USB2_LOGIC) && is_logic_group) {
		logic_props_box_ = props_box;
	}

	layout_.addRow(props_box);

	if (binding) {
		binding->add_properties_to_form(&layout_, true);
		group_bindings_.push_back(binding);
	}
	
}

// ============================================================================
// Channel selection
// ============================================================================

void Channels::channelSelect(uint16_t index)
{
	updating_channels_ = true;

	/*
	 * The triggers used to be dropped here, so that a mode change could
	 * not leave one on a channel the new mode has disabled. This runs on
	 * every rebuild of the page as well, though - a board that only got a
	 * new instance from a rescan had its whole trigger setup wiped for
	 * nothing. A trigger on a channel that is not shown does no harm, so
	 * it is left alone.
	 */

	struct ChannelConfig {
		int channel_count;
		uint64_t max_rate_usb3;
	};

	static const ChannelConfig configs[] = {
		{2, SR_GHZ(1)},      // 2 channels
		{4, SR_MHZ(500)},    // 4 channels
		{8, SR_MHZ(250)},    // 8 channels
		{16, SR_MHZ(125)}    // 16 channels
	};

	const ChannelConfig& config = configs[index];
	channel_max_ = config.channel_count;

	uint64_t max_sample_rate = 0;
	bool emit_signal = true;

	switch (device_mode_) {
	case DeviceMode::CH569_USB3:
		max_sample_rate = config.max_rate_usb3;
		break;

	case DeviceMode::CH569_USB2:
		max_sample_rate = config.max_rate_usb3 / 2;
		break;

	case DeviceMode::CH32H417_USB3_LOGIC:
		max_sample_rate = SR_MHZ(200);
		if (index >= 2) {
			channel_count_change(config.channel_count);
		} else {
			channel_count_change(8);
		}
		emit_signal = false;  // CH32H417 sample rates are fixed, the rate list does not need updating
		break;

	case DeviceMode::CH32H417_USB2_LOGIC:
		// CH32H417 USB 2.0: up to 40 MHz with 8 channels, up to 20 MHz with 16 channels
		switch (index) {
		case 0: // 2 channels
			max_sample_rate = SR_MHZ(40);
			channel_count_change(8);  // The hardware actually uses 8 channels
			break;
		case 1: // 4 channels
			max_sample_rate = SR_MHZ(40);
			channel_count_change(8);  // The hardware actually uses 8 channels
			break;
		case 2: // 8 channels
			max_sample_rate = SR_MHZ(40);
			channel_count_change(8);
			break;
		case 3: // 16 channels
			max_sample_rate = SR_MHZ(20);
			channel_count_change(16);
			break;
		}
		emit_signal = true;  // On USB 2.0 the sample rate depends on the channel count, so the rate list must be updated
		break;

	case DeviceMode::CH32H417_ADC:
		emit_signal = false;
		break;

	default:
		max_sample_rate = config.max_rate_usb3;
		break;
	}

	vector<QCheckBox*>* target_checkboxes = &logic_checkboxes_;
	if (device_mode_ == DeviceMode::CH32H417_ADC) {
		target_checkboxes = &analog_checkboxes_;
	}

	for (int i = 0; i < target_checkboxes->size(); ++i) {
		bool should_enable = (i < channel_max_);
		(*target_checkboxes)[i]->setChecked(should_enable);

		auto it = checkbox_signal_map_.find((*target_checkboxes)[i]);
		if (it != checkbox_signal_map_.end()) {
			it->second->set_enabled(should_enable);
		}
	}

	if (emit_signal) {
		max_sample_rate_change(max_sample_rate);
	}

	updating_channels_ = false;

	session_.update_signals();

	channel_selection_changed();
	}

// ============================================================================
// set_all_channels
// ============================================================================

void Channels::set_all_channels(bool set)
{
	updating_channels_ = true;

	if (device_mode_ != DeviceMode::OTHER) {
		vector<QCheckBox*>* target_checkboxes = &logic_checkboxes_;
		if (device_mode_ == DeviceMode::CH32H417_ADC) {
			target_checkboxes = &analog_checkboxes_;
		}

		for (int i = 0; i < target_checkboxes->size(); ++i) {
			bool should_enable = (i < channel_max_) && set;
			(*target_checkboxes)[i]->setChecked(should_enable);

			auto it = checkbox_signal_map_.find((*target_checkboxes)[i]);
			if (it != checkbox_signal_map_.end()) {
				it->second->set_enabled(should_enable);
			}
		}
	} else {
		for (auto& entry : checkbox_signal_map_) {
			QCheckBox* cb = entry.first;
			const shared_ptr<SignalBase> sig = entry.second;
			assert(sig);
			sig->set_enabled(set);
			cb->setChecked(set);
		}
	}

	updating_channels_ = false;
}

void Channels::clear_all_logic_triggers()
{
	vector<shared_ptr<data::SignalBase>> v = session_.signalbases();
	for (int i = 0; i < v.size(); ++i) {
		QString signal_name = "D" + QString::number(i);
		for (auto& s : v) {
			if (s->internal_name() == signal_name) {
				s->set_none_trigger();
			}
		}
	}
}

void Channels::on_set_threshold_value_1(int index)
{
	auto it = threshold_value_map_.find(index);
	if (it != threshold_value_map_.end()) {
		threshold_value_change_1(it->second);
	}
}

void Channels::on_set_threshold_value_2(int index)
{
	auto it = threshold_value_map_.find(index);
	if (it != threshold_value_map_.end()) {
		threshold_value_change_2(it->second);
	}
}

void Channels::set_default_bank_threshold(float threshold_1, float threshold_2)
{
	if (device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	    device_mode_ == DeviceMode::CH32H417_USB2_LOGIC) {
		if (voltage_level_spinbox_) {
			voltage_level_spinbox_->setValue(threshold_1);
			if(is_weact_logic_v2_)
			{
				if(round(threshold_1 * 10) <= 10)
					threshold_1 = 1.0;
				on_input_level_changed(threshold_1);
			}
			else
			{
				if(round(threshold_1 * 10) >= 23)
					threshold_1 = 2.3;
				on_voltage_level_changed(threshold_1);
			}
		}
		return;
	}

	int index = 0;
	for (auto& it : threshold_value_map_) {
		if (it.second == threshold_1) {
			if (threshold_selector_1_) {
				threshold_selector_1_->setCurrentIndex(index);
				on_set_threshold_value_1(index);
			}
		}

		// The CH569 has two thresholds
		if (it.second == threshold_2) {
			if (threshold_selector_2_) {
				threshold_selector_2_->setCurrentIndex(index);
				on_set_threshold_value_2(index);
			}
		}
		index++;
	}
}

void Channels::set_default_pre_trigger(uint8_t pre_trigger)
{
	if (pre_trigger_selector_) {
		pre_trigger_selector_->setValue(pre_trigger);
	}
}

// ============================================================================
// Mode switching (CH32H417)
// ============================================================================

void Channels::on_mode_changed(int index)
{
	if (index == current_mode_) {
		return;
	}

	current_mode_ = index;
	updating_channels_ = true;

	if (index == 0) {
		device_mode_ = is_usb2_ ? DeviceMode::CH32H417_USB2_LOGIC : DeviceMode::CH32H417_USB3_LOGIC;

		for (auto* cb : analog_checkboxes_) {
			cb->setChecked(false);
			auto it = checkbox_signal_map_.find(cb);
			if (it != checkbox_signal_map_.end()) {
				it->second->set_enabled(false);
			}
		}

		if (logic_props_box_) logic_props_box_->setVisible(true);
		if (analog_props_box_) analog_props_box_->setVisible(false);

		for (int i = 0; i < 4; ++i) {
			if (radioChannels[i]) radioChannels[i]->setVisible(true);
		}
		if (voltage_level_spinbox_) voltage_level_spinbox_->setVisible(true);
		if (threshold_label_) threshold_label_->setVisible(true);
		if (pre_trigger_selector_) pre_trigger_selector_->setVisible(true);
		if (adc_channel_selector_) adc_channel_selector_->setVisible(false);
		if (adc_channel_label_) adc_channel_label_->setVisible(false);
		if (adc_precision_selector_) adc_precision_selector_->setVisible(false);
		if (adc_precision_label_) adc_precision_label_->setVisible(false);

		for (int i = 0; i < 4; ++i) {
			if (radioChannels[i] && radioChannels[i]->isChecked()) {
				channelSelect(i);
				break;
			}
		}
	} else {
		device_mode_ = DeviceMode::CH32H417_ADC;

		for (auto* cb : logic_checkboxes_) {
			cb->setChecked(false);
			auto it = checkbox_signal_map_.find(cb);
			if (it != checkbox_signal_map_.end()) {
				it->second->set_enabled(false);
			}
		}

		if (logic_props_box_) logic_props_box_->setVisible(false);
		if (analog_props_box_) analog_props_box_->setVisible(true);

		for (int i = 0; i < 4; ++i) {
			if (radioChannels[i]) radioChannels[i]->setVisible(false);
		}
		if (voltage_level_spinbox_) voltage_level_spinbox_->setVisible(false);
		if (threshold_label_) threshold_label_->setVisible(false);
		if (pre_trigger_selector_) pre_trigger_selector_->setVisible(false);
		if (adc_channel_selector_) adc_channel_selector_->setVisible(true);
		if (adc_channel_label_) adc_channel_label_->setVisible(true);
		if (adc_precision_selector_) adc_precision_selector_->setVisible(true);
		if (adc_precision_label_) adc_precision_label_->setVisible(true);

		if (analog_checkboxes_.size() >= 2) {
			for (auto* cb : analog_checkboxes_) {
				cb->setVisible(true);
				cb->setEnabled(true);
			}

			int adc_idx = adc_channel_selector_ ? adc_channel_selector_->currentIndex() : 0;
			analog_checkboxes_[0]->setChecked(adc_idx == 0);
			analog_checkboxes_[1]->setChecked(adc_idx == 1);

			auto it0 = checkbox_signal_map_.find(analog_checkboxes_[0]);
			if (it0 != checkbox_signal_map_.end()) {
				it0->second->set_enabled(adc_idx == 0);
			}
			auto it1 = checkbox_signal_map_.find(analog_checkboxes_[1]);
			if (it1 != checkbox_signal_map_.end()) {
				it1->second->set_enabled(adc_idx == 1);
			}
		}
	}

	updating_channels_ = false;

	// A mode switch changes which channels are enabled, so the signalbase list in the view must be updated
	// (restore_setup may already have removed the disabled channels from the view with remove_signalbase;
	//  the channels re-enabled by the mode switch must be added back through update_signals)
	session_.update_signals();

	mode_changed(index);
}

void Channels::on_adc_channel_changed(int index)
{
	if (analog_checkboxes_.size() >= 2) {
		updating_channels_ = true;

		analog_checkboxes_[0]->setVisible(true);
		analog_checkboxes_[1]->setVisible(true);

		analog_checkboxes_[0]->setChecked(index == 0);
		analog_checkboxes_[1]->setChecked(index == 1);

		auto it0 = checkbox_signal_map_.find(analog_checkboxes_[0]);
		if (it0 != checkbox_signal_map_.end()) {
			it0->second->set_enabled(index == 0);
		}

		auto it1 = checkbox_signal_map_.find(analog_checkboxes_[1]);
		if (it1 != checkbox_signal_map_.end()) {
			it1->second->set_enabled(index == 1);
		}

		updating_channels_ = false;
	}

	// After an ADC channel switch the signalbase list in the view must be updated
	session_.update_signals();
	adc_channel_changed(index);
	qDebug() << "ADC channel changed to:" << index + 1;
}

void Channels::on_adc_precision_changed(int index)
{
	adc_precision_changed(index);
	qDebug() << "ADC precision changed to:" << (index == 0 ? "8-bit" : "10-bit");
}

void Channels::checkbox_toggled(bool state)
{
	if (updating_channels_) {
		return;
	}

	QCheckBox* checkBox = qobject_cast<QCheckBox*>(QObject::sender());

	if (device_mode_ == DeviceMode::CH32H417_ADC) {
		int clicked_index = -1;
		for (int i = 0; i < analog_checkboxes_.size(); ++i) {
			if (checkBox == analog_checkboxes_[i]) {
				clicked_index = i;
				break;
			}
		}

		if (clicked_index >= 0 && clicked_index < 2) {
			updating_channels_ = true;

			if (state) {
				if (adc_channel_selector_) {
					adc_channel_selector_->blockSignals(true);
					adc_channel_selector_->setCurrentIndex(clicked_index);
					adc_channel_selector_->blockSignals(false);
				}

				int other_index = (clicked_index == 0) ? 1 : 0;
				analog_checkboxes_[clicked_index]->setChecked(true);
				analog_checkboxes_[other_index]->setChecked(false);

				auto it_clicked = checkbox_signal_map_.find(analog_checkboxes_[clicked_index]);
				if (it_clicked != checkbox_signal_map_.end()) {
					it_clicked->second->set_enabled(true);
				}
				auto it_other = checkbox_signal_map_.find(analog_checkboxes_[other_index]);
				if (it_other != checkbox_signal_map_.end()) {
					it_other->second->set_enabled(false);
				}

				adc_channel_changed(clicked_index);
				qDebug() << "ADC channel changed by checkbox click to:" << clicked_index + 1;
			} else {
				checkBox->setChecked(true);
			}

			updating_channels_ = false;
			session_.update_signals();
			return;
		}
	}

	vector<QCheckBox*>* target_checkboxes = &logic_checkboxes_;
	if (device_mode_ == DeviceMode::CH32H417_ADC) {
		target_checkboxes = &analog_checkboxes_;
	}

	bool is_valid = false;
	for (int i = 0; i < channel_max_; ++i) {
		if (i < target_checkboxes->size() && checkBox == (*target_checkboxes)[i]) {
			is_valid = true;
			break;
		}
	}

	if (is_valid) {
		check_box_mapper_.map();
		auto it = checkbox_signal_map_.find(checkBox);
		if (it != checkbox_signal_map_.end()) {
			auto sig = it->second;
			assert(sig);
			sig->set_enabled(state);
		}
		session_.update_signals();
		session_.signals_changed();
	} else {
		if (state && device_mode_ != DeviceMode::OTHER) {
			QMessageBox msg(this);
			msg.setIcon(QMessageBox::Information);
			msg.setWindowTitle(tr("Information"));
			msg.setText(tr("The current mode does not support opening this channel."));
			msg.addButton(tr("Confirm"), QMessageBox::AcceptRole);
			msg.exec();
			checkBox->setChecked(false);
		}
	}
}

void Channels::on_channel_checked(QObject* widget)
{
	if (updating_channels_) {
		return;
	}

	QCheckBox* check_box = qobject_cast<QCheckBox*>(widget);
	assert(check_box);

	auto iter = checkbox_signal_map_.find(check_box);
	assert(iter != checkbox_signal_map_.end());

	const shared_ptr<SignalBase> s = (*iter).second;
	assert(s);

	s->set_enabled(check_box->isChecked());
}

void Channels::showEvent(QShowEvent* event)
{
	pv::widgets::Popup::showEvent(event);

	const shared_ptr<sigrok::Device> device = session_.device()->device();
	assert(device);

	for (auto& entry : device->channel_groups()) {
		const shared_ptr<ChannelGroup> group = entry.second;
		if (group_label_map_.count(group) > 0) {
			QLabel* label = group_label_map_[group];
			label->setText(QString("<h3>%1</h3>").arg(group->name().c_str()));
		}
	}

	updating_channels_ = true;

	for (auto& entry : checkbox_signal_map_) {
		QCheckBox* cb = entry.first;
		const shared_ptr<SignalBase> sig = entry.second;
		assert(sig);
		cb->setChecked(sig->enabled());
		cb->setText(sig->internal_name());
	}

	updating_channels_ = false;
}

void Channels::on_voltage_level_changed(double value)
{
	qDebug() << "Threshold Level changed to:" << value << "V";
	threshold_value_raw_changed(value);
	threshold_value_change_ch32h417(static_cast<float>(value));
}

void Channels::on_input_level_changed(double value)
{
	qDebug() << "Input level changed to:" << value << "V";

	/*
	 * The spin box shows the level at the input, while the driver takes
	 * the level on the pins, so the level is walked along the line the two
	 * draw before it is handed over.
	 */
	threshold_value_raw_changed(input_level_to_pin_level(value));
	threshold_value_change_ch32h417(static_cast<float>(value));

	update_threshold_label(value);
}

void Channels::update_threshold_label(double input)
{
	if (!threshold_label_)
		return;

	const double pins = input_level_to_pin_level(input);

	threshold_label_->setText(tr("Threshold Level") + ": " +
		QString::number(pins, 'f', 2) + "V" + ", " +
		QString::number(input/2 * 1.394, 'f', 2) + "V(" +
		tr("Buffer Board") + ")");
}

// ============================================================================
// set_default_channel
// ============================================================================

void Channels::set_default_channel()
{
	// The default channel setup is handled in the constructor
}

// ============================================================================
// set_usb2_mode
// ============================================================================

void Channels::set_usb2_mode(bool is_usb2)
{
	is_usb2_ = is_usb2;
	DeviceMode new_mode = determineDeviceMode();

	if (new_mode != device_mode_) {
		device_mode_ = new_mode;

		update_channel_radio_texts();
	}
}

void Channels::retranslate_ui()
{
	if (options_box_)
		options_box_->setTitle(tr("Options"));
	if (logic_props_box_)
		logic_props_box_->setTitle(tr("Channels"));
	if (analog_props_box_)
		analog_props_box_->setTitle(tr("Channels"));

	if (adc_channel_label_)
		adc_channel_label_->setText(tr("ADC Channel"));
	if (adc_precision_label_)
		adc_precision_label_->setText(tr("ADC Precision"));

	set_field_label(device_name_label_, tr("Model:"));
	set_field_label(serial_number_label_, tr("SN:"));
	set_field_label(port_label_, tr("Port:"));
	set_field_label(mode_selector_, tr("Device Mode"));
	set_field_label(pre_trigger_selector_, tr("Pre-trigger"));
	if (pre_trigger_selector_)
		pre_trigger_selector_->setToolTip(util::wrap_tooltip_text(tr(
			"With a repeating signal the trigger point floats: this is a limit "
			"rather than a fixed place.")));
	set_field_label(threshold_selector_1_, tr("Trigger Threshold(0~7 Channel)"));
	set_field_label(threshold_selector_2_, tr("Trigger Threshold(8~15 Channel)"));
	set_field_label(voltage_level_spinbox_,
		is_weact_logic_v2_ ? tr("Input Level") : tr("Threshold Level"));

	if (mode_selector_ && mode_selector_->count() > 0)
		mode_selector_->setItemText(0, tr("Logic Analyzer"));
	if (mode_selector_ && mode_selector_->count() > 1)
		mode_selector_->setItemText(1, tr("ADC"));

	if (adc_channel_selector_ && adc_channel_selector_->count() > 1) {
		adc_channel_selector_->setItemText(0, tr("ADC Channel 0"));
		adc_channel_selector_->setItemText(1, tr("ADC Channel 1"));
	}

	if (adc_precision_selector_ && adc_precision_selector_->count() > 1) {
		adc_precision_selector_->setItemText(0, tr("8-bit"));
		adc_precision_selector_->setItemText(1, tr("10-bit"));
	}

	if (threshold_label_ && voltage_level_spinbox_)
		update_threshold_label(voltage_level_spinbox_->value());

	if (key_checkbox_) {
		key_checkbox_->setText(tr("Use board key for capture"));
		key_checkbox_->setToolTip(util::wrap_tooltip_text(tr(
			"One short press starts a capture, another one ends it. "
			"Holding the key for two seconds still switches slots.")));
	}
	if (led_brightness_label_)
		led_brightness_label_->setText(tr("Indicator brightness"));
	if (led_brightness_selector_ && led_brightness_selector_->count() > 4) {
		led_brightness_selector_->setItemText(0, tr("Dim"));
		led_brightness_selector_->setItemText(1, tr("Default"));
		led_brightness_selector_->setItemText(2, tr("Bright"));
		led_brightness_selector_->setItemText(3, tr("Brighter"));
		led_brightness_selector_->setItemText(4, tr("Maximum"));
	}

	update_channel_radio_texts();
}

void Channels::set_field_label(QWidget *field, const QString &text)
{
	if (!field)
		return;

	/* The label of a row belongs to the form layout that holds the
	 * field, and there is more than one form layout here. */
	for (QFormLayout *form : findChildren<QFormLayout*>()) {
		QWidget *label = form->labelForField(field);
		if (!label)
			continue;

		QLabel *text_label = qobject_cast<QLabel *>(label);
		if (text_label)
			text_label->setText(text);
		return;
	}
}

void Channels::changeEvent(QEvent *event)
{
	if (event->type() == QEvent::LanguageChange)
		retranslate_ui();

	pv::widgets::Popup::changeEvent(event);
}

void Channels::update_channel_radio_texts()
{
	QStringList channel_modes;

	bool is_ch32h417 = (device_mode_ == DeviceMode::CH32H417_USB3_LOGIC ||
	                 device_mode_ == DeviceMode::CH32H417_USB2_LOGIC ||
	                 device_mode_ == DeviceMode::CH32H417_ADC);

	if (is_ch32h417) {
		if (device_mode_ == DeviceMode::CH32H417_USB2_LOGIC) {
			channel_modes << tr("Use 2 channels (Max 40MHz)");
			channel_modes << tr("Use 4 channels (Max 40MHz)");
			channel_modes << tr("Use 8 channels (Max 40MHz)");
			channel_modes << tr("Use 16 channels (Max 20MHz)");
		} else {
			channel_modes << tr("Use 2 channels (Max 200MHz)");
			channel_modes << tr("Use 4 channels (Max 200MHz)");
			channel_modes << tr("Use 8 channels (Max 200MHz)");
			channel_modes << tr("Use 16 channels (Max 200MHz)");
		}
	} else if (device_mode_ == DeviceMode::CH569_USB3) {
		channel_modes << tr("Use 2 channels (Max 1GHz)");
		channel_modes << tr("Use 4 channels (Max 500MHz)");
		channel_modes << tr("Use 8 channels (Max 250MHz)");
		channel_modes << tr("Use 16 channels (Max 125MHz)");
	} else if (device_mode_ == DeviceMode::CH569_USB2) {
		// TODO
		channel_modes << tr("Use 2 channels (Max 500MHz)");
		channel_modes << tr("Use 4 channels (Max 250MHz)");
		channel_modes << tr("Use 8 channels (Max 125MHz)");
		channel_modes << tr("Use 16 channels (Max 62.5MHz)");
	}

	// Update the radio button labels
	for (int i = 0; i < channel_modes.size() && i < 4; ++i) {
		if (radioChannels[i]) {
			radioChannels[i]->setText(channel_modes[i]);
		}
	}
}

}  // namespace popups
}  // namespace pv
