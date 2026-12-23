/*
 * This file is part of the libsigrok project.
 *
 * Copyright (C) 2013 Bert Vermeulen <bert@biot.com>
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#include <config.h>
#include <glib.h>
#include <glib/gstdio.h>
#include "protocol.h"

#ifdef __ANDROID__
#include "android_usb.h"

/*
 * The firmware version each board last answered when it was opened, keyed by
 * connection id. The page holds the board open, so nobody can ask it again,
 * and libusb cannot walk the bus here for the front end's own prefetch: the
 * answer is kept for the version dialog instead.
 */
static GHashTable *android_fw_versions;

const char *sr_fx2lafw_android_firmware_version(const char *connection_id)
{
	if (!connection_id || !android_fw_versions)
		return NULL;

	return g_hash_table_lookup(android_fw_versions, connection_id);
}
#endif

#pragma pack(push, 1)

struct version_info {
	uint8_t major;
	uint8_t minor;
};

struct cmd_start_acquisition {
	uint8_t flags;
	uint8_t sample_delay_h;
	uint8_t sample_delay_l;
};

#pragma pack(pop)

#define USB_TIMEOUT 100

static int command_get_fw_version(libusb_device_handle *devhdl,
				  struct version_info *vi)
{
	int ret;

	ret = libusb_control_transfer(devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
		LIBUSB_ENDPOINT_IN, CMD_GET_FW_VERSION, 0x0000, 0x0000,
		(unsigned char *)vi, sizeof(struct version_info), USB_TIMEOUT);

	if (ret < 0) {
		sr_err("Unable to get version info: %s.",
		       libusb_error_name(ret));
		return SR_ERR;
	}

	return SR_OK;
}

static int command_get_revid_version(struct sr_dev_inst *sdi, uint8_t *revid)
{
	struct sr_usb_dev_inst *usb = sdi->conn;
	libusb_device_handle *devhdl = usb->devhdl;
	int ret;

	ret = libusb_control_transfer(devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
		LIBUSB_ENDPOINT_IN, CMD_GET_REVID_VERSION, 0x0000, 0x0000,
		revid, 1, USB_TIMEOUT);

	if (ret < 0) {
		sr_err("Unable to get REVID: %s.", libusb_error_name(ret));
		return SR_ERR;
	}

	return SR_OK;
}

static int command_start_acquisition(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	struct sr_usb_dev_inst *usb;
	uint64_t samplerate;
	struct cmd_start_acquisition cmd;
	int delay, ret;

	devc = sdi->priv;
	usb = sdi->conn;
	samplerate = devc->cur_samplerate;

	/* Compute the sample rate. */
	if (devc->sample_wide && samplerate > MAX_16BIT_SAMPLE_RATE) {
		sr_err("Unable to sample at %" PRIu64 "Hz "
		       "when collecting 16-bit samples.", samplerate);
		return SR_ERR;
	}

	delay = 0;
	cmd.flags = cmd.sample_delay_h = cmd.sample_delay_l = 0;
	if ((SR_MHZ(48) % samplerate) == 0) {
		cmd.flags = CMD_START_FLAGS_CLK_48MHZ;
		delay = SR_MHZ(48) / samplerate - 1;
		if (delay > MAX_SAMPLE_DELAY)
			delay = 0;
	}

	if (delay == 0 && (SR_MHZ(30) % samplerate) == 0) {
		cmd.flags = CMD_START_FLAGS_CLK_30MHZ;
		delay = SR_MHZ(30) / samplerate - 1;
	}

	sr_dbg("GPIF delay = %d, clocksource = %sMHz.", delay,
		(cmd.flags & CMD_START_FLAGS_CLK_48MHZ) ? "48" : "30");

	if (delay < 0 || delay > MAX_SAMPLE_DELAY) {
		sr_err("Unable to sample at %" PRIu64 "Hz.", samplerate);
		return SR_ERR;
	}

	cmd.sample_delay_h = (delay >> 8) & 0xff;
	cmd.sample_delay_l = delay & 0xff;

	/* Select the sampling width. */
	cmd.flags |= devc->sample_wide ? CMD_START_FLAGS_SAMPLE_16BIT :
		CMD_START_FLAGS_SAMPLE_8BIT;
	/* Enable CTL2 clock. */
	cmd.flags |= (g_slist_length(devc->enabled_analog_channels) > 0) ? CMD_START_FLAGS_CLK_CTL2 : 0;

	/* Send the control message. */
	ret = libusb_control_transfer(usb->devhdl, LIBUSB_REQUEST_TYPE_VENDOR |
			LIBUSB_ENDPOINT_OUT, CMD_START, 0x0000, 0x0000,
			(unsigned char *)&cmd, sizeof(cmd), USB_TIMEOUT);
	if (ret < 0) {
		sr_err("Unable to send start command: %s.",
		       libusb_error_name(ret));
		return SR_ERR;
	}

	return SR_OK;
}

