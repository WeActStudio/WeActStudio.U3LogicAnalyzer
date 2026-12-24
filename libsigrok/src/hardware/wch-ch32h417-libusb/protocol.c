/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on libsigrok.
 *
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
#include <inttypes.h>
#include "protocol.h"
#include <math.h>
#include <libsigrok/host_feed_profile.h>
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

/*
 * The read loop waits for the device with g_usleep(1000), which on Windows
 * is Sleep(1). At the default timer resolution that sleep returns on the
 * next tick and is regularly 7 to 14 ms; data_read_thread() raises the
 * resolution for as long as it runs, see the call site there.
 */
#ifdef _WIN32
#define read_thread_timer_begin() ((void)timeBeginPeriod(1))
#define read_thread_timer_end()   ((void)timeEndPeriod(1))
#else
#define read_thread_timer_begin() ((void)0)
#define read_thread_timer_end()   ((void)0)
#endif

/*
 * Logic analyzer sample rates - USB 3.0 (up to 200 MHz).
 *
 * The index of an entry is the clock divider index that is sent to the
 * device, so entries may only ever be appended at the end; inserting a
 * rate in the middle would shift the divider of every entry behind it.
 * See samplerate_to_divider().
 */
const uint64_t ch32h417_libusb_logic_samplerates_usb3[] = {
	SR_MHZ(200),	
	SR_MHZ(187.5),	
	SR_MHZ(175),	
	SR_MHZ(162.5),	
	SR_MHZ(156.25), 
	SR_MHZ(150),	
	SR_MHZ(137.5),	
	SR_MHZ(125),	
	SR_MHZ(112.5),	
	SR_MHZ(100),	
	SR_MHZ(93.75),	
	SR_MHZ(87.5),	
	SR_MHZ(81.25),	
	SR_MHZ(78.125), 
	SR_MHZ(75),		
	SR_MHZ(68.75),	
	SR_MHZ(50),
	SR_MHZ(40),
	SR_MHZ(30),
	SR_MHZ(20),
	SR_MHZ(16),
	SR_MHZ(12),
	SR_MHZ(8),
	SR_MHZ(6),
	SR_MHZ(4),
};

/* Logic analyzer USB 2.0, 16 channels (up to 20 MHz) */
const uint64_t ch32h417_libusb_logic_samplerates_usb2_16ch[] = {
	SR_MHZ(20),
	SR_MHZ(16),
	SR_MHZ(12),
	SR_MHZ(8),
	SR_MHZ(6),
	SR_MHZ(4),
};

/* Logic analyzer USB 2.0, 8 channels (up to 40 MHz) */
const uint64_t ch32h417_libusb_logic_samplerates_usb2_8ch[] = {
	SR_MHZ(40),
	SR_MHZ(30),
	SR_MHZ(20),
	SR_MHZ(16),
	SR_MHZ(12),
	SR_MHZ(8),
	SR_MHZ(6),
	SR_MHZ(4),
};

/*
 * ADC sample rates, up to 20 MHz. The table index plus
 * CH32H417_ADC_DIVIDER_OFFSET is the divider index (see
 * ch32h417_libusb_set_adc_params()).
 */
const uint64_t ch32h417_libusb_adc_samplerates[] = {
	SR_MHZ(20),	  
	SR_MHZ(16),	  
	SR_MHZ(13.33),
	SR_MHZ(11.43),
	SR_MHZ(10),
};

/*
 * The divider index that the driver sends in params[1] is the index
 * into these tables (see samplerate_to_divider() below). The firmware
 * adds a fixed offset per USB mode (UHSIF_Clock_Set() in
 * ch32h417_libusb_logic.c):
 *
 *   USB 3.0,              cases 0x00 .. 0x18
 *   USB 2.0,  8 channels, cases 0x11 .. 0x18
 *   USB 2.0, 16 channels, cases 0x13 .. 0x18
 *
 * These assertions keep the tables in sync with the firmware and with
 * the sizes declared in protocol.h; a mismatch would make the device
 * sample at the wrong frequency.
 */
G_STATIC_ASSERT(ARRAY_SIZE(ch32h417_libusb_logic_samplerates_usb3) == 25);
G_STATIC_ASSERT(ARRAY_SIZE(ch32h417_libusb_logic_samplerates_usb2_8ch) == 8);
G_STATIC_ASSERT(ARRAY_SIZE(ch32h417_libusb_logic_samplerates_usb2_16ch) == 6);

/* ADC sample rates start at this divider index */
#define CH32H417_ADC_DIVIDER_OFFSET 3

static uint8_t resp_buffer[PACKET_SIZE_IN];
static int resp_len = 0;

SR_PRIV int ch32h417_libusb_send_command(struct sr_dev_inst *sdi,
							   uint8_t cmd, uint8_t len, const uint8_t *data)
{
	struct dev_context *devc;
	uint8_t out_buffer[PACKET_SIZE_OUT] = {0};
	unsigned long io_length;

	devc = sdi->priv;

	if (len > (PACKET_SIZE_OUT - 2))
	{
		sr_err("Command data too long: %d > %d", len, PACKET_SIZE_OUT - 2);
		return SR_ERR_ARG;
	}

	out_buffer[0] = cmd;
	out_buffer[1] = len;
	if (len > 0 && data)
		memcpy(&out_buffer[2], data, len);

	io_length = PACKET_SIZE_OUT;

	/*
	 * The lock stays held until the answer has been read:
	 * receive_response() releases it. A command the board does not answer
	 * is released by its own wrapper right after the write.
	 */
	g_rec_mutex_lock(&devc->cmd_mutex);

	if (!ch32h417_libusb_write_endpoint(devc->device_index, PIPE_CMD, out_buffer, &io_length))
	{
		sr_err("Endpoint write failed for command 0x%02x", cmd);
		g_rec_mutex_unlock(&devc->cmd_mutex);
		return SR_ERR;
	}

	sr_dbg("Sent command 0x%02x, len=%d, written=%lu bytes", cmd, len, io_length);

	return SR_OK;
}

/*
 * Receive a command response
 *
 * Response packet layout:
 *   [0]      Command byte (CMD_* | 0x10)
 *   [1]      Length field = status byte + number of payload bytes
 *   [2]      Status byte (0x00 means success)
 *   [3..]    Payload
 *
 * @param data      Caller-provided buffer, may be NULL
 * @param data_size Caller buffer capacity in bytes; pass 0 when data is NULL
 * @param len       Returns the payload bytes actually copied into data, may be NULL
 */
SR_PRIV int ch32h417_libusb_receive_response(struct sr_dev_inst *sdi,
								   uint8_t expected_cmd, uint8_t *data,
								   int data_size, int *len)
{
	struct dev_context *devc;
	unsigned long io_length;
	uint8_t resp_data_len;
	int payload_len, avail, copied;
	int ret = SR_OK;

	devc = sdi->priv;

	if (len)
		*len = 0;

	io_length = PACKET_SIZE_IN;

	if (!ch32h417_libusb_read_endpoint(devc->device_index, PIPE_CMD, resp_buffer, &io_length))
	{
		sr_err("Endpoint read failed for response");
		ret = SR_ERR;
		goto out;
	}

	resp_len = (int)io_length;
	if (resp_len < 0 || resp_len > PACKET_SIZE_IN)
		resp_len = PACKET_SIZE_IN;

	if (resp_len < 2)
	{
		sr_err("Response too short: %d bytes", resp_len);
		ret = SR_ERR;
		goto out;
	}

	if (resp_buffer[0] != expected_cmd)
	{
		sr_err("Unexpected response: 0x%02x (expected 0x%02x)",
			   resp_buffer[0], expected_cmd);
		ret = SR_ERR;
		goto out;
	}

	resp_data_len = resp_buffer[1];

	if (resp_data_len > 0)
	{
		if (resp_len < 3)
		{
			sr_err("Response 0x%02x has no status byte (%d bytes)",
				   expected_cmd, resp_len);
			ret = SR_ERR;
			goto out;
		}

		if (resp_buffer[2] != 0x00)
		{
			sr_err("Command failed with status 0x%02x", resp_buffer[2]);
			ret = SR_ERR;
			goto out;
		}
	}

	/* Payload length = length field minus the status byte */
	payload_len = (resp_data_len > 0) ? (resp_data_len - 1) : 0;

	/* Never exceed the bytes actually received, to avoid over-reading resp_buffer */
	avail = (resp_len > 3) ? (resp_len - 3) : 0;
	if (payload_len > avail)
	{
		sr_warn("Response 0x%02x declares %d data bytes, only %d received",
				expected_cmd, payload_len, avail);
		payload_len = avail;
	}

	copied = 0;
	if (data)
	{
		/* Never exceed the caller buffer capacity, to avoid an out-of-bounds write */
		copied = payload_len;
		if (copied > data_size)
		{
			sr_warn("Response 0x%02x truncated: %d data bytes > buffer %d",
					expected_cmd, copied, data_size);
			copied = data_size;
		}
		if (copied > 0)
			memcpy(data, &resp_buffer[3], copied);
	}

	if (len)
		*len = copied;

	sr_dbg("Received response 0x%02x, len=%d", resp_buffer[0], copied);

out:
	/* The exchange is over: the next command, from any thread, may go out. */
	g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}


