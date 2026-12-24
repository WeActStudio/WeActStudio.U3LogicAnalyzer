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

#ifndef LIBSIGROK_HARDWARE_WCH_CH32H417_PROTOCOL_H
#define LIBSIGROK_HARDWARE_WCH_CH32H417_PROTOCOL_H

#include <glib.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"
#include "libusb_wrapper.h"

#define LOG_PREFIX "wch-ch32h417-libusb"

#define USB_VENDOR_ID       0x1a86
#define USB_PRODUCT_ID      0x5537

/* USB configuration */
#define USB_INTERFACE       0
#define USB_CONFIGURATION   1
#define USB_TIMEOUT         500
/*
 * How long a key poll may wait.  The poll runs on the thread that draws the
 * window, so waiting the acquisition timeout there freezes the window for
 * half a second every interval whenever the board is slow to answer.  A board
 * that is listening answers in a millisecond; one that is not can be skipped.
 */
#define KEY_POLL_TIMEOUT_MS  20

/*
 * Timeout of the reads that drain the command endpoint before a capture
 * is set up. An answer that timed out earlier may still be on its way at
 * that point, and a single millisecond does not catch it on every host.
 */
#define CMD_FLUSH_TIMEOUT_MS 10

#define PIPE_CMD            1       /* Command */
#define PIPE_LOGIC_DATA     2       /* Logic analyzer data */
#define PIPE_ADC_DATA       3       /* ADC data */

#define PACKET_SIZE_OUT         64      /* Host-to-device command packet, fixed 64 bytes */
#define PACKET_SIZE_IN          32      /* Device-to-host command packet, fixed 32 bytes */

/* Transfer parameters */
#define NUM_SIMUL_TRANSFERS     64
#define MAX_EMPTY_TRANSFERS     (NUM_SIMUL_TRANSFERS * 2)

/* Buffered upload transfer size (1 MB) */
#define BUFFER_UPLOAD_SIZE      (1024 * 1024)

/*
 * The read buffer has to hold at least one whole stream chunk: the stream
 * ring hands out complete payloads only, so a smaller buffer would make it
 * wait for one that will never fit and the acquisition would stall.
 */
G_STATIC_ASSERT(BUFFER_UPLOAD_SIZE >= LIBUSB_STREAM_RING_CHUNK);

/* Logic analyzer commands */
#define CMD_SET_LOGIC_PARAMS    0xA0
#define CMD_SET_LED_BRIGHT      0xAF
#define CMD_SET_LOGIC_LEVEL     0xA1
#define CMD_START_LOGIC         0xA2
#define CMD_STOP_LOGIC          0xA3
#define CMD_GET_LOGIC_PARAMS    0xA4
#define CMD_GET_LOGIC_LEVEL     0xA5

/* ADC commands */
#define CMD_SET_ADC_PARAMS      0xA6
#define CMD_SET_ADC_CHANNEL     0xA7
#define CMD_START_ADC           0xA8
#define CMD_STOP_ADC            0xA9
#define CMD_GET_ADC_PARAMS      0xAA
#define CMD_GET_ADC_CHANNEL     0xAB

/* Miscellaneous commands */
#define CMD_GET_VERSION         0xAC
#define CMD_ENTER_IAP           0xAE

/* Response commands */
#define RESP_SET_LOGIC_PARAMS   0xB0
#define RESP_SET_LOGIC_LEVEL    0xB1
#define RESP_GET_LOGIC_PARAMS   0xB4
#define RESP_GET_LOGIC_LEVEL    0xB5
#define RESP_SET_ADC_PARAMS     0xB6
#define RESP_SET_ADC_CHANNEL    0xB7
#define RESP_GET_ADC_PARAMS     0xBA
#define RESP_GET_ADC_CHANNEL    0xBB
#define RESP_SET_LED_BRIGHT     0xBF
#define RESP_GET_VERSION        0xBC

/* Sample width */
#define SAMPLE_WIDTH_8BIT       0x08
#define SAMPLE_WIDTH_16BIT      0x10

/* ADC width */
#define ADC_WIDTH_8BIT          0x08
#define ADC_WIDTH_10BIT         0x0A

/* Device capability flags */
#define DEV_CAPS_16BIT_LOGIC    (1 << 0)
#define DEV_CAPS_ADC            (1 << 1)
#define DEV_CAPS_ADC_10BIT      (1 << 2)

/* Operating mode */
enum ch32h417_libusb_mode {
	MODE_LOGIC_ANALYZER,
	MODE_ADC,
};