#ifdef __ANDROID__
/*
 * The Android counterpart of the lookup in fx2lafw_dev_open(). libusb cannot
 * see the bus here (the device nodes belong to the system), so the device is
 * found through the framework bridge (android_usb.h) and opened through the
 * fd UsbManager hands out, wrapped with libusb_wrap_sys_device(). Everything
 * after the open - control transfers, bulk transfers - is the same as on the
 * other platforms, the libusb handle just carries this fd.
 */
static int fx2lafw_dev_open_android(struct sr_dev_inst *sdi,
		struct sr_dev_driver *di)
{
	struct drv_context *drvc = di->context;
	struct dev_context *devc = sdi->priv;
	struct sr_usb_dev_inst *usb = sdi->conn;
	struct sr_android_usb_dev *adevs = NULL;
	struct libusb_device_descriptor des;
	struct libusb_device_handle *hdl = NULL;
	libusb_device *dev = NULL;
	struct version_info vi;
	uint8_t revid;
	int ret = SR_ERR, n, i, fd, speed;
	gboolean found = FALSE;

	if (!usb || !devc || !devc->profile)
		return SR_ERR;

	n = sr_android_usb_enumerate(&adevs);
	if (n < 0) {
		sr_err("UsbManager is not reachable, the device cannot be found.");
		return SR_ERR;
	}

	for (i = 0; i < n; i++) {
		unsigned int b, a;

		if (sscanf(adevs[i].name, "/dev/bus/usb/%u/%u", &b, &a) != 2)
			continue;

		if (usb->address == 0xff) {
			/*
			 * The board has just been given its firmware and has
			 * re-enumerated at an address nobody told us. It comes
			 * back with the profile's VID and PID.
			 */
			if (adevs[i].vid != devc->profile->vid ||
					adevs[i].pid != devc->profile->pid)
				continue;
		} else if (b != usb->bus || a != usb->address) {
			continue;
		}

		if (!adevs[i].permitted) {
			sr_warn("No permission for %s yet.", adevs[i].name);
			continue;
		}

		fd = sr_android_usb_open(adevs[i].name);
		if (fd < 0)
			continue;

		ret = libusb_wrap_sys_device(drvc->sr_ctx->libusb_ctx,
				(intptr_t)fd, &hdl);
		if (ret != LIBUSB_SUCCESS) {
			sr_warn("Failed to wrap %s: %s.", adevs[i].name,
				libusb_error_name(ret));
			sr_android_usb_close(adevs[i].name);
			hdl = NULL;
			continue;
		}

		dev = libusb_get_device(hdl);
		if (!dev || libusb_get_device_descriptor(dev, &des) != LIBUSB_SUCCESS ||
				des.idVendor != devc->profile->vid ||
				des.idProduct != devc->profile->pid) {
			libusb_close(hdl);
			sr_android_usb_close(adevs[i].name);
			hdl = NULL;
			dev = NULL;
			continue;
		}

		usb->bus = (uint8_t)b;
		usb->address = (uint8_t)a;

		g_free(devc->android_dev_name);
		devc->android_dev_name = g_strdup(adevs[i].name);

		found = TRUE;
		break;
	}

	sr_android_usb_free_devices(adevs, n);

	if (!found || !hdl)
		return SR_ERR;

	usb->devhdl = hdl;

	ret = command_get_fw_version(usb->devhdl, &vi);
	if (ret != SR_OK) {
		sr_err("Failed to get firmware version.");
		goto fail;
	}

	ret = command_get_revid_version(sdi, &revid);
	if (ret != SR_OK) {
		sr_err("Failed to get REVID.");
		goto fail;
	}