/*
 * Map a sample rate to the hardware clock divider index.
 *
 * The divider index is the position of the rate inside the table the
 * driver handed to the device: the firmware takes the index that the host
 * sends in params[1] and looks it up in its own divider table
 * (UHSIF_Clock_Set(), "case 0x00 .. 0x18" in ch32h417_libusb_logic.c), adding a
 * fixed offset for USB 2.0 mode.
 *
 * @param rates      Sample rate table, in divider order.
 * @param num_rates  Number of entries in @p rates.
 * @param samplerate Rate to look up.
 *
 * @return The divider index, or -1 when the rate is not in the table.
 */
static int samplerate_to_divider(const uint64_t *rates,
								 unsigned int num_rates, uint64_t samplerate)
{
	unsigned int i;

	for (i = 0; i < num_rates; i++) {
		if (rates[i] == samplerate)
			return (int)i;
	}

	return -1;
}

SR_PRIV int ch32h417_libusb_set_logic_params(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	uint8_t params[3];
	int ret;

	devc = sdi->priv;

	/* Sample width */
	params[0] = devc->sample_width;

	/* Clock divider index */
	int div = samplerate_to_divider(devc->samplerates,
			(unsigned int)devc->num_samplerates, devc->cur_samplerate);
	if (div < 0)
	{
		sr_err("Invalid samplerate: %" PRIu64, devc->cur_samplerate);
		return SR_ERR_ARG;
	}
	params[1] = (uint8_t)div;

	/* Third byte: whether the key on the board may end this capture. Firmware
	 * that predates the key stops reading after the second byte. */
	params[2] = devc->key_stop_enabled ? 1 : 0;

	sr_info("Setting logic params: width=0x%02x, div=%d, key_stop=%d",
			params[0], params[1], params[2]);

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_SET_LOGIC_PARAMS, 3, params);
	if (ret != SR_OK)
		return ret;

	return ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_SET_LOGIC_PARAMS, NULL, 0, NULL);
}

/*
 * Set the indicator brightness, percent of full scale.
 */
SR_PRIV int ch32h417_libusb_set_led_brightness(const struct sr_dev_inst *sdi,
		uint8_t level)
{
	int ret;

	if (level > 100)
		level = 100;

	sr_info("Setting indicator brightness: %u%%", (unsigned int)level);

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi,
			CMD_SET_LED_BRIGHT, 1, &level);
	if (ret != SR_OK)
		return ret;

	return ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi,
			RESP_SET_LED_BRIGHT, NULL, 0, NULL);
}

/*
 * Set the DAC threshold
 * Sends the two-byte DAC value: buf[0] = high byte, buf[1] = low byte
 * Value range 0-1024: 0 maps to about 3.3 V, 1024 to about 1.2 V
 */
SR_PRIV int ch32h417_libusb_set_threshold_value(const struct sr_dev_inst *sdi, uint16_t value)
{
	uint8_t params[2];
	int ret;

	params[0] = (value >> 8) & 0xFF;  /* high byte */
	params[1] = value & 0xFF;          /* low byte */

	sr_info("Setting DAC threshold: 0x%04x (%d)", value, value);

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_SET_LOGIC_LEVEL, 2, params);
	if (ret != SR_OK)
		return ret;

	return ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_SET_LOGIC_LEVEL, NULL, 0, NULL);
}

/*
 * Get the logic analyzer parameters
 */
SR_PRIV int ch32h417_libusb_get_logic_params(const struct sr_dev_inst *sdi,
								   uint8_t *width, uint8_t *div, uint8_t *key_seq)
{
	struct dev_context *devc = sdi->priv;
	/* Three bytes now: the two as before plus the key counter.  Firmware
	 * without the key answers with two, and the length is what says so. */
	uint8_t data[3] = {0};
	int len = 0;
	int ret;
	gint64 t1, t2;

	t1 = g_get_monotonic_time();
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_GET_LOGIC_PARAMS, 0, NULL);
	t2 = g_get_monotonic_time();
	sr_dbg("ch32h417_libusb_get_logic_params: send_command took %" G_GINT64_FORMAT " us", t2 - t1);
	if (ret != SR_OK)
		return ret;

	t1 = g_get_monotonic_time();
	ret = ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_GET_LOGIC_PARAMS, data, (int)sizeof(data), &len);
	t2 = g_get_monotonic_time();
	sr_dbg("ch32h417_libusb_get_logic_params: receive_response took %" G_GINT64_FORMAT " us", t2 - t1);
	if (ret != SR_OK)
		return ret;

	devc->key_available = (len >= 3);

	if (width)
		*width = data[0];
	if (div)
		*div = data[1];
	if (key_seq)
		*key_seq = devc->key_available ? data[2] : 0;

	sr_dbg("Got logic params: width=0x%02x, div=%d, key_seq=%d%s",
			data[0], data[1], devc->key_available ? data[2] : 0,
			devc->key_available ? "" : " (no key support)");

	return SR_OK;
}

/*
 * Has the board key been pressed since this was last asked?
 *
 * The counter is compared against the copy the host keeps, so a press is
 * reported exactly once whether the caller is the poll that starts a capture
 * or the one that explains why a capture ended.
 */
SR_PRIV gboolean ch32h417_libusb_key_seq_changed(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	uint8_t seq = 0;
	int ret;

	if (!devc->key_available)
		return FALSE;

	/*
	 * The command channel carries one exchange at a time and a capture being
	 * set up from the sampling thread holds it. This runs on the thread that
	 * draws the window, so it does not wait behind the setup, and does not
	 * cut into it either: the tick is skipped and the next one asks again.
	 */
	if (!g_rec_mutex_trylock(&devc->cmd_mutex))
		return FALSE;

	/*
	 * A board that is listening answers at once, and one that is not is
	 * better skipped than frozen for half a second.
	 */
	ch32h417_libusb_set_timeout_ex(devc->device_index,
		KEY_POLL_TIMEOUT_MS, KEY_POLL_TIMEOUT_MS,
		KEY_POLL_TIMEOUT_MS, KEY_POLL_TIMEOUT_MS);
	ret = ch32h417_libusb_get_logic_params(sdi, NULL, NULL, &seq);
	ch32h417_libusb_set_timeout_ex(devc->device_index,
		USB_TIMEOUT, USB_TIMEOUT, USB_TIMEOUT, USB_TIMEOUT);

	g_rec_mutex_unlock(&devc->cmd_mutex);

	if (ret != SR_OK)
		return FALSE;

	devc->key_seq = seq;

	if (seq == devc->last_key_seq)
		return FALSE;

	devc->last_key_seq = seq;
	return TRUE;
}

/*
 * Get the logic analyzer threshold level
 */
SR_PRIV int ch32h417_libusb_get_logic_level(const struct sr_dev_inst *sdi,
								  uint16_t *level)
{
	/*
	 * The firmware keeps the sixteen bit value it was last given and hands
	 * it back unchanged, so both bytes are needed: the low byte carries the
	 * DAC code, and on the b5 board the high byte is the "direct" flag.
	 * Asking for one byte used to return only the flag.
	 */
	uint8_t data[2] = {0};
	int len = 0;
	int ret;

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_GET_LOGIC_LEVEL, 0, NULL);
	if (ret != SR_OK)
		return ret;

	ret = ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_GET_LOGIC_LEVEL, data, 2, &len);
	if (ret != SR_OK)
		return ret;

	if (len < 2) {
		sr_dbg("Threshold read back %d byte(s), firmware predates the two byte answer", len);
		return SR_ERR_NA;
	}

	if (level)
		*level = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);

	sr_dbg("Got logic level: 0x%04x", (unsigned int)(((uint16_t)data[0] << 8) | data[1]));

	return SR_OK;
}

/*
 * Set the ADC parameters
 * Buf[0]: 0x08 = 8-bit ADC, 0x0a = 10-bit ADC
 * Buf[1]: clock divider index (0 = 20 MHz, 1 = 10 MHz, ..., divider 64 max)
 */
SR_PRIV int ch32h417_libusb_set_adc_params(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	uint8_t params[2];
	int ret;

	devc = sdi->priv;

	params[0] = devc->adc_width;

	/* Determine the clock divider index */
	int div = samplerate_to_divider(ch32h417_libusb_adc_samplerates,
			(unsigned int)ARRAY_SIZE(ch32h417_libusb_adc_samplerates), devc->cur_samplerate);
	if (div < 0)
	{
		sr_err("Invalid ADC samplerate: %" PRIu64, devc->cur_samplerate);
		return SR_ERR_ARG;
	}
	div += CH32H417_ADC_DIVIDER_OFFSET;
	params[1] = (uint8_t)div;

	sr_info("Setting ADC params: width=0x%02x, div=%d", params[0], params[1]);

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_SET_ADC_PARAMS, 2, params);
	if (ret != SR_OK)
		return ret;

	return ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_SET_ADC_PARAMS, NULL, 0, NULL);
}

/*
 * Set the ADC channel
 * Buf[0]: 0 = channel 1, 1 = channel 2
 */
SR_PRIV int ch32h417_libusb_set_adc_channel(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	uint8_t param;
	int ret;

	devc = sdi->priv;

	param = (uint8_t)devc->adc_channel;

	sr_info("Setting ADC channel: %d", param);

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_SET_ADC_CHANNEL, 1, &param);
	if (ret != SR_OK)
		return ret;

	return ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_SET_ADC_CHANNEL, NULL, 0, NULL);
}