/*
 * Why the driver stopped an acquisition, reported through
 * SR_CONF_LINK_STOP_REASON.
 *
 * The device stops uploading on its own as soon as the USB link cannot
 * carry the configured sample rate, so the only thing worth reporting is
 * that samples stopped arriving before the capture was due to end. What
 * the host could conclude from byte counts is guesswork next to that, and
 * a host that is merely too slow to consume the data stays on
 * LINK_STOP_NONE.
 */
#define LINK_STOP_NONE           0  /* Not stopped by the driver */
#define LINK_STOP_NO_DATA        1  /* Device stopped sending data early */

/* ADC channels */
enum adc_channel {
	ADC_CHANNEL_1 = 0,
	ADC_CHANNEL_2 = 1,
};

/* Device profile */
struct ch32h417_libusb_profile {
	uint16_t vid;
	uint16_t pid;
	const char *vendor;
	const char *model;
	const char *SN_start;
	uint32_t dev_caps;
};

/* Device context */
struct dev_context {
	const struct ch32h417_libusb_profile *profile;

	/* Operating mode */
	enum ch32h417_libusb_mode mode;

	/* Sample rates */
	const uint64_t *samplerates;
	int num_samplerates;
	uint64_t cur_samplerate;

	/* Logic analyzer configuration */
	uint64_t limit_samples;
	uint64_t limit_frames;
	uint64_t capture_ratio;
	uint64_t num_frames;
	uint64_t sent_samples;
	gboolean frame_open;       /* a frame begin was sent and not yet ended */
	uint8_t sample_width;      /* 8bit or 16bit */
	int32_t num_channels;      /* 8 or 16 channels */
	double cur_threshold;    /* Current threshold value (0.6-1.5V/0.8-2.3V) */

	/*
	 * Which unit the threshold was last set in: 0 none, 1 the level at the
	 * pins, 2 the level at the buffer board input. Both write the same DAC
	 * code, so a capture that asks for both would end up with whichever
	 * happened to be applied last; that is reported instead of guessed.
	 */
	uint8_t threshold_set_by;

	/*
	 * What the board reports it was last given. Asked for once, then kept:
	 * both threshold keys describe the same DAC setting and there is no
	 * point in a second round trip. -1 means the board could not tell.
	 */
	int8_t threshold_read_state;
	uint16_t threshold_read_code;

	/*
	 * Per-channel glitch filter, in samples. It decides how the trigger
	 * comparison reads the signal; filter_output additionally asks for the
	 * samples handed to the session to be filtered too.
	 */
	uint8_t filter_width[16];
	uint16_t filter_active;    /* channels with a width above 0 */
	uint16_t filter_lag;       /* widest width, 0 when nothing is filtered */
	gboolean filter_output;
	struct sr_logic_filter_state filter;

	/* ADC configuration */
	uint8_t adc_width;         /* 8bit or 10bit */
	enum adc_channel adc_channel;
	GSList *enabled_analog_channels;

	/* Trigger */
	gboolean trigger_fired;
	gboolean acq_aborted;

	/*
	 * One of the LINK_STOP_* values: set when the driver itself stopped the
	 * last acquisition, so that the GUI can tell the user why.
	 */
	guint link_stop_reason;

	/*
	 * Bytes per second the device actually delivered during the last
	 * capture (SR_CONF_LINK_RATE). Set when the driver stops the capture
	 * because the device fell silent: against the rate that was asked for
	 * it says whether the link carried the rate or the host could not
	 * drain it.
	 */
	uint64_t link_rate;

	/*
	 * The last statistics window of the read loop, as the GUI shows it
	 * beside the memory note (SR_CONF_LINK_STATS): the bytes per second
	 * the device delivered and the bytes per second the configured rate
	 * needs, then the time trigger matching and feeding the session took
	 * per MiB and the worst gap between two reads, in milliseconds.
	 * Zero until the first window has passed.
	 */
	uint64_t stat_rate;
	uint64_t stat_need;
	double stat_trigger_ms;
	double stat_feed_ms;
	double stat_gap_ms;

	/*
	 * The key on the board. The device counts presses and the host keeps the
	 * number it read last, so a press is never hidden by one that happened
	 * before the previous answer was read. Whether the key may end a capture
	 * is the host's choice and travels down with the parameters.
	 */
	guint8 key_seq;            /* Count as the device last reported it */
	guint8 last_key_seq;       /* Count the host has already acted on */
	gboolean key_stop_enabled; /* A press ends the running capture */
	uint8_t led_brightness;   /* Indicator level, percent */
	gboolean key_available;    /* Firmware reports the counter at all */
	gboolean led_available;    /* Firmware drives the indicator at all */