	if (vi.major != FX2LAFW_REQUIRED_VERSION_MAJOR) {
		sr_err("Expected firmware version %d.x, got %d.%d.",
			FX2LAFW_REQUIRED_VERSION_MAJOR, vi.major, vi.minor);
		ret = SR_ERR;
		goto fail;
	}

	/* The page's version dialog reads the answer from here. */
	if (!android_fw_versions)
		android_fw_versions = g_hash_table_new_full(g_str_hash, g_str_equal,
			g_free, g_free);
	g_hash_table_replace(android_fw_versions, g_strdup(sdi->connection_id),
		g_strdup_printf("%u.%u", (unsigned)vi.major, (unsigned)vi.minor));

	sr_info("Opened device on %d.%d (logical) / %s (physical), "
		"interface %d, firmware %d.%d.",
		usb->bus, usb->address, sdi->connection_id,
		USB_INTERFACE, vi.major, vi.minor);

	sr_info("Detected REVID=%d, it's a Cypress CY7C68013%s.",
		revid, (revid != 1) ? " (FX2)" : "A (FX2LP)");

	/*
	 * Not every kernel answers the usbfs speed request on a wrapped fd.
	 * The FX2 is a high speed part, so that is the answer when the
	 * kernel gives none.
	 */
	speed = libusb_get_device_speed(dev);
	if (speed == LIBUSB_SPEED_UNKNOWN)
		speed = LIBUSB_SPEED_HIGH;

	/* What the frontend shows next to the device name. */
	devc->usb_version = (speed >= LIBUSB_SPEED_SUPER) ? 3 : 2;

	switch (speed) {
	case LIBUSB_SPEED_HIGH:
		sr_info("Device is on a high speed (USB 2.0) link.");
		break;
	case LIBUSB_SPEED_FULL:
		sr_warn("Device is on a full speed link, not high speed; "
			"the higher sample rates will not be reached.");
		break;
	default:
		sr_warn("Device is not on a high speed link; sample rates "
			"above about 1 MHz will not be reached.");
		break;
	}

	return SR_OK;

fail:
	libusb_close(usb->devhdl);
	usb->devhdl = NULL;

	if (devc->android_dev_name)
		sr_android_usb_close(devc->android_dev_name);

	return SR_ERR;
}
#endif /* __ANDROID__ */