/*
 * Get the ADC parameters
 */
SR_PRIV int ch32h417_libusb_get_adc_params(const struct sr_dev_inst *sdi,
								 uint8_t *width, uint8_t *div)
{
	uint8_t data[2] = {0};
	int len = 0;
	int ret;

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_GET_ADC_PARAMS, 0, NULL);
	if (ret != SR_OK)
		return ret;

	ret = ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_GET_ADC_PARAMS, data, (int)sizeof(data), &len);
	if (ret != SR_OK)
		return ret;

	if (width)
		*width = data[0];
	if (div)
		*div = data[1];

	return SR_OK;
}

/*
 * Get the ADC channel
 */
SR_PRIV int ch32h417_libusb_get_adc_channel(const struct sr_dev_inst *sdi,
								  uint8_t *channel)
{
	uint8_t data = 0;
	int len = 0;
	int ret;

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_GET_ADC_CHANNEL, 0, NULL);
	if (ret != SR_OK)
		return ret;

	ret = ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_GET_ADC_CHANNEL, &data, 1, &len);
	if (ret != SR_OK)
		return ret;

	if (channel)
		*channel = data;

	return SR_OK;
}

/*
 * Start logic acquisition
 */
SR_PRIV int ch32h417_libusb_start_logic(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	int ret;

	sr_info("Starting logic acquisition");
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_START_LOGIC, 0, NULL);
	/* Nothing answers this command: the channel is free again at once. */
	if (ret == SR_OK)
		g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}

/*
 * Stop logic acquisition
 */
SR_PRIV int ch32h417_libusb_stop_logic(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	int ret;

	sr_info("Stopping logic acquisition");
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_STOP_LOGIC, 0, NULL);
	/* Nothing answers this command: the channel is free again at once. */
	if (ret == SR_OK)
		g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}

/*
 * Start ADC acquisition
 */
SR_PRIV int ch32h417_libusb_start_adc(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	int ret;

	sr_info("Starting ADC acquisition");
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_START_ADC, 0, NULL);
	/* Nothing answers this command: the channel is free again at once. */
	if (ret == SR_OK)
		g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}

/*
 * Stop ADC acquisition
 */
SR_PRIV int ch32h417_libusb_stop_adc(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	int ret;

	sr_info("Stopping ADC acquisition");
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_STOP_ADC, 0, NULL);
	/* Nothing answers this command: the channel is free again at once. */
	if (ret == SR_OK)
		g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}

/*
 * Enter IAP mode (firmware upgrade mode)
 * Command: 0xAE + len(0)
 * The device switches to IAP mode after this command, enabling a firmware upgrade
 */
SR_PRIV int ch32h417_libusb_enter_iap(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	int ret;

	sr_info("Entering IAP mode for firmware upgrade");
	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_ENTER_IAP, 0, NULL);
	/* Nothing answers this command: the channel is free again at once. */
	if (ret == SR_OK)
		g_rec_mutex_unlock(&devc->cmd_mutex);
	return ret;
}

/* Send the stop command and emit SR_DF_END */
static void send_stop_command(const struct sr_dev_inst *sdi)
{
	int ret = -1;
	struct dev_context *devc = sdi->priv;

	/* Send the stop command */
	if (devc->mode == MODE_LOGIC_ANALYZER)
	{
		ret = ch32h417_libusb_stop_logic(sdi);
		if (ret != SR_OK)
		{
			sr_warn("Failed to send stop logic command on finish.");
		}
	}
	else
	{
		ret = ch32h417_libusb_stop_adc(sdi);
		if (ret != SR_OK)
		{
			sr_warn("Failed to send stop ADC command on finish.");
		}
	}
	
	/* Flush the buffered upload cache */
	unsigned long pipe_num = (devc->mode == MODE_LOGIC_ANALYZER) ?
									 PIPE_LOGIC_DATA : PIPE_ADC_DATA;
	if (!ch32h417_libusb_clear_buf_upload(devc->device_index, pipe_num)) {
		sr_warn("Failed to clear upload buffer pipe %lu for device at index %d", pipe_num, devc->device_index);
	}
}

/*
 * Create the device context
 */
SR_PRIV struct dev_context *ch32h417_libusb_dev_new(void)
{
	struct dev_context *devc;

	devc = g_malloc0(sizeof(struct dev_context));
	/* Shipped level: the firmware boots at 20 %, so a host that never sets it
	 * reads back what the board is actually showing. */
	devc->led_brightness = 20;
	devc->mode = MODE_LOGIC_ANALYZER;
	devc->cur_samplerate = ch32h417_libusb_logic_samplerates_usb3[0];
	devc->limit_samples = 0;
	devc->limit_frames = 1;
	devc->capture_ratio = 0;
	devc->sample_width = SAMPLE_WIDTH_16BIT;
	devc->num_channels = 16; /* 16 channels by default */
	devc->adc_width = ADC_WIDTH_8BIT;
	devc->adc_channel = ADC_CHANNEL_1;
	devc->fw_version = 0;
	devc->led_available = FALSE;
	devc->is_usb2 = FALSE;
	devc->samplerates = ch32h417_libusb_logic_samplerates_usb3;
	devc->num_samplerates = ARRAY_SIZE(ch32h417_libusb_logic_samplerates_usb3);

	/* USB transport initialization */
	devc->device_index = -1;
	devc->device_handle = NULL;
	devc->buffer_size = BUFFER_UPLOAD_SIZE;

	g_mutex_init(&devc->mutex);
	g_rec_mutex_init(&devc->cmd_mutex);

	return devc;
}

/*
 * Detect the USB speed from the bcdUSB field of the device descriptor
 * USB device descriptor layout:
 *   offset 0:   bLength (descriptor length)
 *   offset 1:   bDescriptorType (descriptor type)
 *   offset 2-3: bcdUSB (USB version, BCD encoded)
 *   ...
 * @return TRUE for USB 2.0, FALSE for USB 3.0
 */
SR_PRIV gboolean ch32h417_libusb_detect_usb_speed(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	uint8_t descr[18];  /* A USB device descriptor is always 18 bytes */
	unsigned long length;
	uint16_t bcd_usb;

	devc = sdi->priv;

	g_usleep(50000);

	length = sizeof(descr);
	if (!ch32h417_libusb_get_device_descr(devc->device_index, descr, &length)) {
		sr_warn("Failed to get device descriptor, assuming USB 3.0");
		return FALSE;  /* Default to USB 3.0 */
	}

	if (length < 4) {
		sr_warn("Device descriptor too short (%lu bytes), assuming USB 3.0", length);
		return FALSE;
	}

	/* The bcdUSB field sits at offset 2-3, little endian */
	bcd_usb = descr[2] | (descr[3] << 8);

	sr_info("Device descriptor: bcdUSB=0x%04x", bcd_usb);

	/* USB 2.0: bcdUSB = 0x0200
	 * USB 3.0: bcdUSB = 0x0300
	 */
	if (bcd_usb >= 0x0300) {
		sr_info("USB 3.0 device detected (bcdUSB=0x%04x)", bcd_usb);
		return FALSE;
	} else {
		sr_info("USB 2.0 device detected (bcdUSB=0x%04x)", bcd_usb);
		return TRUE;
	}
}

/*
 * Get the firmware version
 * The CH32H417 has no FPGA, only a firmware version
 * Command: 0xAC + len(0)
 * Response: 0xBC + len(2) + status(0x00) + buf[0] (fw version) + buf[1] (hw version)
 */
SR_PRIV int ch32h417_libusb_get_fw_version(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	uint8_t data[2] = {0};
	int len = 0;
	int ret;
	uint8_t hw_version;

	devc = sdi->priv;

	ret = ch32h417_libusb_send_command((struct sr_dev_inst *)sdi, CMD_GET_VERSION, 0, NULL);
	if (ret != SR_OK) {
		sr_err("Failed to send get version command");
		return ret;
	}

	ret = ch32h417_libusb_receive_response((struct sr_dev_inst *)sdi, RESP_GET_VERSION, data, (int)sizeof(data), &len);
	if (ret != SR_OK) {
		sr_err("Failed to receive version response");
		return ret;
	}

	if (len >= 1) {
		/* Some firmware revisions return only one payload byte (the software
		 * version); a missing hardware version is treated as 0 instead of reading stale data. */
		hw_version = (len >= 2) ? data[1] : 0;
		devc->fw_version = ((uint16_t)data[0] << 8) | hw_version;
		/* The board key and the indicator brightness arrived with firmware 2:
		 * a 0.1 board answers with version 1 and has neither, so a host can
		 * skip offering them instead of sending commands into the void. */
		devc->led_available = (data[0] >= 2);
		sr_info("Firmware version: %d, IAP version: %d%s", data[0], hw_version,
				devc->led_available ? "" : " (no key or indicator control)");
	} else {
		sr_warn("Version response too short: %d", len);
		devc->fw_version = 0;
		devc->led_available = FALSE;
	}

	sr_dbg("Firmware version: 0x%04x", devc->fw_version);

	return SR_OK;
}

/*
 * The abort flag. Several threads write it: the GUI when the capture is
 * stopped, the read thread when it ends on its own. It is also read from
 * inside the trigger hand-over, where the read thread holds devc->mutex,
 * and the GUI needs that same lock when it stops - with the flag under the
 * lock neither could make progress. It is one word, so it is an atomic
 * instead and may be read and written with or without the lock.
 */
