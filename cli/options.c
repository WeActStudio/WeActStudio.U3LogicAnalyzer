/*
 * This file is part of u3logicanalyzer-cli, a fork of the sigrok-cli project.
 *
 * Copyright (C) 2013 Bert Vermeulen <bert@biot.com>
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
#include "u3logicanalyzer-cli.h"

gboolean opt_version = FALSE;
gboolean opt_list_supported = FALSE;
gboolean opt_list_supported_wiki = FALSE;
gint opt_loglevel = SR_LOG_WARN; /* Show errors+warnings by default. */
gboolean opt_scan_devs = FALSE;
gboolean opt_dont_scan = FALSE;
gboolean opt_wait_trigger = FALSE;
gchar *opt_input_file = NULL;
gchar *opt_output_file = NULL;
gchar *opt_drv = NULL;
gchar **opt_configs = NULL;
gchar *opt_channels = NULL;
gchar *opt_channel_group = NULL;
gchar *opt_triggers = NULL;
gchar **opt_pds = NULL;
#ifdef HAVE_SRD
gchar *opt_pd_annotations = NULL;
gchar *opt_pd_meta = NULL;
gchar *opt_pd_binary = NULL;
gboolean opt_pd_samplenum = FALSE;
gboolean opt_pd_jsontrace = FALSE;
#endif
gchar *opt_input_format = NULL;
gchar *opt_output_format = NULL;
gchar *opt_transform_module = NULL;
gboolean opt_show = FALSE;
gchar *opt_time = NULL;
gchar *opt_samples = NULL;
gchar *opt_frames = NULL;
gboolean opt_continuous = FALSE;
gchar **opt_gets = NULL;
gboolean opt_set = FALSE;
gboolean opt_list_serial = FALSE;

/*
 * Defines a callback function that generates an error if an
 * option occurs twice.
 */
#define CHECK_ONCE(option) \
static gboolean check_ ## option                                          \
	(const gchar *option_name, const gchar *value,                    \
	gpointer data, GError **error)                                    \
{                                                                         \
	(void)data;                                                       \
                                                                          \
	static gboolean seen = FALSE;                                     \
	if (seen) {                                                       \
		g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED, \
		            "superfluous option \"%s\"", option_name);    \
		return FALSE;                                             \
	}                                                                 \
                                                                          \
	option = g_strdup(value);                                         \
	seen = TRUE;                                                      \
	return TRUE;                                                      \
}

CHECK_ONCE(opt_drv)
CHECK_ONCE(opt_input_format)
CHECK_ONCE(opt_output_format)
CHECK_ONCE(opt_transform_module)
CHECK_ONCE(opt_channels)
CHECK_ONCE(opt_channel_group)
CHECK_ONCE(opt_triggers)
#ifdef HAVE_SRD
CHECK_ONCE(opt_pd_annotations)
CHECK_ONCE(opt_pd_meta)
CHECK_ONCE(opt_pd_binary)
#endif
CHECK_ONCE(opt_time)
CHECK_ONCE(opt_samples)
CHECK_ONCE(opt_frames)

#undef CHECK_STR_ONCE

static gchar **input_file_array = NULL;
static gchar **output_file_array = NULL;