SR_PRIV int fx2lafw_dev_open(struct sr_dev_inst *sdi, struct sr_dev_driver *di)
{
#ifdef __ANDROID__
	return fx2lafw_dev_open_android(sdi, di);
#else
	libusb_device **devlist;
	struct sr_usb_dev_inst *usb;
	struct libusb_device_descriptor des;
	struct dev_context *devc;
	struct drv_context *drvc;
	struct version_info vi;
	int ret = SR_ERR, i, device_count;
	gboolean opened = FALSE;
	uint8_t revid;
	char connection_id[64];

	drvc = di->context;
	devc = sdi->priv;
	usb = sdi->conn;

	device_count = libusb_get_device_list(drvc->sr_ctx->libusb_ctx, &devlist);
	if (device_count < 0) {
		sr_err("Failed to get device list: %s.",
		       libusb_error_name(device_count));
		return SR_ERR;
	}

	for (i = 0; i < device_count; i++) {
		libusb_get_device_descriptor(devlist[i], &des);

		if (des.idVendor != devc->profile->vid
		    || des.idProduct != devc->profile->pid)
			continue;

		if ((sdi->status == SR_ST_INITIALIZING) ||
				(sdi->status == SR_ST_INACTIVE)) {
			/*
			 * Check device by its physical USB bus/port address.
			 */
			if (usb_get_port_path(devlist[i], connection_id, sizeof(connection_id)) < 0)
				continue;

			if (strcmp(sdi->connection_id, connection_id))
				/* This is not the one. */
				continue;
		}

		if (!(ret = libusb_open(devlist[i], &usb->devhdl))) {
			opened = TRUE;
			if (usb->address == 0xff)
				/*
				 * First time we touch this device after FW
				 * upload, so we don't know the address yet.
				 */
				usb->address = libusb_get_device_address(devlist[i]);
		} else {
			sr_err("Failed to open device: %s.",
			       libusb_error_name(ret));
			ret = SR_ERR;
			break;
		}

		if (libusb_has_capability(LIBUSB_CAP_SUPPORTS_DETACH_KERNEL_DRIVER)) {
			if (libusb_kernel_driver_active(usb->devhdl, USB_INTERFACE) == 1) {
				if ((ret = libusb_detach_kernel_driver(usb->devhdl, USB_INTERFACE)) < 0) {
					sr_err("Failed to detach kernel driver: %s.",
						libusb_error_name(ret));
					ret = SR_ERR;
					break;
				}
			}
		}

		ret = command_get_fw_version(usb->devhdl, &vi);
		if (ret != SR_OK) {
			sr_err("Failed to get firmware version.");
			break;
		}

		ret = command_get_revid_version(sdi, &revid);
		if (ret != SR_OK) {
			sr_err("Failed to get REVID.");
			break;
		}

		/*
		 * Changes in major version mean incompatible/API changes, so
		 * bail out if we encounter an incompatible version.
		 * Different minor versions are OK, they should be compatible.
		 */
		if (vi.major != FX2LAFW_REQUIRED_VERSION_MAJOR) {
			sr_err("Expected firmware version %d.x, "
			       "got %d.%d.", FX2LAFW_REQUIRED_VERSION_MAJOR,
			       vi.major, vi.minor);
			break;
		}

		sr_info("Opened device on %d.%d (logical) / %s (physical), "
			"interface %d, firmware %d.%d.",
			usb->bus, usb->address, connection_id,
			USB_INTERFACE, vi.major, vi.minor);

		sr_info("Detected REVID=%d, it's a Cypress CY7C68013%s.",
			revid, (revid != 1) ? " (FX2)" : "A (FX2LP)");

		/*
		 * The FX2 is a USB 2.0 high speed part, and the sample rates this
		 * driver offers are the ones its bulk endpoint keeps up with on a
		 * high speed link. Worth saying out loud: a device that ended up
		 * on a full speed link (a slow hub, or a cable that only carries
		 * the four wires) enumerates the same way but cannot be read fast
		 * enough for the higher rates.
		 */
		const int speed = libusb_get_device_speed(devlist[i]);

		/* What the frontend shows next to the device name. */
		devc->usb_version = (speed >= LIBUSB_SPEED_SUPER) ? 3 : 2;

		switch (speed) {
		case LIBUSB_SPEED_HIGH:
			sr_info("Device is on a high speed (USB 2.0) link.");
			break;
		case LIBUSB_SPEED_FULL:
			sr_warn("Device is on a full speed link, not high speed; "
				"the higher sample rates will not be reached.");
			break;
		default:
			sr_warn("Device is not on a high speed link; sample rates "
				"above about 1 MHz will not be reached.");
			break;
		}

		ret = SR_OK;

		break;
	}

	libusb_free_device_list(devlist, 1);

	/*
	 * The device was let go of on a path that is not the end of a good open:
	 * a board pulled out between the open and the version read leaves the
	 * handle behind, and every later open of it answers LIBUSB_ERROR_ACCESS
	 * - the scan then stops listing the board altogether.
	 */
	if (opened && usb->devhdl && ret != SR_OK) {
		libusb_close(usb->devhdl);
		usb->devhdl = NULL;
	}

	return ret;
#endif
}

SR_PRIV struct dev_context *fx2lafw_dev_new(void)
{
	struct dev_context *devc;

	devc = g_malloc0(sizeof(struct dev_context));
	devc->profile = NULL;
	devc->channel_names = NULL;
	devc->fw_updated = 0;
	devc->cur_samplerate = 0;
	devc->limit_frames = 1;
	devc->limit_samples = 0;
	devc->capture_ratio = 0;
	devc->sample_wide = FALSE;
	devc->num_frames = 0;
	devc->stl = NULL;
	devc->link_stop_reason = LINK_STOP_NONE;
	devc->usb_version = 2;

	return devc;
}

SR_PRIV void fx2lafw_abort_acquisition(struct dev_context *devc)
{
	int i;

	devc->acq_aborted = TRUE;

	for (i = devc->num_transfers - 1; i >= 0; i--) {
		if (devc->transfers[i])
			libusb_cancel_transfer(devc->transfers[i]);
	}
}

