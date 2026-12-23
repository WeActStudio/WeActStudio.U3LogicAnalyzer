/*
 * Tests for soft_trigger_logic_check() and the pre-trigger window hand-over
 * (libsigrok/src/soft-trigger.c).
 *
 * The function under test is linked with three stand-ins for libsigrok
 * (sr_log, sr_session_send, std_session_send_df_trigger) that record the
 * logic packets instead of handing them to a session; no device and no
 * libsigrok library are needed, only glib and the config.h of a configured
 * libsigrok build.
 *
 * Build and run (MSYS2 mingw64, from the repository root, $BUILD = the CMake
 * build directory that holds libsigrok_build/config.h and its include/):
 *   gcc -std=c99 -O1 -Wall -Wextra -o /i/la_cache/soft_trigger_test \
 *       libsigrok/tests/soft_trigger_test.c libsigrok/src/soft-trigger.c \
 *       -I$BUILD/libsigrok_build -I$BUILD/libsigrok_build/include \
 *       -Ilibsigrok/include -Ilibsigrok -Ilibsigrok/src \
 *       $(pkg-config --cflags --libs glib-2.0 libusb-1.0)
 *   /i/la_cache/soft_trigger_test
 *
 * What is checked: the pre-trigger window a driver sends after a match is the
 * exact run of input samples that ends at the trigger mark. The drivers hand
 * the window over in 8 MiB slices while they keep reading their device
 * (protocol.c, soft_trigger_logic_send_pre_trigger()), so a window larger
 * than one slice is the interesting case: it used to restart at the front of
 * the circular buffer at every slice and repeat the first 8 MiB.
 */

#include <config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glib.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"

static int checks;
static int failures;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

/* ---- the three libsigrok symbols soft-trigger.c refers to ---- */

static uint8_t *cap;		/* logic bytes handed to the session, in order */
static size_t cap_len;
static size_t cap_cap;
static int logic_packets;
static int trigger_packets;

SR_PRIV int sr_log(int loglevel, const char *format, ...)
{
	(void)loglevel;
	(void)format;
	return 0;
}

SR_PRIV int sr_session_send(const struct sr_dev_inst *sdi,
		const struct sr_datafeed_packet *packet)
{
	(void)sdi;

	if (packet->type == SR_DF_LOGIC) {
		const struct sr_datafeed_logic *lg = packet->payload;

		if (cap_len + lg->length > cap_cap) {
			cap_cap = (cap_len + lg->length) * 2 + 4096;
			cap = realloc(cap, cap_cap);
			if (!cap)
				abort();
		}
		memcpy(cap + cap_len, lg->data, (size_t)lg->length);
		cap_len += (size_t)lg->length;
		logic_packets++;
	} else if (packet->type == SR_DF_TRIGGER) {
		trigger_packets++;
	}
	return SR_OK;
}

SR_PRIV int std_session_send_df_trigger(const struct sr_dev_inst *sdi)
{
	(void)sdi;
	trigger_packets++;
	return SR_OK;
}

/* ---- the experiment ---- */

struct run_result {
	uint64_t fired_at;	/* index of the sample the match was reported at */
	uint64_t flushed;	/* samples handed over after the match */
	int logic_packets;
	int trigger_packets;
	int identical;		/* window == the input samples before the mark */
	uint64_t first_bad;	/* sample index inside the window of the first difference */
};

/*
 * Feeds `total` samples of a 16-channel stream through the trigger, with D0
 * rising at sample `trigger_at` (held high for 100 samples when a filter is
 * on, or the glitch filter would swallow it). After the match the window is
 * handed over the way the driver does it: in `slice` byte pieces, or in one
 * go when slice is 0 (the non-deferred path demo and fx2lafw take).
 */