static const GOptionEntry optargs[] = {
	{"version", 'V', 0, G_OPTION_ARG_NONE, &opt_version,
			"Show version", NULL},
	{"list-supported", 'L', 0, G_OPTION_ARG_NONE, &opt_list_supported,
			"List supported devices/modules/decoders; the driver names are "
			"the ones -d takes", NULL},
	{"list-supported-wiki", 0, 0, G_OPTION_ARG_NONE, &opt_list_supported_wiki,
			"List supported decoders (MediaWiki)", NULL},
	{"loglevel", 'l', 0, G_OPTION_ARG_INT, &opt_loglevel,
			"Set loglevel, 0 quiet to 5 most verbose", "<level>"},
	{"driver", 'd', 0, G_OPTION_ARG_CALLBACK, &check_opt_drv,
			"The driver to use; -L lists the names", "<driver>"},
	{"config", 'c', 0, G_OPTION_ARG_STRING_ARRAY, &opt_configs,
			"Set a device option as key=value. Several in one argument are "
			"separated by colons, as in samplerate=4m:filter_output=true; "
			"repeat -c for more. The keys and the values a driver accepts "
			"are what -d <driver> --show prints", "<key=value>[:<key=value>...]"},
	{"input-file", 'i', 0, G_OPTION_ARG_FILENAME_ARRAY, &input_file_array,
			"Load input from a file instead of a device", "<file>"},
	{"input-format", 'I', 0, G_OPTION_ARG_CALLBACK, &check_opt_input_format,
			"Input format; taken from the file name unless given", "<format>"},
	{"output-file", 'o', 0, G_OPTION_ARG_FILENAME_ARRAY, &output_file_array,
			"Save the output to a file; the format follows the extension "
			"unless -O is given", "<file>"},
	{"output-format", 'O', 0, G_OPTION_ARG_CALLBACK, &check_opt_output_format,
			"Output format", "<format>"},
	{"transform-module", 'T', 0, G_OPTION_ARG_CALLBACK, &check_opt_transform_module,
			"Transform module; only applies to an acquisition", "<module>"},
	{"channels", 'C', 0, G_OPTION_ARG_CALLBACK, &check_opt_channels,
			"Channels to use, as a comma separated list", "<channels>"},
	{"channel-group", 'g', 0, G_OPTION_ARG_CALLBACK, &check_opt_channel_group,
			"Channel groups", "<group>"},
	{"triggers", 't', 0, G_OPTION_ARG_CALLBACK, &check_opt_triggers,
			"Trigger configuration", "<trigger>"},
	{"wait-trigger", 'w', 0, G_OPTION_ARG_NONE, &opt_wait_trigger,
			"Wait for trigger", NULL},
#ifdef HAVE_SRD
	{"protocol-decoders", 'P', 0, G_OPTION_ARG_STRING_ARRAY, &opt_pds,
			"Protocol decoders to run", "<decoder>"},
	{"protocol-decoder-annotations", 'A', 0, G_OPTION_ARG_CALLBACK, &check_opt_pd_annotations,
			"Protocol decoder annotation(s) to show", "<decoder[=annotation]>"},
	{"protocol-decoder-meta", 'M', 0, G_OPTION_ARG_CALLBACK, &check_opt_pd_meta,
			"Protocol decoder meta output to show", "<decoder=meta>"},
	{"protocol-decoder-binary", 'B', 0, G_OPTION_ARG_CALLBACK, &check_opt_pd_binary,
			"Protocol decoder binary output to show", "<decoder=binary>"},
	{"protocol-decoder-samplenum", 0, 0, G_OPTION_ARG_NONE, &opt_pd_samplenum,
			"Show sample numbers in decoder output", NULL},
	{"protocol-decoder-jsontrace", 0, 0, G_OPTION_ARG_NONE, &opt_pd_jsontrace,
			"Output in Google Trace Event format (JSON)", NULL},
#endif
	{"scan", 0, 0, G_OPTION_ARG_NONE, &opt_scan_devs,
			"Scan for devices", NULL},
	{"dont-scan", 'D', 0, G_OPTION_ARG_NONE, &opt_dont_scan,
			"Don't auto-scan (use -d spec only)", NULL},
	{"show", 0, 0, G_OPTION_ARG_NONE, &opt_show,
			"Show device/format/decoder details, including the options a "
			"driver takes", NULL},
	{"time", 0, 0, G_OPTION_ARG_CALLBACK, &check_opt_time,
			"Stop after this many milliseconds", "<milliseconds>"},
	{"samples", 0, 0, G_OPTION_ARG_CALLBACK, &check_opt_samples,
			"Stop after this many samples", "<count>"},
	{"frames", 0, 0, G_OPTION_ARG_CALLBACK, &check_opt_frames,
			"Stop after this many frames; needs --samples or --time as well",
			"<count>"},
	{"continuous", 0, 0, G_OPTION_ARG_NONE, &opt_continuous,
			"Sample continuously until interrupted", NULL},
	{"get", 0, 0, G_OPTION_ARG_STRING_ARRAY, &opt_gets,
			"Read device options and exit", "<option>"},
	{"set", 0, 0, G_OPTION_ARG_NONE, &opt_set,
			"Set device options and exit", NULL},
	{"list-serial", 0, 0, G_OPTION_ARG_NONE, &opt_list_serial,
			"List available serial/HID/BT/BLE ports", NULL},
	{NULL, 0, 0, 0, NULL, NULL, NULL}
};