static void finish_acquisition(struct sr_dev_inst *sdi)
{
	struct dev_context *devc;

	devc = sdi->priv;

	std_session_send_df_end(sdi);

	usb_source_remove(sdi->session, devc->ctx);

	devc->num_transfers = 0;
	g_free(devc->transfers);

	/* Free the deinterlace buffers if we had them. */
	if (g_slist_length(devc->enabled_analog_channels) > 0) {
		g_free(devc->logic_buffer);
		g_free(devc->analog_buffer);
	}

	if (devc->stl) {
		soft_trigger_logic_free(devc->stl);
		devc->stl = NULL;
	}

	g_free(devc->filter_buf);
	devc->filter_buf = NULL;
	devc->filter_buf_size = 0;
}

static void free_transfer(struct libusb_transfer *transfer)
{
	struct sr_dev_inst *sdi;
	struct dev_context *devc;
	unsigned int i;

	sdi = transfer->user_data;
	devc = sdi->priv;

	g_free(transfer->buffer);
	transfer->buffer = NULL;
	libusb_free_transfer(transfer);

	for (i = 0; i < devc->num_transfers; i++) {
		if (devc->transfers[i] == transfer) {
			devc->transfers[i] = NULL;
			break;
		}
	}

	devc->submitted_transfers--;
	if (devc->submitted_transfers == 0)
		finish_acquisition(sdi);
}

static void resubmit_transfer(struct libusb_transfer *transfer)
{
	int ret;

	if ((ret = libusb_submit_transfer(transfer)) == LIBUSB_SUCCESS)
		return;

	sr_err("%s: %s", __func__, libusb_error_name(ret));
	free_transfer(transfer);

}

static void mso_send_data_proc(struct sr_dev_inst *sdi,
	uint8_t *data, size_t length, size_t sample_width)
{
	size_t i;
	struct dev_context *devc;
	struct sr_datafeed_analog analog;
	struct sr_analog_encoding encoding;
	struct sr_analog_meaning meaning;
	struct sr_analog_spec spec;

	(void)sample_width;

	devc = sdi->priv;

	length /= 2;

	/* Send the logic */
	for (i = 0; i < length; i++) {
		devc->logic_buffer[i] = data[i * 2];
		/* Rescale to -10V - +10V from 0-255. */
		devc->analog_buffer[i] = (data[i * 2 + 1] - 128.0f) / 12.8f;
	};

	const struct sr_datafeed_logic logic = {
		.length = length,
		.unitsize = 1,
		.data = devc->logic_buffer
	};

	const struct sr_datafeed_packet logic_packet = {
		.type = SR_DF_LOGIC,
		.payload = &logic
	};

	sr_session_send(sdi, &logic_packet);

	sr_analog_init(&analog, &encoding, &meaning, &spec, 2);
	analog.meaning->channels = devc->enabled_analog_channels;
	analog.meaning->mq = SR_MQ_VOLTAGE;
	analog.meaning->unit = SR_UNIT_VOLT;
	analog.meaning->mqflags = 0 /* SR_MQFLAG_DC */;
	analog.num_samples = length;
	analog.data = devc->analog_buffer;

	const struct sr_datafeed_packet analog_packet = {
		.type = SR_DF_ANALOG,
		.payload = &analog
	};

	sr_session_send(sdi, &analog_packet);
}

static void la_send_data_proc(struct sr_dev_inst *sdi,
	uint8_t *data, size_t length, size_t sample_width)
{
	const struct sr_datafeed_logic logic = {
		.length = length,
		.unitsize = sample_width,
		.data = data
	};

	const struct sr_datafeed_packet packet = {
		.type = SR_DF_LOGIC,
		.payload = &logic
	};

	sr_session_send(sdi, &packet);
}