static void run_case(uint64_t pre, uint64_t trigger_at, gboolean filter_on,
		gsize slice, struct run_result *res)
{
	const int us = 2;
	const uint64_t total = trigger_at + 100000;
	uint16_t *s = calloc((size_t)total, (size_t)us);
	const uint64_t chunk = 131072;	/* samples per check() call: 256 KiB */
	struct sr_channel ch;
	struct sr_trigger_match mt;
	struct sr_trigger_stage stg;
	struct sr_trigger trg;
	struct sr_dev_inst sdi;
	struct soft_trigger_logic *stl;
	uint64_t fed = 0, trig_pos = 0, want, start;
	uint64_t pre_sent = 0;
	guint64 flushed = 0;
	int off = -1;
	uint64_t i;

	memset(res, 0, sizeof(*res));

	/* Content the trigger does not look at: D0 is 0 everywhere here. */
	srand(1234);
	for (i = 0; i < total; i++)
		s[i] = (uint16_t)(rand() & 0xFFFE);
	for (i = 0; i < (filter_on ? 100 : 1); i++)
		s[trigger_at + i] |= 1;	/* D0: 0 -> 1 at trigger_at */

	memset(&ch, 0, sizeof(ch));
	memset(&mt, 0, sizeof(mt));
	memset(&stg, 0, sizeof(stg));
	memset(&trg, 0, sizeof(trg));
	memset(&sdi, 0, sizeof(sdi));
	ch.index = 0;
	ch.enabled = TRUE;
	ch.type = SR_CHANNEL_LOGIC;
	ch.name = (char *)"D0";
	mt.channel = &ch;
	mt.match = SR_TRIGGER_RISING;
	stg.stage = 0;
	stg.matches = g_slist_append(NULL, &mt);
	trg.name = (char *)"t";
	trg.stages = g_slist_append(NULL, &stg);

	stl = soft_trigger_logic_new(&sdi, &trg, pre, us, FALSE);
	CHECK(stl != NULL, "soft_trigger_logic_new failed");
	if (!stl)
		return;
	if (filter_on) {
		static const uint8_t widths[16] = {
			20, 20, 20, 20, 20, 20, 20, 20,
			20, 20, 20, 20, 20, 20, 20, 20 };
		soft_trigger_logic_set_filter(stl, widths, 16);
	}
	if (slice)
		soft_trigger_logic_set_deferred_send(stl, TRUE);

	cap_len = 0;
	logic_packets = 0;
	trigger_packets = 0;

	while (fed < total) {
		uint64_t n = total - fed < chunk ? total - fed : chunk;

		off = soft_trigger_logic_check(stl,
			(uint8_t *)(s + fed), (int)(n * us), &pre_sent);
		if (off > -1) {
			trig_pos = fed + (uint64_t)off;
			break;
		}
		fed += n;
	}
	CHECK(off > -1, "trigger never fired (pre %llu, at %llu)",
		(unsigned long long)pre, (unsigned long long)trigger_at);
	if (off < 0) {
		soft_trigger_logic_free(stl);
		free(s);
		return;
	}

	if (slice) {
		/* What the read loop does after a match. */
		while (soft_trigger_logic_pre_trigger_pending(stl) > 0)
			soft_trigger_logic_send_pre_trigger(stl, slice, &flushed);
		CHECK(trigger_packets == 0,
			"deferred: check() sent a trigger packet itself");
	} else {
		/* Non-deferred: check() handed the whole window over itself. */
		flushed = pre_sent;
	}

	res->fired_at = trig_pos;
	res->flushed = flushed;
	res->logic_packets = logic_packets;
	res->trigger_packets = trigger_packets;

	/* The window: the `pre` input samples right before the mark. */
	start = trig_pos >= pre ? trig_pos - pre : 0;
	want = trig_pos - start;
	CHECK(flushed == want,
		"window: handed over %llu samples, expected %llu (pre %llu)",
		(unsigned long long)flushed, (unsigned long long)want,
		(unsigned long long)pre);
	CHECK(cap_len == want * us,
		"window: %llu bytes on the session, expected %llu",
		(unsigned long long)cap_len, (unsigned long long)(want * us));

	res->identical = 1;
	for (i = 0; i < want && i * us + us <= cap_len; i++) {
		if (memcmp(cap + i * us, s + start + i, us) != 0) {
			res->identical = 0;
			res->first_bad = i;
			break;
		}
	}
	if (!res->identical)
		printf("  first difference at window sample %llu (%.1f MiB into it)\n",
			(unsigned long long)res->first_bad,
			res->first_bad * us / 1048576.0);

	soft_trigger_logic_free(stl);
	free(s);
}