static gboolean acquisition_aborted(struct dev_context *devc)
{
	return g_atomic_int_get(&devc->acq_aborted) != 0;
}

/* Set the abort flag; callable with or without devc->mutex held. */
static void acquisition_set_aborted(struct dev_context *devc,
									gboolean aborted)
{
	g_atomic_int_set(&devc->acq_aborted, aborted ? 1 : 0);
}

/*
 * Send the stop command at most once per acquisition. Both the data read
 * thread and finish_acquisition() want to stop the device, and re-issuing
 * the command while it is already idle confuses it. The flag is reset by
 * ch32h417_libusb_acquisition_start().
 */
static void send_stop_command_once(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc = sdi->priv;
	gboolean need_send;

	g_mutex_lock(&devc->mutex);
	need_send = !devc->stop_sent;
	devc->stop_sent = TRUE;
	g_mutex_unlock(&devc->mutex);

	if (need_send)
		send_stop_command(sdi);
}

static int acquisition_check_cb(int fd, int revents, void *cb_data)
{
	struct sr_dev_inst *sdi = cb_data;
	struct dev_context *devc = sdi->priv;

	(void)fd;
	(void)revents;

	if (acquisition_aborted(devc)) {
		sr_dbg("acquisition_check_cb: thread requested stop");
		sr_dev_acquisition_stop(sdi);
		return G_SOURCE_REMOVE;
	}

	return G_SOURCE_CONTINUE;
}

/* Send logic analyzer data */
static void la_send_data_proc(struct sr_dev_inst *sdi,
			  uint8_t *data, size_t length, size_t unitsize)
{
	const struct sr_datafeed_logic logic = {
		.length = length,
		.unitsize = unitsize,
		.data = data};

	const struct sr_datafeed_packet packet = {
		.type = SR_DF_LOGIC,
		.payload = &logic};

	sr_session_send(sdi, &packet);
}

/* Send ADC data */
static void adc_send_data_proc(struct sr_dev_inst *sdi,
							   uint8_t *data, size_t length, size_t sample_width)
{
	struct dev_context *devc;
	struct sr_datafeed_analog analog;
	struct sr_analog_encoding encoding;
	struct sr_analog_meaning meaning;
	struct sr_analog_spec spec;
	float *float_data;
	size_t num_samples;
	size_t i;
	uint16_t raw_sample;
	float voltage;

	devc = sdi->priv;

	/* Sample count: 1 byte per sample for 8-bit ADC, 2 bytes for 10-bit ADC */
	size_t sample_bytes = (devc->adc_width == ADC_WIDTH_10BIT) ? 2 : 1;
	num_samples = length / sample_bytes;

	if (num_samples == 0)
		return;

	/* Convert the raw ADC data into float voltages */
	float_data = g_try_malloc(sizeof(float) * num_samples);
	if (!float_data) {
		sr_err("Failed to allocate float buffer for ADC data");
		return;
	}

	if (devc->adc_width == ADC_WIDTH_10BIT) {
		/* 10-bit ADC: assemble the value byte by byte, little endian, to avoid unaligned access and host endianness differences */
		const float scale = 320.0f / 220.0f / 1024.0f * 3.3f;

		for (i = 0; i < num_samples; i++) {
			raw_sample = (uint16_t)data[i * 2] |
						 ((uint16_t)data[i * 2 + 1] << 8);
			voltage = (float)(raw_sample & 0x3FF) * scale;
			float_data[i] = voltage;
		}
	} else {
		/* 8-bit ADC: read a single byte */
		const float scale = 320.0f / 220.0f / 256.0f * 3.3f;

		for (i = 0; i < num_samples; i++)
			float_data[i] = (float)data[i] * scale;
	}

	sr_analog_init(&analog, &encoding, &meaning, &spec, 2);
	analog.meaning->channels = devc->enabled_analog_channels;
	analog.meaning->mq = SR_MQ_VOLTAGE;
	analog.meaning->unit = SR_UNIT_VOLT;
	analog.meaning->mqflags = 0;
	analog.num_samples = num_samples;
	analog.data = float_data;

	const struct sr_datafeed_packet packet = {
		.type = SR_DF_ANALOG,
		.payload = &analog};

	sr_session_send(sdi, &packet);

	g_free(float_data);
}

/*
 * One debug line per statistics window: the rate the device actually
 * delivered and the time each phase of the read loop took, per MB. A host
 * too slow to drain the device and a link too slow to carry the rate both
 * end the same way - "no data for 500 ms" - and the numbers are what tells
 * them apart: the delivered rate says whether the bytes came at all, the
 * breakdown says which phase spent the budget. Trigger matching is the usual
 * one at 200 MHz: it walks every sample while the trigger is armed and has
 * to keep up with 200 million of them a second.
 *
 * "feed" is the session send, and most of it happens in the host rather than
 * here: sr_session_send() calls the host's datafeed callback on this thread
 * and only returns once the host is done with the block. The bracketed
 * figures are the host's own count of that time (copy into the segment,
 * display filter, mip map, telling the views, data_received()); "other" is
 * the rest of feed - the send path, the lock, the memory check. A feed that
 * is all "other" points at the plumbing; one that is mostly "copy" or
 * "notify" points at the GUI's per-block work.
 */
static void log_stream_stats(struct dev_context *devc, unsigned int unitsize,
		int64_t window_us, uint64_t bytes, int64_t query_us,
		int64_t read_us, int64_t trigger_us, int64_t feed_us,
		int64_t idle_us, int64_t max_gap_us)
{
	const double secs = (double)window_us / 1e6;
	const double need = (double)devc->cur_samplerate * (double)unitsize;
	const double mb = (double)bytes / 1e6;
	const double per_mb = mb > 0.0 ? 1.0 / mb : 0.0;
	/*
	 * Where the host spent the feed time. Counted inside the datafeed
	 * callback, on this thread; taken (and zeroed) here so that every
	 * window starts from zero.
	 */
	const gint64 copy_us = sr_host_feed_take(SR_HOST_FEED_COPY);
	const gint64 filter_us = sr_host_feed_take(SR_HOST_FEED_FILTER);
	const gint64 mipmap_us = sr_host_feed_take(SR_HOST_FEED_MIPMAP);
	const gint64 notify_us = sr_host_feed_take(SR_HOST_FEED_NOTIFY);
	const gint64 recv_us = sr_host_feed_take(SR_HOST_FEED_RECEIVED);
	/*
	 * What the host did not attribute: the send path itself, the lock,
	 * the memory check. Clamped at zero, since the two sides read the
	 * clock at slightly different moments.
	 */
	gint64 other_us = feed_us - copy_us - filter_us - mipmap_us -
		notify_us - recv_us;
	if (other_us < 0)
		other_us = 0;

	/*
	 * What the GUI puts beside the memory note (SR_CONF_LINK_STATS).
	 * config_get() snapshots these under devc->mutex, so take the whole
	 * window under it too: the GUI never reads a mix of two windows.
	 */
	g_mutex_lock(&devc->mutex);
	devc->stat_rate = secs > 0.0 ? (uint64_t)((double)bytes / secs) : 0;
	devc->stat_need = (uint64_t)need;
	devc->stat_trigger_ms = trigger_us / 1000.0 * per_mb;
	devc->stat_feed_ms = feed_us / 1000.0 * per_mb;
	devc->stat_gap_ms = max_gap_us / 1000.0;
	g_mutex_unlock(&devc->mutex);

	sr_dbg("Stream: %" G_GUINT64_FORMAT " bytes in %.3f s = %.1f MB/s"
			" (need %.1f MB/s); per MB: query %.2f ms, read %.2f ms,"
			" trigger %.2f ms, feed %.2f ms [copy %.2f, filter %.2f,"
			" mipmap %.2f, notify %.2f, recv %.2f, other %.2f],"
			" idle %.2f ms; worst gap between reads %.2f ms",
			bytes, secs, secs > 0.0 ? (double)bytes / secs / 1e6 : 0.0,
			need / 1e6,
			query_us / 1000.0 * per_mb, read_us / 1000.0 * per_mb,
			trigger_us / 1000.0 * per_mb, feed_us / 1000.0 * per_mb,
			copy_us / 1000.0 * per_mb, filter_us / 1000.0 * per_mb,
			mipmap_us / 1000.0 * per_mb, notify_us / 1000.0 * per_mb,
			recv_us / 1000.0 * per_mb, other_us / 1000.0 * per_mb,
			idle_us / 1000.0 * per_mb, max_gap_us / 1000.0);
}

/*
 * One block of samples read from the device but not yet handed to the
 * session: read while the host was busy with the pre-trigger window, to
 * keep the device's own buffer from running full.
 */
struct deferred_block {
	uint8_t *data;
	size_t len;	/* bytes, a whole number of samples */
};

/*
 * Read whatever the device has waiting into the deferred queue, without
 * handing it to the session: the caller is in the middle of the pre-trigger
 * window, which has to go out before it. Returns the bytes read.
 */