static void LIBUSB_CALL receive_transfer(struct libusb_transfer *transfer)
{
	struct sr_dev_inst *sdi;
	struct dev_context *devc;
	gboolean packet_has_error = FALSE;
	unsigned int num_samples;
	int trigger_offset, cur_sample_count, unitsize, processed_samples;
	uint64_t pre_trigger_samples;
	uint8_t *work;
	uint64_t written;
	size_t actual_length;

	sdi = transfer->user_data;
	devc = sdi->priv;

	/*
	 * If acquisition has already ended, just free any queued up
	 * transfer that come in.
	 */
	if (devc->acq_aborted) {
		free_transfer(transfer);
		return;
	}

	sr_dbg("receive_transfer(): status %s received %d bytes.",
		libusb_error_name(transfer->status), transfer->actual_length);

	/* Save incoming transfer before reusing the transfer struct. */
	unitsize = devc->sample_wide ? 2 : 1;
	cur_sample_count = transfer->actual_length / unitsize;
	processed_samples = 0;

	switch (transfer->status) {
	case LIBUSB_TRANSFER_NO_DEVICE:
		fx2lafw_abort_acquisition(devc);
		free_transfer(transfer);
		return;
	case LIBUSB_TRANSFER_COMPLETED:
	case LIBUSB_TRANSFER_TIMED_OUT: /* We may have received some data though. */
		break;
	default:
		packet_has_error = TRUE;
		break;
	}

	if (transfer->actual_length == 0 || packet_has_error) {
		devc->empty_transfer_count++;
		if (devc->empty_transfer_count > MAX_EMPTY_TRANSFERS) {
			/*
			 * The FX2 gave up. End the acquisition and say why: the
			 * samples that did arrive are short of what was asked for
			 * and the waveform carries no hint of that.
			 */
			devc->link_stop_reason = LINK_STOP_NO_DATA;
			fx2lafw_abort_acquisition(devc);
			free_transfer(transfer);
		} else {
			resubmit_transfer(transfer);
		}
		return;
	} else {
		devc->empty_transfer_count = 0;
	}

	/*
	 * When filtered samples are what the session asked for, the whole capture
	 * runs in the filtered domain: the trigger comparison, the pre-trigger
	 * window and the samples sent out all see the same stream, so no
	 * position has to be translated between domains. The filter hands out a
	 * sample only once the width after it has arrived, so the stream starts
	 * `lag` samples in and ends `lag` samples short; both ends are a single
	 * width, not a per-packet loss.
	 */
	work = transfer->buffer;
	actual_length = (size_t)cur_sample_count * (size_t)unitsize;
	if (devc->filter_active && devc->filter_output) {
		if (devc->filter_buf_size < (size_t)transfer->actual_length) {
			g_free(devc->filter_buf);
			devc->filter_buf = g_try_malloc((size_t)transfer->actual_length);
			devc->filter_buf_size = devc->filter_buf
				? (size_t)transfer->actual_length : 0;
		}
		if (!devc->filter_buf) {
			sr_err("Failed to allocate filter buffer");
			fx2lafw_abort_acquisition(devc);
			free_transfer(transfer);
			return;
		}
		written = sr_logic_filter_transform(&devc->filter, transfer->buffer,
			devc->filter_buf, cur_sample_count, (unsigned int)unitsize);
		work = devc->filter_buf;
		cur_sample_count = (int)written;
		actual_length = (size_t)(written * unitsize);
	}

check_trigger:
	if (devc->trigger_fired) {
		if (!devc->limit_samples || devc->sent_samples < devc->limit_samples) {
			/* Send the incoming transfer to the session bus. */
			num_samples = cur_sample_count - processed_samples;
			if (devc->limit_samples && devc->sent_samples + num_samples > devc->limit_samples)
				num_samples = devc->limit_samples - devc->sent_samples;

			devc->send_data_proc(sdi, work + processed_samples * unitsize,
				num_samples * unitsize, unitsize);
			devc->sent_samples += num_samples;
			processed_samples += num_samples;
		}
	} else {
		trigger_offset = soft_trigger_logic_check(devc->stl,
			work + processed_samples * unitsize,
			actual_length - processed_samples * unitsize,
			&pre_trigger_samples);
		if (trigger_offset > -1) {
			std_session_send_df_frame_begin(sdi);
			devc->sent_samples += pre_trigger_samples;
			num_samples = cur_sample_count - processed_samples - trigger_offset;
			if (devc->limit_samples &&
					devc->sent_samples + num_samples > devc->limit_samples)
				num_samples = devc->limit_samples - devc->sent_samples;

			devc->send_data_proc(sdi, work
					+ processed_samples * unitsize
					+ trigger_offset * unitsize,
					num_samples * unitsize, unitsize);
			devc->sent_samples += num_samples;
			processed_samples += trigger_offset + num_samples;

			devc->trigger_fired = TRUE;
		}
	}

	const int frame_ended = devc->limit_samples && (devc->sent_samples >= devc->limit_samples);
	const int final_frame = devc->limit_frames && (devc->num_frames >= (devc->limit_frames - 1));

	if (frame_ended) {
		devc->num_frames++;
		devc->sent_samples = 0;
		devc->trigger_fired = FALSE;
		std_session_send_df_frame_end(sdi);

		/* There may be another trigger in the remaining data, go back and check for it */
		if (processed_samples < cur_sample_count) {
			/* Start the next frame from a clean trigger state. */
			if (devc->stl)
				soft_trigger_logic_reset(devc->stl);
			else {
				std_session_send_df_frame_begin(sdi);
				devc->trigger_fired = TRUE;
			}
			if (!final_frame)
				goto check_trigger;
		}
	}
	if (frame_ended && final_frame) {
		fx2lafw_abort_acquisition(devc);
		free_transfer(transfer);
	} else
		resubmit_transfer(transfer);
}