static const gsize slice = (gsize)8 * 1024 * 1024;

static void test_full_window_over_slice(void)
{
	struct run_result r;

	/* 6,000,000 samples = 12 MB of pre-trigger, window full at the match. */
	run_case(6000000ULL, 9000000ULL, FALSE, slice, &r);
	CHECK(r.fired_at == 9000000ULL, "fired at %llu",
		(unsigned long long)r.fired_at);
	CHECK(r.trigger_packets == 0,
		"deferred: trigger packet sent by check()");
	CHECK(r.identical, "full 12 MB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	printf("full window 12 MB, 8 MiB slices: %s (%d packets)\n",
		r.identical ? "ok" : "BROKEN", r.logic_packets);
}

static void test_early_trigger_over_slice(void)
{
	struct run_result r;

	/*
	 * arm_when_full is off: the trigger comes at 4,500,000 samples with
	 * 6,000,000 asked for, so the window holds 9 MB - still more than
	 * one slice.
	 */
	run_case(6000000ULL, 4500000ULL, FALSE, slice, &r);
	CHECK(r.fired_at == 4500000ULL, "fired at %llu",
		(unsigned long long)r.fired_at);
	CHECK(r.flushed == 4500000ULL, "flushed %llu",
		(unsigned long long)r.flushed);
	CHECK(r.identical, "early-trigger 9 MB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	printf("early trigger, 9 MB window, 8 MiB slices: %s\n",
		r.identical ? "ok" : "BROKEN");
}

static void test_filtered_match_over_slice(void)
{
	struct run_result r;

	/* The trigger judges the filtered stream; the window is the raw input. */
	run_case(6000000ULL, 9000000ULL, TRUE, slice, &r);
	CHECK(r.identical, "filtered match, 12 MB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	printf("filtered match (width 20), 12 MB window: %s\n",
		r.identical ? "ok" : "BROKEN");
}