	gboolean acq_started;     /* Acquisition fully started: the session source and the DF header exist */
	gboolean stop_sent;       /* Stop command already sent for this acquisition */
	struct soft_trigger_logic *stl;

	/* Firmware version */
	uint16_t fw_version;

	/* USB speed */
	gboolean is_usb2;

	/* USB transport */
	int device_index;          /* Device index */
	void *device_handle;       /* Device handle */
	
	/* Data read thread */
	GThread *read_thread;      /* Read thread */
	GMutex mutex;              /* Mutex */

	/*
	 * Guards the command endpoint. A command and the answer to it are
	 * one exchange, and two threads use the endpoint: the one that draws
	 * the window, while the board key is polled, and the sampling
	 * thread, which sets a capture up and takes it down. Without the
	 * lock a reply can be read by the wrong caller - the key poll's
	 * answer (0xb4) turns up where the answer to the parameters (0xb0)
	 * is expected - and the capture fails to start. Recursive, because
	 * the routines of a setup call each other.
	 */
	GRecMutex cmd_mutex;

	/* Data read buffer */
	size_t buffer_size;

	void (*send_data_proc)(struct sr_dev_inst *sdi,
		uint8_t *data, size_t length, size_t sample_width);
};

/*
 * Sample rate tables, defined in protocol.c. The index of an entry is
 * the clock divider index that is sent to the device, so entries may
 * only ever be appended at the end; inserting a rate in the middle
 * would shift the divider of every entry behind it. The declared sizes
 * are checked against the definitions by compile-time assertions in
 * protocol.c.
 */
SR_PRIV extern const uint64_t ch32h417_libusb_logic_samplerates_usb3[25];
SR_PRIV extern const uint64_t ch32h417_libusb_logic_samplerates_usb2_16ch[6];
SR_PRIV extern const uint64_t ch32h417_libusb_logic_samplerates_usb2_8ch[8];
SR_PRIV extern const uint64_t ch32h417_libusb_adc_samplerates[5];

/* Protocol function declarations */
SR_PRIV int ch32h417_libusb_send_command(struct sr_dev_inst *sdi,
	uint8_t cmd, uint8_t len, const uint8_t *data);
SR_PRIV int ch32h417_libusb_receive_response(struct sr_dev_inst *sdi,
	uint8_t expected_cmd, uint8_t *data, int data_size, int *len);

SR_PRIV int ch32h417_libusb_set_logic_params(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_set_led_brightness(const struct sr_dev_inst *sdi,
		uint8_t level);
SR_PRIV int ch32h417_libusb_set_threshold_value(const struct sr_dev_inst *sdi, uint16_t value);
SR_PRIV int ch32h417_libusb_get_logic_params(const struct sr_dev_inst *sdi,
	uint8_t *width, uint8_t *div, uint8_t *key_seq);
/*
 * Ask the device for its key counter and report whether it moved since the
 * last call. One place reads it, so the caller that decides to start a
 * capture and the one that explains why one ended cannot steal the press
 * from each other.
 */
SR_PRIV gboolean ch32h417_libusb_key_seq_changed(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_get_logic_level(const struct sr_dev_inst *sdi,
	uint16_t *level);

SR_PRIV int ch32h417_libusb_set_adc_params(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_set_adc_channel(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_get_adc_params(const struct sr_dev_inst *sdi,
	uint8_t *width, uint8_t *div);
SR_PRIV int ch32h417_libusb_get_adc_channel(const struct sr_dev_inst *sdi,
	uint8_t *channel);

SR_PRIV int ch32h417_libusb_start_logic(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_stop_logic(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_start_adc(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_stop_adc(const struct sr_dev_inst *sdi);

SR_PRIV struct dev_context *ch32h417_libusb_dev_new(void);
SR_PRIV gboolean ch32h417_libusb_detect_usb_speed(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_get_fw_version(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_acquisition_start(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_acquisition_stop(const struct sr_dev_inst *sdi);
SR_PRIV int ch32h417_libusb_enter_iap(const struct sr_dev_inst *sdi);

/*
 * Stop the data read thread and wait for it to be gone. Has to be called
 * before the device context and the device instance are freed: the thread
 * uses both, and neither may go away while it is still running. Safe to
 * call when there is no thread.
 */
SR_PRIV void ch32h417_libusb_join_read_thread(struct sr_dev_inst *sdi);

#endif /* LIBSIGROK_HARDWARE_WCH_CH32H417_PROTOCOL_H */