static int configure_channels(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	const GSList *l;
	int p;
	struct sr_channel *ch;
	uint32_t channel_mask = 0, num_analog = 0;

	devc = sdi->priv;

	g_slist_free(devc->enabled_analog_channels);
	devc->enabled_analog_channels = NULL;

	for (l = sdi->channels, p = 0; l; l = l->next, p++) {
		ch = l->data;
		if ((p <= NUM_CHANNELS) && (ch->type == SR_CHANNEL_ANALOG)
				&& (ch->enabled)) {
			num_analog++;
			devc->enabled_analog_channels =
			    g_slist_append(devc->enabled_analog_channels, ch);
		} else {
			channel_mask |= ch->enabled << p;
		}
	}

	/*
	 * Use wide sampling if either any of the LA channels 8..15 is enabled,
	 * and/or at least one analog channel is enabled.
	 */
	devc->sample_wide = channel_mask > 0xff || num_analog > 0;

	return SR_OK;
}

static unsigned int to_bytes_per_ms(unsigned int samplerate)
{
	return samplerate / 1000;
}

static size_t get_buffer_size(struct dev_context *devc)
{
	size_t s;

	/*
	 * The buffer should be large enough to hold 10ms of data and
	 * a multiple of 512.
	 */
	s = 10 * to_bytes_per_ms(devc->cur_samplerate);
	return (s + 511) & ~511;
}

static unsigned int get_number_of_transfers(struct dev_context *devc)
{
	unsigned int n;

	/* Total buffer size should be able to hold about 500ms of data. */
	n = (500 * to_bytes_per_ms(devc->cur_samplerate) /
		get_buffer_size(devc));

	if (n > NUM_SIMUL_TRANSFERS)
		return NUM_SIMUL_TRANSFERS;

	return n;
}

static unsigned int get_timeout(struct dev_context *devc)
{
	size_t total_size;
	unsigned int timeout;

	total_size = get_buffer_size(devc) *
			get_number_of_transfers(devc);
	timeout = total_size / to_bytes_per_ms(devc->cur_samplerate);
	return timeout + timeout / 4; /* Leave a headroom of 25% percent. */
}

static int receive_data(int fd, int revents, void *cb_data)
{
	struct timeval tv;
	struct drv_context *drvc;

	(void)fd;
	(void)revents;

	drvc = (struct drv_context *)cb_data;

	tv.tv_sec = tv.tv_usec = 0;
	libusb_handle_events_timeout(drvc->sr_ctx->libusb_ctx, &tv);

	return TRUE;
}