static void test_control_small_window(void)
{
	struct run_result r;

	/* 2,000,000 samples = 4 MB: one slice, the case that always worked. */
	run_case(2000000ULL, 9000000ULL, FALSE, slice, &r);
	CHECK(r.identical, "4 MB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	/* One slice: a full ring may still hand over in two runs, at its wrap. */
	CHECK(r.logic_packets == 1 || r.logic_packets == 2,
		"4 MB window in %d packets, expected 1 or 2", r.logic_packets);
	printf("control, 4 MB window (%d packets): %s\n", r.logic_packets,
		r.identical ? "ok" : "BROKEN");
}

static void test_control_exact_slice(void)
{
	struct run_result r;

	/* Exactly one slice: 4,194,304 samples * 2 bytes = 8 MiB. */
	run_case(4194304ULL, 9000000ULL, FALSE, slice, &r);
	CHECK(r.identical, "8 MiB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	printf("control, window == one slice (8 MiB): %s\n",
		r.identical ? "ok" : "BROKEN");
}

static void test_control_not_deferred(void)
{
	struct run_result r;

	/*
	 * The path demo and fx2lafw take: check() sends the window and the
	 * trigger packet itself, in one go.
	 */
	run_case(6000000ULL, 9000000ULL, FALSE, 0, &r);
	CHECK(r.identical, "non-deferred 12 MB window differs, first bad sample %llu",
		(unsigned long long)r.first_bad);
	CHECK(r.trigger_packets == 1, "non-deferred: %d trigger packets, expected 1",
		r.trigger_packets);
	printf("control, non-deferred 12 MB window: %s\n",
		r.identical ? "ok" : "BROKEN");
}

/*
 * Two stages: the rewind of a failed later stage has to seed the rescan
 * with the sample before the one it restarts at. Stage 0 is an EDGE on D0
 * and stage 1 a RISING on D1: stage 0 matches on D0 at sample 10, stage 1
 * fails at 11 (D1 does not rise there), the rescan from 11 has to see D0
 * changing at 11 against sample 10 - with the failing sample as its own
 * previous it cannot - and then D1 rising at 12 fires the trigger.
 */
static void test_multistage_rewind(void)
{
	const int us = 2;
	const int nsamp = 64;
	uint16_t s[64];
	struct sr_channel ch0, ch1;
	struct sr_trigger_match m0, m1;
	struct sr_trigger_stage stg0, stg1;
	struct sr_trigger trg;
	struct sr_dev_inst sdi;
	struct soft_trigger_logic *stl;
	int off, i;
	uint64_t pts = 0;

	memset(s, 0, sizeof(s));
	s[10] |= 1u;			/* D0: 0 -> 1 at 10, 1 -> 0 at 11 */
	for (i = 12; i < nsamp; i++)
		s[i] |= 2u;		/* D1: 0 -> 1 at 12 */

	memset(&ch0, 0, sizeof(ch0));
	memset(&ch1, 0, sizeof(ch1));
	memset(&m0, 0, sizeof(m0));
	memset(&m1, 0, sizeof(m1));
	memset(&stg0, 0, sizeof(stg0));
	memset(&stg1, 0, sizeof(stg1));
	memset(&trg, 0, sizeof(trg));
	memset(&sdi, 0, sizeof(sdi));
	ch0.index = 0;
	ch0.enabled = TRUE;
	ch0.type = SR_CHANNEL_LOGIC;
	ch0.name = (char *)"D0";
	ch1.index = 1;
	ch1.enabled = TRUE;
	ch1.type = SR_CHANNEL_LOGIC;
	ch1.name = (char *)"D1";
	m0.channel = &ch0;
	m0.match = SR_TRIGGER_EDGE;
	m1.channel = &ch1;
	m1.match = SR_TRIGGER_RISING;
	stg0.stage = 0;
	stg0.matches = g_slist_append(NULL, &m0);
	stg1.stage = 1;
	stg1.matches = g_slist_append(NULL, &m1);
	trg.name = (char *)"t";
	trg.stages = g_slist_append(g_slist_append(NULL, &stg0), &stg1);

	stl = soft_trigger_logic_new(&sdi, &trg, 0, us, FALSE);
	CHECK(stl != NULL, "multistage: soft_trigger_logic_new failed");
	if (!stl)
		return;

	/* Two calls: the second one enters with samples already scanned. */
	off = soft_trigger_logic_check(stl, (uint8_t *)s, 8 * us, &pts);
	CHECK(off == -1, "multistage: fired too early, off %d", off);
	off = soft_trigger_logic_check(stl, (uint8_t *)(s + 8),
		(nsamp - 8) * us, &pts);
	CHECK(off == 4, "multistage: fired at sample %d, expected 12",
		off < 0 ? off : off + 8);
	printf("multistage rewind (edge then rising): %s\n",
		off == 4 ? "ok" : "BROKEN");

	soft_trigger_logic_free(stl);
	g_slist_free(stg0.matches);
	g_slist_free(stg1.matches);
	g_slist_free(trg.stages);
}

static void test_zero_pretrigger_window(void)
{
	struct run_result r;

	/* capture_ratio 0: no pre-trigger window asked for at all. */
	run_case(0ULL, 5000ULL, FALSE, slice, &r);
	CHECK(r.fired_at == 5000ULL, "zero window: fired at %llu",
		(unsigned long long)r.fired_at);
	CHECK(r.flushed == 0, "zero window: flushed %llu",
		(unsigned long long)r.flushed);
	CHECK(r.identical, "zero window: unexpected window content");
	printf("zero pre-trigger window: %s\n", r.fired_at == 5000ULL ? "ok" : "BROKEN");
}

int main(void)
{
	test_full_window_over_slice();
	test_early_trigger_over_slice();
	test_filtered_match_over_slice();
	test_control_small_window();
	test_control_exact_slice();
	test_control_not_deferred();
	test_multistage_rewind();
	test_zero_pretrigger_window();

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