/*
 * Printed under the option table, both by -h and by a run with no options at
 * all. The table alone says what each option is called, not how to use it.
 */
static const char help_text[] =
	"Examples:\n"
	"\n"
	"  List the drivers, then what one of them offers:\n"
	"    -L\n"
	"    -d wch-ch32h417 --show\n"
	"\n"
	"  Capture 1,000,000 samples and save them. The extension decides the\n"
	"  format, so .sr writes a session file:\n"
	"    -d wch-ch32h417 --samples 1000000 -o capture.sr\n"
	"\n"
	"  The same with the device configured. Quotes keep the shell away from\n"
	"  the comma separated values, and logic_filter takes one width per\n"
	"  channel:\n"
	"    -d wch-ch32h417 -c \"samplerate=4m\" --samples 1000000 -o capture.sr\n"
	"    -d wch-ch32h417 -c \"logic_filter=10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0\"\n"
	"        --samples 1000000 -o capture.sr\n"
	"\n"
	"  Ask the driver to hand out the filtered samples rather than the raw\n"
	"  ones, so nothing filters the stream a second time:\n"
	"    -c \"filter_output=true\"\n"
	"\n"
	"  Read a capture back and decode it, instead of using a device:\n"
	"    -i capture.sr -P uart:rx=D0:tx=D1 -A uart\n"
	"\n"
	"Notes:\n"
	"  A capture needs one of --samples, --time, --frames or --continuous;\n"
	"  --frames also needs --samples or --time to know how wide a frame is.\n"
	"  Run -d <driver> --show first: the sampling rates and the range of\n"
	"  every option are what the driver reports, not something this tool\n"
	"  can guess.\n";

/*
 * Parses the command line and sets all the 'opt_...' variables.
 * Returns zero on success, non-zero otherwise.
 */
int parse_options(int argc, char **argv)
{
	GError *error = NULL;
	GOptionContext *context = g_option_context_new(
		"- capture, decode and save a logic analyzer stream");
	int ret = 1;

	g_option_context_set_description(context, help_text);
	g_option_context_add_main_entries(context, optargs, NULL);

	if (!g_option_context_parse(context, &argc, &argv, &error)) {
		g_critical("%s", error->message);
		goto done;
	}

	/*
	 * Because of encoding issues with filenames (mentioned in the glib
	 * documentation), we don't check them with a callback function, but
	 * collect them into arrays and then check if the arrays contain at
	 * most one element.
	 */
	if (NULL != input_file_array) {
		if (NULL != input_file_array[0] && NULL != input_file_array[1]) {
			g_critical("option \"--input-file/-i\" only allowed once");
			goto done;
		}
		opt_input_file = g_strdup(input_file_array[0]);
	}

	if (NULL != output_file_array) {
		if (NULL != output_file_array[0] && NULL != output_file_array[1]) {
			g_critical("option \"--output-file/-o\" only allowed once");
			goto done;
		}
		opt_output_file = g_strdup(output_file_array[0]);
	}

	if (1 != argc) {
		g_critical("superfluous command line argument \"%s\"", argv[1]);
		goto done;
	}

	ret = 0;

done:
	g_option_context_free(context);
	g_strfreev(input_file_array);
	g_strfreev(output_file_array);
	input_file_array = NULL;
	output_file_array = NULL;

	return ret;
}

void show_help(void)
{
	GOptionContext *context = g_option_context_new(
		"- capture, decode and save a logic analyzer stream");
	g_option_context_set_description(context, help_text);
	g_option_context_add_main_entries(context, optargs, NULL);

	char *help = g_option_context_get_help(context, TRUE, NULL);
	printf("%s", help);
	g_free(help);

	g_option_context_free(context);
}