static uint64_t drain_device_into_queue(struct dev_context *devc,
		unsigned long pipe_num, size_t unitsize, GQueue *deferred,
		uint64_t max_bytes)
{
	uint64_t drained = 0;

	/*
	 * Reads at most max_bytes per call. A device that is still streaming
	 * has a block ready again the moment one is taken, so "until the
	 * device has nothing" is no bound at all at the rates this matters
	 * for: the caller passes one flush slice, so what is read between
	 * two slices - and the time this thread keeps devc->mutex - stays of
	 * that order and the queue cannot grow without limit.
	 */
	while (drained < max_bytes) {
		unsigned long transfer_count = 0, total_data_len = 0;
		unsigned long length;
		uint8_t *block;
		struct deferred_block *entry;

		/* A stop request ends the draining where it stands. */
		if (acquisition_aborted(devc))
			break;

		if (!ch32h417_libusb_query_buf_upload_ex(devc->device_index, pipe_num,
				&transfer_count, &total_data_len) ||
				transfer_count == 0)
			break;

		block = g_try_malloc(devc->buffer_size);
		if (!block)
			break;

		length = devc->buffer_size;
		if (!ch32h417_libusb_read_endpoint(devc->device_index, pipe_num, block,
				&length) || length == 0) {
			g_free(block);
			break;
		}
		if (length > (unsigned long)devc->buffer_size)
			length = (unsigned long)devc->buffer_size;
		length -= length % unitsize;
		if (length == 0) {
			g_free(block);
			break;
		}

		if (devc->filter_active && devc->filter_output &&
				devc->mode == MODE_LOGIC_ANALYZER) {
			/*
			 * The same filter pass the read loop runs on every block:
			 * the session is handed filtered samples, and the filter's
			 * state has to move on over these samples as much as over
			 * the ones the loop reads itself.
			 */
			uint8_t *const filtered = g_try_malloc(devc->buffer_size);
			uint64_t written;

			if (!filtered) {
				g_free(block);
				break;
			}
			written = sr_logic_filter_transform(&devc->filter, block,
				filtered, length / unitsize, (unsigned int)unitsize);
			g_free(block);
			if (written == 0) {
				g_free(filtered);
				continue;
			}
			block = filtered;
			length = (unsigned long)(written * unitsize);
		}

		entry = g_new(struct deferred_block, 1);
		entry->data = block;
		entry->len = (size_t)length;
		g_queue_push_tail(deferred, entry);
		drained += length;
	}

	return drained;
}

static void deferred_queue_free(GQueue *deferred)
{
	struct deferred_block *entry;

	while ((entry = g_queue_pop_head(deferred)) != NULL) {
		g_free(entry->data);
		g_free(entry);
	}
}