static int start_transfers(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	struct sr_usb_dev_inst *usb;
	struct sr_trigger *trigger;
	struct libusb_transfer *transfer;
	unsigned int i, num_transfers;
	int timeout, ret;
	unsigned char *buf;
	size_t size;

	devc = sdi->priv;
	usb = sdi->conn;

	devc->sent_samples = 0;
	devc->acq_aborted = FALSE;
	devc->empty_transfer_count = 0;

	/*
	 * The output filter carries state from one transfer to the next, so a
	 * new capture has to start from its own first sample instead of
	 * inheriting the level the previous one ended on.
	 */
	if (devc->filter_active && devc->filter_output) {
		unsigned int channels = g_slist_length(sdi->channels);

		if (channels > SR_LOGIC_FILTER_MAX_CHANNELS)
			channels = SR_LOGIC_FILTER_MAX_CHANNELS;
		sr_logic_filter_reset(&devc->filter, devc->filter_width,
			channels, devc->sample_wide ? 2 : 1);
	}

	if ((trigger = sr_session_trigger_get(sdi->session))) {
		uint64_t pre_trigger_samples = 0;
		if (devc->limit_samples > 0)
			pre_trigger_samples = ((uint64_t)devc->capture_ratio
				* devc->limit_samples) / 100;
		devc->stl = soft_trigger_logic_new(sdi, trigger, pre_trigger_samples,
			0, FALSE);
		if (!devc->stl)
			return SR_ERR_MALLOC;
		/*
		 * The trigger has to judge the filtered signal, but the samples
		 * it hands to the session stay raw: when filter_output asks for
		 * filtered data the transfer is rewritten below, and letting the
		 * trigger filter an already filtered stream would only cost time.
		 */
		if (devc->filter_active && !devc->filter_output)
			soft_trigger_logic_set_filter(devc->stl, devc->filter_width,
				g_slist_length(sdi->channels));
		devc->trigger_fired = FALSE;
	} else {
		std_session_send_df_frame_begin(sdi);
		devc->trigger_fired = TRUE;
	}

	num_transfers = get_number_of_transfers(devc);

	size = get_buffer_size(devc);
	devc->submitted_transfers = 0;

	devc->transfers = g_try_malloc0(sizeof(*devc->transfers) * num_transfers);
	if (!devc->transfers) {
		sr_err("USB transfers malloc failed.");
		return SR_ERR_MALLOC;
	}

	timeout = get_timeout(devc);
	devc->num_transfers = num_transfers;
	for (i = 0; i < num_transfers; i++) {
		if (!(buf = g_try_malloc(size))) {
			sr_err("USB transfer buffer malloc failed.");
			return SR_ERR_MALLOC;
		}
		transfer = libusb_alloc_transfer(0);
		libusb_fill_bulk_transfer(transfer, usb->devhdl,
				2 | LIBUSB_ENDPOINT_IN, buf, size,
				receive_transfer, (void *)sdi, timeout);
		sr_info("submitting transfer: %d", i);
		if ((ret = libusb_submit_transfer(transfer)) != 0) {
			sr_err("Failed to submit transfer: %s.",
			       libusb_error_name(ret));
			libusb_free_transfer(transfer);
			g_free(buf);
			fx2lafw_abort_acquisition(devc);
			return SR_ERR;
		}
		devc->transfers[i] = transfer;
		devc->submitted_transfers++;
	}

	/*
	 * If this device has analog channels and at least one of them is
	 * enabled, use mso_send_data_proc() to properly handle the analog
	 * data. Otherwise use la_send_data_proc().
	 */
	if (g_slist_length(devc->enabled_analog_channels) > 0)
		devc->send_data_proc = mso_send_data_proc;
	else
		devc->send_data_proc = la_send_data_proc;

	std_session_send_df_header(sdi);

	return SR_OK;
}

SR_PRIV int fx2lafw_start_acquisition(const struct sr_dev_inst *sdi)
{
	struct sr_dev_driver *di;
	struct drv_context *drvc;
	struct dev_context *devc;
	int timeout, ret;
	size_t size;

	di = sdi->driver;
	drvc = di->context;
	devc = sdi->priv;

	devc->ctx = drvc->sr_ctx;
	devc->num_frames = 0;
	devc->sent_samples = 0;
	devc->empty_transfer_count = 0;
	devc->acq_aborted = FALSE;
	devc->link_stop_reason = LINK_STOP_NONE;

	if (configure_channels(sdi) != SR_OK) {
		sr_err("Failed to configure channels.");
		return SR_ERR;
	}

	timeout = get_timeout(devc);
	usb_source_add(sdi->session, devc->ctx, timeout, receive_data, drvc);

	size = get_buffer_size(devc);
	/* Prepare for analog sampling. */
	if (g_slist_length(devc->enabled_analog_channels) > 0) {
		/* We need a buffer half the size of a transfer. */
		devc->logic_buffer = g_try_malloc(size / 2);
		devc->analog_buffer = g_try_malloc(
			sizeof(float) * size / 2);
	}
	start_transfers(sdi);
	if ((ret = command_start_acquisition(sdi)) != SR_OK) {
		fx2lafw_abort_acquisition(devc);
		return ret;
	}

	return SR_OK;
}