/* Data read thread */
static gpointer data_read_thread(gpointer arg)
{
	struct sr_dev_inst *sdi = arg;
	struct dev_context *devc = sdi->priv;
	unsigned long pipe_num;
	unsigned long transfer_count, total_data_len;
	unsigned long length;
	uint8_t *buffer;
	uint8_t *work;
	uint8_t *filter_buf = NULL;
	uint64_t written;
	size_t unitsize;
	unsigned int num_samples;
	int trigger_offset, cur_sample_count, processed_samples;
	uint64_t pre_trigger_samples = 0;
	int64_t no_data_timeout_ms = 500; /* 500 ms without data counts as a timeout */
	int link_dead = FALSE;
	/* The query alone is refreshed by a board that is gone; the reads are
	 * what tell whether anything really came. */
	int64_t last_read_time = g_get_monotonic_time();
	/*
	 * Samples read from the device while the pre-trigger window was being
	 * handed over after a trigger; passed on right after the window.
	 */
	GQueue deferred = G_QUEUE_INIT;

	pipe_num = (devc->mode == MODE_LOGIC_ANALYZER) ? PIPE_LOGIC_DATA : PIPE_ADC_DATA;

	if (devc->mode == MODE_LOGIC_ANALYZER)
		unitsize = (devc->sample_width == SAMPLE_WIDTH_16BIT) ? 2 : 1;
	else
		unitsize = (devc->adc_width == ADC_WIDTH_10BIT) ? 2 : 1;

	buffer = g_try_malloc(devc->buffer_size);
	if (!buffer) {
		/*
		 * Stop the acquisition the same way a link problem does instead of
		 * just returning: acq_aborted is still FALSE at this point, so the
		 * timer callback would keep the capture running and the GUI would
		 * wait forever for data that is never going to come.
		 */
		sr_err("Failed to allocate read buffer");
		send_stop_command_once(sdi);
		acquisition_set_aborted(devc, TRUE);
		sr_dbg("data_read_thread EXIT (no buffer)");
		deferred_queue_free(&deferred);
		return NULL;
	}

	sr_dbg("Data read thread started, pipe=%lu, buffer_size=%zu",
		   pipe_num, devc->buffer_size);
	
	/*
	 * The wait between polls is g_usleep(1000), and on Windows that is
	 * Sleep(1): at the default timer resolution it returns at the next
	 * 15.6 ms tick. Measured at 200 MHz with 16 channels the loop is
	 * faster than the link and always ends up waiting, so reads arrive in
	 * bursts of four or five about a millisecond apart with sleeps of 7
	 * to 14 ms in between - and during each of those the device keeps
	 * streaming several MiB that nobody is taking. Raising the timer
	 * resolution to 1 ms for the lifetime of this thread makes the sleep
	 * really about a millisecond, so the loop keeps polling at the pace
	 * the data arrives and the device's own buffer stays close to empty.
	 * The setting is per process (Windows 10 2004 and later) and is undone
	 * on every exit below.
	 */
	read_thread_timer_begin();

	int64_t last_query_time = g_get_monotonic_time();
	int64_t current_time = last_query_time;

	/*
	 * Where the time goes: a debug line once a second with the delivered
	 * rate and the time each phase of the loop took, per MB. See
	 * log_stream_stats().
	 */
	int64_t stat_start = last_query_time;
	int64_t start_time = last_query_time;
	uint64_t stat_bytes = 0, total_bytes = 0;
	int64_t stat_query_us = 0, stat_read_us = 0, stat_trigger_us = 0;
	int64_t stat_feed_us = 0, stat_idle_us = 0;
	/*
	 * The longest silence between two reads in the window. A host that
	 * is too slow shows up as a low delivered rate, a host that is busy
	 * elsewhere shows up here: an average over a second hides a 17 ms
	 * pause that the device-side buffer cannot survive, the worst gap
	 * does not.
	 */
	int64_t stat_max_gap_us = 0, stat_read_done = 0;
	int64_t mark_us;
	gboolean query_ok, read_ok;

	while (!acquisition_aborted(devc)) {
		processed_samples = 0;
		current_time = g_get_monotonic_time();

		if (current_time - stat_start >= G_USEC_PER_SEC) {
			log_stream_stats(devc, unitsize, current_time - stat_start,
					stat_bytes, stat_query_us, stat_read_us, stat_trigger_us,
					stat_feed_us, stat_idle_us, stat_max_gap_us);
			stat_start = current_time;
			stat_bytes = 0;
			stat_query_us = stat_read_us = stat_trigger_us = 0;
			stat_feed_us = stat_idle_us = 0;
			stat_max_gap_us = 0;
		}

		/* Poll for buffered data */
		mark_us = g_get_monotonic_time();
		query_ok = ch32h417_libusb_query_buf_upload_ex(devc->device_index, pipe_num,
									   &transfer_count, &total_data_len);
		stat_query_us += g_get_monotonic_time() - mark_us;
		if (!query_ok) {
			/*
			 * A board that was pulled fails every call, which used to spin
			 * here for good: it counts as no data like any other silence.
			 */
			if ((current_time - last_query_time) / 1000 >= no_data_timeout_ms) {
				link_dead = TRUE;
				break;
			}
			/* Query failed, wait briefly and retry */
			sr_warn("Failed to query buffer upload, retrying in 1ms");
			mark_us = g_get_monotonic_time();
			g_usleep(1000);
			stat_idle_us += g_get_monotonic_time() - mark_us;
			continue;
		}

		if (transfer_count == 0) {
			/*
			 * Nothing arrived although the capture was not due to end. A link
			 * that cannot sustain the rate looks like this, and so does a
			 * board that was pulled.
			 */
			const int64_t no_data_time_ms =
				(current_time - last_query_time) / 1000;
			if (no_data_time_ms >= no_data_timeout_ms) {
				link_dead = TRUE;
				break;
			}
			mark_us = g_get_monotonic_time();
			g_usleep(1000);
			stat_idle_us += g_get_monotonic_time() - mark_us;
			continue;
		}

		/* Data received, reset the idle timer */
		last_query_time = current_time;

		/* Read the data */
		length = devc->buffer_size;
		mark_us = g_get_monotonic_time();
		read_ok = ch32h417_libusb_read_endpoint(devc->device_index, pipe_num, buffer, &length);
		stat_read_us += g_get_monotonic_time() - mark_us;
		if (!read_ok) {
			/*
			 * A pulled board keeps answering the query with a stale count and
			 * then fails every read; that is why this path needs the timeout.
			 */
			if ((current_time - last_read_time) / 1000 >= no_data_timeout_ms) {
				link_dead = TRUE;
				break;
			}
			sr_warn("Failed to read data from pipe %lu", pipe_num);
			mark_us = g_get_monotonic_time();
			g_usleep(1000);
			stat_idle_us += g_get_monotonic_time() - mark_us;
			continue;
		}

		if (length == 0) {
			mark_us = g_get_monotonic_time();
			g_usleep(1000);
			stat_idle_us += g_get_monotonic_time() - mark_us;
			continue;
		}

		last_read_time = current_time;

		/*
		 * The per-read line is kept for chasing the pacing (log level
		 * SPEW); the once-a-second "Stream:" line is what the normal
		 * debug level shows.
		 */
		sr_spew("Read %lu bytes from pipe %lu", length, pipe_num);

		/*
		 * The read reports how much arrived, and nothing guarantees it fits
		 * the buffer that was handed over. The length also becomes the
		 * number of samples passed on, so it has to stay inside what was
		 * allocated. The CH375 backend clamps the same way; without it the
		 * two drivers differ in what a short report does.
		 */
		if (length > (unsigned long)devc->buffer_size) {
			sr_warn("Read %lu bytes, more than the %lu byte buffer",
				length, (unsigned long)devc->buffer_size);
			length = (unsigned long)devc->buffer_size;
		}

		/*
		 * A sample is unitsize bytes. A trailing partial sample cannot be
		 * used, and keeping it would shift every sample after it by a byte.
		 */
		length -= length % unitsize;

		cur_sample_count = length / unitsize;

		stat_bytes += length;
		total_bytes += length;

		mark_us = g_get_monotonic_time();
		if (stat_read_done != 0 && mark_us - stat_read_done > stat_max_gap_us)
			stat_max_gap_us = mark_us - stat_read_done;
		stat_read_done = mark_us;

		/*
		 * When filtered samples are what the session asked for, the whole
		 * capture runs in the filtered domain: the trigger comparison, the
		 * pre-trigger window and the samples sent out all see the same
		 * stream, so no position has to be translated between domains.
		 * The filter hands out a sample only once the width after it has
		 * arrived, so the stream starts `lag` samples in and ends `lag`
		 * samples short; both ends are a single width, not a per-packet
		 * loss.
		 */
		work = buffer;
		if (devc->filter_active && devc->filter_output &&
				devc->mode == MODE_LOGIC_ANALYZER) {
			if (!filter_buf) {
				filter_buf = g_try_malloc(devc->buffer_size);
				if (!filter_buf) {
					/*
					 * Nobody is going to consume the data any more, so the
					 * capture has to end here rather than wait for a stop
					 * that would never come.
					 */
					sr_err("Failed to allocate filter buffer");
					acquisition_set_aborted(devc, TRUE);
					break;
				}
			}
			mark_us = g_get_monotonic_time();
			written = sr_logic_filter_transform(&devc->filter, buffer,
				filter_buf, cur_sample_count, (unsigned int)unitsize);
			/*
			 * Counted with the trigger: the trigger is judged on this
			 * filtered stream, and this is the same filter the other
			 * mode runs inside soft_trigger_logic_check().
			 */
			stat_trigger_us += g_get_monotonic_time() - mark_us;
			work = filter_buf;
			cur_sample_count = (int)written;
			length = (unsigned long)(written * unitsize);
		}

		/* Trigger handling */
	check_trigger:
		g_mutex_lock(&devc->mutex);

		if (devc->trigger_fired) {
			if (!devc->limit_samples || devc->sent_samples < devc->limit_samples) {
				/* A capture without a trigger never announces its
				 * frame, and a frame end with no begin before it
				 * leaves the stream unbalanced. */
				if (!devc->frame_open) {
					std_session_send_df_frame_begin(sdi);
					devc->frame_open = TRUE;
				}

				/* Send the incoming transfer to the session bus. */
				num_samples = cur_sample_count - processed_samples;
				if (devc->limit_samples && devc->sent_samples + num_samples > devc->limit_samples)
					num_samples = devc->limit_samples - devc->sent_samples;

				mark_us = g_get_monotonic_time();
				devc->send_data_proc(sdi, work + processed_samples * unitsize,
					num_samples * unitsize, unitsize);
				stat_feed_us += g_get_monotonic_time() - mark_us;
				devc->sent_samples += num_samples;
				processed_samples += num_samples;
			}
		} else {
			mark_us = g_get_monotonic_time();
			trigger_offset = soft_trigger_logic_check(devc->stl,
				work + processed_samples * unitsize,
				length - processed_samples * unitsize,
				&pre_trigger_samples);
			stat_trigger_us += g_get_monotonic_time() - mark_us;
			if (trigger_offset > -1) {
				/*
				 * Hand the pre-trigger window over in slices, and poll the
				 * device between them.
				 *
				 * Handing the whole window over in one go kept this thread
				 * from reading for as long as the host took to store it -
				 * 0.7 s and more with a display filter on. The device
				 * buffers 16 blocks only (two UHSIF lines, 8 x 16 KiB =
				 * 256 KiB: 1.3 ms at 200 MB/s, 0.66 ms at 400 MB/s) and
				 * stops sampling without a word once they are full,
				 * which lost the rest of the capture. What is read in
				 * between is kept and passed on right after the window.
				 */
				const gsize flush_slice = (gsize)8 * 1024 * 1024;
				guint64 flushed_samples = 0, drained_bytes, drained_total = 0;
				guint64 fed_since_drain = 0;
				struct deferred_block *entry;

				while (soft_trigger_logic_pre_trigger_pending(devc->stl) > 0) {
					soft_trigger_logic_send_pre_trigger(devc->stl,
						flush_slice, &flushed_samples);
					if (acquisition_aborted(devc))
						break;
					drained_bytes = drain_device_into_queue(devc,
						pipe_num, unitsize, &deferred, (uint64_t)flush_slice);
					stat_bytes += drained_bytes;
					total_bytes += drained_bytes;
					drained_total += drained_bytes;
				}
				pre_trigger_samples = flushed_samples;

				/*
				 * The reads above were reads too: let the worst-gap figure
				 * measure from here on.
				 */
				stat_read_done = g_get_monotonic_time();
				sr_dbg("trigger flush: %llu samples in slices, "
					"%llu bytes read from the device in between",
					(unsigned long long)flushed_samples,
					(unsigned long long)drained_total);

				/*
				 * Stopped by the host while the window was going out: the rest
				 * of this block and what was read in between are dropped, and
				 * the read loop ends on its next look at the abort flag. The
				 * mutex is held here, so it is let go.
				 */
				if (acquisition_aborted(devc)) {
					deferred_queue_free(&deferred);
					g_mutex_unlock(&devc->mutex);
					break;
				}

				/* The trigger packet goes out after the window. */
				std_session_send_df_trigger(sdi);

				/*
				 * The flush took a while and nothing was read during it:
				 * the no-data clock starts again from now.
				 */
				last_query_time = g_get_monotonic_time();
				last_read_time = last_query_time;

				std_session_send_df_frame_begin(sdi);
				devc->frame_open = TRUE;
				devc->sent_samples += pre_trigger_samples;
				num_samples = cur_sample_count - processed_samples - trigger_offset;
				if (devc->limit_samples &&
						devc->sent_samples + num_samples > devc->limit_samples)
					num_samples = devc->limit_samples - devc->sent_samples;

				mark_us = g_get_monotonic_time();
				devc->send_data_proc(sdi, work
						+ processed_samples * unitsize
						+ trigger_offset * unitsize,
						num_samples * unitsize, unitsize);
				stat_feed_us += g_get_monotonic_time() - mark_us;
				devc->sent_samples += num_samples;
				processed_samples += trigger_offset + num_samples;

				sr_dbg("trigger hit: cur_sample_count %d, trigger_offset %d, "
					"pre_trigger_samples %llu, sent_samples %llu, "
					"limit_samples %llu, num_samples %u",
					cur_sample_count, trigger_offset,
					(unsigned long long)pre_trigger_samples,
					(unsigned long long)devc->sent_samples,
					(unsigned long long)devc->limit_samples, num_samples);

				/*
				 * What was read while the window went out is older than
				 * anything read next: pass it on now, as far as the sample
				 * limit allows. A stop request ends it where it stands;
				 * what is still queued is freed below.
				 */
				while (!acquisition_aborted(devc) &&
					(entry = g_queue_pop_head(&deferred)) != NULL) {
					uint64_t n = entry->len / unitsize;

					if (devc->limit_samples) {
						const uint64_t left =
							devc->sent_samples < devc->limit_samples
							? devc->limit_samples - devc->sent_samples : 0;
						if (n > left)
							n = left;
					}
					if (n == 0) {
						/* The sample limit is reached. */
						g_free(entry->data);
						g_free(entry);
						break;
					}
					devc->send_data_proc(sdi, entry->data,
						(size_t)n * unitsize, unitsize);
					devc->sent_samples += n;
					fed_since_drain += entry->len;
					g_free(entry->data);
					g_free(entry);

					/*
					 * Reading went on while the window was handed over,
					 * and it has to go on while this backlog goes out
					 * too: fill the queue up again every slice's worth.
					 */
					if (fed_since_drain >= flush_slice) {
						fed_since_drain = 0;
						drained_bytes = drain_device_into_queue(devc,
							pipe_num, unitsize, &deferred, (uint64_t)flush_slice);
						stat_bytes += drained_bytes;
						total_bytes += drained_bytes;
					}
				}
				deferred_queue_free(&deferred);

				/*
				 * Handing the backlog over is not reading either, and it can
				 * take a while: the no-data clock starts again only now. Left
				 * where it was set, after the window, a long backlog made the
				 * next empty query look like a link that had gone silent.
				 */
				last_query_time = g_get_monotonic_time();
				last_read_time = last_query_time;

				devc->trigger_fired = TRUE;
			}
		}
		g_mutex_unlock(&devc->mutex);

		/* Enforce the sample limit */
		const int frame_ended = devc->limit_samples && (devc->sent_samples >= devc->limit_samples);
		const int final_frame = devc->limit_frames && (devc->num_frames >= (devc->limit_frames - 1));

		if (frame_ended) {
			devc->num_frames++;
			devc->sent_samples = 0;
			devc->trigger_fired = FALSE;
			std_session_send_df_frame_end(sdi);
			devc->frame_open = FALSE;

			/* There may be another trigger in the remaining data, go back and check for it */
			if (processed_samples < cur_sample_count) {
				/* Start the next frame from a clean trigger state. */
				if (devc->stl)
					soft_trigger_logic_reset(devc->stl);
				else {
					std_session_send_df_frame_begin(sdi);
					devc->frame_open = TRUE;
					devc->trigger_fired = TRUE;
				}
				if (!final_frame)
					goto check_trigger;
			}
		}
		if (frame_ended && final_frame) {
			send_stop_command_once(sdi);

			acquisition_set_aborted(devc, TRUE);
			g_free(buffer);
			g_free(filter_buf);
			read_thread_timer_end();
			sr_dbg("data_read_thread EXIT (frame limit)");
			deferred_queue_free(&deferred);
			return NULL;
		}

	}

	/*
	 * The board stopped answering. Reported as a link stop so the GUI ends the
	 * capture and asks about the page, instead of showing data that is only
	 * there because nothing else came.
	 */
	if (link_dead) {
		/*
		 * A board that fell silent because its key was pressed is not a link
		 * problem, and saying it is would send the user off to change the
		 * sample rate for nothing.  Anything else - a rate the link cannot
		 * carry, a board that was pulled - still is one, and asking the device
		 * is what tells the two apart.
		 */
		if (ch32h417_libusb_key_seq_changed(sdi))
			devc->link_stop_reason = LINK_STOP_NONE;
		else
			devc->link_stop_reason = LINK_STOP_NO_DATA;

		send_stop_command_once(sdi);
		{
			const double secs = (g_get_monotonic_time() - start_time) / 1e6;
			const double need = (double)devc->cur_samplerate * (double)unitsize;

			sr_info("No data for %" PRId64 " ms, %s (delivered %" G_GUINT64_FORMAT
					" bytes in %.2f s = %.1f MB/s, need %.1f MB/s)",
					no_data_timeout_ms,
					devc->link_stop_reason == LINK_STOP_NONE ?
						"stopped by the key" : "device may have stopped",
					total_bytes, secs,
					secs > 0.0 ? (double)total_bytes / secs / 1e6 : 0.0,
					need / 1e6);
			/* What the GUI shows beside the configured rate. */
			g_mutex_lock(&devc->mutex);
			devc->link_rate = secs > 0.0 ?
				(uint64_t)((double)total_bytes / secs) : 0;
			devc->stat_rate = devc->link_rate;
			devc->stat_need = (uint64_t)need;
			g_mutex_unlock(&devc->mutex);
		}
		g_free(buffer);
		g_free(filter_buf);
		/* Flag the thread as exiting; the timer callback handles the stop */
		acquisition_set_aborted(devc, TRUE);
		read_thread_timer_end();
		sr_dbg("data_read_thread EXIT (dead link)");
		deferred_queue_free(&deferred);
		return NULL;
	}

	g_free(buffer);
	g_free(filter_buf);
	sr_dbg("Data read thread exiting");

	deferred_queue_free(&deferred);
	read_thread_timer_end();
	return NULL;
}

/* Finish acquisition */
/*
 * Take the sample ring down. It has to go with any start that failed after it
 * was put up as well as with the end of an acquisition: with nothing to carry,
 * every transfer times out and is sent again, and the commands that follow
 * wait behind that until the device is told to start once more.
 */
static void stop_upload_ring(struct dev_context *devc, unsigned long pipe_num)
{
	if (!ch32h417_libusb_set_buf_upload_ex(devc->device_index, 0, pipe_num, 0))
		sr_warn("Failed to stop upload buffer pipe %lu for device at index %d",
			pipe_num, devc->device_index);
}

static void finish_acquisition(struct sr_dev_inst *sdi)
{
	struct dev_context *devc;

	devc = sdi->priv;

	/* Send the stop command and the end packet */
	send_stop_command_once(sdi);

	/* Remove the timer callback. It only exists when the acquisition was
	 * started successfully, and so does the DF header sent below. */
	if (devc->acq_started)
		sr_session_source_remove(sdi->session, -1);

	/* Stop the read thread */
	acquisition_set_aborted(devc, TRUE);

	/* Wait for the thread to finish */
	if (devc->read_thread) {
		g_thread_join(devc->read_thread);
		devc->read_thread = NULL;
	}
	
	if (devc->acq_started) {
		std_session_send_df_end(sdi);
		devc->acq_started = FALSE;
	}

	/*
	 * The samples have stopped, so the ring goes with them. Left in flight
	 * it would have every transfer time out half a second later and be sent
	 * again, and that churn is what a command sent in between waits for.
	 */
	stop_upload_ring(devc,
		(devc->mode == MODE_LOGIC_ANALYZER) ? PIPE_LOGIC_DATA : PIPE_ADC_DATA);

	sr_dbg("devc->read_thread EXIT");

	if (devc->stl)
	{
		soft_trigger_logic_free(devc->stl);
		devc->stl = NULL;
	}

	sr_dbg("finish_acquisition function done");
}

/*
 * Stop the data read thread and wait for it to be gone. Used on teardown:
 * the thread uses both the device context and the device instance, so
 * neither may be freed while it is still running. Safe when there is no
 * thread, and safe after finish_acquisition(), which clears the pointer.
 */
SR_PRIV void ch32h417_libusb_join_read_thread(struct sr_dev_inst *sdi)
{
	struct dev_context *devc;

	if (!sdi)
		return;

	devc = sdi->priv;
	if (!devc || !devc->read_thread)
		return;

	acquisition_set_aborted(devc, TRUE);
	g_thread_join(devc->read_thread);
	devc->read_thread = NULL;
}

static void ch32h417_libusb_flush_cmd_endpoint(struct dev_context *devc)
{
	uint8_t buffer[PACKET_SIZE_IN];
	unsigned long io_length;
	const unsigned long index = (unsigned long)devc->device_index;

	/*
	 * The command channel is held for the whole drain: what is read here is
	 * the answer to a command sent earlier, and reading it is what keeps the
	 * next command from taking it for its own.
	 */
	g_rec_mutex_lock(&devc->cmd_mutex);

	/* Reply reads get CMD_FLUSH_TIMEOUT_MS rather than a single millisecond:
	 * the answer being drained may still be on its way. */
	if (!ch32h417_libusb_set_timeout_ex(index, CMD_FLUSH_TIMEOUT_MS, CMD_FLUSH_TIMEOUT_MS, CMD_FLUSH_TIMEOUT_MS, CMD_FLUSH_TIMEOUT_MS)) {
		sr_warn("Failed to set timeout ex for device at index %lu", index);
	}
	g_usleep(1000);

	uint8_t retry_count = 0;
	while(1)
	{
		io_length = PACKET_SIZE_IN;
		if(!ch32h417_libusb_read_endpoint(index, PIPE_CMD, buffer, &io_length))
			break;
		else{
			if(io_length == 0)
				break;
			sr_warn("Device has data not read, ignore it. Data: %02x", buffer[0]);
		}
		retry_count++;
		if(retry_count > 10)
		{
			sr_err("Timeout while flushing command endpoint for device at index %lu", index);
			break;
		}
		g_usleep(1000);
	}

	/* Restore the timeout */
	if (!ch32h417_libusb_set_timeout_ex(index, USB_TIMEOUT, USB_TIMEOUT, USB_TIMEOUT, USB_TIMEOUT)) {
		sr_warn("Failed to set timeout ex for device at index %lu", index);
	}

	g_usleep(1000);

	g_rec_mutex_unlock(&devc->cmd_mutex);
}

/*
 * Start acquisition
 */
SR_PRIV int ch32h417_libusb_acquisition_start(const struct sr_dev_inst *sdi)
{
	struct dev_context *devc;
	struct sr_trigger *trigger;
	unsigned long pipe_num;
	int ret;

	devc = sdi->priv;
	devc->sent_samples = 0;
	acquisition_set_aborted(devc, FALSE);
	devc->link_stop_reason = LINK_STOP_NONE;
	devc->link_rate = 0;
	/* The statistics of the capture before are no part of this one. */
	devc->stat_rate = 0;
	devc->stat_need = 0;
	devc->stat_trigger_ms = 0.0;
	devc->stat_feed_ms = 0.0;
	devc->stat_gap_ms = 0.0;
	devc->num_frames = 0;
	devc->frame_open = FALSE;
	devc->acq_started = FALSE;

	/* Flush endpoint 0 */
	sr_info("Flushing cmd endpoint...");
	ch32h417_libusb_flush_cmd_endpoint(devc);

	/* Enable buffered upload */
	if (!ch32h417_libusb_set_buf_upload_ex(devc->device_index, 0, PIPE_LOGIC_DATA, devc->buffer_size)) {
		sr_warn("Failed to set upload buffer pipe %d for device at index %d", PIPE_LOGIC_DATA, devc->device_index);
	}
	if (!ch32h417_libusb_set_buf_upload_ex(devc->device_index, 0, PIPE_ADC_DATA, devc->buffer_size)) {
		sr_warn("Failed to set upload buffer pipe %d for device at index %d", PIPE_ADC_DATA, devc->device_index);
	}

	/*
	 * The ring is put back up at the end of the setup below, just before the
	 * device is told to start: while it is in flight on an idle device every
	 * transfer waits out the timeout and is sent again, and the commands in
	 * between would queue behind that.
	 */

	/* Configure the channels */
	if (devc->mode == MODE_LOGIC_ANALYZER)
	{
		pipe_num = PIPE_LOGIC_DATA;
		/* Send a stop command first to make sure the device is idle */
		ret = ch32h417_libusb_stop_logic(sdi);
		if (ret != SR_OK)
		{
			sr_warn("Pre-stop logic command failed, continuing anyway...");
		}

		/* Set the logic analyzer parameters */
		ret = ch32h417_libusb_set_logic_params(sdi);
		if (ret != SR_OK)
		{
			sr_err("Failed to set logic params.");
			return ret;
		}

		/* Verification test command */
		// {
		// 	uint8_t width, div, level;
		// 	int test_failed = 0;

		// 	/* Test A4: get the logic analyzer parameters */
		// 	ret = ch32h417_libusb_get_logic_params(sdi, &width, &div);
		// 	if (ret == SR_OK) {
		// 		sr_info("Verify A4: width=0x%02x, div=%d (expect width=0x%02x)",
		// 			width, div, devc->sample_width);
		// 		if (width != devc->sample_width) {
		// 			sr_warn("A4 verification: width mismatch!");
		// 			test_failed = 1;
		// 		}
		// 	} else {
		// 		sr_err("A4 command failed!");
		// 		test_failed = 1;
		// 	}
		// }

		/* The samples are about to flow: this is where the ring goes up. */
		if (!ch32h417_libusb_set_buf_upload_ex(devc->device_index, 1, pipe_num, devc->buffer_size)) {
			sr_warn("Failed to set upload buffer pipe %lu for device at index %d", pipe_num, devc->device_index);
		}

		/* Start logic acquisition */
		ret = ch32h417_libusb_start_logic(sdi);
		if (ret != SR_OK)
		{
			sr_err("Failed to start logic acquisition.");
			stop_upload_ring(devc, pipe_num);
			return ret;
		}
	}
	else
	{
		pipe_num = PIPE_ADC_DATA;

		sr_dbg("ADC mode: initializing enabled_analog_channels");
		sr_dbg("  sdi->channels = %p", sdi->channels);

		if (devc->enabled_analog_channels)
			g_slist_free(devc->enabled_analog_channels);
		devc->enabled_analog_channels = NULL;

		int analog_count = 0;
		for (GSList *l = sdi->channels; l; l = l->next) {
			struct sr_channel *ch = l->data;
			sr_dbg("  channel %p: type=%d, enabled=%d", ch, ch->type, ch->enabled);
			if (ch->type == SR_CHANNEL_ANALOG && ch->enabled) {
				devc->enabled_analog_channels = g_slist_append(
					devc->enabled_analog_channels, ch);
				analog_count++;
			}
		}
		sr_dbg("  enabled_analog_channels count = %d", analog_count);

		ret = ch32h417_libusb_stop_adc(sdi);
		if (ret != SR_OK)
		{
			sr_warn("Pre-stop ADC command failed, continuing anyway...");
		}

		ret = ch32h417_libusb_set_adc_params(sdi);
		if (ret != SR_OK)
		{
			sr_err("Failed to set ADC params.");
			return ret;
		}

		ret = ch32h417_libusb_set_adc_channel(sdi);
		if (ret != SR_OK)
		{
			sr_err("Failed to set ADC channel.");
			return ret;
		}

		/* The samples are about to flow: this is where the ring goes up. */
		if (!ch32h417_libusb_set_buf_upload_ex(devc->device_index, 1, pipe_num, devc->buffer_size)) {
			sr_warn("Failed to set upload buffer pipe %lu for device at index %d", pipe_num, devc->device_index);
		}

		/* Start ADC acquisition */
		ret = ch32h417_libusb_start_adc(sdi);
		if (ret != SR_OK)
		{
			sr_err("Failed to start ADC acquisition.");
			stop_upload_ring(devc, pipe_num);
			return ret;
		}
	}

	/*
	 * The output filter carries state from one transfer to the next, so a
	 * new capture has to start from its own first sample instead of
	 * inheriting the level the previous one ended on.
	 */
	if (devc->filter_active && devc->filter_output &&
			devc->mode == MODE_LOGIC_ANALYZER) {
		size_t us = (devc->sample_width == SAMPLE_WIDTH_16BIT) ? 2 : 1;

		sr_logic_filter_reset(&devc->filter, devc->filter_width,
			(unsigned int)devc->num_channels, (unsigned int)us);
	}

	/* Configure the trigger */
	if ((trigger = sr_session_trigger_get(sdi->session)))
	{
		uint64_t pre_trigger_samples = 0;
		size_t unitsize;

		if (devc->limit_samples > 0)
			pre_trigger_samples = ((uint64_t)devc->capture_ratio
				* devc->limit_samples) / 100;

		/*
		 * The width of a sample on the wire follows the channel count that
		 * was handed to the board, not the number of channels the device
		 * has: in eight channel mode it is one byte. Passing it in keeps
		 * the trigger from scanning the stream at the wrong stride, which
		 * halves the trigger offset and reports a pre-trigger depth that is
		 * only half of what was really captured.
		 */
		unitsize = (devc->mode == MODE_LOGIC_ANALYZER) ?
			((devc->sample_width == SAMPLE_WIDTH_16BIT) ? 2 : 1) :
			((devc->adc_width == ADC_WIDTH_10BIT) ? 2 : 1);

		/*
		 * Matching starts with the first sample: a trigger that comes before
		 * the pre-trigger window is full is still honoured. The window then
		 * holds what has been collected up to the mark - less than asked
		 * for, which is all a trigger that early can have - and the capture
		 * goes on to the sample limit from there.
		 */
		devc->stl = soft_trigger_logic_new(sdi, trigger, pre_trigger_samples,
			(int)unitsize, FALSE);
		if (!devc->stl)
		{
			stop_upload_ring(devc, pipe_num);
			return SR_ERR_MALLOC;
		}
		/* The read loop hands the window over itself, in slices. */
		soft_trigger_logic_set_deferred_send(devc->stl, TRUE);
		/*
		 * The trigger has to judge the filtered signal, but the samples
		 * it hands to the session stay raw: when filter_output asks for
		 * filtered data the buffer is rewritten below, and letting the
		 * trigger filter an already filtered stream would only cost time.
		 */
		if (devc->filter_active && !devc->filter_output)
			soft_trigger_logic_set_filter(devc->stl, devc->filter_width,
				(uint16_t)devc->num_channels);
		devc->trigger_fired = FALSE;
	}
	else
	{
		devc->trigger_fired = TRUE;
	}

	if (devc->mode == MODE_LOGIC_ANALYZER)
	{
		devc->send_data_proc = la_send_data_proc;
	}
	else
	{
		devc->send_data_proc = adc_send_data_proc;
	}

	acquisition_set_aborted(devc, TRUE);

	if (devc->read_thread) {
		g_thread_join(devc->read_thread);
		devc->read_thread = NULL;
	}

	acquisition_set_aborted(devc, FALSE);

	/* A new acquisition may send the stop command again */
	g_mutex_lock(&devc->mutex);
	devc->stop_sent = FALSE;
	g_mutex_unlock(&devc->mutex);

	if (!ch32h417_libusb_clear_buf_upload(devc->device_index, pipe_num)) {
		sr_warn("Failed to clear upload buffer pipe %lu for device at index %d", pipe_num, devc->device_index);
	}

	devc->read_thread = g_thread_new("ch32h417-read", data_read_thread, (void *)sdi);
	if (!devc->read_thread) {
		sr_err("Failed to create read thread");
		if (!ch32h417_libusb_clear_buf_upload(devc->device_index, pipe_num)) {
			sr_warn("Failed to clear upload buffer pipe %lu for device at index %d", pipe_num, devc->device_index);
		}
		/*
		 * Give back what was set up for the acquisition and mark it as
		 * over: there is no thread to read anything, and leaving the flag
		 * alone would keep the timer callback waiting for one.
		 */
		acquisition_set_aborted(devc, TRUE);
		if (devc->stl) {
			soft_trigger_logic_free(devc->stl);
			devc->stl = NULL;
		}
		send_stop_command_once(sdi);
		return SR_ERR;
	}

	std_session_send_df_header(sdi);
	devc->acq_started = TRUE;

	/* Add a timer callback that watches the acquisition state and stops it on the main thread */
	sr_session_source_add(sdi->session, -1, 0, 5,
		acquisition_check_cb, (void *)sdi);

	return SR_OK;
}

/*
 * Stop acquisition
 */
SR_PRIV int ch32h417_libusb_acquisition_stop(const struct sr_dev_inst *sdi)
{
	finish_acquisition((struct sr_dev_inst *)sdi);
	return SR_OK;
}
